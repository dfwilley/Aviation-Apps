// Hangar Board — drawing the extra pages (800 x 480). Same Adafruit GFX calls as the main screen,
// so these also render in a desktop preview.
#pragma once
#include "board_draw.h"
#include "pages_logic.h"

namespace hb {

inline std::string money(double v) { if (v <= 0) return "--"; char b[16]; snprintf(b, sizeof b, "$%.2f", v); return b; }

inline void drawPageFrame(Painter& p, const PageData& d, const std::string& title) {
  Adafruit_GFX& g = p.g; const int W = 800, H = 480, L = 14;
  g.fillScreen(C_WHITE);
  g.fillRect(0, 0, W, 42, C_BLACK);
  p.text(&FreeSansBold12pt7b, L, 29, d.tail + "  " + title, C_WHITE);
  p.textRight(&FreeSans9pt7b, W - L, 27, d.updated, C_WHITE);
  g.drawFastHLine(0, H - 24, W, C_BLACK);
  p.text(&FreeSans9pt7b, L, H - 7, d.footer, C_BLACK);
}
// A message in place of the page's content (nothing set up, or the source couldn't be reached).
inline int drawPageNote(Painter& p, int y, const std::string& head, const std::string& body) {
  int x = p.alertMark(14, y - 4, 16);
  p.text(&FreeSansBold12pt7b, x, y, head, p.alertColor()); y += 30;
  for (auto& ln : p.wrap(&FreeSans12pt7b, body, 770)) { p.text(&FreeSans12pt7b, 14, y, ln, C_BLACK); y += 26; }
  return y;
}

inline void drawWxPage(Painter& p, const PageData& d) {
  Adafruit_GFX& g = p.g; const int L = 14, R = 786, top = 50, bottom = 452;
  bool any = false; for (auto& w : d.wx) any |= w.have;
  if (!any && !d.error.empty()) { drawPageNote(p, 90, "Weather couldn't be read", "aviationweather.gov didn't answer (" + d.error + "). The board will try again the next time this page comes up."); return; }
  int n = std::max<int>(1, d.wx.size()), h = (bottom - top) / n;
  for (int i = 0; i < (int)d.wx.size(); i++) {
    const WxStation& w = d.wx[i]; int y0 = top + i * h, y = y0 + 30;
    if (i) g.drawFastHLine(L, y0, R - L, C_BLACK);
    int x = p.text(&FreeSansBold18pt7b, L, y, w.id, C_BLACK) + 16;
    if (!w.have) { p.text(&FreeSans12pt7b, x, y - 4, "No current weather report for this airport", C_BLACK); continue; }
    if (w.catAlert) x = p.alertMark(x, y - 4, 16);
    x = p.text(&FreeSansBold12pt7b, x, y - 4, w.cat.empty() ? "--" : w.cat, w.catAlert ? p.alertColor() : C_BLACK) + 18;
    if (w.windAlert) x = p.alertMark(x, y - 6);
    x = p.text(&FreeSansBold12pt7b, x, y - 4, w.wind, w.windAlert ? p.alertColor() : C_BLACK) + 18;
    std::string vs = w.vis + "   " + w.sky; bool va = w.visAlert || w.skyAlert;
    if (va) x = p.alertMark(x, y - 6);
    p.text(&FreeSans12pt7b, x, y - 4, vs, va ? p.alertColor() : C_BLACK);
    y += 24; x = L;
    x = p.text(&FreeSans9pt7b, x, y, w.temp + "    " + w.altim + "    DA ", C_BLACK);
    if (w.daAlert) x = p.alertMark(x, y - 2);
    x = p.text(&FreeSansBold9pt7b, x, y, w.da.empty() ? "--" : w.da, w.daAlert ? p.alertColor() : C_BLACK) + 16;
    if (!w.age.empty()) p.text(&FreeSans9pt7b, x, y, w.age, w.ageAlert ? p.alertColor() : C_BLACK);
    if (h >= 92 && !w.taf.empty()) {
      y += 21; x = L; if (w.tafBad) x = p.alertMark(x, y - 2);
      auto t = p.wrap(&FreeSansBold9pt7b, w.taf, R - x); if (!t.empty()) p.text(&FreeSansBold9pt7b, x, y, t[0], w.tafBad ? p.alertColor() : C_BLACK);
    }
    int rawLines = (y0 + h - 8 - y) / 17;
    auto lines = p.wrap(&FreeMono9pt7b, w.raw, R - L);
    for (int k = 0; k < rawLines && k < (int)lines.size(); k++) { y += 17; p.text(&FreeMono9pt7b, L, y, lines[k], C_BLACK); }
  }
}

inline void drawNotamPage(Painter& p, const PageData& d) {
  const int colW = 376, xs[2] = {14, 410}, top = 66, bottom = 428;
  if (d.notams.empty()) {
    if (!d.notamFailed.empty() && d.notamFailed.size() == d.ids.size())
      drawPageNote(p, 90, "NOTAMs couldn't be read", "The FAA NOTAM Search didn't answer as expected" + (d.error.empty() ? std::string(".") : " (" + d.error + ").") +
                   " Check NOTAMs at notams.aim.faa.gov or 1800wxbrief.com before flight.");
    else drawPageNote(p, 90, "No current NOTAMs found", "None were listed for " + joinIds(d.ids, ", ") + ". Always confirm in an official briefing.");
    return;
  }
  int col = 0, y = top, shown = 0; std::string lastWhere;
  for (auto& n : d.notams) {
    auto lines = p.wrap(n.alert ? &FreeSansBold9pt7b : &FreeSans9pt7b, n.text, colW - 60);
    int need = 19 * (int)lines.size() + 5 + (n.where != lastWhere ? 26 : 0);
    if (y + need - 19 > bottom) { if (col == 1) break; col = 1; y = top; lastWhere.clear(); need = 19 * (int)lines.size() + 31; if (y + need - 19 > bottom) break; }
    int x = xs[col];
    if (n.where != lastWhere) { p.text(&FreeSansBold12pt7b, x, y, n.where, C_BLACK); y += 26; lastWhere = n.where; }
    uint16_t c = n.alert ? p.alertColor() : C_BLACK;
    int tx = x + 60;
    if (n.alert && !p.red) p.alertMark(x + 46, y - 2, 11);
    p.text(&FreeSans9pt7b, x, y, n.number.size() > 7 ? n.number.substr(n.number.size() - 7) : n.number, C_BLACK);
    for (auto& ln : lines) { p.text(n.alert ? &FreeSansBold9pt7b : &FreeSans9pt7b, tx, y, ln, c); y += 19; }
    y += 5; shown++;
  }
  p.g.drawFastVLine(400, 52, 400, C_BLACK);
  if (shown < (int)d.notams.size()) {
    char b[96]; snprintf(b, sizeof b, "+ %d more not shown (lowest priority: obstacles, cranes, other)", (int)d.notams.size() - shown);
    p.g.fillRect(401, 434, 399, 20, C_WHITE);
    p.text(&FreeSans9pt7b, 410, 450, b, C_BLACK);
  }
}

inline void drawTfrPage(Painter& p, const PageData& d) {
  const int L = 14, R = 786; int y = 70;
  std::string where = d.tfrStates.empty() ? std::string("the area") : joinIds(d.tfrStates, ", ");
  if (!d.error.empty()) { drawPageNote(p, 90, "TFRs couldn't be read", "tfr.faa.gov didn't answer (" + d.error + "). Check tfr.faa.gov or 1800wxbrief.com before flight."); return; }
  p.text(&FreeSans9pt7b, L, y, "Every TFR in " + where + " (states of " + joinIds(d.ids, ", ") + "). Shapes and distances: tfr.faa.gov.", C_BLACK); y += 34;
  if (d.tfrs.empty()) { p.text(&FreeSansBold18pt7b, L, y + 20, "No TFRs listed in " + where, C_BLACK); return; }
  int shown = 0; const int DX = 300;
  for (auto& t : d.tfrs) {
    auto lines = p.wrap(&FreeSans12pt7b, t.desc, R - L - DX);
    int need = std::max(46, 24 * (int)lines.size());
    if (y + need - 20 > 446) break;
    int x = p.alertMark(L, y - 4, 14);
    p.text(&FreeSansBold12pt7b, x, y, tfrTypeText(t.type), p.alertColor());
    p.text(&FreeSans9pt7b, L, y + 22, "NOTAM " + t.id + (t.created.empty() ? "" : "   issued " + t.created), C_BLACK);
    int yy = y; for (auto& ln : lines) { p.text(&FreeSans12pt7b, L + DX, yy, ln, C_BLACK); yy += 24; }
    y += need; p.g.drawFastHLine(L, y - 10, R - L, C_BLACK); y += 22; shown++;
  }
  if (shown < (int)d.tfrs.size()) { char b[48]; snprintf(b, sizeof b, "+ %d more - see tfr.faa.gov", (int)d.tfrs.size() - shown); p.text(&FreeSansBold9pt7b, L, 450, b, p.alertColor()); }
}

inline void drawFuelPage(Painter& p, const PageData& d) {
  const int L = 14; int y = 70;
  if (d.fuel.empty()) {
    drawPageNote(p, 90, "No fuel prices yet", "Prices come with the daily maintenance file. Once the daily task starts adding them (from AirNav), they show here.");
    return;
  }
  std::vector<FuelPrice> mine, others;
  for (auto& f : d.fuel) { bool m = false; for (auto& id : d.ids) if (f.id == id || (f.id.size() == 4 && f.id[0] == 'K' && f.id.substr(1) == id) || (id.size() == 4 && id[0] == 'K' && id.substr(1) == f.id)) m = true; (m ? mine : others).push_back(f); }
  auto best = [](const FuelPrice& f) { double a = f.self > 0 ? f.self : 99, b = f.full > 0 ? f.full : 99; return std::min(a, b); };
  std::stable_sort(others.begin(), others.end(), [&](const FuelPrice& a, const FuelPrice& b) { return best(a) < best(b); });
  double low = 99; for (auto& f : d.fuel) low = std::min(low, best(f));
  const int cId = L, cName = 100, cSelf = 470, cFull = 590, cPost = 786;
  p.text(&FreeSansBold9pt7b, cId, y, "Airport", C_BLACK); p.text(&FreeSansBold9pt7b, cName, y, "Where", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cSelf + 70, y, "Self-serve", C_BLACK); p.textRight(&FreeSansBold9pt7b, cFull + 80, y, "Full service", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cPost, y, "Posted", C_BLACK);
  y += 8; p.g.drawFastHLine(L, y, 786 - L, C_BLACK); y += 26;
  auto row = [&](const FuelPrice& f) {
    bool isLow = best(f) <= low + 0.001;
    p.text(&FreeSansBold12pt7b, cId, y, f.id, C_BLACK);
    std::string nm = f.name; if (!f.fbo.empty()) nm += (nm.empty() ? "" : " - ") + f.fbo;
    while (nm.size() > 4 && p.width(&FreeSans9pt7b, nm) > cSelf - cName - 20) nm = nm.substr(0, nm.size() - 4) + "...";
    p.text(&FreeSans9pt7b, cName, y - 2, nm, C_BLACK);
    p.textRight(isLow && f.self > 0 && f.self <= low + 0.001 ? &FreeSansBold12pt7b : &FreeSans12pt7b, cSelf + 70, y, money(f.self), C_BLACK);
    p.textRight(isLow && f.full > 0 && f.full <= low + 0.001 ? &FreeSansBold12pt7b : &FreeSans12pt7b, cFull + 80, y, money(f.full), C_BLACK);
    int py, pm, pd; bool old = !parseDate(f.posted, py, pm, pd) || d.todayDays - daysFromCivil(py, pm, pd) > 30;
    std::string ps = f.posted.empty() ? "not shown" : fmtDate(f.posted); if (ps.size() > 6 && ps.find(',') != std::string::npos) ps = ps.substr(0, ps.find(','));
    p.textRight(&FreeSans9pt7b, cPost, y - 2, ps + (old ? " (old)" : ""), old ? p.alertColor() : C_BLACK);
    y += 30;
  };
  for (auto& f : mine) { if (y > 400) break; row(f); }
  if (!others.empty() && y < 380) {
    y += 4; p.text(&FreeSansBold9pt7b, L, y, mine.empty() ? "Your airports aren't in the daily price list. Cheapest nearby:" : "Others in the daily list, cheapest first", C_BLACK); y += 28;
    for (auto& f : others) { if (y > 420) break; row(f); }
  }
  std::string note = "Bold = lowest price shown. 100LL, from AirNav" + (d.fuelDate.empty() ? std::string("") : ", checked " + fmtDate(d.fuelDate)) + ". Call the FBO to confirm.";
  p.text(&FreeSans9pt7b, L, 448, note, C_BLACK);
}

inline void drawFlightsPage(Painter& p, const PageData& d) {
  const int L = 14; int y = 70;
  if (!d.mfbConnected) { drawPageNote(p, 90, "MyFlightbook isn't connected", "Connect it on the settings page (http://hangarboard.local) to see recent flights here."); return; }
  if (d.flights.empty()) { drawPageNote(p, 90, "No recent flights yet", "The board reads MyFlightbook every six hours. Flights show here after the next check."); return; }
  const int cDate = L, cTail = 140, cRoute = 245, cTime = 560, cLdg = 640, cNote = 660;
  p.text(&FreeSansBold9pt7b, cDate, y, "Date", C_BLACK); p.text(&FreeSansBold9pt7b, cTail, y, "Aircraft", C_BLACK);
  p.text(&FreeSansBold9pt7b, cRoute, y, "Route", C_BLACK); p.textRight(&FreeSansBold9pt7b, cTime, y, "Time", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cLdg, y, "Ldg", C_BLACK); p.text(&FreeSansBold9pt7b, cNote, y, "Night / appr", C_BLACK);
  y += 8; p.g.drawFastHLine(L, y, 786 - L, C_BLACK); y += 26;
  double sum = 0;
  for (auto& f : d.flights) {
    if (y > 430) break;
    sum += f.total; char b[32];
    p.text(&FreeSans12pt7b, cDate, y, f.date.empty() ? "--" : fmtDate(f.date).substr(0, fmtDate(f.date).find(',')), C_BLACK);
    p.text(&FreeSans12pt7b, cTail, y, f.tail, C_BLACK);
    std::string rt = f.route.empty() ? "--" : f.route; while (rt.size() > 4 && p.width(&FreeSans12pt7b, rt) > cTime - cRoute - 70) rt = rt.substr(0, rt.size() - 4) + "...";
    p.text(&FreeSans12pt7b, cRoute, y, rt, C_BLACK);
    snprintf(b, sizeof b, "%.1f", f.total); p.textRight(&FreeSansBold12pt7b, cTime, y, b, C_BLACK);
    snprintf(b, sizeof b, "%d", f.landings); p.textRight(&FreeSans12pt7b, cLdg, y, b, C_BLACK);
    std::string ex; if (f.night > 0) { snprintf(b, sizeof b, "%.1f night", f.night); ex = b; }
    if (f.approaches > 0) { snprintf(b, sizeof b, "%s%d appr", ex.empty() ? "" : ", ", f.approaches); ex += b; }
    p.text(&FreeSans9pt7b, cNote, y - 2, ex, C_BLACK);
    y += 21;
    if (!f.comment.empty()) { auto c = p.wrap(&FreeSans9pt7b, f.comment, 786 - cRoute); p.text(&FreeSans9pt7b, cRoute, y - 2, c[0] + (c.size() > 1 ? "..." : ""), C_BLACK); y += 18; }
    y += 10;
  }
  char t[64]; snprintf(t, sizeof t, "%.1f hours in the flights shown", sum);
  p.text(&FreeSans9pt7b, L, 448, std::string(t) + ". From MyFlightbook (read-only).", C_BLACK);
}

inline void drawPage(Adafruit_GFX& gfx, const PageData& d, bool hasRed) {
  Painter p(gfx, hasRed);
  std::string title = pageName(d.page);
  if (d.page == PAGE_WX || d.page == PAGE_NOTAM) title += "  " + joinIds(d.ids, " ");
  drawPageFrame(p, d, title);
  switch (d.page) {
    case PAGE_WX: drawWxPage(p, d); break;
    case PAGE_NOTAM: drawNotamPage(p, d); break;
    case PAGE_TFR: drawTfrPage(p, d); break;
    case PAGE_FUEL: drawFuelPage(p, d); break;
    default: drawFlightsPage(p, d); break;
  }
}

} // namespace hb
