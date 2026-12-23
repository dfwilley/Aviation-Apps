/*
  Hangar Board — 7.5" e-paper status board for the hangar.
  Runs on an ESP32, an ESP32-S3 or a Raspberry Pi Pico W (the Pico with Wi-Fi).
  Shows current METAR (decoded), density altitude, sunrise/sunset and TAF for one
  airport, plus aircraft maintenance and pilot currency due items. Due items can be
  loaded from the Access maintenance database on the settings page (read-only).
  The Hobbs time can follow the owner's MyFlightbook logbook (read-only, optional).
  A push button steps through extra pages: weather, TFRs with SIGMETs and AIRMETs, and fuel prices for airports the owner
  lists, and recent flights from MyFlightbook. After a few minutes the main screen comes back by itself.

  Weather: aviationweather.gov (NWS Aviation Weather Center data API).
  First power-up: join the Wi-Fi network "HangarBoard-Setup" on your phone and
  enter your hangar Wi-Fi. Settings page afterward: http://hangarboard.local
*/
#define ENABLE_GxEPD2_GFX 1   // lets one program drive any of the three displays
#if defined(ARDUINO_ARCH_RP2040)
#define HB_PICO 1               // Raspberry Pi Pico W, Arduino-Pico core (earlephilhower)
#else
#define HB_PICO 0               // ESP32 or ESP32-S3
#endif
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <SPI.h>
#if HB_PICO
#include <LEAmDNS.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <Updater.h>
#else
#include <WiFiManager.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_random.h>
#include <Update.h>
#endif
#include <GxEPD2_BW.h>
#include <GxEPD2_3C.h>
#include <time.h>
#include "board_logic.h"
#include "board_draw.h"
#include "pages_draw.h"
#include "web_assets.h"

using namespace hb;

#if HB_PICO
static const int HB_BOARD = BOARD_PICO_W;
static const char* HB_BOARD_NAME = "pico";
#elif CONFIG_IDF_TARGET_ESP32S3
static const int HB_BOARD = BOARD_ESP32S3;
static const char* HB_BOARD_NAME = "esp32s3";
#else
static const int HB_BOARD = BOARD_ESP32;
static const char* HB_BOARD_NAME = "esp32";
#endif
static const char* FW_VERSION = "1.26.1";
static const char* AP_NAME = "HangarBoard-Setup";

Config cfg;
BoardData data;
WebServer server(80);
std::vector<WifiNet> wifiNets;  // up to five networks, saved on the board (Pico: its flash storage; ESP32 since 1.23: with the settings); it joins whichever is in range
unsigned wifiTurn = 0;
std::string wifiUse, wifiNote;      // "Use this network" on the settings page: the name waiting to be joined, and what came of the last one
#if !HB_PICO
Preferences prefs;
WiFiManager wm;
#endif
GxEPD2_GFX* epd = nullptr;
bool epdRed = false;
unsigned long lastUpdate = 0;
unsigned long drawT0 = 0; long lastDrawMs = -1;   // how long the last screen draw took: tells whether the display answered
bool wantUpdate = true, wantRestart = false, timeOk = false;
bool clockMissed = false;          // the main screen was last worked out without the time; it is redone as soon as the time arrives (1.26.1)
bool missedUpdate = false, missedFeed = false, missedMfb = false;   // skipped for lack of Wi-Fi; done as soon as it returns
std::string lastMetarRaw, lastTafRaw, lastUpdatedText;
// Extra pages: the push button (or the phone) moves to the next one; the main screen returns after cfg.pageMin minutes.
// A second input steps backwards: a two-position switch that sets the button's direction, or a second button.
int curPage = PAGE_MAIN, btnPin = -1, backPin = -1;
volatile int pressCount = 0, backCount = 0, webSteps = 0; volatile unsigned long lastPressMs = 0, lastBackMs = 0;
unsigned long pageShownAt = 0;
std::vector<FuelPrice> feedFuel; std::string feedFuelDate;      // from the daily data file
// A board with no daily data file (or one whose file carries no prices) reads the public prices file instead: the same
// ten airports near Tucson, written each morning. It is fetched when the Fuel page is shown, at most every 6 hours.
static const char* FUEL_URL = "https://dfwilley.github.io/Aviation-Apps/hangar-board/fuel/tucson.json";
std::vector<FuelPrice> pubFuel; std::string pubFuelDate; unsigned long pubFuelAt = 0;
std::vector<FlightRow> mfbRecent;                               // from the same MyFlightbook answer that gives the Hobbs time

/* ---------- settings storage ---------- */
#if HB_PICO
String readFile(const char* path) {
  File f = LittleFS.open(path, "r"); if (!f) return "";
  String s = f.readString(); f.close(); return s;
}
void writeFile(const char* path, const String& s) {
  File f = LittleFS.open(path, "w"); if (!f) return;
  f.print(s); f.close();
}
// Up to 1.11 the Pico kept 256 KB at the end of its memory for saved settings. 1.12 keeps 1 MB there, so a new
// version downloaded over Wi-Fi has somewhere to wait. The bigger space starts earlier in the memory and comes up
// empty the first time, but the old one is still sitting at the end: read the saved files out of it once.
extern uint8_t _FS_start; extern uint8_t _FS_end;
void bringOldSettings() {
  const uint32_t oldSize = 262144;
  if (LittleFS.exists("/cfg.json") || LittleFS.exists("/wifi.json")) return;
  if ((uint32_t)(&_FS_end - &_FS_start) <= oldSize) return;
  struct Kept { String name; std::vector<uint8_t> bytes; }; std::vector<Kept> kept;
  {
    FS old = FS(FSImplPtr(new littlefs_impl::LittleFSImpl(&_FS_end - oldSize, oldSize, 256, 4096, 4)));
    LittleFSConfig c; c.setAutoFormat(false); old.setConfig(c);          // never wipe it: if it can't be read, leave it alone
    if (!old.begin()) return;
    Dir d = old.openDir("/");
    while (d.next() && kept.size() < 8) {
      if (!d.isFile() || d.fileSize() > 32768) continue;
      File f = d.openFile("r"); if (!f) continue;
      Kept k; k.name = d.fileName(); k.bytes.resize(f.size());
      size_t got = f.read(k.bytes.data(), k.bytes.size()); f.close();
      if (got == k.bytes.size()) kept.push_back(k);
    }
    old.end();
  }
  for (auto& k : kept) {                                          // written only after the old space is closed
    File f = LittleFS.open(k.name.startsWith("/") ? k.name : String("/") + k.name, "w"); if (!f) continue;
    f.write(k.bytes.data(), k.bytes.size()); f.close();
  }
}
void loadConfig() {
  LittleFS.begin();
  bringOldSettings();
  applyPreset(cfg, HB_BOARD);
  String s = readFile("/cfg.json");
  if (s.length()) configFromJson(cfg, std::string(s.c_str()), HB_BOARD);
}
void saveConfig() { writeFile("/cfg.json", configToJson(cfg).c_str()); }
void restartBoard() { rp2040.reboot(); }
#else
void loadConfig() {
  applyPreset(cfg, HB_BOARD);
  prefs.begin("hb", true); String s = prefs.getString("cfg", ""); prefs.end();
  if (s.length()) configFromJson(cfg, std::string(s.c_str()), HB_BOARD);
}
void saveConfig() { prefs.begin("hb", false); prefs.putString("cfg", configToJson(cfg).c_str()); prefs.end(); }
void restartBoard() { ESP.restart(); }
#endif

/* ---------- display ---------- */
typedef GxEPD2_3C<GxEPD2_750c_GDEY075Z08, GxEPD2_750c_GDEY075Z08::HEIGHT / 4> PanelRedGoodDisplay;
typedef GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4> PanelRedWaveshare;
typedef GxEPD2_BW<GxEPD2_750_GDEY075T7, GxEPD2_750_GDEY075T7::HEIGHT / 2> PanelBwGoodDisplay;
typedef GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT / 2> PanelBwWaveshare;

#if HB_PICO
// The Pico has two SPI buses; which one depends on the clock pin. Point the display at the right one.
// The display also calls serveWhileDrawing() while it waits for the panel, so web pages keep answering
// during a redraw. Without that, a missing or wrongly set display stalls the pages for minutes.
#define HB_USE_BUS(d) { (d)->epd2.selectSPI(picoBus(), SPISettings(4000000, MSBFIRST, SPI_MODE0)); (d)->epd2.setBusyCallback(serveWhileDrawing); }
SPIClassRP2040& picoBus() { return picoSpiBus(cfg.sck, cfg.mosi) == 1 ? SPI1 : SPI; }
WebServer* liveServer = nullptr;   // whichever web server is answering right now (setup page or settings page)
DNSServer* liveDns = nullptr;
void serveWhileDrawing(const void*) {
  if (liveDns) liveDns->processNextRequest();
  if (liveServer) liveServer->handleClient();
  delay(1);
}
#else
#define HB_USE_BUS(d)
#endif

