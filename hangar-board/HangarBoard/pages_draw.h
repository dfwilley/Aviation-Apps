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

// SIGMETs and AIRMETs near the listed airports, one to a row, sitting at the bottom of the TFR page.
// Gives back the y where the block starts, so the TFR list above knows how much room it has.
inline int drawHazards(Painter& p, const PageData& d, bool draw) {
  const int L = 14, R = 786, last = 426, maxRows = 6;
  if (!d.hazError.empty() || d.hazards.empty()) {
    if (draw) {
      p.g.drawFastHLine(L, last - 22, R - L, C_BLACK);
      if (!d.hazError.empty()) p.text(&FreeSansBold9pt7b, L, last, "SIGMETs and AIRMETs couldn't be read (" + d.hazError + "). Check aviationweather.gov.", p.alertColor());
      else p.text(&FreeSansBold9pt7b, L, last, "No SIGMETs or AIRMETs within 150 nm of these airports.", C_BLACK);
    }
    return last - 22;
  }
  int rows = std::min<int>(maxRows, d.hazards.size()), h = last - 28 - 20 * (rows - 1);
  if (!draw) return h - 20;
  char t[80]; int more = (int)d.hazards.size() - rows;
  if (more > 0) snprintf(t, sizeof t, "SIGMETs and AIRMETs near these airports (+ %d more)", more);
  else snprintf(t, sizeof t, "SIGMETs and AIRMETs near these airports");
  p.text(&FreeSansBold12pt7b, L, h, t, C_BLACK); p.g.drawFastHLine(L, h + 8, R - L, C_BLACK);
  for (int i = 0; i < rows; i++) {
    const HazardItem& z = d.hazards[i]; int y = h + 28 + 20 * i, x = L;
    if (z.sigmet) x = p.alertMark(x, y - 2);
    x = p.text(&FreeSansBold9pt7b, x, y, (z.sigmet ? "SIGMET  " : "AIRMET  ") + z.what, z.sigmet ? p.alertColor() : C_BLACK) + 14;
    std::string right = z.where + (z.when.empty() ? "" : "   " + z.when);
    int room = R - p.width(&FreeSans9pt7b, right) - 14 - x;      // the middle text gives way to the place and time
    if (!z.levels.empty() && room > 40) { auto ln = p.wrap(&FreeSans9pt7b, z.levels, room); if (!ln.empty()) p.text(&FreeSans9pt7b, x, y, ln[0], C_BLACK); }
    p.textRight(&FreeSans9pt7b, R, y, right, C_BLACK);
  }
  return h - 20;
}

// TFRs for the states the typed airports are in, one to a row, with the weather hazards under them (NOTAMs were taken off in 1.11).
inline void drawTfrPage(Painter& p, const PageData& d) {
  const int L = 14, R = 786; int y = 72;
  int top = drawHazards(p, d, false), moreY = top - 10, bottom = moreY - 8;
  std::string where = d.tfrStates.empty() ? std::string("the area") : joinIds(d.tfrStates, ", ");
  p.text(&FreeSans9pt7b, L, 448, "NOTAMs are not shown here. Get NOTAMs, TFRs and weather from an official briefing.", C_BLACK);
  drawHazards(p, d, true);
  if (!d.tfrError.empty()) { drawPageNote(p, 90, "TFRs couldn't be read", "tfr.faa.gov didn't answer as expected (" + d.tfrError + "). Check tfr.faa.gov before flight."); return; }
  if (d.tfrs.empty()) { p.text(&FreeSansBold18pt7b, L, 100, "No TFRs listed in " + where, C_BLACK); return; }
  char h[64]; snprintf(h, sizeof h, "%d TFR%s in %s", (int)d.tfrs.size(), d.tfrs.size() == 1 ? "" : "s", where.c_str());
  p.text(&FreeSansBold12pt7b, L, y, h, C_BLACK); y += 10; p.g.drawFastHLine(L, y, R - L, C_BLACK); y += 26;
  int shown = 0;
  for (auto& t : d.tfrs) {
    auto lines = p.wrap(&FreeSans9pt7b, t.desc, R - L - 24);
    if (lines.size() > 2) { lines.resize(2); lines[1] += "..."; }
    int need = 21 + 19 * (int)lines.size() + 8;
    if (y + need - 19 > bottom) break;
    int x = p.alertMark(L, y - 2);
    x = p.text(&FreeSansBold9pt7b, x, y, t.state + "  " + tfrTypeText(t.type), p.alertColor()) + 14;
    if (!t.id.empty()) x = p.text(&FreeSans9pt7b, x, y, t.id, C_BLACK) + 14;
    if (!t.created.empty()) p.textRight(&FreeSans9pt7b, R, y, "issued " + t.created, C_BLACK);
    y += 21;
    for (auto& ln : lines) { p.text(&FreeSans9pt7b, L + 24, y, ln, C_BLACK); y += 19; }
    y += 8; shown++;
  }
  if (shown < (int)d.tfrs.size()) { char b[64]; snprintf(b, sizeof b, "+ %d more - see tfr.faa.gov", (int)d.tfrs.size() - shown); p.text(&FreeSansBold9pt7b, L, moreY, b, p.alertColor()); }
}

