// Hangar Board — the extra pages a push button steps through (no hardware here, so it is tested on a computer):
// weather, NOTAMs, TFRs and fuel prices for airports the owner lists, and recent flights from MyFlightbook.
#pragma once
#include "board_logic.h"

namespace hb {

enum Page { PAGE_MAIN = 0, PAGE_WX, PAGE_NOTAM, PAGE_FLIGHTS, PAGE_FUEL, PAGE_TODO, PAGE_SUN, PAGE_OUTLOOK, PAGE_CURRENCY, PAGE_COUNT };   // the order the button steps through. PAGE_NOTAM is the TFR page (NOTAMs were taken off in 1.11)
inline const char* pageName(int p) {
  static const char* n[] = {"Main", "Weather", "TFRs", "Recent flights", "Fuel prices", "To Do list", "Sun and moon", "Forecast outlook", "Pilot currency"};
  return p >= 0 && p < PAGE_COUNT ? n[p] : "";
}

// The airports for the extra pages: up to four, from the settings box; the weather station if the box is empty.
inline std::vector<std::string> pageAirports(const Config& c) {
  std::vector<std::string> out; std::string cur;
  auto take = [&]() {
    bool ok = cur.size() >= 3 && cur.size() <= 4;
    for (char ch : cur) if (!isalnum((unsigned char)ch)) ok = false;
    if (ok && std::find(out.begin(), out.end(), cur) == out.end() && out.size() < 4) out.push_back(cur);
    cur.clear();
  };
  for (char ch : c.pageIds) { if (ch == ' ' || ch == ',' || ch == ';' || ch == '\n') take(); else cur += (char)toupper((unsigned char)ch); }
  take();
  if (out.empty() && !c.station.empty()) out.push_back(c.station);
  return out;
}
inline std::string joinIds(const std::vector<std::string>& ids, const char* sep = ",") {
  std::string s; for (size_t i = 0; i < ids.size(); i++) { if (i) s += sep; s += ids[i]; } return s;
}
// The button's pin: the owner's choice, or the usual one for the board. Never a pin the display uses.
inline int freeInputPin(const Config& c, int board, int p) {
  if (p < 0) return -1;
  int used[6] = {c.cs, c.dc, c.rst, c.busy, c.sck, c.mosi};
  for (int u : used) if (u == p) return -1;
  if (board == BOARD_PICO_W && (p > 28 || (p >= 23 && p <= 25) || p == picoSpareRx(c))) return -1;
  return p;
}
inline int buttonPinFor(const Config& c, int board) {
  int p = c.buttonPin;
  if (p == -2) p = board == BOARD_PICO_W ? 15 : 0;          // Pico W: GP15 (free on the Waveshare module). ESP32: the BOOT button
  return freeInputPin(c, board, p);
}
// The second input, for stepping backwards: a two-position switch that sets the direction, or a second button.
// Pico W: GP14, the pin beside the button's. ESP32: none unless the owner picks one. Never the button's own pin.
inline int backPinFor(const Config& c, int board) {
  int p = c.backPin;
  if (p == -2) p = board == BOARD_PICO_W ? 14 : -1;
  p = freeInputPin(c, board, p);
  return p >= 0 && p == buttonPinFor(c, board) ? -1 : p;
}
// A pin held low to stand in for a ground pin, for the page switch or button only (it carries next to no current; the
// display's ground must be a real GND pin). Never a pin the display, its power, the button or the back pin uses, and on an
// ESP32 never 34 to 39, which can only read.
inline int gndPinFor(const Config& c, int board) {
  int p = freeInputPin(c, board, c.gndPin);
  if (p < 0 || p == c.powerPin || p == buttonPinFor(c, board) || p == backPinFor(c, board)) return -1;
  if (board != BOARD_PICO_W && p >= 34) return -1;
  return p;
}
// The page that is `steps` away, forwards (positive) or backwards (negative), going round the end.
// "off" has one bit for each extra page the owner has switched off on the settings page (bit 1 Weather ... bit 8 Pilot currency).
// The main screen can't be switched off.
inline bool pageOn(int p, int off) { return p == PAGE_MAIN || (p > 0 && p < PAGE_COUNT && !((off >> p) & 1)); }
// "order" is the order the owner put the extra pages in on the settings page, as page-number digits ("12345678"
// unless he moved one). A digit that isn't a page, or comes twice, is dropped, and a page that is missing (one added
// in a later version) goes on the end, so an order saved by older firmware still holds.
inline std::string pageOrderOk(const std::string& order) {
  bool seen[PAGE_COUNT] = {false}; std::string out;
  for (char ch : order) { int p = ch - '0'; if (p >= 1 && p < PAGE_COUNT && !seen[p]) { seen[p] = true; out += ch; } }
  for (int p = 1; p < PAGE_COUNT; p++) if (!seen[p]) out += (char)('0' + p);
  return out;
}
// The pages the button steps through: the main screen, then each extra page that is on, in the owner's order.
inline std::vector<int> pageSeq(int off = 0, const std::string& order = "") {
  std::vector<int> seq{PAGE_MAIN};
  for (char ch : pageOrderOk(order)) if (pageOn(ch - '0', off)) seq.push_back(ch - '0');
  return seq;
}
inline int stepPage(int cur, int steps, int off = 0, const std::string& order = "") {
  std::vector<int> seq = pageSeq(off, order); int n = (int)seq.size(), at = 0;
  for (int i = 0; i < n; i++) if (seq[i] == cur) at = i;       // a page just switched off counts as the main screen
  return seq[((at + steps) % n + n) % n];
}
inline int pagesOn(int off) { return (int)pageSeq(off).size() - 1; }                                  // extra pages in use
inline int pagePlace(int page, int off, const std::string& order = "") {                             // "Page 2 of 3"
  std::vector<int> seq = pageSeq(off, order); for (int i = 0; i < (int)seq.size(); i++) if (seq[i] == page) return i;
  return 0;
}

/* ---------------- weather for several airports ---------------- */
struct WxStation {
  std::string id, cat, wind, vis, sky, temp, altim, da, age, raw, taf;
  bool have = false, catAlert = false, windAlert = false, visAlert = false, skyAlert = false, daAlert = false, ageAlert = false, tafBad = false;
};
// metarJson: aviationweather.gov metar?ids=A,B&format=json. tafJson: taf?ids=A,B&format=json (may be empty).
inline std::vector<WxStation> fillWxPage(const std::vector<std::string>& ids, const Config& c, const std::string& metarJson,
                                         const std::string& tafJson, long nowEpoch, int tzOffsetMin) {
  std::vector<WxStation> out;
  for (auto& id : ids) { WxStation w; w.id = id; out.push_back(w); }
  auto find = [&](std::string id) -> WxStation* {
    for (auto& ch : id) ch = toupper((unsigned char)ch);
    for (auto& w : out) if (w.id == id || (id.size() == 4 && id[0] == 'K' && w.id == id.substr(1))) return &w;
    return nullptr;
  };
  JsonDocument d;
  if (!deserializeJson(d, metarJson) && d.is<JsonArray>()) {
    for (JsonObject m : d.as<JsonArray>()) {
      WxStation* w = find(m["icaoId"] | std::string("")); if (!w || w->have) continue;   // newest report comes first
      BoardData b; Config cc = c; cc.station = w->id;
      if (!fillWeatherObj(b, cc, m, nowEpoch, tzOffsetMin)) continue;
      w->have = true; w->cat = b.fltCat; w->wind = b.wind; w->vis = b.vis; w->sky = b.sky; w->temp = b.temp; w->altim = b.altim; w->da = b.da;
      w->age = b.age; w->raw = b.rawMetar; w->catAlert = b.catAlert; w->windAlert = b.windAlert; w->visAlert = b.visAlert;
      w->skyAlert = b.skyAlert; w->daAlert = b.daAlert; w->ageAlert = b.ageAlert;
    }
  }
  JsonDocument t;
  if (!tafJson.empty() && !deserializeJson(t, tafJson) && t.is<JsonArray>()) {
    for (JsonObject o : t.as<JsonArray>()) {
      WxStation* w = find(o["icaoId"] | std::string("")); if (!w || !w->taf.empty()) continue;
      std::string raw = o["rawTAF"] | std::string(""); if (raw.empty()) continue;
      TafAlert a = scanTaf(raw); w->taf = a.summary; w->tafBad = a.bad;
    }
  }
  return out;
}

/* ---------------- NOTAMs (FAA NOTAM Search) ---------------- */
struct NotamItem { std::string where, number, text; bool alert = false; int rank = 4; };
inline std::string upperText(std::string s) { for (auto& ch : s) ch = toupper((unsigned char)ch); return s; }
inline bool hasWord(const std::string& up, const char* w) {
  size_t n = strlen(w);
  for (size_t p = up.find(w); p != std::string::npos; p = up.find(w, p + 1)) {
    bool l = p == 0 || !isalnum((unsigned char)up[p - 1]), r = p + n >= up.size() || !isalnum((unsigned char)up[p + n]);
    if (l && r) return true;
  }
  return false;
}
// "2612011500-2612012300" -> "Dec 1 1500Z-Dec 1 2300Z" so the times can be read at a glance.
inline std::string niceNotamTimes(const std::string& s) {
  static const char* M[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  std::string out, tok;
  auto one = [&](const std::string& d) -> std::string {          // 10 digits YYMMDDHHMM
    int mo = atoi(d.substr(2, 2).c_str()), dy = atoi(d.substr(4, 2).c_str());
    if (mo < 1 || mo > 12 || dy < 1 || dy > 31) return d;
    char b[24]; snprintf(b, sizeof b, "%s %d %sZ", M[mo - 1], dy, d.substr(6, 4).c_str()); return b;
  };
  auto conv = [&](const std::string& t) -> std::string {
    std::string r, part; size_t i = 0;
    while (i <= t.size()) {
      if (i == t.size() || t[i] == '-') {
        std::string core = part, suf;
        if (core.size() > 10 && core.substr(10) == "EST") { suf = " est"; core = core.substr(0, 10); }
        bool dig = core.size() == 10; for (char ch : core) if (!isdigit((unsigned char)ch)) dig = false;
        r += dig ? one(core) + suf : part;
        if (i < t.size()) r += "-";
        part.clear();
      } else part += t[i];
      i++;
    }
    return r;
  };
  for (size_t i = 0; i <= s.size(); i++) {
    if (i == s.size() || s[i] == ' ') { out += conv(tok); if (i < s.size()) out += ' '; tok.clear(); }
    else tok += s[i];
  }
  return out;
}
// Ranks put what matters on the board first: closed runways and airports, then runways, taxiways, navaids
// and services; obstacle lights and cranes last.
inline void classifyNotam(NotamItem& n, const std::string& keyword) {
  std::string up = upperText(n.text), kw = upperText(keyword);
  if (kw.empty()) { size_t sp = up.find(' '); kw = up.substr(0, sp); }
  bool closed = hasWord(up, "CLSD") || hasWord(up, "CLOSED");
  n.alert = closed || hasWord(up, "U/S") || hasWord(up, "UNUSABLE") || hasWord(up, "OTS") || hasWord(up, "UNSERVICEABLE");
  if (kw == "OBST" || hasWord(up, "OBST") || hasWord(up, "CRANE")) n.rank = 6;
  else if ((kw == "RWY" || kw == "AD") && closed) n.rank = 0;
  else if (kw == "RWY") n.rank = 1;
  else if (kw == "TWY" || kw == "AD" || kw == "APRON") n.rank = 2;
  else if (kw == "NAV" || kw == "COM" || kw == "SVC" || kw == "IAP" || kw == "ODP" || kw == "SID" || kw == "STAR") n.rank = 3;
  else n.rank = 4;
  if (n.alert && n.rank > 1 && n.rank < 6) n.rank--;
}
// Read one airport's answer from the FAA NOTAM Search. "in" is the text, or a network stream on the board
// (the filter keeps only the few fields shown, so a long list fits in memory).
template <typename In>
inline bool parseNotams(In&& in, const std::string& where, std::vector<NotamItem>& out, int& total) {
  JsonDocument filter; filter["totalNotamCount"] = true; filter["error"] = true;
  JsonObject f = filter["notamList"][0].to<JsonObject>();
  f["notamNumber"] = true; f["keyword"] = true; f["traditionalMessageFrom4thWord"] = true; f["traditionalMessage"] = true;
  f["icaoMessage"] = true; f["cancelledOrExpired"] = true; f["status"] = true;
  JsonDocument d; if (deserializeJson(d, in, DeserializationOption::Filter(filter))) return false;
  if (!d["notamList"].is<JsonArray>()) return false;
  int n = 0;
  for (JsonObject o : d["notamList"].as<JsonArray>()) {
    if (o["cancelledOrExpired"] | false) continue;
    std::string st = upperText(o["status"] | std::string("")); if (st == "CANCELLED" || st == "EXPIRED") continue;
    NotamItem it; it.where = where; it.number = o["notamNumber"] | std::string("");
    std::string txt = o["traditionalMessageFrom4thWord"] | std::string("");
    if (txt.empty()) {
      txt = o["traditionalMessage"] | std::string("");
      if (!txt.empty() && txt[0] == '!') {                         // "!TUS 12/034 TUS RWY ..." -> from the fourth word on
        size_t p = 0; for (int w = 0; w < 3 && p != std::string::npos; w++) { p = txt.find(' ', p); if (p != std::string::npos) while (p < txt.size() && txt[p] == ' ') p++; }
        if (p != std::string::npos) txt = txt.substr(p);
      }
    }
    if (txt.empty()) {                                             // ICAO form: the plain part sits after "E)"
      txt = o["icaoMessage"] | std::string(""); size_t e = txt.find("E)");
      if (e != std::string::npos) { txt = txt.substr(e + 2); size_t f2 = txt.find(" F)"); if (f2 != std::string::npos) txt = txt.substr(0, f2); }
    }
    std::string clean; bool sp = false;
    for (char ch : txt) { if (ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ') { sp = !clean.empty(); continue; } if (sp) clean += ' '; sp = false; clean += ch; }
    if (clean.empty()) continue;
    if (clean.size() > 300) clean = clean.substr(0, 297) + "...";
    it.text = niceNotamTimes(clean);
    classifyNotam(it, o["keyword"] | std::string(""));
    out.push_back(it); n++;
  }
  total += d["totalNotamCount"] | n;
  return true;
}
inline void sortNotams(std::vector<NotamItem>& v) {
  std::stable_sort(v.begin(), v.end(), [](const NotamItem& a, const NotamItem& b) { return a.rank < b.rank; });
}
// Put the list in the order the airports were typed, most important first within each, and say so
// for an airport with none listed or whose NOTAMs couldn't be read.
inline std::vector<NotamItem> groupNotams(const std::vector<std::string>& ids, const std::vector<NotamItem>& all, const std::vector<std::string>& failed) {
  std::vector<NotamItem> out;
  for (auto& id : ids) {
    std::vector<NotamItem> one; for (auto& n : all) if (n.where == id) one.push_back(n);
    bool bad = std::find(failed.begin(), failed.end(), id) != failed.end();
    if (one.empty()) { NotamItem n; n.where = id; n.rank = 9; n.alert = bad; n.text = bad ? "Couldn't be read. Check notams.aim.faa.gov." : "None listed."; one.push_back(n); }
    sortNotams(one); out.insert(out.end(), one.begin(), one.end());
  }
  return out;
}
// The form the FAA NOTAM Search page itself sends for a search by location.
inline std::string notamSearchBody(const std::string& id) {
  return "searchType=0&designatorsForLocation=" + urlEncode(id) + "&designatorForAccountable=&latDegrees=&latMinutes=0&latSeconds=0"
         "&longDegrees=&longMinutes=0&longSeconds=0&radius=10&sortColumns=5+false&sortDirection=true&designatorForNotamNumberSearch="
         "&notamNumber=&radiusSearchOnDesignator=false&radiusSearchDesignator=&latitudeDirection=N&longitudeDirection=W&freeFormText="
         "&flightPathText=&flightPathDivertAirfields=&flightPathBuffer=4&flightPathIncludeNavaids=true&flightPathIncludeArtcc=false"
         "&flightPathIncludeTfr=true&flightPathIncludeRegulatory=false&flightPathResultsType=All+NOTAMs&archiveDate=&archiveDesignator="
         "&offset=0&notamsOnly=false&filters=&minRunwayLength=&minRunwayWidth=&runwayTypes=&predefinedAbbreviations=&predefinedTemplateMode="
         "&flightPathShowPostDate=false&flightPathShowEffDate=true";
}

/* ---------------- TFRs (tfr.faa.gov) ---------------- */
struct TfrItem { std::string id, type, state, desc, created; };
// The states the listed airports are in, from aviationweather.gov airport?ids=...&format=json.
inline std::vector<std::string> airportStates(const std::string& json) {
  std::vector<std::string> out; JsonDocument filter; filter[0]["state"] = true;
  JsonDocument d; if (deserializeJson(d, json, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return out;
  for (JsonObject o : d.as<JsonArray>()) {
    std::string s = upperText(o["state"] | std::string(""));
    if (s.size() == 2 && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
  }
  return out;
}
// Hands a web answer to the JSON reader one character at a time, as it arrives. Two things it takes care of, both of
// which made a real ESP32 say "unexpected answer" (December 22, 2026): a server may send the answer in numbered pieces
// ("chunked": a line with the piece's length in hexadecimal, the piece, and so on until a piece of length 0), and the
// next character may simply not have arrived yet. Src::next() gives the next raw character, waiting as long as it
// thinks fit, or -1 when there will be no more.
template <typename Src>
struct BodyReader {
  Src& src; bool chunked; long left = 0; bool done = false;
  BodyReader(Src& s, bool isChunked) : src(s), chunked(isChunked) {}
  int read() {
    if (done) return -1;
    if (!chunked) { int c = src.next(); if (c < 0) done = true; return c; }
    if (left == 0) {                                   // at a length line; the line break that ends the last piece comes first
      long n = 0; bool any = false, inExt = false; int c;
      for (;;) {
        c = src.next();
        if (c < 0) { done = true; return -1; }
        if (c == '\r') continue;
        if (c == '\n') { if (any) break; else continue; }
        if (inExt) continue;
        int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
        if (v < 0) { if (c == ';' && any) { inExt = true; continue; } done = true; return -1; }
        n = n * 16 + v; any = true;
        if (n > 0x7FFFFFF) { done = true; return -1; }
      }
      if (n == 0) { done = true; return -1; }
      left = n;
    }
    int c = src.next(); if (c < 0) { done = true; return -1; }
    left--; return c;
  }
  size_t readBytes(char* buf, size_t n) { size_t i = 0; for (; i < n; i++) { int c = read(); if (c < 0) break; buf[i] = (char)c; } return i; }
};

// tfr.faa.gov's list of every TFR in the country; keep the ones in the given states.
template <typename In>
inline bool parseTfrs(In&& in, const std::vector<std::string>& states, std::vector<TfrItem>& out) {
  JsonDocument filter; JsonObject f = filter[0].to<JsonObject>();
  f["notam_id"] = true; f["type"] = true; f["state"] = true; f["description"] = true; f["creation_date"] = true;
  JsonDocument d; if (deserializeJson(d, in, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return false;
  for (JsonObject o : d.as<JsonArray>()) {
    TfrItem t; t.state = upperText(o["state"] | std::string(""));
    if (std::find(states.begin(), states.end(), t.state) == states.end()) continue;
    t.id = o["notam_id"] | std::string(""); t.type = o["type"] | std::string(""); t.desc = o["description"] | std::string(""); t.created = o["creation_date"] | std::string("");
    if (t.desc.size() > 160) t.desc = t.desc.substr(0, 157) + "...";
    if (out.size() < 30) out.push_back(t);
  }
  return true;
}
// What to say when the TFR list can't be read: how long the answer was and how it began, so the cause can be found from the screen.
inline std::string tfrOddAnswer(const std::string& body) {
  std::string start;
  for (size_t i = 0; i < body.size() && start.size() < 14; i++) { unsigned char c = (unsigned char)body[i]; if (c >= 32 && c < 127) start += (char)c; else if (start.empty() || start.back() != '?') start += '?'; }
  return "unexpected answer, " + std::to_string(body.size()) + " characters starting " + (start.empty() ? std::string("with nothing") : start);
}
inline std::string tfrTypeText(const std::string& t) {
  std::string u = upperText(t);
  if (u == "VIP") return "VIP movement";
  if (u == "HAZARDS") return "Hazard (fire, disaster)";
  if (u == "SECURITY") return "Security";
  if (u == "SPACE OPERATIONS") return "Space operations";
  if (u == "SPECIAL") return "Special event";
  if (u == "UAS PUBLIC GATHERING") return "Drone - public gathering";
  return t.empty() ? std::string("TFR") : t;
}

/* ---------------- SIGMETs and G-AIRMETs (aviationweather.gov) ---------------- */
struct GeoPt { std::string id; double lat = 0, lon = 0; };
struct HazardItem { bool sigmet = false; std::string what, levels, where, when; };
const double kHazardNearNm = 150;                              // how close an area must come to a listed airport to be shown
// Where the listed airports are, from the same airport?ids=... answer that gives their states, in the order typed.
inline std::vector<GeoPt> airportPoints(const std::string& json, const std::vector<std::string>& ids) {
  std::vector<GeoPt> got, out; JsonDocument filter; JsonObject f = filter[0].to<JsonObject>();
  f["icaoId"] = true; f["faaId"] = true; f["lat"] = true; f["lon"] = true;
  JsonDocument d; if (deserializeJson(d, json, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return out;
  for (JsonObject o : d.as<JsonArray>()) {
    if (!o["lat"].is<double>() || !o["lon"].is<double>()) continue;
    GeoPt g; g.lat = o["lat"]; g.lon = o["lon"];
    std::string icao = upperText(o["icaoId"] | std::string("")), faa = upperText(o["faaId"] | std::string(""));
    g.id = icao.size() > 1 ? icao : faa;
    for (auto& id : ids) if (id == icao || id == faa) g.id = id;
    got.push_back(g);
  }
  for (auto& id : ids) for (auto& g : got) if (g.id == id) out.push_back(g);
  for (auto& g : got) if (std::find(ids.begin(), ids.end(), g.id) == ids.end()) out.push_back(g);
  return out;
}
inline bool pointInArea(double lat, double lon, const std::vector<GeoPt>& a) {
  bool in = false;
  for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++)
    if ((a[i].lat > lat) != (a[j].lat > lat) && lon < (a[j].lon - a[i].lon) * (lat - a[i].lat) / (a[j].lat - a[i].lat) + a[i].lon) in = !in;
  return in;
}
// Nautical miles from a point to the nearest edge of an area (flat-map arithmetic, fine at these distances).
inline double nmToArea(double lat, double lon, const std::vector<GeoPt>& a) {
  double k = cos(lat * 3.14159265358979 / 180) * 60, best = 1e9;
  for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++) {
    double x1 = (a[j].lon - lon) * k, y1 = (a[j].lat - lat) * 60, x2 = (a[i].lon - lon) * k, y2 = (a[i].lat - lat) * 60;
    double dx = x2 - x1, dy = y2 - y1, len = dx * dx + dy * dy, t = len > 0 ? -(x1 * dx + y1 * dy) / len : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    double px = x1 + t * dx, py = y1 + t * dy; best = std::min(best, sqrt(px * px + py * py));
  }
  return best;
}
// "over KTUS, KRYN", or "40 nm from KTUS" when it only comes close, or nothing when it is too far away to matter.
inline std::string hazardWhere(const std::vector<GeoPt>& area, const std::vector<GeoPt>& pts) {
  if (area.size() < 3) return "";
  std::string over; int n = 0;
  for (auto& p : pts) if (pointInArea(p.lat, p.lon, area)) { if (n < 4) over += (n ? ", " : "") + p.id; n++; }
  if (n) { if (n > 4) { char b[16]; snprintf(b, sizeof b, " +%d", n - 4); over += b; } return "over " + over; }
  double best = 1e9; std::string who;
  for (auto& p : pts) { double d = nmToArea(p.lat, p.lon, area); if (d < best) { best = d; who = p.id; } }
  if (best > kHazardNearNm) return "";
  char b[48]; snprintf(b, sizeof b, "%d nm from %s", (int)(best + 0.5), who.c_str()); return b;
}
inline double jsonNum(JsonVariantConst v) { return v.is<const char*>() ? atof(v.as<const char*>()) : v.as<double>(); }
inline std::vector<GeoPt> areaOf(JsonArrayConst coords) {
  std::vector<GeoPt> a;
  for (JsonObjectConst c : coords) { GeoPt g; g.lat = jsonNum(c["lat"]); g.lon = jsonNum(c["lon"]); a.push_back(g); }
  return a;
}
inline long isoEpoch(const std::string& s) {                    // "2026-12-05T21:00:00.000Z"
  int y, m, d, h, mi; if (sscanf(s.c_str(), "%d-%d-%dT%d:%d", &y, &m, &d, &h, &mi) != 5) return 0;
  return daysFromCivil(y, m, d) * 86400L + h * 3600L + mi * 60L;
}
inline std::string clockText(long epoch, int offMin) {
  long t = epoch + offMin * 60L; t = ((t % 86400) + 86400) % 86400;
  char b[8]; snprintf(b, sizeof b, "%02ld%02ld", t / 3600, (t % 3600) / 60); return b;
}
inline std::string feetText(long ft) {
  char b[24];
  if (ft >= 18000) snprintf(b, sizeof b, "FL%03ld", ft / 100);
  else if (ft >= 1000) snprintf(b, sizeof b, "%ld,%03ld ft", ft / 1000, ft % 1000);
  else snprintf(b, sizeof b, "%ld ft", ft);
  return b;
}
inline std::string levelText(const std::string& s) {            // G-AIRMET levels: "SFC", "FZL" or hundreds of feet
  if (s.empty()) return "";
  if (s == "SFC") return "surface";
  if (s == "FZL") return "freezing level";
  for (char c : s) if (c < '0' || c > '9') return s;
  return feetText(atol(s.c_str()) * 100);
}
inline std::string rangeText(const std::string& lo, const std::string& hi) {
  if (lo.empty() && hi.empty()) return "";
  if (lo.empty()) return "up to " + hi;
  if (hi.empty()) return "from " + lo;
  return lo + " to " + hi;
}
// G-AIRMETs (the graphical AIRMETs): keep the low-altitude areas over or near the listed airports.
template <typename In>
inline bool parseGairmets(In&& in, const std::vector<GeoPt>& pts, long now, int offMin, std::vector<HazardItem>& out) {
  JsonDocument filter; JsonObject f = filter[0].to<JsonObject>();
  f["hazard"] = true; f["geometryType"] = true; f["validTime"] = true; f["severity"] = true; f["due_to"] = true; f["top"] = true; f["base"] = true;
  f["coords"][0]["lat"] = true; f["coords"][0]["lon"] = true;
  JsonDocument d; if (deserializeJson(d, in, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return false;
  for (JsonObject o : d.as<JsonArray>()) {
    std::string hz = upperText(o["hazard"] | std::string("")), sev = upperText(o["severity"] | std::string("")), what;
    if (upperText(o["geometryType"] | std::string("")) != "AREA") continue;      // freezing-level lines aren't areas
    if (hz == "ICE") what = "icing"; else if (hz == "TURB-LO") what = "turbulence"; else if (hz == "IFR") what = "IFR conditions";
    else if (hz == "MT_OBSC") what = "mountain obscuration"; else if (hz == "SFC_WND") what = "surface wind over 30 kt";
    else if (hz == "LLWS") what = "low-level wind shear"; else continue;         // TURB-HI is above 18,000 ft; freezing levels are left out
    long valid = isoEpoch(o["validTime"] | std::string(""));
    if (now > 1000000000L && valid && valid < now - 3 * 3600L) continue;
    HazardItem h; h.where = hazardWhere(areaOf(o["coords"].as<JsonArrayConst>()), pts);
    if (h.where.empty()) continue;
    if (sev == "MOD" && (hz == "ICE" || hz == "TURB-LO")) what = "moderate " + what;
    what[0] = (char)toupper(what[0]); h.what = what;
    h.levels = rangeText(levelText(o["base"] | std::string("")), levelText(o["top"] | std::string("")));
    std::string due = o["due_to"] | std::string("");
    if (h.levels.empty() && (hz == "IFR" || hz == "MT_OBSC")) h.levels = due.size() > 34 ? due.substr(0, 34) : due;
    if (valid) h.when = "for " + clockText(valid, offMin);
    bool dup = false; for (auto& e : out) dup |= !e.sigmet && e.what == h.what && e.where == h.where && e.levels == h.levels;
    if (!dup && out.size() < 20) out.push_back(h);
  }
  return true;
}
// SIGMETs: thunderstorms, severe turbulence, severe icing and the like. Put ahead of the AIRMETs.
template <typename In>
inline bool parseSigmets(In&& in, const std::vector<GeoPt>& pts, long now, int offMin, std::vector<HazardItem>& out) {
  JsonDocument filter; JsonObject f = filter[0].to<JsonObject>();
  f["hazard"] = true; f["validTimeFrom"] = true; f["validTimeTo"] = true; f["altitudeHi1"] = true; f["altitudeLow1"] = true;
  f["coords"][0]["lat"] = true; f["coords"][0]["lon"] = true;
  JsonDocument d; if (deserializeJson(d, in, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return false;
  std::vector<HazardItem> found;
  for (JsonObject o : d.as<JsonArray>()) {
    long to = o["validTimeTo"] | 0L;
    if (now > 1000000000L && to && to < now) continue;                           // already over
    HazardItem h; h.sigmet = true; h.where = hazardWhere(areaOf(o["coords"].as<JsonArrayConst>()), pts);
    if (h.where.empty()) continue;
    std::string hz = upperText(o["hazard"] | std::string(""));
    long hi = o["altitudeHi1"] | 0L, lo = o["altitudeLow1"] | 0L;
    if (hz == "CONVECTIVE") { h.what = "Thunderstorms"; if (hi) h.levels = "tops to " + feetText(hi); }
    else {
      h.what = hz == "TURB" ? "Severe turbulence" : hz == "ICE" ? "Severe icing" : hz == "IFR" ? "IFR conditions"
             : hz == "MTN OBSCN" ? "Mountain obscuration" : hz == "ASH" ? "Volcanic ash" : hz.empty() ? std::string("See the briefing") : hz;
      h.levels = rangeText(lo ? feetText(lo) : std::string(), hi ? feetText(hi) : std::string());
    }
    if (to) h.when = "until " + clockText(to, offMin);
    if (found.size() < 20) found.push_back(h);
  }
  out.insert(out.begin(), found.begin(), found.end());
  return true;
}

/* ---------------- recent flights (MyFlightbook) ---------------- */
struct FlightRow { std::string date, tail, route, comment; double total = 0, night = 0; int landings = 0, approaches = 0; };
// The same answer the board already reads for the Hobbs time, so this costs MyFlightbook nothing extra.
inline bool pickFlights(const char* flightsJson, std::vector<FlightRow>& out) {
  JsonDocument filter; JsonObject f = filter[0].to<JsonObject>();
  f["Date"] = true; f["TailNumDisplay"] = true; f["Route"] = true; f["Comment"] = true; f["TotalFlightTime"] = true;
  f["Nighttime"] = true; f["Landings"] = true; f["Approaches"] = true;
  JsonDocument d; if (deserializeJson(d, flightsJson, DeserializationOption::Filter(filter)) || !d.is<JsonArray>()) return false;
  out.clear();
  for (JsonObject o : d.as<JsonArray>()) {
    if (out.size() >= 8) break;
    FlightRow r; std::string dt = o["Date"] | std::string(""); int y, m, dd;
    r.date = (dt.size() >= 10 && parseDate(dt.substr(0, 10), y, m, dd)) ? dt.substr(0, 10) : "";
    r.tail = o["TailNumDisplay"] | std::string(""); r.route = o["Route"] | std::string(""); r.comment = o["Comment"] | std::string("");
    for (auto& ch : r.comment) if (ch == '\n' || ch == '\r') ch = ' ';
    if (r.comment.size() > 120) r.comment = r.comment.substr(0, 117) + "...";
    if (r.route.size() > 40) r.route = r.route.substr(0, 37) + "...";
    r.total = o["TotalFlightTime"] | 0.0; r.night = o["Nighttime"] | 0.0; r.landings = o["Landings"] | 0; r.approaches = o["Approaches"] | 0;
    out.push_back(r);
  }
  return true;
}

/* ---------------- the owner's To Do list ---------------- */
struct TodoItem {
  std::string title, type, due;            // due = the due date ("2027-03-01"), or empty
  double dueHobbs = 0, hoursLeft = 0;      // due at this Hobbs time (0 = none); hours left when the Hobbs time is known
  bool hasLeft = false, late = false; double rank = 0;
  bool mine = false;                       // typed on the board's settings page, not from a connected list
};
// The To Do list sits beside the maintenance list in the same private GitHub repository, so the board
// reads it with the link and key it already has: ".../contents/hangar-board.json" -> ".../contents/list.json".
inline std::string todoUrlFor(const std::string& feedUrl) {
  if (!feedTakesKey(feedUrl)) return "";
  size_t c = feedUrl.find("/contents/"), q = feedUrl.find('?'), slash = feedUrl.rfind('/', q == std::string::npos ? q : q - 1);
  if (c == std::string::npos || slash == std::string::npos || slash < c) return "";
  return feedUrl.substr(0, slash + 1) + "list.json" + (q == std::string::npos ? "" : feedUrl.substr(q));
}
inline std::string todoTypeText(const std::string& t) {
  if (t == "flight") return "Flight test";
  if (t == "ground") return "Ground test";
  if (t == "inspection") return "Inspection";
  if (t == "records") return "Records";
  if (t == "experience") return "Experience";
  return t;
}
// "Due soon" is the To Do List web page's rule (N721NE-To-Do-List/index.html, dueOf and dueState): an open item
// that is due within 3 calendar months or 10 flight hours, or is overdue. Keep the two in step.
const int kSoonMonths = 3; const double kSoonHours = 10;
inline void civilFromDays(long z, int& y, int& m, int& d) {
  z += 719468; long era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153; d = (int)(doy - (153 * mp + 2) / 5 + 1); m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400) + (m <= 2 ? 1 : 0);
}
// The date n months after a day, as "2027-03-16"; a day past the end of that month becomes its last day.
inline std::string monthsAfter(long days, int n) {
  int y, m, d; civilFromDays(days, y, m, d);
  int mm = m - 1 + n; y += mm / 12; mm %= 12; if (mm < 0) { mm += 12; y--; }
  int ny = mm == 11 ? y + 1 : y, nm = mm == 11 ? 1 : mm + 2;
  int last = (int)(daysFromCivil(ny, nm, 1) - daysFromCivil(y, mm + 1, 1)); if (d > last) d = last;
  char b[16]; snprintf(b, sizeof b, "%04d-%02d-%02d", y, mm + 1, d); return b;
}
// Keep the open items that are due soon, nearest first. An item's due date and due Hobbs come from the maintenance
// list's item of the same name when the To Do item is tied to one ("db"), otherwise from the item's own "dueDate"
// and "dueHobbs". "due" is only a note. hobbs = the current Hobbs time (0 = not known). openCount counts every open item.
template <typename In>
inline bool parseTodo(In&& in, const std::vector<DueItem>& maint, double hobbs, long todayDays, std::vector<TodoItem>& out, int& soonCount, int& openCount) {
  JsonDocument filter; JsonObject f = filter["items"][0].to<JsonObject>();
  f["title"] = true; f["type"] = true; f["status"] = true; f["db"] = true; f["dueDate"] = true; f["dueHobbs"] = true;
  JsonDocument d; if (deserializeJson(d, in, DeserializationOption::Filter(filter)) || !d["items"].is<JsonArray>()) return false;
  out.clear(); soonCount = 0; openCount = 0; std::string limit = monthsAfter(todayDays, kSoonMonths);
  for (JsonObject o : d["items"].as<JsonArray>()) {
    std::string st = o["status"] | std::string("open"); if (st == "done") continue;
    TodoItem t; t.title = o["title"] | std::string(""); if (t.title.empty()) continue;
    openCount++;
    std::string db = o["db"] | std::string(""), date; double dh = 0; const DueItem* tied = nullptr; int y, m, dd;
    if (!db.empty()) for (auto& it : maint) if (it.src == "db" && it.name == db) { tied = &it; break; }
    if (tied) { date = tied->dueDate; dh = tied->dueHours; }
    else { date = o["dueDate"] | std::string(""); if (o["dueHobbs"].is<double>()) dh = o["dueHobbs"].as<double>(); }
    bool hasD = date.size() == 10 && parseDate(date, y, m, dd), hasH = tied ? dh > 0 : o["dueHobbs"].is<double>();
    if (!hasD && !hasH) continue;
    bool soon = false; t.rank = 1e18;
    if (hasD) {
      long left = daysFromCivil(y, m, dd) - todayDays; t.due = date;
      if (date <= limit) soon = true;
      if (left < 0) t.late = true;
      if ((double)left < t.rank) t.rank = (double)left;
    }
    if (hasH) {
      dh = round(dh * 100) / 100; t.dueHobbs = dh;
      if (hobbs > 0) {
        double left = round((dh - hobbs) * 100) / 100; t.hasLeft = true; t.hoursLeft = left;   // to a hundredth: the numbers arrive as short decimals
        if (left <= kSoonHours + 1e-9) soon = true;
        if (left < -1e-9) t.late = true;
        double r = left * (kSoonMonths * 30 / kSoonHours); if (r < t.rank) t.rank = r;
      }
    }
    if (!soon) continue;
    soonCount++;
    for (auto& ch : t.title) if (ch == '\n' || ch == '\r' || ch == '\t' || (unsigned char)ch > 126) ch = ' ';   // the screen's letters are plain ones only
    if (t.title.size() > 110) t.title = t.title.substr(0, 107) + "...";
    t.type = o["type"] | std::string("");
    if (out.size() < 40) out.push_back(t);
  }
  std::stable_sort(out.begin(), out.end(), [](const TodoItem& a, const TodoItem& b) { return a.rank < b.rank; });
  return true;
}
// The board's own list: every line not ticked off goes on the page, dated ones in date order among the connected
// list's items and undated ones after them. Gives back how many were added.
inline int addLocalTodo(const std::vector<TodoNote>& notes, long todayDays, std::vector<TodoItem>& out) {
  int n = 0;
  for (auto& nt : notes) {
    if (nt.done || nt.text.empty()) continue;
    TodoItem t; t.title = nt.text; t.mine = true; t.rank = 1e17; int y, m, d;
    for (auto& ch : t.title) if (ch == '\n' || ch == '\r' || ch == '\t' || (unsigned char)ch > 126) ch = ' ';
    if (parseDate(nt.due, y, m, d)) { long left = daysFromCivil(y, m, d) - todayDays; t.due = nt.due; t.late = left < 0; t.rank = (double)left; }
    out.push_back(t); n++;
  }
  std::stable_sort(out.begin(), out.end(), [](const TodoItem& a, const TodoItem& b) { return a.rank < b.rank; });
  return n;
}
// The line under a due-soon item: "OVERDUE Sep 30, 2026" or "due Mar 1, 2027 or at 63.3 Hobbs (3.2 hr left)".
inline std::string todoDueText(const TodoItem& t) {
  std::string s; char b[48];
  if (t.due.empty() && t.dueHobbs <= 0 && !t.hasLeft) return "";   // a line with no date
  if (!t.due.empty()) s = fmtDate(t.due);
  if (t.dueHobbs > 0 || t.hasLeft) {
    if (!s.empty()) s += " or ";
    snprintf(b, sizeof b, "at %.1f Hobbs", t.dueHobbs); s += b;
    if (t.hasLeft) { if (t.hoursLeft < -1e-9) snprintf(b, sizeof b, " (%.1f hr over)", -t.hoursLeft); else snprintf(b, sizeof b, " (%.1f hr left)", t.hoursLeft < 0 ? 0.0 : t.hoursLeft); s += b; }
  }
  return (t.late ? "OVERDUE " : "due ") + s;
}

/* ---------------- saved Wi-Fi networks (Pico W) ---------------- */
struct WifiNet { std::string ssid, pass; };
const size_t kMaxWifi = 5;
// The saved file: {"nets":[{"ssid":..,"pass":..},..]}. Before 1.13 it held one network as {"ssid":..,"pass":..}.
inline std::vector<WifiNet> parseWifi(const std::string& json) {
  std::vector<WifiNet> out; JsonDocument d; if (deserializeJson(d, json)) return out;
  auto take = [&](JsonVariantConst v) {
    WifiNet n; n.ssid = v["ssid"] | std::string(""); n.pass = v["pass"] | std::string("");
    if (n.ssid.empty() || n.ssid.size() > 32 || n.pass.size() > 64 || out.size() >= kMaxWifi) return;
    for (auto& e : out) if (e.ssid == n.ssid) return;
    out.push_back(n);
  };
  if (d["nets"].is<JsonArrayConst>()) { for (JsonVariantConst v : d["nets"].as<JsonArrayConst>()) take(v); }
  else take(d.as<JsonVariantConst>());
  return out;
}
inline std::string wifiToJson(const std::vector<WifiNet>& nets) {
  JsonDocument d; JsonArray a = d["nets"].to<JsonArray>();
  for (auto& n : nets) { JsonObject o = a.add<JsonObject>(); o["ssid"] = n.ssid; o["pass"] = n.pass; }
  std::string s; serializeJson(d, s); return s;
}
// A network typed in goes to the top of the list; the same name again replaces its password. The oldest drops off past five.
inline bool addWifi(std::vector<WifiNet>& nets, const std::string& ssid, const std::string& pass) {
  if (ssid.empty() || ssid.size() > 32 || pass.size() > 64) return false;
  for (size_t i = 0; i < nets.size(); i++) if (nets[i].ssid == ssid) { nets.erase(nets.begin() + i); break; }
  nets.insert(nets.begin(), WifiNet{ssid, pass});
  if (nets.size() > kMaxWifi) nets.resize(kMaxWifi);
  return true;
}
// The last network can't be forgotten this way: the board would have nothing to join (Reset Wi-Fi is for that).
inline bool forgetWifi(std::vector<WifiNet>& nets, const std::string& ssid) {
  if (nets.size() < 2) return false;
  for (size_t i = 0; i < nets.size(); i++) if (nets[i].ssid == ssid) { nets.erase(nets.begin() + i); return true; }
  return false;
}
// "Use this network" on the settings page: the chosen network moves to the top of the list, so the board also picks it
// first after a power cut. False when the name isn't saved.
inline bool useWifi(std::vector<WifiNet>& nets, const std::string& ssid) {
  for (size_t i = 0; i < nets.size(); i++) if (nets[i].ssid == ssid) { WifiNet n = nets[i]; nets.erase(nets.begin() + i); nets.insert(nets.begin(), n); return true; }
  return false;
}
// Which saved network to try: the first one on the list that the scan can see, or -1 when none is in sight.
inline int pickWifi(const std::vector<WifiNet>& nets, const std::vector<std::string>& seen) {
  for (size_t i = 0; i < nets.size(); i++) if (std::find(seen.begin(), seen.end(), nets[i].ssid) != seen.end()) return (int)i;
  return -1;
}

/* ---------------- everything one extra page shows ---------------- */
/* ---------------- Sun and moon ---------------- */
// Times are minutes after local midnight; -1 where the sun doesn't rise or set that day.
struct SunMoon {
  bool have = false; int rise = -1, set = -1, dawn = -1, dusk = -1, riseTomorrow = -1, setTomorrow = -1;
  double moonAge = 0, moonFrac = 0; int moonLit = 0; std::string moonName, nextFull, nextNew;   // age in days since new; frac 0 new, 0.5 full
};
inline std::string hhmm(int min) { if (min < 0) return "--"; char b[8]; min = ((min % 1440) + 1440) % 1440; snprintf(b, sizeof b, "%02d%02d", min / 60, min % 60); return b; }
inline std::string isoOfDays(long days) { int y, m, d; civilFromDays(days, y, m, d); char b[16]; snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d); return b; }
// The moon's place in its month, from the average length of a month (29.53 days) counted from the new moon of
// January 6, 2000 at 1814 UTC. Good to about half a day, which is plenty for "how dark will tonight be".
inline double moonFraction(long epoch) { double f = fmod((epoch - 947182440.0) / 86400.0 / 29.530588853, 1.0); return f < 0 ? f + 1 : f; }
inline const char* moonPhaseName(double f) {
  static const char* n[] = {"New moon", "Waxing crescent", "First quarter", "Waxing gibbous", "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"};
  return n[(int)floor(f * 8 + 0.5) % 8];
}
inline SunMoon sunMoonFor(double lat, double lon, long nowEpoch, int tzOffsetMin) {
  SunMoon s; long days = (nowEpoch + tzOffsetMin * 60L) / 86400; int y, m, d; double a, b;
  auto local = [&](double utcMin) { return (((int)lround(utcMin) + tzOffsetMin) % 1440 + 1440) % 1440; };
  civilFromDays(days, y, m, d);
  if (sunTimesUTC(y, m, d, lat, lon, a, b)) { s.rise = local(a); s.set = local(b); }
  if (sunTimesUTC(y, m, d, lat, lon, a, b, 96)) { s.dawn = local(a); s.dusk = local(b); }
  civilFromDays(days + 1, y, m, d);
  if (sunTimesUTC(y, m, d, lat, lon, a, b)) { s.riseTomorrow = local(a); s.setTomorrow = local(b); }
  s.moonFrac = moonFraction(nowEpoch); s.moonAge = s.moonFrac * 29.530588853;
  s.moonLit = (int)lround((1 - cos(2 * 3.14159265358979 * s.moonFrac)) / 2 * 100); s.moonName = moonPhaseName(s.moonFrac);
  double toFull = fmod(0.5 - s.moonFrac + 1, 1.0) * 29.530588853, toNew = (1 - s.moonFrac) * 29.530588853;
  s.nextFull = isoOfDays((long)floor((nowEpoch + tzOffsetMin * 60L + toFull * 86400) / 86400));
  s.nextNew = isoOfDays((long)floor((nowEpoch + tzOffsetMin * 60L + toNew * 86400) / 86400));
  s.have = true; return s;
}

/* ---------------- Forecast outlook (the TAF hour by hour) ---------------- */
// Flight category from visibility (miles) and ceiling (feet): 0 VFR, 1 MVFR, 2 IFR, 3 LIFR.
inline int fltCatOf(double vis, int ceil) {
  if ((vis >= 0 && vis < 1) || ceil < 500) return 3;
  if ((vis >= 0 && vis < 3) || ceil < 1000) return 2;
  if ((vis >= 0 && vis <= 5) || ceil <= 3000) return 1;
  return 0;
}
inline const char* fltCatName(int c) { static const char* n[] = {"VFR", "MVFR", "IFR", "LIFR"}; return c >= 0 && c < 4 ? n[c] : "--"; }
const int OUTLOOK_HOURS = 24;
struct OutlookRow {
  std::string id, note; bool have = false, bad = false;
  int cat[OUTLOOK_HOURS], tempo[OUTLOOK_HOURS], wind[OUTLOOK_HOURS];   // each hour: the expected category (-1 past the forecast's end), a worse one "at times" (-1 none), the strongest wind or gust in knots
  OutlookRow() { for (int i = 0; i < OUTLOOK_HOURS; i++) { cat[i] = tempo[i] = -1; wind[i] = 0; } }
};
// tafJson: aviationweather.gov taf?ids=A,B&format=json. startEpoch: the top of the current hour.
inline std::vector<OutlookRow> fillOutlook(const std::vector<std::string>& ids, const std::string& tafJson, long startEpoch) {
  std::vector<OutlookRow> out;
  for (auto& id : ids) { OutlookRow r; r.id = id; out.push_back(r); }
  JsonDocument d; if (tafJson.empty() || deserializeJson(d, tafJson) || !d.is<JsonArray>()) return out;
  for (JsonObject o : d.as<JsonArray>()) {
    std::string id = o["icaoId"] | std::string(""); for (auto& ch : id) ch = toupper((unsigned char)ch);
    OutlookRow* r = nullptr;
    for (auto& w : out) if (!w.have && (w.id == id || (id.size() == 4 && id[0] == 'K' && w.id == id.substr(1)))) { r = &w; break; }
    if (!r || !o["fcsts"].is<JsonArray>()) continue;
    double baseVis = -1; int baseCeil = 99999;                 // a BECMG group that leaves visibility or clouds out keeps what came before
    for (JsonObject f : o["fcsts"].as<JsonArray>()) {
      long from = f["timeFrom"] | 0L, to = f["timeTo"] | 0L; if (!from || to <= from) continue;
      std::string chg = f["fcstChange"] | std::string(""); bool attimes = chg == "TEMPO" || chg == "PROB" || !f["probability"].isNull();
      std::string vs; char t[16]; if (f["visib"].is<const char*>()) vs = f["visib"].as<std::string>(); else if (!f["visib"].isNull()) { snprintf(t, sizeof t, "%g", f["visib"].as<double>()); vs = t; }
      double vis = parseVisib(vs); int ceil = 99999; bool sky = false;
      for (JsonObject cl : f["clouds"].as<JsonArray>()) { sky = true; std::string cov = cl["cover"] | std::string(""); int base = cl["base"] | -1; if ((cov == "BKN" || cov == "OVC" || cov == "OVX") && base >= 0) ceil = std::min(ceil, base); }
      if (!f["vertVis"].isNull()) { sky = true; ceil = std::min(ceil, (int)(f["vertVis"].as<double>() * 100)); }
      if (!attimes) { if (chg == "BECMG") { if (vis < 0) vis = baseVis; if (!sky) ceil = baseCeil; } baseVis = vis; baseCeil = ceil; }
      else { if (vis < 0) vis = baseVis; if (!sky) ceil = baseCeil; }
      int c = fltCatOf(vis, ceil), w = std::max(f["wspd"] | 0, f["wgst"] | 0);
      for (int h = 0; h < OUTLOOK_HOURS; h++) {
        long t0 = startEpoch + h * 3600L; if (t0 + 3600 <= from || t0 >= to) continue;
        if (attimes) { r->tempo[h] = std::max(r->tempo[h], c); r->wind[h] = std::max(r->wind[h], w); }
        else { r->cat[h] = c; r->wind[h] = std::max(r->wind[h], w); }
      }
    }
    for (int h = 0; h < OUTLOOK_HOURS; h++) { if (r->cat[h] >= 0) r->have = true; if (r->tempo[h] <= r->cat[h]) r->tempo[h] = -1; if (r->cat[h] < 0) r->tempo[h] = -1; }
    std::string raw = o["rawTAF"] | std::string(""); if (!raw.empty()) { TafAlert a = scanTaf(raw); r->note = a.summary; r->bad = a.bad; }
  }
  return out;
}

/* ---------------- Pilot currency ---------------- */
struct PilotRow { std::string name, date, left, src; bool alert = false; long sortKey = 0; };
// Every Pilot line with its date and the days left, soonest first. todayDays = local days since 1970.
inline std::vector<PilotRow> pilotRows(const std::vector<DueItem>& items, long todayDays) {
  std::vector<PilotRow> out; char t[32];
  for (auto& it : items) {
    if (it.group != 'p' || it.name.empty()) continue;
    PilotRow r; r.name = it.name; r.src = it.src == "mfb" ? "MyFlightbook" : it.src == "ff" ? "ForeFlight file" : "typed";
    int y, m, d;
    if (!parseDate(it.dueDate, y, m, d)) { if (it.text.empty()) continue; r.left = it.text; r.date = "--"; r.alert = true; r.sortKey = -(1L << 20); out.push_back(r); continue; }
    long left = daysFromCivil(y, m, d) - todayDays; r.date = fmtDate(it.dueDate); r.sortKey = left;
    if (left < 0) { r.left = it.expires ? "Not current" : "OVERDUE"; r.alert = true; }
    else if (left == 0) { r.left = "Today"; r.alert = true; }
    else { snprintf(t, sizeof t, "%ld day%s", left, left == 1 ? "" : "s"); r.left = t; r.alert = left <= it.warnDays; }
    out.push_back(r);
  }
  std::sort(out.begin(), out.end(), [](const PilotRow& a, const PilotRow& b) { return a.sortKey < b.sortKey; });
  return out;
}

struct PageData {
  int page = PAGE_MAIN; std::string tail, updated, footer, error;
  std::vector<std::string> ids;
  std::vector<WxStation> wx;
  std::vector<NotamItem> notams; int notamTotal = 0; std::vector<std::string> notamFailed;
  std::vector<TfrItem> tfrs; std::vector<std::string> tfrStates; std::string tfrError;
  std::vector<HazardItem> hazards; std::string hazError;   // SIGMETs and G-AIRMETs near the listed airports
  std::vector<TodoItem> todo; int todoSoon = 0, todoOpen = 0, todoMine = 0; bool todoSetUp = false;   // todoMine: open lines from the board's own list
  std::vector<FuelPrice> fuel; std::string fuelDate; long todayDays = 0;
  std::vector<FlightRow> flights; bool mfbConnected = false;
  SunMoon sun; std::string sunWhere;                       // Sun and moon page, for the weather station
  std::vector<OutlookRow> outlook; long outlookStart = 0; int tzOffsetMin = 0;   // Forecast outlook page; outlookStart is the top of the current hour
  std::vector<PilotRow> pilot;                             // Pilot currency page
};

} // namespace hb