void makeDisplay() {
#if HB_PICO
  picoBus().setSCK(cfg.sck); picoBus().setTX(cfg.mosi);
  picoBus().setRX(picoSpareRx(cfg));               // unused input, parked on a free pin so it can't take over the reset pin
  bool shortReset = cfg.pinPreset == 0;            // Waveshare's Pico e-Paper modules
#else
  SPI.end();
  SPI.begin(cfg.sck, -1, cfg.mosi, cfg.cs);
  // Waveshare's driver boards (the ESP32 one and the e-Paper Driver HAT) switch the display off on a long reset pulse,
  // so they get a short one. A Waveshare display or a display power pin means one of those boards is in use.
  bool shortReset = cfg.pinPreset == 1 || cfg.panel == 2 || cfg.panel == 3 || cfg.powerPin >= 0;
#endif
  // Waveshare's e-Paper Driver HAT (rev 2.3) only powers the display while its PWR pin is held high.
  if (cfg.powerPin >= 0 && cfg.powerPin != cfg.cs && cfg.powerPin != cfg.dc && cfg.powerPin != cfg.rst && cfg.powerPin != cfg.busy && cfg.powerPin != cfg.sck && cfg.powerPin != cfg.mosi) {
    pinMode(cfg.powerPin, OUTPUT); digitalWrite(cfg.powerPin, HIGH); delay(20);
  }
  switch (cfg.panel) {
    case 0: { auto* d = new PanelRedGoodDisplay(GxEPD2_750c_GDEY075Z08(cfg.cs, cfg.dc, cfg.rst, cfg.busy)); HB_USE_BUS(d); epd = d; epdRed = true; break; }
    case 1: { auto* d = new PanelBwGoodDisplay(GxEPD2_750_GDEY075T7(cfg.cs, cfg.dc, cfg.rst, cfg.busy)); HB_USE_BUS(d); epd = d; epdRed = false; break; }
    case 3: { auto* d = new PanelRedWaveshare(GxEPD2_750c_Z08(cfg.cs, cfg.dc, cfg.rst, cfg.busy)); HB_USE_BUS(d); epd = d; epdRed = true; break; }
    default: { auto* d = new PanelBwWaveshare(GxEPD2_750_T7(cfg.cs, cfg.dc, cfg.rst, cfg.busy)); HB_USE_BUS(d); epd = d; epdRed = false; break; }
  }
  epd->init(115200, true, shortReset ? 2 : 10, false);   // Waveshare boards need a short reset pulse
  epd->setRotation(0);
}

void showBoard() {
  epd->setFullWindow();
  drawT0 = millis();
  epd->firstPage();
  do { drawBoard(*epd, data, epdRed); } while (epd->nextPage());
  lastDrawMs = (long)(millis() - drawT0);
  epd->hibernate();
}

void showPageData(const PageData& pd) {
  epd->setFullWindow();
  drawT0 = millis();
  epd->firstPage();
  do { drawPage(*epd, pd, epdRed); } while (epd->nextPage());
  lastDrawMs = (long)(millis() - drawT0);
  epd->hibernate();
}

// Simple full-screen message (setup instructions, errors)
void showMessage(const char* title, const std::vector<std::string>& lines) {
  epd->setFullWindow();
  drawT0 = millis();
  epd->firstPage();
  do {
    Painter p(*epd, epdRed);
    epd->fillScreen(C_WHITE);
    epd->fillRect(0, 0, 800, 42, C_BLACK);
    p.text(&FreeSansBold12pt7b, 14, 29, cfg.tail + "  hangar board", C_WHITE);
    p.text(&FreeSansBold18pt7b, 30, 110, title, epdRed ? C_RED : C_BLACK);
    int y = 160;
    for (auto& l : lines) { for (auto& w : p.wrap(&FreeSans12pt7b, l, 740)) { p.text(&FreeSans12pt7b, 30, y, w, C_BLACK); y += 34; } y += 8; }
  } while (epd->nextPage());
  lastDrawMs = (long)(millis() - drawT0);
  epd->hibernate();
}

/* ---------- network ---------- */
bool httpGet(String url, std::string& out, int& code, const String& key = String()) {
  static const char* wanted[] = {"Location"};
  for (int hop = 0; hop < 5; hop++) {                 // Dropbox answers a share link by pointing to another address
    WiFiClientSecure client; client.setInsecure();    // public weather data; certificate not pinned
    HTTPClient http; http.setTimeout(15000); http.setUserAgent("HangarBoard/1.6 (e-paper status board)");
    if (!http.begin(client, url)) { code = -1; return false; }
    if (key.length() && feedTakesKey(std::string(url.c_str()))) {   // the key goes to GitHub only, never to an address a reply points to
      http.addHeader("Authorization", "Bearer " + key); http.addHeader("Accept", "application/vnd.github.raw+json"); http.addHeader("X-GitHub-Api-Version", "2022-11-28");
    }
    http.collectHeaders(wanted, 1);
    code = http.GET();
    if (code == 200) { out = http.getString().c_str(); http.end(); return true; }
    String next = (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) ? http.header("Location") : String("");
    http.end();
    if (!next.length()) return false;
    if (next.startsWith("/")) { int slash = url.indexOf('/', 8); next = (slash > 0 ? url.substring(0, slash) : url) + next; }
    if (!next.startsWith("https://")) return false;
    url = next;
  }
  return false;
}

int tzOffsetMin(time_t now) {
  struct tm lt, gt; localtime_r(&now, &lt); gmtime_r(&now, &gt);
  int d = (lt.tm_year - gt.tm_year) * 400 + (lt.tm_yday - gt.tm_yday);
  if (d > 1) d = -1; else if (d < -1) d = 1;
  return d * 1440 + (lt.tm_hour - gt.tm_hour) * 60 + (lt.tm_min - gt.tm_min);
}

void startTime() {
#if HB_PICO
  setenv("TZ", cfg.tz.c_str(), 1); tzset();
  NTP.begin("pool.ntp.org", "time.nist.gov");
#else
  configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.nist.gov");
#endif
  for (int i = 0; i < 40 && time(nullptr) < 1700000000; i++) delay(250);
  timeOk = time(nullptr) >= 1700000000;
}

/* ---------- MyFlightbook: Hobbs time from the online logbook ---------- */
// The owner approves the board once on MyFlightbook's own site (the board never sees the password).
// MyFlightbook then hands the board a key that can only read flights. A few times a day the board
// asks for the latest flights and takes the highest ending Hobbs for this aircraft.
static const char* MFB_BASE = "https://myflightbook.com/logbook/mvc/oAuth/";
static const char* MFB_RETURN = "https://dfwilley.github.io/Aviation-Apps/hangar-board/mfb.html";   // must be listed as a callback on the MyFlightbook client
static const unsigned long MFB_EVERY_MS = 6UL * 3600000UL;     // MyFlightbook is a small free service: ask rarely
struct MfbLink { String clientId, secret, refresh, access, scope; long exp = 0; bool pilot = false; } mfb;   // kept apart from the settings so a settings backup never contains the keys
std::vector<DueItem> mfbPilot;   // medical and flight review dates read from MyFlightbook, shown under Pilot
std::vector<std::string> mfbHide; // names of those lines the owner chose to leave off the screen
String mfbStatus, mfbVerifier, mfbState, mfbCode;
unsigned long lastMfb = 0; bool wantMfb = false;

void loadMfb() {
#if HB_PICO
  String s = readFile("/mfb.json");
#else
  prefs.begin("hb", true); String s = prefs.getString("mfb", ""); prefs.end();
#endif
  JsonDocument d; if (!s.length() || deserializeJson(d, s)) return;
  mfb.clientId = d["id"] | ""; mfb.secret = d["secret"] | ""; mfb.refresh = d["refresh"] | ""; mfb.access = d["access"] | ""; mfb.exp = d["exp"] | 0L;
  mfb.scope = d["scope"] | ""; mfb.pilot = d["pilot"] | false;
  for (JsonObject o : d["items"].as<JsonArray>()) {
    DueItem it; it.name = o["n"] | std::string(""); it.dueDate = o["d"] | std::string(""); it.group = 'p'; it.kind = 'd'; it.src = "mfb";
    it.text = o["t"] | std::string(""); it.expires = o["e"] | false; it.warnDays = it.expires ? 14 : 30;
    if (!it.name.empty() && (!it.dueDate.empty() || !it.text.empty())) mfbPilot.push_back(it);
  }
  for (JsonVariant v : d["hide"].as<JsonArray>()) { std::string n = v | std::string(""); if (!n.empty() && mfbHide.size() < 12) mfbHide.push_back(n); }
}
void saveMfb() {
  JsonDocument d; d["id"] = mfb.clientId; d["secret"] = mfb.secret; d["refresh"] = mfb.refresh; d["access"] = mfb.access; d["exp"] = mfb.exp;
  d["scope"] = mfb.scope; d["pilot"] = mfb.pilot;
  JsonArray a = d["items"].to<JsonArray>();
  for (auto& it : mfbPilot) { JsonObject o = a.add<JsonObject>(); o["n"] = it.name; o["d"] = it.dueDate; if (!it.text.empty()) o["t"] = it.text; if (it.expires) o["e"] = true; }
  JsonArray h = d["hide"].to<JsonArray>(); for (auto& n : mfbHide) h.add(n);
  String s; serializeJson(d, s);
#if HB_PICO
  writeFile("/mfb.json", s);
#else
  prefs.begin("hb", false); prefs.putString("mfb", s); prefs.end();
#endif
}
String randomText(int n) {                                     // from the chip's hardware random number source
  static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  String o;
  for (int i = 0; i < n; i++) {
#if HB_PICO
    uint32_t r = rp2040.hwrand32();
#else
    uint32_t r = esp_random();
#endif
    o += A[r % 62];
  }
  return o;
}
String enc(const String& v) { return String(urlEncode(std::string(v.c_str())).c_str()); }