// The N721NE To Do List's open items that are due soon (see parseTodo), in two columns, nearest first, overdue in the alert color.
inline void drawTodoPage(Painter& p, const PageData& d) {
  const int colW = 376, xs[2] = {14, 410}, top = 96, bottom = 428;
  if (!d.todoSetUp && d.todoMine == 0) { drawPageNote(p, 90, "The To Do list is empty", "Type your list on the settings page (http://hangarboard.local), under To Do list. The page can also read an N721NE To Do List with the same GitHub link and key as the automatic maintenance list."); return; }
  if (!d.error.empty() && d.todo.empty()) { drawPageNote(p, 90, "To Do list couldn't be read", "GitHub didn't give the list (" + d.error + "). The board will try again the next time this page comes up."); return; }
  char rest[96];
  if (!d.todoSetUp) snprintf(rest, sizeof rest, "Typed on the settings page");
  else if (!d.error.empty()) snprintf(rest, sizeof rest, "Connected list not read (%s)", d.error.substr(0, 40).c_str());
  else snprintf(rest, sizeof rest, "%d open item%s in all on the To Do List page", d.todoOpen, d.todoOpen == 1 ? "" : "s");
  if (d.todo.empty()) {
    p.text(&FreeSansBold18pt7b, 14, 110, "Nothing on the To Do list is due soon", C_BLACK);
    p.text(&FreeSans12pt7b, 14, 150, "Due soon means within 3 months or 10 flight hours, or overdue.", C_BLACK);
    if (d.todoOpen > 0) p.text(&FreeSans12pt7b, 14, 184, rest, C_BLACK);
    return;
  }
  char h[96]; int total = d.todoSoon + d.todoMine;
  if (!d.todoSetUp) snprintf(h, sizeof h, "%d to do", d.todoMine);
  else if (d.todoMine) snprintf(h, sizeof h, "%d due soon from your To Do List, %d typed on the board", d.todoSoon, d.todoMine);
  else snprintf(h, sizeof h, "%d due soon (within 3 months or 10 flight hours)", d.todoSoon);
  p.text(&FreeSansBold12pt7b, 14, 68, h, C_BLACK);
  p.g.drawFastHLine(14, 78, 772, C_BLACK);
  int col = 0, y = top, shown = 0;
  for (auto& t : d.todo) {
    const GFXfont* f = t.late ? &FreeSansBold9pt7b : &FreeSans9pt7b;
    auto lines = p.wrap(f, t.title, colW - 24);
    if (lines.size() > 2) { lines.resize(2); lines[1] += "..."; }
    auto dueLines = p.wrap(&FreeSansBold9pt7b, todoDueText(t), colW - 24);
    if (dueLines.size() > 2) dueLines.resize(2);
    int need = 19 * (int)(lines.size() + dueLines.size()) + 7;
    if (y + need - 19 > bottom) { if (col == 1) break; col = 1; y = top; if (y + need - 19 > bottom) break; }
    int x = xs[col]; uint16_t c = t.late ? p.alertColor() : C_BLACK;
    p.g.drawRect(x, y - 12, 12, 12, C_BLACK);                    // an empty tick box
    for (auto& ln : lines) { p.text(f, x + 22, y, ln, c); y += 19; }
    for (auto& ln : dueLines) { p.text(&FreeSansBold9pt7b, x + 22, y, ln, c); y += 19; }
    y += 7; shown++;
  }
  p.g.drawFastVLine(400, 84, 452 - 84, C_BLACK);
  char b[96];
  if (shown < total) snprintf(b, sizeof b, d.todoSetUp ? "+ %d more on the To Do List page" : "+ %d more on the settings page", total - shown);
  else snprintf(b, sizeof b, "%s", rest);
  p.g.fillRect(401, 434, 399, 20, C_WHITE);
  p.text(&FreeSans9pt7b, 410, 450, b, C_BLACK);
}

