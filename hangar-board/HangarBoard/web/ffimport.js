/* Hangar Board — read a ForeFlight Logbook export (the CSV file from ForeFlight on the Web, Logbook, Export).
   Works out the latest Hobbs for one aircraft, the flight review date, and day and night passenger currency.
   The file is read in the browser; only the few results are sent to the board. Works in Node for tests. */
(function (root) {
  'use strict';
  function parseCsv(text) {            // quoted fields, doubled quotes, commas and line breaks inside quotes
    var rows = [], row = [], cell = '', q = false, i = 0, c;
    text = String(text || '').replace(/^\uFEFF/, '');
    for (; i < text.length; i++) {
      c = text[i];
      if (q) { if (c === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else q = false; } else cell += c; }
      else if (c === '"') q = true;
      else if (c === ',') { row.push(cell); cell = ''; }
      else if (c === '\n' || c === '\r') { if (c === '\r' && text[i + 1] === '\n') i++; row.push(cell); rows.push(row); row = []; cell = ''; }
      else cell += c;
    }
    if (cell !== '' || row.length) { row.push(cell); rows.push(row); }
    return rows;
  }
  function pad(n) { return String(n).padStart(2, '0'); }
  function isoOf(y, m, d) { return y + '-' + pad(m) + '-' + pad(d); }
  function dateOf(s) {                 // "2026-11-30", "2026-11-30 00:00", "11/30/2026" or "11/30/26" -> "2026-11-30"
    s = String(s || '').trim(); var m = /^(\d{4})-(\d{1,2})-(\d{1,2})/.exec(s);
    if (m) return valid(+m[1], +m[2], +m[3]);
    m = /^(\d{1,2})\/(\d{1,2})\/(\d{2,4})/.exec(s);
    if (m) return valid(+m[3] < 100 ? 2000 + +m[3] : +m[3], +m[1], +m[2]);
    return '';
  }
  function valid(y, m, d) { return y > 1900 && m >= 1 && m <= 12 && d >= 1 && d <= 31 ? isoOf(y, m, d) : ''; }
  function addDays(iso, n) { var p = iso.split('-'), d = new Date(Date.UTC(+p[0], +p[1] - 1, +p[2] + n)); return isoOf(d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate()); }
  function endOfMonthAfter(iso, months) {   // the last day of the month that many calendar months later
    var p = iso.split('-'), d = new Date(Date.UTC(+p[0], +p[1] - 1 + months + 1, 0)); return isoOf(d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate());
  }
  function num(s) { var v = parseFloat(String(s == null ? '' : s).replace(/,/g, '')); return isFinite(v) ? v : 0; }
  function yes(s) { return /^(x|true|yes|y|1)$/i.test(String(s == null ? '' : s).trim()); }
  function tailKey(s) { return String(s || '').toUpperCase().replace(/[^A-Z0-9]/g, ''); }

  // The date through which three landings in 90 days still holds: 90 days after the flight that holds the third most recent landing.
  function currentThrough(flights, count) {
    var have = 0;
    for (var i = 0; i < flights.length; i++) { have += count(flights[i]); if (have >= 3) return addDays(flights[i].date, 90); }
    return '';
  }

  function importForeFlight(text, opts) {
    opts = opts || {};
    var rows = parseCsv(text), head = -1, col = {}, i;
    for (i = 0; i < rows.length; i++) {
      var names = rows[i].map(function (c) { return String(c).trim(); });
      if (names.indexOf('Date') >= 0 && names.indexOf('AircraftID') >= 0) { head = i; names.forEach(function (n, k) { if (n && col[n] == null) col[n] = k; }); break; }
    }
    if (head < 0) throw new Error('this is not a ForeFlight logbook export (no Flights table with Date and AircraftID columns)');
    function get(r, name) { return col[name] == null ? '' : (r[col[name]] == null ? '' : r[col[name]]); }
    var flights = [];
    for (i = head + 1; i < rows.length; i++) {
      var r = rows[i], date = dateOf(get(r, 'Date')); if (!date) continue;      // skips blank lines and the row of column types
      var dayLdg = num(get(r, 'DayLandingsFullStop')), nightLdg = num(get(r, 'NightLandingsFullStop')), all = num(get(r, 'AllLandings'));
      flights.push({ date: date, tail: tailKey(get(r, 'AircraftID')), landings: Math.max(all, dayLdg + nightLdg), night: nightLdg,
                     hobbs: num(get(r, 'HobbsEnd')), review: yes(get(r, 'FlightReview')) || yes(get(r, 'CheckRide')) });
    }
    if (!flights.length) throw new Error('the file has a Flights table but no flights in it');
    flights.sort(function (a, b) { return a.date < b.date ? 1 : a.date > b.date ? -1 : 0; });    // newest first
    var want = tailKey(opts.tail), res = { flights: flights.length, newest: flights[0].date, hobbs: null, review: null, items: [], notes: [] };
    flights.forEach(function (f) { if (want && f.tail === want && f.hobbs > 0 && (!res.hobbs || f.hobbs > res.hobbs.value)) res.hobbs = { value: Math.round(f.hobbs * 10) / 10, date: f.date }; });
    for (i = 0; i < flights.length; i++) if (flights[i].review) { res.review = { date: flights[i].date, due: endOfMonthAfter(flights[i].date, 24) }; break; }
    if (res.review) res.items.push({ name: 'Flight review', dueDate: res.review.due, warnDays: 60 });
    else res.notes.push('No flight is marked as a flight review or checkride, so no flight review line was made. Add one by hand under Due items.');
    var day = currentThrough(flights, function (f) { return f.landings; }), night = currentThrough(flights, function (f) { return f.night; });
    // A date with fewer than three landings behind it is given as the newest flight's date, which is already past or soon will be: "Not current".
    res.items.push({ name: 'Passengers', dueDate: day || '', warnDays: 14, none: !day });
    res.items.push({ name: 'Night passengers', dueDate: night || '', warnDays: 14, none: !night });
    if (!res.hobbs) res.notes.push(want ? 'No flight in ' + (opts.tail || '') + ' has an ending Hobbs, so the Hobbs time was left alone.' : 'No aircraft is set on the Board card, so the Hobbs time was left alone.');
    return res;
  }

  root.importForeFlight = importForeFlight; root.ffParseCsv = parseCsv; root.ffEndOfMonthAfter = endOfMonthAfter;
  if (typeof module !== 'undefined' && module.exports) module.exports = { importForeFlight: importForeFlight, parseCsv: parseCsv, endOfMonthAfter: endOfMonthAfter, addDays: addDays };
})(typeof window !== 'undefined' ? window : globalThis);