int mfbPost(const String& url, const String& body, const String& bearer, String& out) {
  WiFiClientSecure client; client.setInsecure();              // encrypted, but the certificate is not pinned (same as the weather)
  HTTPClient http; http.setTimeout(20000); http.setUserAgent("HangarBoard/1.3 (e-paper status board)");
  if (!http.begin(client, url)) return -1;
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.addHeader("Accept-Language", "en-US");                 // so dates come back in a known order
  if (bearer.length()) http.addHeader("Authorization", "Bearer " + bearer);
  int code = http.POST(body);
  out = code > 0 ? http.getString() : String();
  http.end();
  return code;
}

// Trade a one-time approval code, or the renewal key, for a fresh key. MyFlightbook may replace the renewal key each time, so save at once.
bool mfbToken(String body) {
  body += "&client_id=" + enc(mfb.clientId);
  if (mfb.secret.length()) body += "&client_secret=" + enc(mfb.secret);
  String url = String(MFB_BASE) + "OAuthToken", out;
  int code = mfbPost(url, body, "", out);
  if (code < 0) { delay(2000); code = mfbPost(url, body, "", out); }      // one more try straight away if the network dropped
  JsonDocument d; deserializeJson(d, out);
  String at = d["access_token"] | "", rt = d["refresh_token"] | "";
  if (code == 200 && at.length()) {
    mfb.access = at; if (rt.length()) mfb.refresh = rt;
    mfb.scope = d["scope"] | "";
    long life = d["expires_in"] | 0L; mfb.exp = (timeOk && life > 0) ? (long)time(nullptr) + life : 0;
    saveMfb(); return true;
  }
  if (code == 400 || code == 401) {                             // MyFlightbook said no: the approval has to be done again
    String why = d["error_description"] | ""; if (!why.length()) why = d["error"] | "";
    mfb.access = ""; mfb.refresh = ""; mfb.scope = ""; mfb.exp = 0; saveMfb();
    mfbStatus = "MyFlightbook turned the board down";
    if (why.length()) mfbStatus += " (" + why + ")";
    mfbStatus += ". Tap Connect to approve it again.";
  } else mfbStatus = String("Couldn't reach MyFlightbook (") + code + "). The board will try again later.";
  return false;
}

void mfbExchange() {                                           // finish a connection the owner just approved
  String code = mfbCode; mfbCode = "";
  if (mfbToken("grant_type=authorization_code&code=" + enc(code) + "&code_verifier=" + mfbVerifier + "&redirect_uri=" + enc(MFB_RETURN))) {
    mfbStatus = "Connected. Reading your flights..."; wantMfb = true;
  }
  mfbVerifier = "";
}

int mfbFlights(bool thisAircraftOnly, String& out) {
  String fq = "{}";
  if (thisAircraftOnly) { JsonDocument q; q["GeneralText"] = normTail(cfg.tail); fq = ""; serializeJson(q, fq); }
  return mfbPost(String(MFB_BASE) + "OAuthResource/FlightsWithQueryAndOffset", "json=1&offset=0&maxCount=8&fq=" + enc(fq), mfb.access, out);
}

// Medical and flight review dates, if the owner asked for them and MyFlightbook granted the "currency" permission.
bool mfbHasCurrency() { return (String(" ") + mfb.scope + " ").indexOf(" currency ") >= 0; }
void mfbPilotDates() {
  if (!mfb.pilot) { if (mfbPilot.size()) { mfbPilot.clear(); saveMfb(); wantUpdate = true; } return; }
  if (!mfbHasCurrency()) { mfbStatus += " Pilot dates need the currency permission: add it to your MyFlightbook client, then tap Connect again."; return; }
  String out; int code = mfbPost(String(MFB_BASE) + "OAuthResource/GetCurrencyForUser", "json=1", mfb.access, out);
  std::vector<DueItem> found;
  if (code != 200 || !pickPilotDates(out.c_str(), found)) { mfbStatus += String(" Pilot dates could not be read (") + code + ")."; return; }
  bool same = found.size() == mfbPilot.size();
  for (size_t i = 0; same && i < found.size(); i++) same = found[i].name == mfbPilot[i].name && found[i].dueDate == mfbPilot[i].dueDate && found[i].text == mfbPilot[i].text;
  if (!same) { mfbPilot = found; saveMfb(); wantUpdate = true; }
  mfbStatus += " Pilot: ";
  for (size_t i = 0; i < found.size(); i++) mfbStatus += String(i ? "; " : "") + found[i].name.c_str() + " " + (found[i].dueDate.empty() ? found[i].text.c_str() : fmtDate(found[i].dueDate).c_str());
  mfbStatus += ".";
}

void mfbCheck() {
  wantMfb = false; lastMfb = millis();
  if (!mfb.refresh.length()) return;
  if (WiFi.status() != WL_CONNECTED) { mfbStatus = "No Wi-Fi. The board will try again as soon as the network is back."; missedMfb = true; return; }
  String renew = "grant_type=refresh_token&refresh_token=" + enc(mfb.refresh);
  time_t now = time(nullptr);
  if (!mfb.access.length() || (mfb.exp && timeOk && (long)now > mfb.exp - 86400)) { if (!mfbToken(renew)) return; }
  String out; int code = mfbFlights(true, out);
  if (code == 401) {                                            // key no longer accepted: renew it once and ask again
    if (!mfbToken("grant_type=refresh_token&refresh_token=" + enc(mfb.refresh))) return;
    code = mfbFlights(true, out);
  }
  HobbsPick pick; bool ok = code == 200 && pickHobbs(out.c_str(), cfg.tail, pick), allFlights = false;
  if (ok && pick.matched == 0) {                                // nothing found by searching for the tail number: look through the latest flights instead
    out = ""; code = mfbFlights(false, out); pick = HobbsPick();
    ok = code == 200 && pickHobbs(out.c_str(), cfg.tail, pick); allFlights = true;
  }
  if (ok) pickFlights(out.c_str(), mfbRecent);
  if (ok && !allFlights) {                                      // the Recent flights page shows every aircraft, so ask once more without the tail number
    String all; if (mfbFlights(false, all) == 200) pickFlights(all.c_str(), mfbRecent);
  }
  out = "";
  if (!ok) {
    if (code == 200) mfbStatus = "MyFlightbook's answer couldn't be read. The board will try again later.";
    else mfbStatus = String("MyFlightbook error ") + code + ". The board will try again later.";
    return;
  }
  char t[40]; struct tm lt; localtime_r(&now, &lt);
  strftime(t, sizeof t, "%Y-%m-%d", &lt); std::string today = timeOk ? t : "";
  strftime(t, sizeof t, "%a %b %d %H%M", &lt); String when = timeOk ? String(" Checked ") + t + "." : String("");
  if (pick.hobbs <= 0) {
    mfbStatus = String("Connected, but no recent flight in ") + cfg.tail.c_str() + " has an ending Hobbs time." + when;
  } else {
    char h[24]; snprintf(h, sizeof h, "%.1f", pick.hobbs);
    String from = pick.date.empty() ? String("") : String(" from the flight on ") + fmtDate(pick.date).c_str();
    if (applyHobbs(cfg, pick, today)) { saveConfig(); wantUpdate = true; mfbStatus = String("Connected. Hobbs updated to ") + h + from + "." + when; }
    else if (pick.hobbs < cfg.tach - 0.05) mfbStatus = String("Connected. MyFlightbook's latest is ") + h + from + ", lower than the Hobbs entered here, so nothing was changed." + when;
    else mfbStatus = String("Connected. Hobbs ") + h + from + " is up to date." + when;
  }
  mfbPilotDates();
}

/* ---------- maintenance list from the daily database file ---------- */
static const unsigned long FEED_EVERY_MS = 2UL * 3600000UL;
unsigned long lastFeed = 0; bool wantFeed = false; String feedStatus;
// The access key for a private GitHub file is kept apart from the settings, so the settings page never gets it back.
String loadFeedKey() {
#if HB_PICO
  String s = readFile("/feedkey.txt");
#else
  prefs.begin("hb", true); String s = prefs.getString("feedkey", ""); prefs.end();
#endif
  s.trim(); return s;
}
void saveFeedKey(const String& k) {
#if HB_PICO
  if (k.length()) writeFile("/feedkey.txt", k); else LittleFS.remove("/feedkey.txt");
#else
  prefs.begin("hb", false); if (k.length()) prefs.putString("feedkey", k); else prefs.remove("feedkey"); prefs.end();
#endif
}
void feedCheck() {
  wantFeed = false; lastFeed = millis();
  if (cfg.feedUrl.empty()) { feedStatus = ""; return; }
  std::string link = dropboxDirect(cfg.feedUrl);
  if (link.empty()) { feedStatus = "That link doesn't look right. It should start with https://"; return; }
  if (WiFi.status() != WL_CONNECTED) { feedStatus = "No Wi-Fi. The board will try again as soon as the network is back."; missedFeed = true; return; }
  std::string body; int code = 0; Feed feed;
  String key = feedTakesKey(link) ? loadFeedKey() : String();
  if (feedTakesKey(link) && !key.length()) { feedStatus = "A GitHub link needs its access key. Paste the key and tap the button again."; return; }
  if (!httpGet(String(link.c_str()), body, code, key)) { feedStatus = feedError(code, feedTakesKey(link)).c_str(); return; }
  if (!parseFeed(body.c_str(), feed)) { feedStatus = "The link opened, but it isn't a Hangar Board Data file."; return; }
  body.clear();
  feedFuel = feed.fuel; feedFuelDate = feed.fuelDate;
  if (applyFeed(cfg, feed)) { saveConfig(); wantUpdate = true; }
  time_t now = time(nullptr); char t[40]; struct tm lt; localtime_r(&now, &lt); strftime(t, sizeof t, "%a %b %d %H%M", &lt);
  feedStatus = String("Working. ") + (int)feed.items.size() + " items in the file made " + (feed.date.empty() ? "on an unknown date" : fmtDate(feed.date).c_str()) + ".";
  if (timeOk) feedStatus += String(" Checked ") + t + ".";
}