inline void drawFuelPage(Painter& p, const PageData& d) {
  const int L = 14; int y = 70;
  if (d.fuel.empty()) {
    drawPageNote(p, 90, "No fuel prices yet", "The prices for the airports nearest Tucson couldn't be downloaded. The board tries again the next time this page is shown.");
    return;
  }
  auto best = [](const FuelPrice& f) { double a = f.self > 0 ? f.self : 99, b = f.full > 0 ? f.full : 99; return std::min(a, b); };
  double low = 99; for (auto& f : d.fuel) low = std::min(low, best(f));
  const int cId = L, cName = 100, cSelf = 450, cFull = 560, cDate = 786;      // cDate is the right edge of the price date column (back in 1.15)
  p.text(&FreeSansBold9pt7b, cId, y, "Airport", C_BLACK); p.text(&FreeSansBold9pt7b, cName, y, "Where", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cSelf + 70, y, "Self-serve", C_BLACK); p.textRight(&FreeSansBold9pt7b, cFull + 80, y, "Full service", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cDate, y, "Price dated", C_BLACK);
  y += 8; p.g.drawFastHLine(L, y, 786 - L, C_BLACK); y += 26;
  auto row = [&](const FuelPrice& f) {
    bool isLow = best(f) <= low + 0.001;
    p.text(&FreeSansBold12pt7b, cId, y, f.id, C_BLACK);
    std::string nm = f.name; if (!f.fbo.empty()) nm += (nm.empty() ? "" : " - ") + f.fbo;
    while (nm.size() > 4 && p.width(&FreeSans9pt7b, nm) > cSelf - cName) nm = nm.substr(0, nm.size() - 4) + "...";
    p.text(&FreeSans9pt7b, cName, y - 2, nm, C_BLACK);
    p.textRight(isLow && f.self > 0 && f.self <= low + 0.001 ? &FreeSansBold12pt7b : &FreeSans12pt7b, cSelf + 70, y, money(f.self), C_BLACK);
    p.textRight(isLow && f.full > 0 && f.full <= low + 0.001 ? &FreeSansBold12pt7b : &FreeSans12pt7b, cFull + 80, y, money(f.full), C_BLACK);
    p.textRight(&FreeSans9pt7b, cDate, y - 2, fuelDateText(f.posted), C_BLACK);
    y += 30;
  };
  for (auto& f : d.fuel) { if (y > 420) break; row(f); }     // every airport in the daily list, in its order (nearest first); 11 fit
  std::string note = "Bold = lowest 100LL. From AirNav" + (d.fuelDate.empty() ? std::string("") : " on " + fmtDate(d.fuelDate)) + "; Price dated is AirNav's date. Call to confirm.";
  p.text(&FreeSans9pt7b, L, 448, note, C_BLACK);
}

