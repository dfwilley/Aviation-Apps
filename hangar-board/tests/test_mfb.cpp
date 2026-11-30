// Checks the MyFlightbook pieces: the sign-in maths and picking the Hobbs time out of a flight list.
// Runs on an ordinary computer:
//   g++ -std=c++17 -I <ArduinoJson>/src -I ../HangarBoard test_mfb.cpp -o test_mfb && ./test_mfb
// The flights below are made up.
#include "board_logic.h"
#include <cstdio>
using namespace hb;

static int failed = 0;
static void check(const char* what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) failed++; }
static std::string hex(const std::string& s) {
  uint8_t h[32]; sha256((const uint8_t*)s.data(), s.size(), h); char b[65]; for (int i = 0; i < 32; i++) snprintf(b + i * 2, 3, "%02x", h[i]); return b;
}
static bool near(double a, double b) { return a > b - 0.001 && a < b + 0.001; }

int main() {
  // SHA-256, published test values (FIPS 180-4) and the PKCE example from RFC 7636 appendix B
  check("SHA-256 of nothing", hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  check("SHA-256 of abc", hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  check("SHA-256 of a two-block message", hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  check("sign-in challenge matches RFC 7636", pkceChallenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
  check("web address encoding", urlEncode("https://a.b/c d?x=1&y") == "https%3A%2F%2Fa.b%2Fc%20d%3Fx%3D1%26y");
  check("tail numbers compare without case or dashes", normTail("n-721ne ") == "N721NE");

  // Newest flight first, as MyFlightbook sends them. Fields MyFlightbook leaves out when zero are left out here too.
  const char* flights = "["
    "{\"FlightID\":9,\"Date\":\"2026-11-20T00:00:00\",\"TailNumDisplay\":\"N12345\",\"HobbsStart\":900.0,\"HobbsEnd\":901.5,\"Comment\":\"rental\",\"CustomProperties\":[{\"PropTypeID\":1,\"DecValue\":3.5}]},"
    "{\"FlightID\":8,\"Date\":\"2026-11-18T00:00:00\",\"TailNumDisplay\":\"N721NE\",\"Route\":\"KTUS KRYN\"},"
    "{\"FlightID\":7,\"Date\":\"2026-11-15T00:00:00\",\"TailNumDisplay\":\"N721NE\",\"HobbsStart\":210.2,\"HobbsEnd\":211.6,\"FlightImages\":[{\"URLFullImage\":\"x\"}]},"
    "{\"FlightID\":6,\"Date\":\"2026-11-02T00:00:00\",\"TailNumDisplay\":\"N721NE\",\"HobbsStart\":208.9,\"HobbsEnd\":210.2}]";
  { HobbsPick p; bool ok = pickHobbs(flights, "N721NE", p);
    check("flight list is read", ok && p.flights == 4 && p.matched == 3);
    check("highest ending Hobbs for this aircraft, ignoring another aircraft's higher number", near(p.hobbs, 211.6));
    check("date comes from that flight", p.date == "2026-11-15"); }
  { HobbsPick p; pickHobbs(flights, "n721ne", p); check("tail number typed in lower case still matches", near(p.hobbs, 211.6)); }
  { HobbsPick p; bool ok = pickHobbs(flights, "N999ZZ", p); check("no flights for this aircraft gives no Hobbs", ok && p.matched == 0 && p.hobbs == 0); }
  { HobbsPick p; check("an empty list is fine", pickHobbs("[]", "N721NE", p) && p.flights == 0); }
  { HobbsPick p; check("an error page is not a flight list", !pickHobbs("Error: something", "N721NE", p) && !pickHobbs("{\"error\":\"x\"}", "N721NE", p)); }

  { Config c; c.tach = 210.2; c.tachDate = "2026-11-02"; HobbsPick p; pickHobbs(flights, "N721NE", p);
    check("a higher Hobbs from MyFlightbook is taken", applyHobbs(c, p, "2026-11-27") && near(c.tach, 211.6) && c.tachDate == "2026-11-15"); }
  { Config c; c.tach = 213.0; c.tachDate = "2026-11-26"; HobbsPick p; pickHobbs(flights, "N721NE", p);
    check("a higher hand-typed Hobbs is never pulled down", !applyHobbs(c, p, "2026-11-27") && near(c.tach, 213.0) && c.tachDate == "2026-11-26"); }
  { Config c; c.tach = 211.6; c.tachDate = "2026-11-16"; HobbsPick p; pickHobbs(flights, "N721NE", p);
    check("the same Hobbs changes nothing", !applyHobbs(c, p, "2026-11-27") && c.tachDate == "2026-11-16"); }
  { Config c; HobbsPick p; p.hobbs = 50.0; check("a flight without a readable date is dated today", applyHobbs(c, p, "2026-11-27") && c.tachDate == "2026-11-27"); }

  // Pilot lines from MyFlightbook's currency list (made up). Groups: 1 flight experience, 2 flight review, 6 medical.
  check("date inside text, US order", dateFromText("Current Until: 11/30/2027") == "2027-11-30" && dateFromText("Expired: 6/5/2025") == "2025-06-05");
  check("ISO date inside text", dateFromText("until 2027-01-09") == "2027-01-09");
  check("text without a date", dateFromText("Cannot determine without birth date").empty() && dateFromText("90 days / 3 landings").empty());
  const char* cur = "["
    "{\"Attribute\":\"ASEL\",\"Value\":\"Current Until: 1/15/2027\",\"Status\":2,\"CurrencyGroup\":1,\"Query\":{\"UserName\":\"x\"}},"
    "{\"Attribute\":\"ASEL - Night\",\"Value\":\"Expired: 12/30/2024\",\"Status\":0,\"CurrencyGroup\":1},"
    "{\"Attribute\":\"ASEL - Tailwheel\",\"Value\":\"Current Until: 1/10/2027\",\"CurrencyGroup\":1},"
    "{\"Attribute\":\"ASEL - Night Vision\",\"Value\":\"Current Until: 1/10/2027\",\"CurrencyGroup\":1},"
    "{\"Attribute\":\"Flight Review\",\"Value\":\"Current Until: 8/31/2028\",\"Status\":2,\"CurrencyGroup\":2},"
    "{\"Attribute\":\"N12345 - Annual\",\"Value\":\"Current Until: 3/31/2027\",\"Status\":2,\"CurrencyGroup\":3},"
    "{\"Attribute\":\"Medical\",\"Value\":\"Current Until: 2/29/2028\",\"CurrencyGroup\":6},"
    "{\"Attribute\":\"Medical Due (BasicMed)\",\"Value\":\"Current Until: 7/31/2027\",\"Status\":1,\"CurrencyGroup\":\"Medical\"},"
    "{\"Attribute\":\"Medical\",\"Value\":\"Cannot determine without birth date\",\"CurrencyGroup\":6},"
    "{\"Attribute\":\"No group\",\"Value\":\"Current Until: 1/1/2030\"}]";
  { std::vector<DueItem> v; bool ok = pickPilotDates(cur, v);
    check("four pilot lines: medical, flight review, passengers, night", ok && v.size() == 4);
    check("the medical date that comes first is the one shown", v.size() == 4 && v[0].name == "Medical" && v[0].dueDate == "2027-07-31" && v[0].group == 'p' && v[0].kind == 'd');
    check("flight review date", v.size() == 4 && v[1].name == "Flight review" && v[1].dueDate == "2028-08-31");
    check("passenger currency comes from the plain class line", v.size() == 4 && v[2].name == "Passengers" && v[2].dueDate == "2027-01-15");
    check("night currency is read; tailwheel and night vision are left out", v.size() == 4 && v[3].name == "Night" && v[3].dueDate == "2024-12-30");
    Config c; c.items = v; BoardData b; fillItems(b, c, daysFromCivil(2026, 11, 28));
    check("they show under Pilot, most urgent first", b.pilot.size() == 4 && b.aircraft.empty() && b.pilot[0].label == "Night" && b.pilot[0].alert && b.pilot[0].value == "Not current");
    check("a date well ahead is shown plainly", b.pilot[3].label == "Flight review" && !b.pilot[3].alert && b.pilot[3].value == "Aug 31, 2028"); }
  { std::vector<DueItem> v; bool ok = pickPilotDates("[{\"Attribute\":\"Flight Review\",\"Value\":\"Current Until: 4/30/2028\",\"CurrencyGroup\":2},"
      "{\"Attribute\":\"ASEL\",\"Value\":\"Never current!\",\"CurrencyGroup\":1},{\"Attribute\":\"AMEL\",\"Value\":\"Current Until: 2/1/2027\",\"CurrencyGroup\":1}]", v);
    check("two classes are both listed by name; a missing night line reads Not current", ok && v.size() == 4 && v[1].name == "Passengers ASEL" && v[1].text == "Not current" && v[2].name == "Passengers AMEL" && v[3].name == "Night" && v[3].text == "Not current");
    Config c; c.items = v; BoardData b; fillItems(b, c, daysFromCivil(2026, 11, 28));
    check("Not current is flagged and listed first", b.pilot.size() == 4 && b.pilot[0].alert && b.pilot[0].value == "Not current"); }
  { std::vector<DueItem> v; check("an error page is not a currency list", !pickPilotDates("Error: no", v)); }

  // The daily maintenance list file (made up) and the private Dropbox link it is fetched through.
  check("a pasted Dropbox link is turned into its download form", dropboxDirect(" https://www.dropbox.com/scl/fi/abc/Hangar%20Board%20Data.json?rlkey=k&st=s&dl=0 ") == "https://www.dropbox.com/scl/fi/abc/Hangar%20Board%20Data.json?rlkey=k&st=s&dl=1");
  check("a link without the dl part gets one", dropboxDirect("https://www.dropbox.com/scl/fi/abc/x.json?rlkey=k") == "https://www.dropbox.com/scl/fi/abc/x.json?rlkey=k&dl=1");
  check("only https links are accepted", dropboxDirect("http://example.com/x.json").empty() && dropboxDirect("").empty());
  check("a GitHub link is left as pasted", dropboxDirect("https://api.github.com/repos/someone/data/contents/board.json") == "https://api.github.com/repos/someone/data/contents/board.json");
  check("the access key goes to GitHub's address only", feedTakesKey("https://api.github.com/repos/someone/data/contents/board.json")
    && !feedTakesKey("https://api.github.com.example.com/repos/x") && !feedTakesKey("https://www.dropbox.com/scl/fi/abc/x.json") && !feedTakesKey("https://example.com/https://api.github.com/repos/"));
  check("a refused key gets a plain message", feedError(401, true).find("access key") != std::string::npos && feedError(404, true).find("no file") != std::string::npos
    && feedError(404, false).find("(404)") != std::string::npos);
  const char* feedJson = "{\"schema\":1,\"generatedAt\":\"2026-11-29T13:05:00Z\",\"hobbs\":{\"value\":13.3,\"date\":\"2024-10-01\"},\"items\":["
    "{\"name\":\"Oil Change\",\"kind\":\"h\",\"dueHours\":50.0,\"warnHours\":5},"
    "{\"name\":\"ELT\",\"kind\":\"d\",\"dueDate\":\"2027-11-30\",\"warnDays\":60},"
    "{\"name\":\"Annual Condition Inspection\",\"kind\":\"d\",\"dueDate\":\"2025-06-30\",\"warnDays\":60},"
    "{\"name\":\"SB 18-03-01\",\"kind\":\"b\",\"dueHours\":113.3,\"warnHours\":10,\"dueDate\":\"2027-03-31\",\"warnDays\":60},"
    "{\"name\":\"Nothing due\"},{\"dueDate\":\"2027-01-01\"}]}";
  { Feed f; bool ok = parseFeed(feedJson, f);
    check("the daily file is read; lines with no name or nothing due are dropped", ok && f.items.size() == 4 && f.date == "2026-11-29" && near(f.hobbs, 13.3) && f.hobbsDate == "2024-10-01");
    check("hours, date and both kinds are told apart", f.items.size() == 4 && f.items[0].kind == 'h' && f.items[1].kind == 'd' && f.items[3].kind == 'b' && f.items[1].warnDays == 60 && f.items[0].src == "db");
    Config c; c.feedUrl = "https://x"; c.tach = 13.3; c.tachDate = "2024-10-01";
    DueItem old; old.name = "ELT"; old.dueDate = "2025-06-30"; old.src = "db"; c.items.push_back(old);
    DueItem gone; gone.name = "Pitot Static Certification"; gone.dueDate = "2026-09-30"; gone.src = "db"; c.items.push_back(gone);
    DueItem mine; mine.name = "Hangar rent"; mine.dueDate = "2027-01-01"; c.items.push_back(mine);
    check("the file's list replaces the old database items", applyFeed(c, f) && c.items.size() == 5 && c.feedDate == "2026-11-29");
    bool eltNew = false, pitot = false, kept = false;
    for (auto& it : c.items) { if (it.name == "ELT") eltNew = it.dueDate == "2027-11-30"; if (it.name == "Pitot Static Certification") pitot = true; if (it.name == "Hangar rent") kept = it.src.empty(); }
    check("a completed job gets its new date, a job no longer in the file goes, the owner's own item stays", eltNew && !pitot && kept);
    check("reading the same file again changes nothing", !applyFeed(c, f));
    BoardData b; fillItems(b, c, daysFromCivil(2026, 11, 29));
    check("overdue first, then what comes up soonest", b.aircraft.size() == 5 && b.aircraft[0].label == "Annual Condition Inspection" && b.aircraft[0].alert && b.aircraft[0].value == "OVERDUE Jun 30, 2025" && b.aircraft[1].label == "Hangar rent" && b.aircraft[2].label == "SB 18-03-01");
    check("no warning while the file is fresh", b.listNote.empty());
    fillItems(b, c, daysFromCivil(2026, 12, 8));
    check("a file more than a week old is flagged", b.listNote == "List is from Nov 29, 2026");
    Config hi; hi.tach = 20.0; hi.tachDate = "2026-11-20"; applyFeed(hi, f);
    check("the file never lowers the Hobbs time", near(hi.tach, 20.0) && hi.tachDate == "2026-11-20");
    Config lo; lo.tach = 10.0; applyFeed(lo, f);
    check("a higher Hobbs in the file is taken", near(lo.tach, 13.3) && lo.tachDate == "2024-10-01"); }
  { Feed f; check("a web page or another file is not a maintenance list", !parseFeed("<html>Sign in</html>", f) && !parseFeed("{\"schema\":2,\"items\":[]}", f) && !parseFeed("{\"schema\":1}", f)); }
  { Config c; c.feedUrl = "https://www.dropbox.com/x?dl=0"; c.feedDate = "2026-11-29"; Config c2; configFromJson(c2, configToJson(c));
    check("the link is kept in the settings", c2.feedUrl == c.feedUrl && c2.feedDate == "2026-11-29"); }

  { std::vector<DueItem> all(3); all[0].name = "Medical"; all[1].name = "Passengers ASK 21 (Glider)"; all[2].name = "Night";
    auto v = visiblePilot(all, {"Passengers ASK 21 (Glider)", "Not on the list"});
    check("a hidden Pilot line is left off and the rest keep their order", v.size() == 2 && v[0].name == "Medical" && v[1].name == "Night");
    check("nothing hidden shows every line", visiblePilot(all, {}).size() == 3); }

  printf(failed ? "\n%d check(s) FAILED\n" : "\nAll MyFlightbook checks passed\n", failed);
  return failed ? 1 : 0;
}