/* ---------- the update cycle ---------- */
void doUpdate() {
  wantUpdate = false; lastUpdate = millis();
  if (!timeOk) startTime();
  clockMissed = !timeOk;
  time_t now = time(nullptr); int off = tzOffsetMin(now);
  data.tail = cfg.tail; data.station = cfg.station;

  std::string body; int code = 0;
  String base = "https://aviationweather.gov/api/data/";
  if (WiFi.status() != WL_CONNECTED) { data.wxError = "No Wi-Fi connection"; missedUpdate = true; }
  else if (httpGet(base + "metar?ids=" + cfg.station.c_str() + "&format=json", body, code)) {
    if (fillWeather(data, cfg, body, (long)now, off)) lastMetarRaw = data.rawMetar;
  } else {
    char b[64];
    if (code == 204) snprintf(b, sizeof b, "No report for %s", cfg.station.c_str());
    else snprintf(b, sizeof b, "Weather server error %d", code);
    data.wxError = b;
  }
  if (WiFi.status() == WL_CONNECTED && httpGet(base + "taf?ids=" + cfg.station.c_str() + "&format=raw", body, code) && body.size() > 10) {
    lastTafRaw = body; data.rawTaf = formatTaf(body); data.taf = scanTaf(body); data.haveTaf = true;
  } else if (code == 204) { data.haveTaf = false; }

  Config shown = cfg;                                          // the owner's own items, plus any pilot dates from MyFlightbook
  std::vector<DueItem> pilot = visiblePilot(mfbPilot, mfbHide);
  shown.items.insert(shown.items.end(), pilot.begin(), pilot.end());
  fillItems(data, shown, (long)((now + off * 60L) / 86400));
  char t[64]; struct tm lt; localtime_r(&now, &lt);
  strftime(t, sizeof t, "Updated %a %b %d, %Y %H%M %Z", &lt); data.updated = timeOk ? t : "Clock not set";
  lastUpdatedText = data.updated.substr(timeOk ? 8 : 0);
  time_t nx = now + cfg.refreshMin * 60; struct tm nt; localtime_r(&nx, &nt); char nb[8]; strftime(nb, sizeof nb, "%H%M", &nt);
  if (WiFi.status() == WL_CONNECTED) data.footer = std::string("Settings: http://hangarboard.local  (") + WiFi.localIP().toString().c_str() + ")    Next update " + nb + "    Firmware " + FW_VERSION;
  else data.footer = std::string("No Wi-Fi. The board updates by itself when the network is back.    Firmware ") + FW_VERSION;
  if (curPage == PAGE_MAIN) showBoard();                       // an extra page on the screen stays until its time is up
}

/* ---------- extra pages ---------- */
#if HB_PICO
#define HB_ISR
#else
#define HB_ISR IRAM_ATTR
#endif
void HB_ISR onButton() {
  unsigned long t = millis();
  if (t - lastPressMs > 300) pressCount = pressCount + 1;     // ignore contact bounce
  lastPressMs = t;
}
void HB_ISR onBack() {
  unsigned long t = millis();
  if (t - lastBackMs > 300) backCount = backCount + 1;
  lastBackMs = t;
}
void setupButton() {
  int gnd = gndPinFor(cfg, HB_BOARD);
  if (gnd >= 0) { pinMode(gnd, OUTPUT); digitalWrite(gnd, LOW); }   // stands in for a ground pin for the switch
  btnPin = buttonPinFor(cfg, HB_BOARD);
  if (btnPin >= 0) {
    pinMode(btnPin, INPUT_PULLUP);                             // button between the pin and ground
    attachInterrupt(digitalPinToInterrupt(btnPin), onButton, FALLING);
  }
  backPin = backPinFor(cfg, HB_BOARD);
  if (backPin >= 0) {
    pinMode(backPin, INPUT_PULLUP);                            // switch or second button between the pin and ground
    if (cfg.backMode == 1) attachInterrupt(digitalPinToInterrupt(backPin), onBack, FALLING);
  }
}
bool stepsWaiting() { return pressCount || backCount || webSteps; }
// How many pages to move: button presses go the way the switch points, the second button and the phone's Previous go back.
int takeSteps() {
  noInterrupts(); int n = pressCount, b = backCount, w = webSteps; pressCount = 0; backCount = 0; webSteps = 0; interrupts();
  bool reversed = backPin >= 0 && cfg.backMode == 0 && digitalRead(backPin) == LOW;
  return (reversed ? -n : n) - b + w;
}

// Read a web answer straight into a parser, so a long list never has to sit in memory whole.
// The next character of the answer, waiting up to 10 seconds for it while the connection is open.
struct NetSrc {
  HTTPClient& http; Stream& s;
  int next() {
    unsigned long t0 = millis();
    for (;;) {
      int c = s.read(); if (c >= 0) return c;
      if (!http.connected() && s.available() <= 0) return -1;
      if (millis() - t0 > 10000) return -1;
      delay(1);
    }
  }
};
typedef BodyReader<NetSrc> NetBody;
template <typename F>
int fetchInto(const String& url, const String& postBody, F&& parse) {
  static const char* wanted[] = {"Transfer-Encoding"};
  WiFiClientSecure client; client.setInsecure();               // public data; certificate not pinned (same as the weather)
  HTTPClient http; http.setTimeout(20000); http.setUserAgent("HangarBoard/1.8 (e-paper status board)");
  http.useHTTP10(true);                                        // asks for a plain (not chunked) answer; a server may send pieces anyway
  if (!http.begin(client, url)) return -1;
  http.collectHeaders(wanted, 1);
  int code;
  if (postBody.length()) { http.addHeader("Content-Type", "application/x-www-form-urlencoded"); code = http.POST(postBody); }
  else code = http.GET();
  if (code == 200) {
    String te = http.header("Transfer-Encoding"); te.toLowerCase();
    NetSrc src{http, http.getStream()}; NetBody body(src, te.indexOf("chunked") >= 0);
    if (!parse(body)) code = -2;                               // -2: an answer, but not one the board could read
  }
  http.end();
  return code;
}
String errText(int code) { return code == -2 ? String("unexpected answer") : code < 0 ? String("no connection") : String("error ") + code; }