inline void drawFlightsPage(Painter& p, const PageData& d) {
  const int L = 14; int y = 70;
  if (!d.mfbConnected) { drawPageNote(p, 90, "MyFlightbook isn't connected", "Connect it on the settings page (http://hangarboard.local) to see recent flights here."); return; }
  if (d.flights.empty()) { drawPageNote(p, 90, "No recent flights yet", "The board reads MyFlightbook every six hours. Flights show here after the next check."); return; }
  const int cDate = L, cTail = 110, cRoute = 200, cTime = 560, cLdg = 640, cNote = 660;
  p.text(&FreeSansBold9pt7b, cDate, y, "Date", C_BLACK); p.text(&FreeSansBold9pt7b, cTail, y, "Aircraft", C_BLACK);
  p.text(&FreeSansBold9pt7b, cRoute, y, "Route", C_BLACK); p.textRight(&FreeSansBold9pt7b, cTime, y, "Time", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cLdg, y, "Ldg", C_BLACK); p.text(&FreeSansBold9pt7b, cNote, y, "Night / appr", C_BLACK);
  y += 8; p.g.drawFastHLine(L, y, 786 - L, C_BLACK); y += 22;
  double sum = 0;
  for (auto& f : d.flights) {
    if (y > 430) break;
    sum += f.total; char b[32];
    p.text(&FreeSans9pt7b, cDate, y, f.date.empty() ? "--" : fmtDate(f.date).substr(0, fmtDate(f.date).find(',')), C_BLACK);
    p.text(&FreeSans9pt7b, cTail, y, f.tail, C_BLACK);
    std::string rt = f.route.empty() ? "--" : f.route; while (rt.size() > 4 && p.width(&FreeSans9pt7b, rt) > cTime - cRoute - 70) rt = rt.substr(0, rt.size() - 4) + "...";
    p.text(&FreeSans9pt7b, cRoute, y, rt, C_BLACK);
    snprintf(b, sizeof b, "%.1f", f.total); p.textRight(&FreeSansBold9pt7b, cTime, y, b, C_BLACK);
    snprintf(b, sizeof b, "%d", f.landings); p.textRight(&FreeSans9pt7b, cLdg, y, b, C_BLACK);
    std::string ex; if (f.night > 0) { snprintf(b, sizeof b, "%.1f night", f.night); ex = b; }
    if (f.approaches > 0) { snprintf(b, sizeof b, "%s%d appr", ex.empty() ? "" : ", ", f.approaches); ex += b; }
    p.text(&FreeSans9pt7b, cNote, y, ex, C_BLACK);
    y += 18;
    if (!f.comment.empty()) { auto c = p.wrap(&FreeSans9pt7b, f.comment, 786 - cRoute); p.text(&FreeSans9pt7b, cRoute, y, c[0] + (c.size() > 1 ? "..." : ""), C_BLACK); y += 18; }
    y += 7;
  }
  char t[64]; snprintf(t, sizeof t, "%.1f hours in the flights shown", sum);
  p.text(&FreeSans9pt7b, L, 448, std::string(t) + ". From MyFlightbook (read-only).", C_BLACK);
}

