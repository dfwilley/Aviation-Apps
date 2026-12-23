// Checks the extra pages' reading of weather, NOTAMs, TFRs, fuel prices and flights, and the button pin choice.
// Runs on an ordinary computer:
//   g++ -std=c++17 -I <ArduinoJson>/src -I ../HangarBoard test_pages.cpp -o test_pages && ./test_pages
// All the data below is made up, in the shape each source sends.
#include "pages_logic.h"
#include <cstdio>
#include <cmath>
using namespace hb;

static int failed = 0;
static void check(const char* what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) failed++; }

int main() {
  // airports typed on the settings page
  { Config c; c.pageIds = " ktus, KRYN;kavq  E60 KTUS KSAD"; auto v = pageAirports(c);
    check("airports are read in order, upper case, without repeats, four at most", v.size() == 4 && v[0] == "KTUS" && v[1] == "KRYN" && v[2] == "KAVQ" && v[3] == "E60"); }
  { Config c; c.station = "KTUS"; c.pageIds = "  "; auto v = pageAirports(c); check("an empty box falls back to the weather station", v.size() == 1 && v[0] == "KTUS"); }
  { Config c; c.pageIds = "KT-US TOOLONG X1"; auto v = pageAirports(c); check("nonsense entries are dropped", v.size() == 1 && v[0] == "KTUS"); }

  // the button pin
  { Config c; applyPreset(c, BOARD_PICO_W); check("Pico W: usual button pin is GP15", buttonPinFor(c, BOARD_PICO_W) == 15); }
  { Config c; applyPreset(c, BOARD_ESP32); check("ESP32: usual button pin is the BOOT button", buttonPinFor(c, BOARD_ESP32) == 0); }
  { Config c; applyPreset(c, BOARD_PICO_W); c.buttonPin = 9; check("a pin the display uses is refused", buttonPinFor(c, BOARD_PICO_W) == -1); }
  { Config c; applyPreset(c, BOARD_PICO_W); c.buttonPin = 24; check("a Pico W pin that runs the Wi-Fi chip is refused", buttonPinFor(c, BOARD_PICO_W) == -1); }
  { Config c; c.buttonPin = -1; check("no button", buttonPinFor(c, BOARD_ESP32) == -1); }
  { Config c; applyPreset(c, BOARD_PICO_W); check("Pico W: usual back pin is GP14", backPinFor(c, BOARD_PICO_W) == 14); }
  { Config c; applyPreset(c, BOARD_ESP32); check("ESP32: no back pin unless one is chosen", backPinFor(c, BOARD_ESP32) == -1); }
  { Config c; applyPreset(c, BOARD_PICO_W); c.backPin = 15; check("the back pin cannot be the button's pin", backPinFor(c, BOARD_PICO_W) == -1); }
  { Config c; applyPreset(c, BOARD_PICO_W); c.backPin = 13; check("a display pin is refused as the back pin", backPinFor(c, BOARD_PICO_W) == -1); }
  { Config c; c.backPin = 7; c.backMode = 0; Config d; configFromJson(d, configToJson(c), BOARD_PICO_W); check("back pin settings survive saving and loading", d.backPin == 7 && d.backMode == 0); }
  { Config d; configFromJson(d, "{\"backPin\":-9,\"backMode\":5}"); check("back pin and mode are kept in range", d.backPin == -2 && d.backMode == 1); }
  { Config c; check("a new board expects a spring-return switch or second button on the back pin", c.backMode == 1); }
  check("stepping forwards goes round the end", stepPage(PAGE_CURRENCY, 1) == PAGE_MAIN && stepPage(PAGE_MAIN, 1) == PAGE_WX && stepPage(PAGE_OUTLOOK, 3) == PAGE_WX && stepPage(PAGE_TODO, 1) == PAGE_SUN);
  check("a page that is switched off is stepped over", stepPage(PAGE_WX, 1, 1 << PAGE_NOTAM) == PAGE_FLIGHTS && stepPage(PAGE_FLIGHTS, -1, 1 << PAGE_NOTAM) == PAGE_WX && stepPage(PAGE_MAIN, -1, 1 << PAGE_CURRENCY) == PAGE_OUTLOOK && stepPage(PAGE_MAIN, 2, (1 << PAGE_WX) | (1 << PAGE_FLIGHTS)) == PAGE_FUEL);
  check("with every extra page off the button stays on the main screen", stepPage(PAGE_MAIN, 1, 0x1FE) == PAGE_MAIN && stepPage(PAGE_MAIN, -3, 0x1FE) == PAGE_MAIN && pagesOn(0x1FE) == 0);
  check("the footer counts only the pages in use", pagesOn(0) == 8 && pagesOn(1 << PAGE_WX) == 7 && pagePlace(PAGE_FUEL, 0) == 4 && pagePlace(PAGE_FUEL, (1 << PAGE_WX) | (1 << PAGE_FLIGHTS)) == 2);
  check("the owner's page order is followed", stepPage(PAGE_MAIN, 1, 0, "45123") == PAGE_FUEL && stepPage(PAGE_FUEL, 1, 0, "45123") == PAGE_TODO && stepPage(PAGE_MAIN, -1, 0, "45123") == PAGE_CURRENCY && stepPage(PAGE_FLIGHTS, 1, 0, "45123") == PAGE_SUN && stepPage(PAGE_MAIN, 1, 1 << PAGE_FUEL, "45123") == PAGE_TODO && pagePlace(PAGE_WX, 0, "45123") == 3 && pagePlace(PAGE_WX, 1 << PAGE_FUEL, "45123") == 2);
  check("a page order keeps what makes sense and adds the pages it leaves out", pageOrderOk("") == "12345678" && pageOrderOk("54321") == "54321678" && pageOrderOk("11345") == "13452678" && pageOrderOk("87654321") == "87654321" && pageOrderOk("129x0") == "12345678" && stepPage(PAGE_MAIN, 1, 0, "junk!") == PAGE_WX);
  check("stepping backwards goes round the start", stepPage(PAGE_MAIN, -1) == PAGE_CURRENCY && stepPage(PAGE_WX, -1) == PAGE_MAIN && stepPage(PAGE_WX, -11) == PAGE_CURRENCY);
  { Config c; c.pageIds = "KTUS KRYN"; c.buttonPin = 14; c.pageMin = 7; Config d; configFromJson(d, configToJson(c), BOARD_PICO_W);
    check("page settings survive saving and loading", d.pageIds == "KTUS KRYN" && d.buttonPin == 14 && d.pageMin == 7); }
  // repeating items and ForeFlight lines (1.16)
  { Config c; DueItem it; it.name = "Annual condition inspection"; it.kind = 'b'; it.dueDate = "2027-06-30"; it.dueHours = 150; it.everyMonths = 12; it.everyHours = 100; c.items.push_back(it);
    DueItem pl; pl.name = "Oil"; c.items.push_back(pl);
    Config d; configFromJson(d, configToJson(c));
    check("how often an item repeats survives saving and loading", d.items.size() == 2 && d.items[0].everyMonths == 12 && d.items[0].everyHours > 99.9 && d.items[1].everyMonths == 0 && configToJson(d).find("\"everyMonths\":12") != std::string::npos);
    Config f; configFromJson(f, "{\"tach\":10,\"items\":[{\"name\":\"Flight review\",\"group\":\"p\",\"kind\":\"d\",\"dueDate\":\"2027-03-31\",\"src\":\"ff\"},"
      "{\"name\":\"Passengers\",\"group\":\"p\",\"kind\":\"d\",\"dueDate\":\"2026-11-01\",\"src\":\"ff\"},{\"name\":\"Night passengers\",\"group\":\"p\",\"kind\":\"d\",\"dueDate\":\"\",\"src\":\"ff\",\"everyMonths\":9999}]}");
    BoardData b; fillItems(b, f, daysFromCivil(2026, 12, 21));
    bool lapsed = false, none = false, review = false;
    for (auto& l : b.pilot) { if (l.label == "Passengers" && l.value == "Not current" && l.alert) lapsed = true; if (l.label == "Night passengers" && l.value == "Not current" && l.alert) none = true; if (l.label == "Flight review" && l.value == "Mar 31, 2027") review = true; }
    check("ForeFlight passenger lines say Not current when lapsed or without a date", f.items.size() == 3 && lapsed && none && review && f.items[2].everyMonths == 240); }
  { Config d; configFromJson(d, "{\"pageMin\":500,\"buttonPin\":-9}"); check("page time and pin are kept in range", d.pageMin == 30 && d.buttonPin == -2); }

  // weather for several airports
  { Config c; long now = 1796310000;
    std::string m = "[{\"icaoId\":\"KAVQ\",\"obsTime\":1796307000,\"temp\":19,\"dewp\":-4,\"wdir\":300,\"wspd\":18,\"wgst\":26,\"visib\":4,\"altim\":1017.6,\"rawOb\":\"METAR KAVQ\",\"elev\":629,\"fltCat\":\"MVFR\",\"clouds\":[{\"cover\":\"BKN\",\"base\":2500}]},"
                    "{\"icaoId\":\"KTUS\",\"obsTime\":1796308500,\"temp\":21,\"dewp\":-6,\"wdir\":120,\"wspd\":8,\"visib\":\"10+\",\"altim\":1018.3,\"rawOb\":\"METAR KTUS new\",\"elev\":779,\"fltCat\":\"VFR\",\"clouds\":[]},"
                    "{\"icaoId\":\"KTUS\",\"obsTime\":1796305000,\"temp\":22,\"wspd\":5,\"altim\":1018,\"rawOb\":\"METAR KTUS old\",\"fltCat\":\"VFR\"}]";
    std::string t = "[{\"icaoId\":\"KTUS\",\"rawTAF\":\"TAF KTUS 022320Z 0300/0406 12008KT P6SM FEW200 FM031800 27015G25KT P6SM\"}]";
    auto w = fillWxPage({"KTUS", "KAVQ", "E60"}, c, m, t, now, -420);
    check("weather: one block per airport, in the order typed", w.size() == 3 && w[0].id == "KTUS" && w[1].id == "KAVQ" && w[2].id == "E60");
    check("weather: the newest report is used", w[0].have && w[0].raw == "METAR KTUS new");
    check("weather: gusts, low ceiling and MVFR are flagged", w[1].windAlert && w[1].skyAlert && w[1].catAlert && w[1].visAlert);
    check("weather: an airport with no report says so", !w[2].have);
    check("weather: forecast summary per airport", w[0].tafBad && w[0].taf.find("25 kt") != std::string::npos && w[1].taf.empty());
    auto bad = fillWxPage({"KTUS"}, c, "not json", "", now, -420); check("weather: an unreadable answer leaves the block empty", bad.size() == 1 && !bad[0].have); }

  // NOTAMs
  { check("NOTAM times are made readable", niceNotamTimes("RWY 11L/29R CLSD 2612031400-2612032200") == "RWY 11L/29R CLSD Dec 3 1400Z-Dec 3 2200Z");
    check("estimated and permanent end times", niceNotamTimes("X 2612010600-2612152300EST") == "X Dec 1 0600Z-Dec 15 2300Z est" && niceNotamTimes("X 2610010700-PERM") == "X Oct 1 0700Z-PERM");
    check("other numbers are left alone", niceNotamTimes("OBST 2810FT (180FT AGL) 321012N1105630W") == "OBST 2810FT (180FT AGL) 321012N1105630W");
    std::string j = "{\"notamList\":["
      "{\"notamNumber\":\"11/221\",\"keyword\":\"OBST\",\"traditionalMessageFrom4thWord\":\"OBST CRANE 2810FT FLAGGED AND LGTD\",\"cancelledOrExpired\":false},"
      "{\"notamNumber\":\"12/011\",\"keyword\":\"TWY\",\"traditionalMessage\":\"!TUS 12/011 TUS TWY A CLSD 2612010600-2612152300EST\"},"
      "{\"notamNumber\":\"12/034\",\"keyword\":\"RWY\",\"traditionalMessageFrom4thWord\":\"RWY 11L/29R CLSD 2612031400-2612032200\"},"
      "{\"notamNumber\":\"10/400\",\"keyword\":\"SVC\",\"traditionalMessageFrom4thWord\":\"SVC TWR OPN 0600-2300 DLY\"},"
      "{\"notamNumber\":\"12/099\",\"keyword\":\"NAV\",\"icaoMessage\":\"A1234/26 NOTAMN Q) ZAB/QICAS E) ILS RWY 11L U/S F) SFC\"},"
      "{\"notamNumber\":\"12/001\",\"keyword\":\"APRON\",\"traditionalMessageFrom4thWord\":\"APRON CLSD\",\"cancelledOrExpired\":true}],\"totalNotamCount\":6}";
    std::vector<NotamItem> all; int total = 0;
    bool ok = parseNotams(j.c_str(), "KTUS", all, total);
    check("NOTAM list is read, cancelled ones dropped", ok && all.size() == 5 && total == 6);
    check("full-form text is cut to the part after the location", all[1].text == "TWY A CLSD Dec 1 0600Z-Dec 15 2300Z est");
    check("ICAO-form text keeps the plain part", all[4].text == "ILS RWY 11L U/S" && all[4].alert);
    auto g = groupNotams({"KTUS", "KRYN", "KAVQ"}, all, {"KAVQ"});
    check("closed runway comes first, cranes last", g[0].number == "12/034" && g[0].alert && g[4].number == "11/221" && !g[4].alert);
    check("an airport with none says so", g[5].where == "KRYN" && g[5].text == "None listed.");
    check("an airport that couldn't be read says so", g[6].where == "KAVQ" && g[6].alert);
    std::vector<NotamItem> v; int t2 = 0; check("an error page is not a NOTAM list", !parseNotams("<html>busy</html>", "KTUS", v, t2) && !parseNotams("{\"error\":\"x\"}", "KTUS", v, t2));
    check("search request names the airport", notamSearchBody("KTUS").find("designatorsForLocation=KTUS&") != std::string::npos); }

  // TFRs
  { auto st = airportStates("[{\"icaoId\":\"KTUS\",\"state\":\"AZ\"},{\"icaoId\":\"KDMN\",\"state\":\"nm\"},{\"icaoId\":\"KRYN\",\"state\":\"AZ\"}]");
    check("states of the airports, without repeats", st.size() == 2 && st[0] == "AZ" && st[1] == "NM");
    std::string j = "[{\"notam_id\":\"6/0167\",\"type\":\"VIP\",\"facility\":\"ZAB\",\"state\":\"AZ\",\"description\":\"Phoenix, AZ, Friday, December 4, 2026 Local\",\"creation_date\":\"12/01/2026\"},"
                    "{\"notam_id\":\"6/0177\",\"type\":\"HAZARDS\",\"facility\":\"ZMP\",\"state\":\"MN\",\"description\":\"NASHWAUK, MN\",\"creation_date\":\"12/01/2026\"}]";
    std::vector<TfrItem> t; bool ok = parseTfrs(j.c_str(), st, t);
    check("only TFRs in those states", ok && t.size() == 1 && t[0].id == "6/0167" && tfrTypeText(t[0].type) == "VIP movement");
    std::vector<TfrItem> t2; check("an error page is not a TFR list", !parseTfrs("{\"message\":\"down\"}", st, t2)); }
  { // SIGMETs and AIRMETs near the listed airports
    std::string ap = "[{\"icaoId\":\"KRYN\",\"faaId\":\"RYN\",\"state\":\"AZ\",\"lat\":32.1422,\"lon\":-111.1746},{\"icaoId\":\"KTUS\",\"faaId\":\"TUS\",\"state\":\"AZ\",\"lat\":32.1171,\"lon\":-110.9415}]";
    auto pts = airportPoints(ap, {"KTUS", "KRYN"});
    check("airport positions, in the order typed", pts.size() == 2 && pts[0].id == "KTUS" && fabs(pts[0].lon + 110.9415) < 1e-4 && pts[1].id == "KRYN");
    long now = isoEpoch("2026-12-05T20:00:00.000Z"); int off = -420;
    check("reads the weather server's time", now == 1796500800L && clockText(now, off) == "1300");
    std::string g = "[{\"tag\":\"1W\",\"forecastHour\":6,\"validTime\":\"2026-12-05T21:00:00.000Z\",\"hazard\":\"TURB-LO\",\"geometryType\":\"AREA\",\"severity\":\"MOD\",\"due_to\":\"TURB\",\"top\":\"160\",\"base\":\"SFC\","
                    "\"coords\":[{\"lat\":\"34.00\",\"lon\":\"-113.00\"},{\"lat\":\"34.00\",\"lon\":\"-109.00\"},{\"lat\":\"31.00\",\"lon\":\"-109.00\"},{\"lat\":\"31.00\",\"lon\":\"-113.00\"}]},"
                    "{\"validTime\":\"2026-12-05T21:00:00.000Z\",\"hazard\":\"ICE\",\"geometryType\":\"AREA\",\"severity\":\"MOD\",\"top\":\"200\",\"base\":\"FZL\","
                    "\"coords\":[{\"lat\":\"49.08\",\"lon\":\"-95.82\"},{\"lat\":\"47.92\",\"lon\":\"-93.37\"},{\"lat\":\"45.85\",\"lon\":\"-90.29\"}]},"
                    "{\"validTime\":\"2026-12-05T21:00:00.000Z\",\"hazard\":\"TURB-HI\",\"geometryType\":\"AREA\",\"severity\":\"MOD\",\"top\":\"410\",\"base\":\"200\","
                    "\"coords\":[{\"lat\":\"34.00\",\"lon\":\"-113.00\"},{\"lat\":\"34.00\",\"lon\":\"-109.00\"},{\"lat\":\"31.00\",\"lon\":\"-109.00\"},{\"lat\":\"31.00\",\"lon\":\"-113.00\"}]},"
                    "{\"validTime\":\"2026-12-05T21:00:00.000Z\",\"hazard\":\"FZLVL\",\"geometryType\":\"LINE\",\"level\":\"080\","
                    "\"coords\":[{\"lat\":\"34.00\",\"lon\":\"-113.00\"},{\"lat\":\"34.00\",\"lon\":\"-109.00\"},{\"lat\":\"31.00\",\"lon\":\"-109.00\"}]},"
                    "{\"validTime\":\"2026-12-05T21:00:00.000Z\",\"hazard\":\"MT_OBSC\",\"geometryType\":\"AREA\",\"severity\":null,\"due_to\":\"MTNS OBSC BY CLDS PCPN BR\",\"top\":null,\"base\":null,"
                    "\"coords\":[{\"lat\":\"35.00\",\"lon\":\"-112.00\"},{\"lat\":\"35.00\",\"lon\":\"-110.00\"},{\"lat\":\"33.00\",\"lon\":\"-110.00\"},{\"lat\":\"33.00\",\"lon\":\"-112.00\"}]}]";
    std::vector<HazardItem> hz; bool ok = parseGairmets(g, pts, now, off, hz);
    check("AIRMET over both airports, low altitude only", ok && hz.size() == 2 && hz[0].what == "Moderate turbulence" && hz[0].levels == "surface to 16,000 ft" && hz[0].where == "over KTUS, KRYN" && hz[0].when == "for 1400");
    check("AIRMET that only comes close gives the distance", hz.size() == 2 && hz[1].what == "Mountain obscuration" && hz[1].where == "51 nm from KRYN" && hz[1].levels == "MTNS OBSC BY CLDS PCPN BR");
    std::string sg = "[{\"icaoId\":\"KKCI\",\"validTimeFrom\":1796497200,\"validTimeTo\":1796504400,\"airSigmetType\":\"SIGMET\",\"hazard\":\"CONVECTIVE\",\"altitudeHi1\":45000,\"altitudeLow1\":null,\"severity\":5,"
                     "\"coords\":[{\"lon\":-112.0,\"lat\":33.0},{\"lon\":-110.0,\"lat\":33.0},{\"lon\":-110.0,\"lat\":31.5},{\"lon\":-112.0,\"lat\":31.5}]},"
                     "{\"validTimeFrom\":1796490000,\"validTimeTo\":1796497200,\"hazard\":\"CONVECTIVE\",\"altitudeHi1\":40000,"
                     "\"coords\":[{\"lon\":-112.0,\"lat\":33.0},{\"lon\":-110.0,\"lat\":33.0},{\"lon\":-110.0,\"lat\":31.5},{\"lon\":-112.0,\"lat\":31.5}]},"
                     "{\"validTimeFrom\":1796497200,\"validTimeTo\":1796504400,\"hazard\":\"TURB\",\"altitudeHi1\":18000,\"altitudeLow1\":8000,"
                     "\"coords\":[{\"lon\":-84.8,\"lat\":29.634},{\"lon\":-83.589,\"lat\":29.128},{\"lon\":-84.236,\"lat\":27.39}]}]";
    ok = parseSigmets(sg, pts, now, off, hz);
    check("current SIGMET over the airports comes first; ended and far-away ones are left out", ok && hz.size() == 3 && hz[0].sigmet && hz[0].what == "Thunderstorms" && hz[0].levels == "tops to FL450" && hz[0].when == "until 1400" && !hz[1].sigmet);
    std::vector<HazardItem> none; check("an answer that isn't a list is an error", !parseSigmets(std::string("{\"error\":1}"), pts, now, off, none) && !parseGairmets(std::string("oops"), pts, now, off, none));
  }

  { // saved Wi-Fi networks
    auto one = parseWifi("{\"ssid\":\"Hangar\",\"pass\":\"abc12345\"}");
    check("the single network saved by older versions is still read", one.size() == 1 && one[0].ssid == "Hangar" && one[0].pass == "abc12345");
    std::vector<WifiNet> n = one;
    check("a new network goes to the top of the list", addWifi(n, "Home", "pw") && n.size() == 2 && n[0].ssid == "Home" && n[1].ssid == "Hangar");
    check("typing a saved name again replaces its password", addWifi(n, "Hangar", "new") && n.size() == 2 && n[0].ssid == "Hangar" && n[0].pass == "new");
    addWifi(n, "Phone", ""); addWifi(n, "FBO", "x"); addWifi(n, "Fifth", "y"); addWifi(n, "Sixth", "z");
    check("five networks at most; the oldest drops off", n.size() == 5 && n[0].ssid == "Sixth" && n[4].ssid == "Hangar");
    check("a blank or overlong name is refused", !addWifi(n, "", "x") && !addWifi(n, std::string(33, 'a'), "x") && n.size() == 5);
    auto back = parseWifi(wifiToJson(n));
    check("the list survives being saved and read back", back.size() == 5 && back[2].ssid == "FBO" && back[2].pass == "x" && back[3].pass.empty());
    check("joins the first saved network in sight", pickWifi(n, {"Neighbor", "Hangar", "FBO"}) == 2 && pickWifi(n, {"Neighbor"}) == -1);
    std::vector<WifiNet> last = one;
    check("forgets one network but never the last", forgetWifi(n, "FBO") && n.size() == 4 && !forgetWifi(n, "Nope") && !forgetWifi(last, "Hangar") && last.size() == 1);
    { std::vector<WifiNet> u = parseWifi(wifiToJson(n)); std::string was0 = u[0].ssid, pick = u[2].ssid, pw = u[2].pass;
      check("Use this network moves it to the top and keeps the rest in order", useWifi(u, pick) && u.size() == 4 && u[0].ssid == pick && u[0].pass == pw && u[1].ssid == was0 && !useWifi(u, "Nope") && u.size() == 4); }
    check("a damaged file gives an empty list", parseWifi("oops").empty() && parseWifi("{\"nets\":[{\"pass\":\"x\"}]}").empty());
  }

  // fuel prices in the daily file
  { Feed f; bool ok = parseFeed("{\"schema\":1,\"generatedAt\":\"2026-12-02T11:42:00Z\",\"items\":[],\"fuelCheckedAt\":\"2026-12-02T11:45:00Z\",\"fuel\":["
      "{\"id\":\"kryn\",\"name\":\"Ryan Field\",\"self\":6.05,\"posted\":\"2026-11-30\"},{\"id\":\"KTUS\",\"full\":8.19},{\"name\":\"no id\"}]}", f);
    check("fuel prices are read from the daily file", ok && f.fuel.size() == 2 && f.fuel[0].id == "KRYN" && f.fuel[0].self > 6.04 && f.fuel[1].self == 0 && f.fuelDate == "2026-12-02");
    check("a fuel price shows AirNav's date, or says there is none", fuelDateText(f.fuel[0].posted) == "Nov 30, 2026" && fuelDateText(f.fuel[1].posted) == "no date" && fuelDateText("soon") == "no date");
    Feed g; check("a file without fuel prices still reads", parseFeed("{\"schema\":1,\"items\":[]}", g) && g.fuel.empty()); }

  // recent flights
  { std::vector<FlightRow> r;
    bool ok = pickFlights("[{\"Date\":\"2026-11-30T00:00:00\",\"TailNumDisplay\":\"N721NE\",\"Route\":\"KTUS KCGZ KTUS\",\"TotalFlightTime\":1.4,\"Landings\":2,\"Comment\":\"Fuel run\\nline two\"},"
                          "{\"Date\":\"2026-11-26T00:00:00\",\"TailNumDisplay\":\"N721NE\",\"TotalFlightTime\":0.9,\"Nighttime\":0.6,\"Approaches\":1}]", r);
    check("flights are read", ok && r.size() == 2 && r[0].date == "2026-11-30" && r[0].landings == 2 && r[0].total > 1.39 && r[1].night > 0.59 && r[1].approaches == 1);
    check("line breaks in remarks become spaces", r[0].comment == "Fuel run line two");
    check("an error page is not a flight list", !pickFlights("Error", r)); }

  // To Do list
  { check("the To Do list sits beside the maintenance list", todoUrlFor("https://api.github.com/repos/someone/some-data/contents/hangar-board.json") == "https://api.github.com/repos/someone/some-data/contents/list.json");
    check("a branch on the link is kept", todoUrlFor("https://api.github.com/repos/someone/some-data/contents/hangar-board.json?ref=main") == "https://api.github.com/repos/someone/some-data/contents/list.json?ref=main");
    check("no To Do link without a GitHub link", todoUrlFor("").empty() && todoUrlFor("https://www.dropbox.com/s/abc/file.json?dl=0").empty());
    // The same rule as the To Do List web page: due within 3 months or 10 flight hours, or overdue.
    const char* list = "{\"version\":1,\"items\":["
      "{\"id\":\"a\",\"type\":\"flight\",\"title\":\"Stall speed check\",\"status\":\"open\",\"due\":\"Before the checklist fix\"},"
      "{\"id\":\"b\",\"type\":\"records\",\"title\":\"Fix the logbook entry\",\"status\":\"done\",\"done\":\"2026-11-23\",\"dueDate\":\"2026-11-01\"},"
      "{\"id\":\"c\",\"type\":\"inspection\",\"title\":\"ELT battery\",\"status\":\"open\",\"dueDate\":\"2027-11-30\"},"
      "{\"id\":\"d\",\"type\":\"inspection\",\"title\":\"Transponder check\",\"status\":\"open\",\"db\":\"Transponder Certification\",\"dueDate\":\"2030-01-01\"},"
      "{\"id\":\"e\",\"type\":\"ground\",\"title\":\"\",\"status\":\"open\",\"dueDate\":\"2026-01-01\"},"
      "{\"id\":\"f\",\"type\":\"ground\",\"title\":\"Brake check\",\"status\":\"open\",\"dueDate\":\"2027-03-16\"},"
      "{\"id\":\"g\",\"type\":\"ground\",\"title\":\"Tire check\",\"status\":\"open\",\"dueDate\":\"2027-03-17\"},"
      "{\"id\":\"h\",\"type\":\"inspection\",\"title\":\"Oil change\",\"status\":\"open\",\"db\":\"Oil Change\"},"
      "{\"id\":\"i\",\"type\":\"inspection\",\"title\":\"Rotate plugs\",\"status\":\"open\",\"dueHobbs\":23.3},"
      "{\"id\":\"j\",\"type\":\"inspection\",\"title\":\"Prop grease\",\"status\":\"open\",\"dueHobbs\":23.4},"
      "{\"id\":\"k\",\"type\":\"inspection\",\"title\":\"Gone from the database\",\"status\":\"open\",\"db\":\"No Such Item\",\"dueDate\":\"2026-12-20\"}],\"deleted\":{\"x\":1}}";
    std::vector<DueItem> maint;
    { DueItem m; m.name = "Transponder Certification"; m.kind = 'd'; m.dueDate = "2026-09-30"; m.src = "db"; maint.push_back(m); }
    { DueItem m; m.name = "Oil Change"; m.kind = 'h'; m.dueHours = 50.0; m.src = "db"; maint.push_back(m); }
    { DueItem m; m.name = "No Such Item"; m.kind = 'd'; m.dueDate = "2020-01-01"; m.src = ""; maint.push_back(m); }   // the owner's own line, not the database's
    long today = daysFromCivil(2026, 12, 16);
    std::vector<TodoItem> t; int soon = 0, open = 0; bool ok = parseTodo(list, maint, 13.3, today, t, soon, open);
    check("every open item with a title is counted", ok && open == 9);
    check("only the items due within 3 months or 10 flight hours, or overdue, are kept", ok && soon == 4 && t.size() == 4);
    check("nearest first: overdue, then by days or flight hours left", ok && t.size() == 4 && t[0].title == "Transponder check" && t[1].title == "Gone from the database" && t[2].title == "Brake check" && t[3].title == "Rotate plugs");   // equally near: the list's own order
    check("a tied item takes the database's date, not its own", ok && t.size() == 4 && t[0].due == "2026-09-30" && t[0].late && !t[2].late);
    check("an item tied to a name the database doesn't have falls back to its own date", ok && t.size() == 4 && t[1].due == "2026-12-20");
    check("ten flight hours left counts, a little more does not", ok && t.size() == 4 && t[3].hasLeft && fabs(t[3].hoursLeft - 10.0) < 1e-6);
    check("the wording under an item", ok && t.size() == 4 && todoDueText(t[0]) == "OVERDUE Sep 30, 2026" && todoDueText(t[3]) == "due at 23.3 Hobbs (10.0 hr left)" && todoDueText(t[2]) == "due Mar 16, 2027");
    { std::vector<TodoItem> u; int s2 = 0, o2 = 0; bool ok2 = parseTodo(list, maint, 45.0, today, u, s2, o2);
      check("more Hobbs time brings the oil change in and makes the plugs overdue", ok2 && s2 == 6 && u.size() == 6 && u[0].title == "Rotate plugs" && u[0].late && todoDueText(u[0]) == "OVERDUE at 23.3 Hobbs (21.7 hr over)"); }
    { std::vector<TodoItem> u; int s2 = 0, o2 = 0; bool ok2 = parseTodo(list, maint, 0, today, u, s2, o2);
      check("with no Hobbs time only dates count", ok2 && s2 == 3 && u.size() == 3 && o2 == 9); }
    check("three months on: same day, or the month's last day", monthsAfter(daysFromCivil(2026, 12, 16), 3) == "2027-03-16" && monthsAfter(daysFromCivil(2026, 11, 30), 3) == "2027-02-28" && monthsAfter(daysFromCivil(2027, 11, 30), 3) == "2028-02-29" && monthsAfter(daysFromCivil(2026, 10, 5), 3) == "2027-01-05");
    check("item kinds are named in plain words", todoTypeText("flight") == "Flight test" && todoTypeText("records") == "Records");
    std::vector<TodoItem> t2; int s3 = 0, o3 = 0;
    check("a web page or another file is not a To Do list", !parseTodo("<html>Sign in</html>", maint, 13.3, today, t2, s3, o3) && !parseTodo("{\"schema\":1}", maint, 13.3, today, t2, s3, o3)); }
  check("the button order: weather, TFRs, flights, fuel, To Do, sun and moon, outlook, currency", PAGE_COUNT == 9 && PAGE_SUN == 6 && PAGE_OUTLOOK == 7 && PAGE_CURRENCY == 8 && std::string(pageName(PAGE_CURRENCY)) == "Pilot currency" && std::string(pageName(PAGE_NOTAM)) == "TFRs" && PAGE_FLIGHTS == 3 && PAGE_FUEL == 4 && PAGE_TODO == 5);

  { Config gc; check("no switch ground pin unless one is chosen", gc.gndPin == -1 && gndPinFor(gc, BOARD_ESP32) == -1);
    configFromJson(gc, "{\"gndPin\":26,\"buttonPin\":25,\"backPin\":27}"); Config back; configFromJson(back, configToJson(gc));
    check("a chosen switch ground pin is kept and used", back.gndPin == 26 && gndPinFor(back, BOARD_ESP32) == 26);
    Config g2 = back; g2.backPin = 26; Config g3 = back; g3.powerPin = 26; Config g4 = back; g4.gndPin = g4.cs; Config g5 = back; g5.gndPin = 35;
    check("the switch ground pin gives way to the button, back, power and display pins, and to a read-only pin", gndPinFor(g2, BOARD_ESP32) == -1 && backPinFor(g2, BOARD_ESP32) == 26 && gndPinFor(g3, BOARD_ESP32) == -1 && gndPinFor(g4, BOARD_ESP32) == -1 && gndPinFor(g5, BOARD_ESP32) == -1); }
  { Config pc; check("no display power pin unless one is chosen", pc.powerPin == -1 && configToJson(pc).find("\"powerPin\":-1") != std::string::npos);
    configFromJson(pc, "{\"powerPin\":27}"); Config back; configFromJson(back, configToJson(pc));
    check("a chosen display power pin is kept", pc.powerPin == 27 && back.powerPin == 27); }

  { std::vector<TfrItem> tf; std::vector<std::string> st = {"AZ"};
    std::string raw = "\xEF\xBB\xBF" "1f\r\n[{\"notam_id\":\"6/1234\",\"type\":\"VIP\",\"state\":\"AZ\",\"description\":\"Tucson\",\"creation_date\":\"12/20/2026\"}]";
    check("a TFR list with stray characters ahead of it is still read", parseTfrs(raw.substr(raw.find('[')), st, tf) && tf.size() == 1 && tf[0].id == "6/1234");
    check("an unreadable TFR answer says how it began", tfrOddAnswer("<html>\nSign in") == "unexpected answer, 14 characters starting <html>?Sign in" && tfrOddAnswer("") == "unexpected answer, 0 characters starting with nothing"); }

  { struct StrSrc { std::string d; size_t i = 0; int next() { return i < d.size() ? (unsigned char)d[i++] : -1; } };
    std::string list = "[{\"notam_id\":\"6/1234\",\"type\":\"VIP\",\"state\":\"AZ\",\"description\":\"Tucson\",\"creation_date\":\"12/20/2026\"},{\"notam_id\":\"6/5\",\"type\":\"HAZARDS\",\"state\":\"az\",\"description\":\"Fire\",\"creation_date\":\"12/21/2026\"}]";
    std::vector<std::string> st = {"AZ"};
    // the same list cut into pieces of 7, 40 and the rest, each with its length line, then the closing piece of length 0
    char h[16]; std::string cut;
    size_t at = 0; for (size_t n : {(size_t)7, (size_t)40, list.size() - 47}) { snprintf(h, sizeof h, "%zx", n); cut += std::string(h) + (at ? "\r\n" : ";x=1\r\n") + list.substr(at, n) + "\r\n"; at += n; }
    cut += "0\r\n\r\n";
    { StrSrc src{cut}; BodyReader<StrSrc> body(src, true); std::vector<TfrItem> tf; check("an answer sent in numbered pieces is read", parseTfrs(body, st, tf) && tf.size() == 2 && tf[1].id == "6/5"); }
    { StrSrc src{list}; BodyReader<StrSrc> body(src, false); std::vector<TfrItem> tf; check("an answer sent in one piece is read the same way", parseTfrs(body, st, tf) && tf.size() == 2); }
    { StrSrc src{cut.substr(0, 30)}; BodyReader<StrSrc> body(src, true); std::vector<TfrItem> tf; check("an answer that stops part way is refused", !parseTfrs(body, st, tf)); }
    { StrSrc src{"zz\r\n[]"}; BodyReader<StrSrc> body(src, true); std::vector<TfrItem> tf; check("pieces with a bad length line are refused", !parseTfrs(body, st, tf)); } }

  { std::vector<FuelPrice> fu; std::string day;
    check("the public prices file is read", parseFuelFile("{\"schema\":1,\"fuel\":[{\"id\":\"ktus\",\"name\":\"Tucson International\",\"fbo\":\"Executive Air\",\"full\":8.3},{\"id\":\"E77\",\"self\":6.85,\"posted\":\"2026-11-12\"}],\"fuelCheckedAt\":\"2026-12-22T12:08:00Z\"}", fu, day)
          && fu.size() == 2 && fu[0].id == "KTUS" && fabs(fu[0].full - 8.3) < 1e-6 && fabs(fu[1].self - 6.85) < 1e-6 && fu[1].posted == "2026-11-12" && day == "2026-12-22");
    check("a page that isn't the prices file is refused", !parseFuelFile("<html>Not found</html>", fu, day) && !parseFuelFile("{\"schema\":1,\"items\":[]}", fu, day)); }

  // Sun and moon (Tucson, December 23, 2026 local: sunrise 0721, sunset 1724 MST; the moon was full that evening)
  { SunMoon s = sunMoonFor(32.116, -110.941, 1798033800, -420);
    check("sunrise and sunset come out in local time", abs(s.rise - (7 * 60 + 21)) <= 2 && abs(s.set - (17 * 60 + 24)) <= 2);
    check("civil twilight is about half an hour outside them", s.dawn < s.rise && s.rise - s.dawn > 20 && s.rise - s.dawn < 35 && s.dusk > s.set && s.dusk - s.set > 20 && s.dusk - s.set < 35);
    check("the moon is full on the right day", s.moonName == "Full moon" && s.moonLit >= 98 && s.nextNew == "2027-01-07");
    SunMoon n = sunMoonFor(32.116, -110.941, 1798033800 + 15 * 86400L, -420);
    check("two weeks later it is new", n.moonName == "New moon" && n.moonLit <= 2 && n.nextFull == "2027-01-22");
    check("times print as four digits", hhmm(441) == "0721" && hhmm(1500) == "0100" && hhmm(-1) == "--" && hhmm(-30 + 1440) == "2330"); }
  // Forecast outlook
  check("flight categories follow the usual limits", fltCatOf(10, 99999) == 0 && fltCatOf(5, 99999) == 1 && fltCatOf(10, 3000) == 1 && fltCatOf(2.5, 99999) == 2 && fltCatOf(10, 900) == 2 && fltCatOf(0.5, 99999) == 3 && fltCatOf(10, 400) == 3 && fltCatOf(-1, 99999) == 0);
  { long s = 1798030800; char j[2400];
    snprintf(j, sizeof j, "[{\"icaoId\":\"KTUS\",\"rawTAF\":\"TAF KTUS 221120Z 2212/2312 29012G20KT P6SM BKN050\",\"fcsts\":["
      "{\"timeFrom\":%ld,\"timeTo\":%ld,\"fcstChange\":null,\"probability\":null,\"wspd\":12,\"wgst\":20,\"visib\":\"6+\",\"clouds\":[{\"cover\":\"SCT\",\"base\":4000},{\"cover\":\"BKN\",\"base\":5000}]},"
      "{\"timeFrom\":%ld,\"timeTo\":%ld,\"fcstChange\":\"TEMPO\",\"probability\":null,\"wspd\":null,\"visib\":2,\"clouds\":[{\"cover\":\"OVC\",\"base\":900}]},"
      "{\"timeFrom\":%ld,\"timeTo\":%ld,\"fcstChange\":\"FM\",\"wspd\":8,\"visib\":\"6+\",\"clouds\":[{\"cover\":\"BKN\",\"base\":2500}]},"
      "{\"timeFrom\":%ld,\"timeTo\":%ld,\"fcstChange\":\"BECMG\",\"wspd\":25,\"visib\":null,\"clouds\":[]},"
      "{\"timeFrom\":%ld,\"timeTo\":%ld,\"fcstChange\":\"FM\",\"wspd\":5,\"visib\":\"1/2\",\"vertVis\":2,\"clouds\":[]}]}]",
      s - 3600, s + 4 * 3600, s, s + 2 * 3600, s + 4 * 3600, s + 9 * 3600, s + 9 * 3600, s + 12 * 3600, s + 12 * 3600, s + 20 * 3600);
    auto o = fillOutlook({"TUS", "KRYN"}, j, s);
    check("each hour takes the forecast period it falls in", o.size() == 2 && o[0].have && o[0].cat[0] == 0 && o[0].cat[3] == 0 && o[0].cat[4] == 1 && o[0].cat[8] == 1 && o[0].cat[12] == 3 && o[0].cat[19] == 3);
    check("a TEMPO group shows as worse at times, only for its hours", o[0].tempo[0] == 2 && o[0].tempo[1] == 2 && o[0].tempo[2] == -1);
    check("a BECMG group that leaves the clouds out keeps the ones before", o[0].cat[9] == 1 && o[0].cat[11] == 1 && o[0].wind[10] == 25);
    check("hours past the end of the forecast are left empty", o[0].cat[20] == -1 && o[0].cat[23] == -1);
    check("the strongest wind or gust is kept for each hour", o[0].wind[0] == 20 && o[0].wind[5] == 8);
    check("an airport with no forecast is shown as having none", !o[1].have && o[1].id == "KRYN");
    check("an answer that isn't a forecast list gives empty rows", fillOutlook({"KTUS"}, "<html>", s).size() == 1 && !fillOutlook({"KTUS"}, "<html>", s)[0].have); }
  // Pilot currency
  { std::vector<DueItem> it; auto add = [&](const char* n, const char* dt, char g, const char* src, bool ex = false, const char* text = "") { DueItem i; i.name = n; i.group = g; i.dueDate = dt; i.src = src; i.expires = ex; i.text = text; it.push_back(i); };
    add("Flight review", "2027-08-31", 'p', "ff"); add("Medical", "2027-01-10", 'p', ""); add("Annual", "2027-03-31", 'a', ""); add("Night currency", "", 'p', "mfb", true, "Not current"); add("Passenger currency", "2026-12-01", 'p', "ff", true); add("IPC", "2026-12-22", 'p', "");
    long today = daysFromCivil(2026, 12, 22); auto r = pilotRows(it, today);
    check("the currency page lists pilot lines only, soonest first", r.size() == 5 && r[0].name == "Night currency" && r[1].name == "Passenger currency" && r[2].name == "IPC" && r[3].name == "Medical" && r[4].name == "Flight review");
    check("each line says how long is left", r[0].left == "Not current" && r[1].left == "Not current" && r[2].left == "Today" && r[3].left == "19 days" && r[4].left == "252 days");
    check("lines inside their warning time are flagged", r[0].alert && r[1].alert && r[2].alert && r[3].alert && !r[4].alert);
    check("each line says where its date came from", r[0].src == "MyFlightbook" && r[1].src == "ForeFlight file" && r[3].src == "typed"); }
  { Config c; c.pagesOff = (1 << PAGE_SUN) | (1 << PAGE_WX); c.pageOrder = "87654321"; c.logbook = 2; Config d; configFromJson(d, configToJson(c), BOARD_ESP32);
    check("the page choices survive saving and loading", d.pagesOff == c.pagesOff && d.pageOrder == "87654321" && d.logbook == 2); }

  // the board's own To Do list
  { Config c; c.todo.push_back({"Order brake pads", "2027-01-15", false}); c.todo.push_back({"Wash the airplane", "", false}); c.todo.push_back({"Old job", "2026-11-01", true}); c.todo.push_back({"Renew hangar lease", "2026-12-01", false});
    Config d; configFromJson(d, configToJson(c), BOARD_ESP32);
    check("the board's own To Do list survives saving and loading", d.todo.size() == 4 && d.todo[0].text == "Order brake pads" && d.todo[0].due == "2027-01-15" && d.todo[1].due.empty() && d.todo[2].done && !d.todo[3].done);
    std::vector<TodoItem> t; TodoItem g; g.title = "From the connected list"; g.due = "2027-01-01"; g.rank = 10; t.push_back(g);
    int n = addLocalTodo(d.todo, daysFromCivil(2026, 12, 22), t);
    check("open lines go on the page, ticked ones don't", n == 3 && t.size() == 4);
    check("dated lines sort in with the connected list and undated ones go last", t[0].title == "Renew hangar lease" && t[0].late && t[0].mine && t[1].title == "From the connected list" && !t[1].mine && t[2].title == "Order brake pads" && t[3].title == "Wash the airplane");
    check("a line with no date has no due wording", todoDueText(t[3]).empty() && todoDueText(t[0]) == "OVERDUE Dec 1, 2026" && todoDueText(t[2]) == "due Jan 15, 2027");
    Config e; configFromJson(e, "{\"todo\":[{\"text\":\"\"},{\"text\":\"Bad date\",\"due\":\"soon\"}]}", BOARD_ESP32);
    BoardData bd; fillItems(bd, d, daysFromCivil(2026, 12, 22));
    check("open To Do lines go on the main screen, soonest first", bd.todo.size() == 3 && bd.todo[0].label == "Renew hangar lease" && bd.todo[0].alert && bd.todo[0].value == "Dec 1" && bd.todo[1].value == "Jan 15" && bd.todo[2].label == "Wash the airplane" && bd.todo[2].value.empty());
    Config f; configFromJson(f, "{\"note\":\"Check left brake pad\\nat next flight\",\"todo\":[{\"text\":\"One\"}]}", BOARD_ESP32);
    check("a note saved before 1.24 becomes a To Do line", f.note.empty() && f.todo.size() == 2 && f.todo[1].text == "Check left brake pad at next flight");
    check("an empty line is dropped and a date that isn't one is cleared", e.todo.size() == 1 && e.todo[0].due.empty()); }

  printf(failed ? "\n%d check(s) FAILED\n" : "\nAll extra-page checks passed\n", failed);
  return failed ? 1 : 0;
}