/* ---------- new versions over Wi-Fi ---------- */
// The build on GitHub leaves the newest firmware for each kind of board, and a small note of its version and size, on
// the project's web pages. Pico W: the board downloads the gzipped file into its storage and the Pico's start-up code
// installs it at the next restart. ESP32 (since 1.17): the file goes into the chip's second program slot, and the chip
// starts from that slot next time; this needs the two-slot storage layout the installer page has loaded since 1.17.
// If anything goes wrong the old version keeps running, and loading by USB always still works.
bool wantOtaCheck = false, wantOta = false; String otaNote; std::string otaLatest; long otaSize = 0;
static const char* OTA_BASE = "https://dfwilley.github.io/Aviation-Apps/hangar-board/firmware/";
#if HB_PICO
static const char* OTA_NOTE = "picow-version.json";
static const char* OTA_FILE = "hangarboard-picow.bin.gz";
#elif CONFIG_IDF_TARGET_ESP32S3
static const char* OTA_NOTE = "esp32s3-version.json";
static const char* OTA_FILE = "hangarboard-esp32s3-app.bin";
#else
static const char* OTA_NOTE = "esp32-version.json";
static const char* OTA_FILE = "hangarboard-esp32-app.bin";
#endif
bool otaCheck() {
  wantOtaCheck = false; otaLatest.clear(); otaSize = 0;
  if (WiFi.status() != WL_CONNECTED) { otaNote = "No Wi-Fi connection."; return false; }
  std::string body; int code = 0;
  if (!httpGet(String(OTA_BASE) + OTA_NOTE, body, code)) { otaNote = String("Couldn't check for a new version (") + errText(code) + ")."; return false; }
  JsonDocument d;
  if (deserializeJson(d, body) || !d["version"].is<const char*>() || (d["size"] | 0L) < 100000L) { otaNote = "Couldn't check for a new version (unexpected answer)."; return false; }
  otaLatest = d["version"].as<std::string>(); otaSize = d["size"] | 0L;
  otaNote = otaLatest == FW_VERSION ? String("This board has the newest version.") : String("Version ") + otaLatest.c_str() + " is available.";
  return true;
}
void otaRun() {
  wantOta = false;
  if (!otaCheck()) return;
  String ver = otaLatest.c_str();
  WiFiClientSecure client; client.setInsecure();               // certificate not pinned, the same as the board's other downloads
  HTTPClient http; http.setTimeout(20000); http.setUserAgent("HangarBoard/1.12 (e-paper status board)");
  http.useHTTP10(true);
  if (!http.begin(client, String(OTA_BASE) + OTA_FILE)) { otaNote = "Download failed (no connection)."; return; }
  int code = http.GET(); long len = http.getSize();
  if (code != 200) { http.end(); otaNote = String("Download failed (") + errText(code) + ")."; return; }
  if (len != otaSize) { http.end(); otaNote = "Download failed (the file isn't the size it should be). Try again in a few minutes."; return; }
  if (!Update.begin((size_t)len)) {
    http.end();
#if HB_PICO
    otaNote = String("Not enough room to hold the new version (code ") + (int)Update.getError() + ").";
#else
    otaNote = String("This board's storage has no second slot for a new version (code ") + (int)Update.getError() + "). Load it once more by USB from the installer page; after that, updates work over Wi-Fi.";
#endif
    return;
  }
  Stream& in = http.getStream(); static uint8_t buf[1024]; long got = 0; unsigned long quiet = millis(); bool bad = false;
  while (got < len && millis() - quiet < 20000) {
    int n = in.available();
    if (n <= 0) { delay(2); continue; }
    n = in.readBytes(buf, std::min<long>(std::min<int>(n, sizeof buf), len - got));
    if (n <= 0) continue;
    if (Update.write(buf, n) != (size_t)n) { bad = true; break; }
    got += n; quiet = millis();
  }
  http.end();
  if (bad || got != len) { Update.end(); otaNote = bad ? String("Couldn't save the new version (code ") + (int)Update.getError() + ")." : String("The download stopped part way. Try again."); return; }
  if (!Update.end()) { otaNote = String("The new version didn't pass its check (code ") + (int)Update.getError() + ")."; return; }
  otaNote = String("Version ") + ver + " is downloaded. The board is restarting to install it; that takes about a minute.";
  wantRestart = true;
}

void fillPage(PageData& pd, time_t now, int off) {
  pd.ids = pageAirports(cfg);
  std::string idList = joinIds(pd.ids);
  if (WiFi.status() != WL_CONNECTED && (pd.page == PAGE_WX || pd.page == PAGE_NOTAM || pd.page == PAGE_TODO || pd.page == PAGE_OUTLOOK)) { pd.error = "no Wi-Fi"; }
  if (pd.page == PAGE_WX) {
    std::string m, t; int code = 0;
    String base = "https://aviationweather.gov/api/data/";
    if (pd.error.empty()) { httpGet(base + "metar?ids=" + idList.c_str() + "&format=json", m, code); httpGet(base + "taf?ids=" + idList.c_str() + "&format=json", t, code); }
    pd.wx = fillWxPage(pd.ids, cfg, m, t, (long)now, off);
  } else if (pd.page == PAGE_NOTAM) {
    // TFRs only since 1.11: the FAA NOTAM Search refuses requests from a device (error 403), so NOTAMs were taken off.
    if (WiFi.status() != WL_CONNECTED) pd.tfrError = "no Wi-Fi";   // TFRs share this page, with their own error so one source failing doesn't hide the other
    else {
      std::string body; int code = 0; std::vector<GeoPt> pts;
      if (httpGet(String("https://aviationweather.gov/api/data/airport?ids=") + idList.c_str() + "&format=json", body, code)) { pd.tfrStates = airportStates(body); pts = airportPoints(body, pd.ids); }
      body.clear(); body.shrink_to_fit();
      if (pd.tfrStates.empty()) pd.tfrError = "couldn't look up the airports' states";
      else {
        // The whole list is read first and then picked through (it is about 30 KB). Reading it as it arrived, as the
        // weather lists are, failed on a real board with "unexpected answer": the FAA server's answer isn't always
        // the plain, unbroken text that needs. Anything ahead of the list's opening bracket is skipped.
        std::string list;
        if (!httpGet("https://tfr.faa.gov/tfrapi/exportTfrList", list, code)) pd.tfrError = errText(code).c_str();
        else {
          size_t at = list.find('[');
          if (at == std::string::npos || !parseTfrs(list.substr(at), pd.tfrStates, pd.tfrs)) pd.tfrError = tfrOddAnswer(list);
        }
        list.clear(); list.shrink_to_fit();
      }
      // SIGMETs and G-AIRMETs over or near the same airports. 204 is the weather server's way of saying "none right now".
      if (pts.empty()) pd.hazError = "couldn't look up where the airports are";
      else {
        code = fetchInto("https://aviationweather.gov/api/data/gairmet?format=json", "", [&](NetBody& s) { return parseGairmets(s, pts, (long)now, off, pd.hazards); });
        if (code != 200 && code != 204) pd.hazError = errText(code).c_str();
        code = fetchInto("https://aviationweather.gov/api/data/airsigmet?format=json", "", [&](NetBody& s) { return parseSigmets(s, pts, (long)now, off, pd.hazards); });
        if (code != 200 && code != 204) pd.hazError = errText(code).c_str();
      }
    }
  } else if (pd.page == PAGE_TODO) {
    std::string link = todoUrlFor(cfg.feedUrl); String key = link.empty() ? String() : loadFeedKey();
    pd.todoSetUp = !link.empty() && key.length() > 0;
    if (pd.todoSetUp && pd.error.empty()) {
      std::string body; int code = 0;
      if (!httpGet(String(link.c_str()), body, code, key)) pd.error = errText(code).c_str();
      else if (!parseTodo(body.c_str(), cfg.items, cfg.tach, pd.todayDays, pd.todo, pd.todoSoon, pd.todoOpen)) pd.error = "unexpected answer";
    }
    if (!pd.todoSetUp) pd.error.clear();                       // the board's own list needs no Wi-Fi
    pd.todoMine = addLocalTodo(cfg.todo, pd.todayDays, pd.todo);
  } else if (pd.page == PAGE_FUEL) {
    if (!feedFuel.empty()) { pd.fuel = feedFuel; pd.fuelDate = feedFuelDate; }
    else {
      if (WiFi.status() == WL_CONNECTED && (pubFuel.empty() || millis() - pubFuelAt > 6UL * 3600000UL)) {
        std::string body; int code = 0; std::vector<FuelPrice> got; std::string day;
        if (httpGet(FUEL_URL, body, code) && parseFuelFile(body.c_str(), got, day) && !got.empty()) { pubFuel = got; pubFuelDate = day; pubFuelAt = millis(); }
      }
      pd.fuel = pubFuel; pd.fuelDate = pubFuelDate;
    }
  } else if (pd.page == PAGE_SUN) {                            // worked out on the board from where the weather station is; no request
    if (data.havePos && timeOk) { pd.sun = sunMoonFor(data.lat, data.lon, (long)now, off); pd.sunWhere = cfg.station; }
  } else if (pd.page == PAGE_OUTLOOK) {
    std::string t; int code = 0;
    if (pd.error.empty() && !httpGet(String("https://aviationweather.gov/api/data/taf?ids=") + idList.c_str() + "&format=json", t, code)) pd.error = errText(code).c_str();
    pd.outlookStart = (long)now / 3600 * 3600; pd.tzOffsetMin = off;
    pd.outlook = fillOutlook(pd.ids, t, pd.outlookStart);
  } else if (pd.page == PAGE_CURRENCY) {
    std::vector<DueItem> all = cfg.items, mine = visiblePilot(mfbPilot, mfbHide);
    all.insert(all.end(), mine.begin(), mine.end());
    pd.pilot = pilotRows(all, pd.todayDays);
  } else {
    pd.flights = mfbRecent; pd.mfbConnected = mfb.refresh.length() > 0;
  }
}

void goToPage(int page) {
  curPage = page; pageShownAt = millis();
  if (page == PAGE_MAIN) {                                     // back to the main screen: fresh data if it's due, else redraw what's there
    if (millis() - lastUpdate > (unsigned long)cfg.refreshMin * 60000UL || !data.updated.size()) wantUpdate = true; else showBoard();
    return;
  }
#if HB_PICO
  digitalWrite(LED_BUILTIN, HIGH);                             // the Pico's light shows the board heard the button
#endif
  if (!timeOk && WiFi.status() == WL_CONNECTED) startTime();
  time_t now = time(nullptr); int off = tzOffsetMin(now);
  PageData pd; pd.page = page; pd.tail = cfg.tail; pd.todayDays = (long)((now + off * 60L) / 86400);
  fillPage(pd, now, off);
  char t[48]; struct tm lt; localtime_r(&now, &lt); strftime(t, sizeof t, "%a %b %d %H%M %Z", &lt); pd.updated = timeOk ? t : "";
  time_t back = now + cfg.pageMin * 60; struct tm bt; localtime_r(&back, &bt); char bb[8]; strftime(bb, sizeof bb, "%H%M", &bt);
  int next = stepPage(page, 1, cfg.pagesOff, cfg.pageOrder), prev = stepPage(page, -1, cfg.pagesOff, cfg.pageOrder), place = pagePlace(page, cfg.pagesOff, cfg.pageOrder), of = pagesOn(cfg.pagesOff);
  char f[160];
  if (backPin >= 0) snprintf(f, sizeof f, "Page %d of %d. Forward: %s. Back: %s. Main screen at %s.", place, of, pageName(next), pageName(prev), timeOk ? bb : "--");
  else snprintf(f, sizeof f, "Page %d of %d. Press for %s. Main screen returns at %s.", place, of, next == PAGE_MAIN ? "the main screen" : pageName(next), timeOk ? bb : "--");
  pd.footer = f;
#if HB_PICO
  digitalWrite(LED_BUILTIN, LOW);
#endif
  if (stepsWaiting()) return;                                  // pressed again while reading: skip ahead without drawing this one
  pageShownAt = millis();
  showPageData(pd);
}