// Sunrise, sunset and twilight for the weather station, the night rules that hang on them, and the moon.
inline void drawMoon(Painter& p, int cx, int cy, int R, double frac) {
  Adafruit_GFX& g = p.g; double c = cos(2 * 3.14159265358979 * frac);
  g.fillCircle(cx, cy, R, C_BLACK);
  for (int dy = -R + 2; dy <= R - 2; dy++) {                   // the lit part: on the right while the moon grows, on the left as it shrinks
    double w = sqrt((double)(R - 2) * (R - 2) - (double)dy * dy);
    int x0 = (int)lround(frac < 0.5 ? w * c : -w), x1 = (int)lround(frac < 0.5 ? w : -w * c);
    if (x1 > x0) g.drawFastHLine(cx + x0, cy + dy, x1 - x0 + 1, C_WHITE);
  }
  g.drawCircle(cx, cy, R, C_BLACK);
}
inline void drawSunPage(Painter& p, const PageData& d) {
  Adafruit_GFX& g = p.g; const int L = 14; const SunMoon& s = d.sun;
  if (!s.have) { drawPageNote(p, 90, "Waiting for the first weather report", "The board learns where the airport is from its weather report. This page fills in after the next weather update."); return; }
  int y = 82; const int cT = 420;
  auto row = [&](const std::string& label, const std::string& sub, int min) {
    p.text(&FreeSansBold12pt7b, L, y, label, C_BLACK);
    if (!sub.empty()) p.text(&FreeSans9pt7b, L, y + 20, sub, C_BLACK);
    p.textRight(&FreeSansBold18pt7b, cT, y + 8, hhmm(min), C_BLACK);
    y += 56; g.drawFastHLine(L, y - 30, cT - L, C_BLACK);
  };
  row("First light", "Morning civil twilight begins", s.dawn);
  row("Sunrise", "", s.rise);
  row("Sunset", "", s.set);
  row("Last light", "Evening civil twilight ends", s.dusk);
  char t[200]; y = 302;
  if (s.rise >= 0 && s.set >= 0) { int len = ((s.set - s.rise) % 1440 + 1440) % 1440; snprintf(t, sizeof t, "Daylight %d hr %02d min.  Tomorrow: sunrise %s, sunset %s", len / 60, len % 60, hhmm(s.riseTomorrow).c_str(), hhmm(s.setTomorrow).c_str()); p.text(&FreeSans9pt7b, L, y, t, C_BLACK); }
  y = 344; g.drawFastHLine(L, y - 20, 786 - L, C_BLACK);
  p.text(&FreeSansBold9pt7b, L, y, "Tonight", C_BLACK); y += 22;
  if (s.set >= 0 && s.riseTomorrow >= 0) {
    std::string rules = "Night landings for carrying passengers count from " + hhmm(s.set + 60) + " to " + hhmm(s.riseTomorrow - 60) + " (1 hour after sunset to 1 hour before sunrise). Log night time from "
                        + hhmm(s.dusk) + " (last light) until first light. Position lights on from " + hhmm(s.set) + " (sunset) to sunrise.";
    for (auto& ln : p.wrap(&FreeSans9pt7b, rules, 772)) { p.text(&FreeSans9pt7b, L, y, ln, C_BLACK); y += 20; }
  }
  p.text(&FreeSans9pt7b, L, 448, "Local time, worked out on the board: good to a minute or two; moon dates to half a day.", C_BLACK);
  // the moon
  const int mx = 612; drawMoon(p, mx, 140, 62, s.moonFrac);
  int w = p.width(&FreeSansBold12pt7b, s.moonName); p.text(&FreeSansBold12pt7b, mx - w / 2, 236, s.moonName, C_BLACK);
  snprintf(t, sizeof t, "%d%% lit, %d day%s after new", s.moonLit, (int)lround(s.moonAge), (int)lround(s.moonAge) == 1 ? "" : "s");
  w = p.width(&FreeSans9pt7b, t); p.text(&FreeSans9pt7b, mx - w / 2, 260, t, C_BLACK);
  auto shortDate = [](const std::string& iso) { std::string f = fmtDate(iso); return f.substr(0, f.find(',')); };
  std::string nx = s.moonFrac < 0.5 ? "Full moon " + shortDate(s.nextFull) + "   New moon " + shortDate(s.nextNew) : "New moon " + shortDate(s.nextNew) + "   Full moon " + shortDate(s.nextFull);
  w = p.width(&FreeSans9pt7b, nx); p.text(&FreeSans9pt7b, mx - w / 2, 284, nx, C_BLACK);
}

// The TAF as a bar for each airport: one cell an hour for the next 24 hours, filled by flight category.
inline void outlookFill(Adafruit_GFX& g, int x, int y, int w, int h, int cat) {
  if (cat <= 0) return;                                        // VFR stays white
  if (cat == 3) { g.fillRect(x, y, w, h, C_BLACK); return; }   // LIFR solid
  int step = cat == 1 ? 8 : 4;                                 // MVFR wide stripes, IFR close stripes
  for (int k = -h; k < w; k += step) for (int j = 0; j < h; j++) { int px = x + k + j; if (px >= x && px < x + w) g.drawPixel(px, y + j, C_BLACK); }
}
inline void drawOutlookPage(Painter& p, const PageData& d) {
  Adafruit_GFX& g = p.g; const int L = 14, X0 = 104, CW = 28, top = 80, bottom = 428;
  bool any = false; for (auto& r : d.outlook) any |= r.have;
  if (!any && !d.error.empty()) { drawPageNote(p, 90, "The forecast couldn't be read", "aviationweather.gov didn't answer (" + d.error + "). The board will try again the next time this page comes up."); return; }
  if (!any) { drawPageNote(p, 90, "No forecast for these airports", "Only larger airports have a terminal forecast (TAF). Add one nearby to the airports on the settings page (http://hangarboard.local)."); return; }
  for (int h = 0; h <= OUTLOOK_HOURS; h++) {                   // hour labels, local time, every third hour
    long lt = d.outlookStart + h * 3600L + d.tzOffsetMin * 60L; int hr = (int)(((lt % 86400) + 86400) % 86400 / 3600);
    if (hr % 3 == 0 && h < OUTLOOK_HOURS) { char b[8]; snprintf(b, sizeof b, "%02d", hr); p.text(hr == 0 ? &FreeSansBold9pt7b : &FreeSans9pt7b, X0 + h * CW - 2, top - 10, b, C_BLACK); }
  }
  int n = std::max<int>(1, d.outlook.size()), rh = (bottom - top) / n, bh = std::min(40, rh - 46);
  for (int i = 0; i < (int)d.outlook.size(); i++) {
    const OutlookRow& r = d.outlook[i]; int y0 = top + i * rh, by = y0 + 12;
    p.text(&FreeSansBold12pt7b, L, by + bh / 2 + 8, r.id, C_BLACK);
    if (!r.have) { p.text(&FreeSans12pt7b, X0, by + bh - 8, "No terminal forecast (TAF) for this airport", C_BLACK); continue; }
    for (int h = 0; h < OUTLOOK_HOURS; ) {                     // runs of the same category
      int e = h; while (e < OUTLOOK_HOURS && r.cat[e] == r.cat[h]) e++;
      int x = X0 + h * CW, w = (e - h) * CW;
      if (r.cat[h] >= 0) {
        outlookFill(g, x, by, w, bh, r.cat[h]); g.drawRect(x, by, w + 1, bh, C_BLACK);
        std::string nm = fltCatName(r.cat[h]); int tw = p.width(&FreeSansBold9pt7b, nm);
        if (tw + 10 <= w) { int tx = x + (w - tw) / 2; if (r.cat[h] > 0) g.fillRect(tx - 4, by + bh / 2 - 10, tw + 8, 20, C_WHITE); p.text(&FreeSansBold9pt7b, tx, by + bh / 2 + 6, nm, r.cat[h] >= 2 ? p.alertColor() : C_BLACK); }
      }
      h = e;
    }
    for (int h = 0; h < OUTLOOK_HOURS; h++) {
      int x = X0 + h * CW;
      if (r.cat[h] >= 0 && h) g.drawFastVLine(x, by + bh - 4, 4, r.cat[h] == 3 ? C_WHITE : C_BLACK);      // hour ticks
      if (r.tempo[h] >= 0) { outlookFill(g, x, by - 11, CW, 11, r.tempo[h]); g.drawRect(x, by - 12, CW + 1, 13, C_BLACK); }   // worse at times
      if (r.wind[h] >= 15) { char b[8]; snprintf(b, sizeof b, "%d", r.wind[h]); const GFXfont* f = r.wind[h] >= 20 ? &FreeSansBold9pt7b : &FreeSans9pt7b; p.text(f, x + (CW - p.width(f, b)) / 2, by + bh + 17, b, r.wind[h] >= 20 ? p.alertColor() : C_BLACK); }
    }
    if (!r.note.empty() && rh >= 96) { int x = X0, y = by + bh + 38; if (r.bad) x = p.alertMark(x, y - 2); auto t = p.wrap(&FreeSans9pt7b, r.note, 786 - x); for (int k = 0; k < (int)t.size() && k < (rh >= 116 ? 2 : 1); k++) p.text(&FreeSans9pt7b, k ? X0 : x, y + k * 18, t[k], r.bad ? p.alertColor() : C_BLACK); }
  }
  // key
  int kx = L, ky = 448; const char* kn[] = {"VFR", "MVFR", "IFR", "LIFR"};
  for (int c = 0; c < 4; c++) { outlookFill(g, kx, ky - 13, 26, 14, c); g.drawRect(kx, ky - 13, 27, 14, C_BLACK); kx = p.text(&FreeSans9pt7b, kx + 32, ky, kn[c], C_BLACK) + 14; }
  p.text(&FreeSans9pt7b, kx, ky, "Strip above a bar = worse at times. Numbers = wind, kt.", C_BLACK);
}