/* ---------- settings web server ---------- */
void sendJson(const std::string& s, int code = 200) { server.send(code, "application/json", s.c_str()); }
void setupServer() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", SETTINGS_HTML); });
  server.on("/dbimport.js", HTTP_GET, []() { server.send_P(200, "application/javascript", DBIMPORT_JS); });
  server.on("/ffimport.js", HTTP_GET, []() { server.send_P(200, "application/javascript", FFIMPORT_JS); });   // reads a ForeFlight logbook file in the browser
  server.on("/mdb.js", HTTP_GET, []() {          // Access-file reader for the import button (gzip)
    server.sendHeader("Content-Encoding", "gzip"); server.sendHeader("Cache-Control", "max-age=86400");
    server.send_P(200, "application/javascript", (const char*)MDB_JS_GZ, MDB_JS_GZ_LEN);
  });
  server.on("/api/config", HTTP_GET, []() {         // settings, plus which board this is so the page can label the wiring choices
    std::string s = configToJson(cfg);
    s.insert(1, std::string("\"board\":\"") + HB_BOARD_NAME + "\",");
    sendJson(s);
  });
  server.on("/api/config", HTTP_POST, []() {
    int oldPanel = cfg.panel, oldPreset = cfg.pinPreset, op[6] = {cfg.cs, cfg.dc, cfg.rst, cfg.busy, cfg.sck, cfg.mosi}, oldBtn = cfg.buttonPin, oldBack = cfg.backPin, oldBackMode = cfg.backMode, oldPower = cfg.powerPin, oldGnd = cfg.gndPin;
    std::string oldTz = cfg.tz;
    if (!configFromJson(cfg, std::string(server.arg("plain").c_str()), HB_BOARD)) { sendJson("{\"ok\":false}", 400); return; }
    saveConfig();
    int np[6] = {cfg.cs, cfg.dc, cfg.rst, cfg.busy, cfg.sck, cfg.mosi};
    bool restart = oldPanel != cfg.panel || oldPreset != cfg.pinPreset || memcmp(op, np, sizeof op) != 0 || oldBtn != cfg.buttonPin || oldBack != cfg.backPin || oldBackMode != cfg.backMode || oldPower != cfg.powerPin || oldGnd != cfg.gndPin;
    if (oldTz != cfg.tz) { setenv("TZ", cfg.tz.c_str(), 1); tzset(); }
    sendJson(restart ? "{\"ok\":true,\"restart\":true}" : "{\"ok\":true,\"restart\":false}");
    if (restart) wantRestart = true; else wantUpdate = true;
    wantFeed = true;                                            // the page may have sent back an older list
  });
  server.on("/api/feed", HTTP_GET, []() {
    JsonDocument d; d["status"] = feedStatus; d["busy"] = wantFeed; d["date"] = cfg.feedDate; d["hasKey"] = loadFeedKey().length() > 0;
    std::string s; serializeJson(d, s); sendJson(s);
  });
  server.on("/api/feed/check", HTTP_POST, []() {                 // saves the link the page has in its box, then reads the file
    JsonDocument d; deserializeJson(d, server.arg("plain"));
    if (d["url"].is<const char*>()) { std::string u = d["url"].as<std::string>(); if (u.size() <= 600 && u != cfg.feedUrl) { cfg.feedUrl = u; if (u.empty()) cfg.feedDate.clear(); saveConfig(); wantUpdate = true; } }
    if (d["key"].is<const char*>()) { String k = d["key"].as<const char*>(); k.trim(); if (k.length() <= 300) saveFeedKey(k); }   // an empty key removes it
    wantFeed = true; sendJson("{\"ok\":true}");
  });
  server.on("/api/refresh", HTTP_POST, []() { wantUpdate = true; sendJson("{\"ok\":true}"); });
  server.on("/api/page", HTTP_POST, []() { if (server.arg("dir") == "back") webSteps = webSteps - 1; else webSteps = webSteps + 1; sendJson("{\"ok\":true}"); });   // same as pressing the button
  server.on("/api/status", HTTP_GET, []() {
    JsonDocument d; d["updated"] = lastUpdatedText; d["wxError"] = data.wxError; d["metar"] = lastMetarRaw; d["taf"] = lastTafRaw;
    d["ip"] = WiFi.localIP().toString().c_str(); d["version"] = FW_VERSION; d["board"] = HB_BOARD_NAME;
    d["page"] = pageName(curPage); d["buttonPin"] = btnPin; d["backPin"] = backPin; d["gndPin"] = gndPinFor(cfg, HB_BOARD);
    d["drawMs"] = lastDrawMs; d["busyPin"] = cfg.busy; d["busyNow"] = (int)digitalRead(cfg.busy);
    d["backNow"] = backPin >= 0 && cfg.backMode == 0 && digitalRead(backPin) == LOW;
    std::string s; serializeJson(d, s); sendJson(s);
  });
  server.on("/api/update", HTTP_GET, []() {                    // new versions over Wi-Fi
    JsonDocument d; d["can"] = true; d["current"] = FW_VERSION; d["latest"] = otaLatest; d["note"] = otaNote; d["busy"] = wantOtaCheck || wantOta;
    std::string s; serializeJson(d, s); sendJson(s);
  });
  server.on("/api/update/check", HTTP_POST, []() { otaNote = "Checking..."; wantOtaCheck = true; sendJson("{\"ok\":true}"); });
  server.on("/api/update/start", HTTP_POST, []() { otaNote = "Downloading the new version. This takes a minute or two."; wantOta = true; sendJson("{\"ok\":true}"); });
  server.on("/api/wifi", HTTP_GET, []() {                      // names only; passwords are never sent to the page
    JsonDocument d; d["can"] = true;
    d["now"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String(""); d["max"] = (int)kMaxWifi;
    JsonArray a = d["nets"].to<JsonArray>(); for (auto& n : wifiNets) a.add(n.ssid);
    d["note"] = wifiNote; d["busy"] = !wifiUse.empty();
    std::string s; serializeJson(d, s); sendJson(s);
  });
  server.on("/api/wifi/add", HTTP_POST, []() {                 // kept for when the network in use isn't there; nothing restarts
    JsonDocument d; deserializeJson(d, server.arg("plain"));
    std::string id = d["ssid"] | std::string(""), pw = d["pass"] | std::string("");
    std::vector<WifiNet> nets = wifiNets; std::string cur = WiFi.status() == WL_CONNECTED ? std::string(WiFi.SSID().c_str()) : std::string();
    if (!addWifi(nets, id, pw)) { sendJson("{\"ok\":false}", 400); return; }
    // keep the network in use at the top of the list unless it is the one being retyped
    if (!cur.empty() && cur != id) for (size_t i = 1; i < nets.size(); i++) if (nets[i].ssid == cur) { std::swap(nets[0], nets[i]); break; }
    wifiNets = nets; saveWifi(); sendJson("{\"ok\":true}");
  });
  server.on("/api/wifi/use", HTTP_POST, []() {                 // answered first; the loop does the change, because it drops this connection
    JsonDocument d; deserializeJson(d, server.arg("plain"));
    std::string id = d["ssid"] | std::string(""); bool have = false;
    for (auto& n : wifiNets) if (n.ssid == id) have = true;
    if (!have) { sendJson("{\"ok\":false}", 400); return; }
    wifiNote = ""; wifiUse = id; sendJson("{\"ok\":true}");
  });
  server.on("/api/wifi/forget", HTTP_POST, []() {
    JsonDocument d; deserializeJson(d, server.arg("plain"));
    if (!forgetWifi(wifiNets, d["ssid"] | std::string(""))) { sendJson("{\"ok\":false}", 400); return; }
    saveWifi(); sendJson("{\"ok\":true}");
  });
  server.on("/api/wifi-reset", HTTP_POST, []() {
    sendJson("{\"ok\":true}"); delay(300);
#if HB_PICO
    LittleFS.remove("/wifi.json");
#else
    wifiNets.clear(); saveWifi();
    wm.resetSettings();
#endif
    restartBoard();
  });
  /* MyFlightbook connection. The keys themselves are never sent to the page. */
  server.on("/api/mfb", HTTP_GET, []() {
    JsonDocument d; d["clientId"] = mfb.clientId; d["hasSecret"] = mfb.secret.length() > 0; d["connected"] = mfb.refresh.length() > 0;
    d["busy"] = mfbCode.length() > 0 || wantMfb; d["status"] = mfbStatus; d["callback"] = MFB_RETURN; d["tach"] = cfg.tach; d["tachDate"] = cfg.tachDate;
    d["pilot"] = mfb.pilot; JsonArray a = d["pilotItems"].to<JsonArray>();
    for (auto& it : mfbPilot) { JsonObject o = a.add<JsonObject>(); o["name"] = it.name; o["dueDate"] = it.dueDate; o["text"] = it.text;
      bool hid = false; for (auto& n : mfbHide) if (n == it.name) hid = true; o["hidden"] = hid; }
    std::string s; serializeJson(d, s); sendJson(s);
  });
  server.on("/api/mfb/hide", HTTP_POST, []() {                 // the names of the Pilot lines to leave off the screen
    JsonDocument d; if (deserializeJson(d, server.arg("plain")) || !d["names"].is<JsonArray>()) { sendJson("{\"ok\":false}", 400); return; }
    mfbHide.clear();
    for (JsonVariant v : d["names"].as<JsonArray>()) { std::string n = v | std::string(""); if (!n.empty() && n.size() <= 60 && mfbHide.size() < 12) mfbHide.push_back(n); }
    saveMfb(); wantUpdate = true; sendJson("{\"ok\":true}");
  });
  server.on("/api/mfb/start", HTTP_POST, []() {                // returns the MyFlightbook approval address for the page to open
    JsonDocument d; deserializeJson(d, server.arg("plain"));
    String id = d["clientId"] | "", secret = d["secret"] | "", host = d["host"] | "";
    id.trim(); secret.trim();
    bool hostOk = host.length() > 0 && host.length() < 64;
    for (size_t i = 0; i < host.length(); i++) { char c = host[i]; if (!isalnum((unsigned char)c) && c != '.' && c != '-') hostOk = false; }
    if (!id.length() || !hostOk) { sendJson("{\"ok\":false}", 400); return; }
    if (id != mfb.clientId) { mfb.secret = ""; mfb.refresh = ""; mfb.access = ""; mfb.scope = ""; mfb.exp = 0; }
    mfb.clientId = id; if (secret.length()) mfb.secret = secret;
    mfb.pilot = d["pilot"] | false;
    saveMfb();
    mfbVerifier = randomText(64); mfbState = randomText(24) + "." + host;   // the part after the dot tells the approval page which board to come back to
    String url = String(MFB_BASE) + "Authorize?response_type=code&scope=" + (mfb.pilot ? "readflight%20currency" : "readflight") + "&client_id=" + enc(mfb.clientId) + "&redirect_uri=" + enc(MFB_RETURN) +
      "&state=" + enc(mfbState) + "&code_challenge=" + pkceChallenge(std::string(mfbVerifier.c_str())).c_str() + "&code_challenge_method=S256";
    JsonDocument r; r["ok"] = true; r["url"] = url; std::string s; serializeJson(r, s); sendJson(s);
  });
  server.on("/mfb", HTTP_GET, []() {                           // the approval page sends the phone back here with a one-time code
    String st = server.arg("state"), code = server.arg("code"), err = server.arg("error");
    if (!mfbState.length() || st != mfbState) mfbStatus = "That approval didn't match this board's request. Tap Connect and try again.";
    else if (!code.length()) { mfbStatus = "MyFlightbook didn't approve the connection"; if (err.length()) mfbStatus += " (" + err + ")"; mfbStatus += ".";
      if (err == "invalid_scope") mfbStatus += " Your MyFlightbook client doesn't have every permission the board asked for. Add the missing scope to the client, or untick the pilot dates box, and tap Connect again."; }
    else { mfbCode = code; mfbStatus = "Approved. Finishing the connection..."; }
    mfbState = "";
    server.sendHeader("Location", "/#mfb"); server.send(302, "text/plain", "");
  });
  server.on("/api/mfb/check", HTTP_POST, []() { wantMfb = true; sendJson("{\"ok\":true}"); });
  server.on("/api/mfb/disconnect", HTTP_POST, []() {
    mfb.secret = ""; mfb.refresh = ""; mfb.access = ""; mfb.scope = ""; mfb.exp = 0;
    if (mfbPilot.size()) { mfbPilot.clear(); wantUpdate = true; }
    saveMfb(); mfbStatus = ""; sendJson("{\"ok\":true}");
  });
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302, "text/plain", ""); });
  server.begin();
}