// Every Pilot line with its date and the days left.
inline void drawCurrencyPage(Painter& p, const PageData& d) {
  const int L = 14; int y = 70;
  if (d.pilot.empty()) { drawPageNote(p, 90, "No pilot dates yet", "Add your flight review, medical and currency dates on the settings page (http://hangarboard.local), under Extra pages. They can be typed in, or read from MyFlightbook or a ForeFlight logbook file."); return; }
  const int cName = L, cDate = 370, cLeft = 650, cSrc = 786;
  p.text(&FreeSansBold9pt7b, cName, y, "Item", C_BLACK); p.text(&FreeSansBold9pt7b, cDate, y, "Good through", C_BLACK);
  p.textRight(&FreeSansBold9pt7b, cLeft, y, "Time left", C_BLACK); p.textRight(&FreeSansBold9pt7b, cSrc, y, "From", C_BLACK);
  y += 8; p.g.drawFastHLine(L, y, 786 - L, C_BLACK); y += 30;
  int shown = 0;
  for (auto& r : d.pilot) {
    if (y > 426) break;
    int x = cName; if (r.alert) x = p.alertMark(x, y - 2, 14);
    std::string nm = r.name; while (nm.size() > 4 && p.width(&FreeSansBold12pt7b, nm) > cDate - x - 12) nm = nm.substr(0, nm.size() - 4) + "...";
    p.text(&FreeSansBold12pt7b, x, y, nm, r.alert ? p.alertColor() : C_BLACK);
    p.text(&FreeSans12pt7b, cDate, y, r.date, C_BLACK);
    p.textRight(&FreeSansBold12pt7b, cLeft, y, r.left, r.alert ? p.alertColor() : C_BLACK);
    std::string src = r.src == "ForeFlight file" ? "ForeFlight" : r.src; p.textRight(&FreeSans9pt7b, cSrc, y - 2, src, C_BLACK);
    y += 34; shown++;
  }
  std::string note = shown < (int)d.pilot.size() ? std::to_string(d.pilot.size() - shown) + " more on the settings page. " : "";
  p.text(&FreeSans9pt7b, L, 448, note + "Soonest first. A flagged line is inside its warning time or has passed.", C_BLACK);
}

inline void drawPage(Adafruit_GFX& gfx, const PageData& d, bool hasRed) {
  Painter p(gfx, hasRed);
  std::string title = pageName(d.page);
  if (d.page == PAGE_SUN && !d.sunWhere.empty()) title += "  " + d.sunWhere;
  if (d.page == PAGE_WX || d.page == PAGE_NOTAM || d.page == PAGE_OUTLOOK) title += "  " + joinIds(d.ids, " ");
  drawPageFrame(p, d, title);
  switch (d.page) {
    case PAGE_WX: drawWxPage(p, d); break;
    case PAGE_NOTAM: drawTfrPage(p, d); break;
    case PAGE_TODO: drawTodoPage(p, d); break;
    case PAGE_FUEL: drawFuelPage(p, d); break;
    case PAGE_SUN: drawSunPage(p, d); break;
    case PAGE_OUTLOOK: drawOutlookPage(p, d); break;
    case PAGE_CURRENCY: drawCurrencyPage(p, d); break;
    default: drawFlightsPage(p, d); break;
  }
}

} // namespace hb