/* ---------- Wi-Fi ---------- */
#if HB_PICO
String htmlEsc(const String& in) {
  String o; for (size_t i = 0; i < in.length(); i++) { char c = in[i]; if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '"') o += "&quot;"; else o += c; }
  return o;
}
#endif
#if HB_PICO
void loadWifi() { wifiNets = parseWifi(std::string(readFile("/wifi.json").c_str())); }
void saveWifi() { writeFile("/wifi.json", wifiToJson(wifiNets).c_str()); }
#else
void loadWifi() { prefs.begin("hb", true); String s = prefs.getString("wifi", ""); prefs.end(); wifiNets = parseWifi(std::string(s.c_str())); }
void saveWifi() { prefs.begin("hb", false); prefs.putString("wifi", wifiToJson(wifiNets).c_str()); prefs.end(); }
#endif
std::vector<std::string> wifiInSight() {
  std::vector<std::string> seen; int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) seen.push_back(std::string(String(WiFi.SSID(i)).c_str()));
#if !HB_PICO
  WiFi.scanDelete();
#endif
  return seen;
}
bool tryWifi(const WifiNet& n, int quarterSeconds) {
  WiFi.begin(n.ssid.c_str(), n.pass.c_str());                // waits until joined or timed out
  for (int i = 0; i < quarterSeconds && WiFi.status() != WL_CONNECTED; i++) delay(250);
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.disconnect(); return false;
}
// Start-up: the saved networks that are in range first, in list order, then the rest in case one hides its name.
bool joinWifi() {
  if (wifiNets.empty()) return false;
  WiFi.mode(WIFI_STA);
#if HB_PICO
  WiFi.setHostname("hangarboard");
#endif
  std::vector<std::string> seen = wifiInSight();
  for (auto& n : wifiNets) if (std::find(seen.begin(), seen.end(), n.ssid) != seen.end() && tryWifi(n, 80)) return true;
  for (auto& n : wifiNets) if (std::find(seen.begin(), seen.end(), n.ssid) == seen.end() && tryWifi(n, wifiNets.size() > 1 ? 40 : 80)) return true;
  return false;
}
// Called every 30 seconds. When the connection is gone, look for any saved network and join the first one in sight;
// with none in sight, try them in turn anyway (one may hide its name). The join is started afresh each time.
void keepWifi() {
  if (WiFi.status() == WL_CONNECTED || wifiNets.empty()) return;
  WiFi.disconnect();
  int k = wifiNets.size() > 1 ? pickWifi(wifiNets, wifiInSight()) : 0;
  if (k < 0) k = wifiTurn++ % wifiNets.size();
  WiFi.begin(wifiNets[k].ssid.c_str(), wifiNets[k].pass.c_str());
}
// "Use this network" on the settings page. The board looks first, so a network that is out of range costs nothing; then it
// leaves the network it is on and joins the chosen one. If that fails it goes back to whichever saved network answers.
// The chosen network moves to the top of the list only once it has been joined.
void switchWifi() {
  std::string id = wifiUse; delay(300);                        // let the page have its answer first
  WifiNet pick; bool have = false;
  for (auto& n : wifiNets) if (n.ssid == id) { pick = n; have = true; }
  if (!have) { wifiUse = ""; return; }
  if (WiFi.status() == WL_CONNECTED && std::string(WiFi.SSID().c_str()) == id) { wifiNote = "The board is already on \"" + id + "\"."; wifiUse = ""; return; }
  std::vector<std::string> seen = wifiInSight();
  if (std::find(seen.begin(), seen.end(), id) == seen.end()) { wifiNote = "The board can't see \"" + id + "\" from here, so it stayed where it was."; wifiUse = ""; return; }
  WiFi.disconnect(); delay(200);
  if (tryWifi(pick, 80)) {
    useWifi(wifiNets, id); saveWifi();
    wifiNote = "The board is now on \"" + id + "\".";
    wantUpdate = true;                                         // the address on the screen's bottom line has changed
  } else {
    wifiNote = "The board could not join \"" + id + "\" (wrong password, or a weak signal), so it went back.";
    if (!joinWifi()) wifiNote = "The board could not join \"" + id + "\" and is looking for its other networks.";   // keepWifi carries on from here
  }
  wifiUse = "";
}
#if HB_PICO
// The Pico makes its own "HangarBoard-Setup" network with a page for choosing the hangar Wi-Fi.
// Runs until a network is saved (then restarts). With a timeout, returns when it runs out.
void wifiSetupPortal(unsigned long timeoutMs) {
  WiFi.mode(WIFI_STA); WiFi.disconnect();
  String options; int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) { String id = WiFi.SSID(i); if (id.length() && options.indexOf("\"" + htmlEsc(id) + "\"") < 0) options += "<option value=\"" + htmlEsc(id) + "\">" + htmlEsc(id) + "</option>"; }
  WiFi.mode(WIFI_AP); WiFi.softAP(AP_NAME);
  delay(500);
  IPAddress ip = WiFi.softAPIP(); if (!ip.isSet()) ip = IPAddress(192, 168, 42, 1);
  String ipText = ip.toString();
  DNSServer dns; dns.start(53, "*", ip);                       // sends every address to the setup page, so phones open it by themselves
  WebServer portal(80); bool saved = false;
  String savedNames; for (auto& n : wifiNets) { if (savedNames.length()) savedNames += ", "; savedNames += htmlEsc(String(n.ssid.c_str())); }
  String page = String("<!DOCTYPE html><html><head><meta name=viewport content='width=device-width,initial-scale=1'><title>Hangar Board Wi-Fi</title>"
    "<style>body{font:18px sans-serif;margin:20px;max-width:480px}input,select,button{font:inherit;width:100%;padding:10px;margin:6px 0 14px;box-sizing:border-box}"
    "button{background:#c62d26;color:#fff;border:0;border-radius:10px;font-weight:700}</style></head><body><h2>Hangar Board Wi-Fi</h2>"
    "<form method=post action=/save><label>Network</label><select name=pick><option value=''>(type the name below)</option>") + options +
    "</select><label>Or type the network name</label><input name=ssid autocapitalize=none autocorrect=off>"
    "<label>Password</label><input name=pass type=password><button>Save and connect</button></form>"
    "<p>The password stays on the board and is never sent anywhere else.</p>" + (wifiNets.empty() ? String("") : String("<p>Already saved: ") + savedNames + ". The board keeps up to five networks and joins whichever is in range.</p>") + "</body></html>";
  portal.on("/", HTTP_GET, [&]() { portal.send(200, "text/html", page); });
  portal.on("/save", HTTP_POST, [&]() {
    String id = portal.arg("ssid"); id.trim(); if (!id.length()) id = portal.arg("pick");
    if (!id.length()) { portal.sendHeader("Location", "/"); portal.send(302, "text/plain", ""); return; }
    if (!addWifi(wifiNets, std::string(id.c_str()), std::string(portal.arg("pass").c_str()))) { portal.sendHeader("Location", "/"); portal.send(302, "text/plain", ""); return; }
    saveWifi();                                                // added to the networks already saved, at the top of the list
    portal.send(200, "text/html", "<!DOCTYPE html><html><body style='font:18px sans-serif;margin:20px'><h2>Saved</h2><p>The board is restarting and will join <b>" + htmlEsc(id) + "</b>. If the screen comes back to the Wi-Fi setup steps, the password was wrong: join HangarBoard-Setup and try again.</p></body></html>");
    saved = true;
  });
  portal.onNotFound([&]() { portal.sendHeader("Location", "http://" + ipText + "/"); portal.send(302, "text/plain", ""); });
  portal.begin();
  liveServer = &portal; liveDns = &dns;                        // keep answering while the screen draws
  digitalWrite(LED_BUILTIN, HIGH);                             // the Pico's green light is on while the setup page is available
  showMessage("Wi-Fi setup", {
    "1. On your phone, open Wi-Fi settings and join the network \"HangarBoard-Setup\".",
    std::string("2. A setup page opens. If it doesn't, open a browser and go to ") + ipText.c_str(),
    "3. Choose your hangar network and enter its password.",
    "The board then connects and shows the weather. Settings: http://hangarboard.local"});
  unsigned long start = millis();
  while (!saved && (!timeoutMs || millis() - start < timeoutMs)) { dns.processNextRequest(); portal.handleClient(); delay(2); }
  if (saved) { unsigned long t = millis(); while (millis() - t < 1500) { portal.handleClient(); delay(2); } restartBoard(); }
  liveServer = nullptr; liveDns = nullptr; digitalWrite(LED_BUILTIN, LOW);
  portal.stop(); dns.stop(); WiFi.softAPdisconnect(true);
}
void connectWifi() {
  loadWifi();
  if (wifiNets.empty()) wifiSetupPortal(0);                  // first power-up: wait here until a network is chosen
  while (!joinWifi()) wifiSetupPortal(180000);                 // saved network not answering: offer setup for 3 minutes, then try it again
}
#else
// ESP32. The setup network and its page are WiFiManager's, as before. Since 1.23 the board also keeps its own list of up
// to five networks (the one WiFiManager holds is copied in the first time) and joins whichever is in range.
void rememberJoined() {                                        // the network in use goes to the top of the list
  if (WiFi.status() != WL_CONNECTED) return;
  std::string id = WiFi.SSID().c_str(), pw = WiFi.psk().c_str();
  if (id.empty()) return;
  for (auto& n : wifiNets) if (n.ssid == id && n.pass == pw) return;
  if (addWifi(wifiNets, id, pw)) saveWifi();
}
void wifiPortalSteps() {
  showMessage("Wi-Fi setup", {
    "1. On your phone, open Wi-Fi settings and join the network \"HangarBoard-Setup\".",
    "2. A setup page opens. If it doesn't, open a browser and go to 192.168.4.1",
    "3. Tap \"Configure WiFi\", choose your hangar network, and enter its password.",
    "The board then connects and shows the weather. Settings: http://hangarboard.local"});
}
void connectWifi() {
  WiFi.mode(WIFI_STA);
  loadWifi();
  wm.setTitle("Hangar Board");
  if (!wifiNets.empty()) {
    // None of the saved networks answering: offer setup for 3 minutes, then try them again (the same as the Pico W).
    wm.setAPCallback([](WiFiManager*) { wifiPortalSteps(); });
    while (!joinWifi()) {
      wm.setConfigPortalTimeout(180);
      if (wm.startConfigPortal(AP_NAME)) break;
      WiFi.mode(WIFI_STA);
    }
    rememberJoined();
    WiFi.setAutoReconnect(true);
    return;
  }
  wm.setConfigPortalTimeout(900);
  wm.setTitle("Hangar Board");
  wm.setAPCallback([](WiFiManager*) {
    showMessage("Wi-Fi setup", {
      "1. On your phone, open Wi-Fi settings and join the network \"HangarBoard-Setup\".",
      "2. A setup page opens. If it doesn't, open a browser and go to 192.168.4.1",
      "3. Tap \"Configure WiFi\", choose your hangar network, and enter its password.",
      "The board then connects and shows the weather. Settings: http://hangarboard.local"});
  });
  if (!wm.autoConnect(AP_NAME)) {
    showMessage("Wi-Fi not set up", {"Setup timed out. Unplug the board and plug it back in to try again."});
    delay(2000); ESP.deepSleep(0);
  }
  rememberJoined();
  WiFi.setAutoReconnect(true);
}
#endif

/* ---------- setup and loop ---------- */
void setup() {
  Serial.begin(115200);
#if HB_PICO
  pinMode(LED_BUILTIN, OUTPUT);
#endif
  loadConfig();
  loadMfb();
  makeDisplay();
  connectWifi();
  MDNS.begin("hangarboard");
  MDNS.addService("http", "tcp", 80);
  setupServer();
#if HB_PICO
  liveServer = &server;                                        // settings page keeps answering while the screen draws
#endif
  startTime();
  setupButton();
  wantUpdate = true; wantMfb = true; wantFeed = true;                            // read the Hobbs time before the first screen is drawn
}

void loop() {
  server.handleClient();
#if HB_PICO
  MDNS.update();
#endif
  if (wantRestart) { delay(500); restartBoard(); }
  static unsigned long lastWifiCheck = 0;
  if (!wifiUse.empty()) { switchWifi(); lastWifiCheck = millis(); }
  if (millis() - lastWifiCheck > 30000) { lastWifiCheck = millis(); keepWifi(); }
  if (WiFi.status() == WL_CONNECTED && (missedUpdate || missedFeed || missedMfb)) {   // the network is back: do now whatever was skipped while it was away
    if (!timeOk) startTime();
    if (missedFeed) wantFeed = true;
    if (missedMfb) wantMfb = true;
    wantUpdate = true;
    missedUpdate = missedFeed = missedMfb = false;
  }
  static unsigned long lastClockCheck = 0;                     // the time servers can answer after the first screen is drawn
  if (clockMissed && millis() - lastClockCheck > 15000) {
    lastClockCheck = millis();
    if (time(nullptr) >= 1700000000) { timeOk = true; wantUpdate = true; }   // doUpdate clears clockMissed and redraws the main screen with the date
  }
  if (wantOtaCheck) otaCheck();
  if (wantOta) otaRun();
  if (mfbCode.length()) mfbExchange();
  if (wantFeed || (!cfg.feedUrl.empty() && millis() - lastFeed > FEED_EVERY_MS)) feedCheck();
  if (wantMfb || (mfb.refresh.length() && millis() - lastMfb > MFB_EVERY_MS)) mfbCheck();
  if (wantUpdate || millis() - lastUpdate > (unsigned long)cfg.refreshMin * 60000UL) doUpdate();
  if (stepsWaiting()) { int n = takeSteps(); int to = stepPage(curPage, n, cfg.pagesOff, cfg.pageOrder); if (to != curPage) goToPage(to); }
  else if (curPage != PAGE_MAIN && millis() - pageShownAt > (unsigned long)cfg.pageMin * 60000UL) goToPage(PAGE_MAIN);
  delay(5);
}
