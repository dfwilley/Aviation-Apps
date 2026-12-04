// Engine Trend Monitor: reads the GRT HXr's engine data files ("GRT FDL yyyymmdd hhmmss.CSV"),
// boils each flight down to a few numbers taken in steady cruise, and compares them with a baseline.
//
// The file is plain text, one row per second, with a header row naming the columns. The columns used:
//   Date, Time (UTC), Pressure Altitude, Indicated Airspeed, OAT, RPM1/N1, CHT1-6, EGT1-6,
//   Fuel Flow, Oil Temp, Oil Pressure, Hourmeter, EIS Volts, Internal MAP
//
// Nothing here is a limit from the engine or airplane documents. The "watch" thresholds are
// starting points that can be changed in Settings; they only say "this moved", never "this is bad".
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.EngineTrend = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  // How far a number may move from the baseline before it is pointed out.
  var DEFAULT_LIMITS = { chtDev: 15, egtDev: 40, oilP: 8, oilRise: 15, volts: 0.4 };

  // What counts as steady cruise.
  var CRUISE = {
    minIas: 70,        // knots: flying, not taxiing
    minRpm: 1800,
    window: 120,       // seconds looked back over
    rpmRange: 50,      // RPM may wander this much inside the window
    mapRange: 0.6,     // inches of manifold pressure
    altRange: 200,     // feet
    settle: 120,       // more seconds to let the temperatures catch up
    minSecs: 60,       // shortest stretch worth using
    maxGap: 5          // seconds; a longer hole in the recording breaks the stretch
  };
  var AIRBORNE_IAS = 55;
  var BASELINE_COUNT = 5, BASELINE_MIN = 3;

  function num(v) {
    if (v === undefined || v === null) return null;
    v = String(v).trim();
    if (v === '') return null;
    var n = Number(v);
    return isFinite(n) ? n : null;
  }

  // Returns { rows: [...] } or { error: '...' }.
  function parseFdl(text) {
    var lines = String(text).split(/\r?\n/);
    if (!lines.length || lines[0].indexOf(',') < 0) return { error: 'not-csv' };
    var head = lines[0].split(',').map(function (s) { return s.trim(); });
    var col = {};
    head.forEach(function (h, i) { if (!(h in col)) col[h] = i; });
    var need = ['Date', 'Time', 'RPM1/N1', 'CHT1', 'EGT1', 'Oil Temp', 'Oil Pressure'];
    for (var k = 0; k < need.length; k++) if (!(need[k] in col)) return { error: 'not-fdl' };
    var rows = [];
    for (var i = 1; i < lines.length; i++) {
      if (!lines[i]) continue;
      var f = lines[i].split(',');
      var d = /^(\d{4})-(\d\d)-(\d\d)$/.exec((f[col.Date] || '').trim());
      var tm = /^(\d\d):(\d\d):(\d\d(?:\.\d+)?)$/.exec((f[col.Time] || '').trim());
      if (!d || !tm) continue;
      var t = Date.UTC(+d[1], +d[2] - 1, +d[3], +tm[1], +tm[2], 0) / 1000 + parseFloat(tm[3]);
      var g = function (name) { return name in col ? num(f[col[name]]) : null; };
      var row = {
        t: t, rpm: g('RPM1/N1'), ias: g('Indicated Airspeed'), palt: g('Pressure Altitude'), oat: g('OAT'),
        ff: g('Fuel Flow'), oilT: g('Oil Temp'), oilP: g('Oil Pressure'), map: g('Internal MAP'),
        volts: g('EIS Volts'), hobbs: g('Hourmeter'), cht: [], egt: []
      };
      for (var c = 1; c <= 6; c++) { row.cht.push(g('CHT' + c)); row.egt.push(g('EGT' + c)); }
      rows.push(row);
    }
    rows.sort(function (a, b) { return a.t - b.t; });
    return { rows: rows };
  }

  function median(list) {
    var a = list.filter(function (v) { return v !== null && v !== undefined && isFinite(v); }).sort(function (x, y) { return x - y; });
    if (!a.length) return null;
    var m = a.length >> 1;
    return a.length % 2 ? a[m] : (a[m - 1] + a[m]) / 2;
  }
  function round(v, places) {
    if (v === null || v === undefined) return null;
    var p = Math.pow(10, places || 0);
    return Math.round(v * p) / p;
  }

  // Finds the longest stretch of steady, settled cruise. Returns the row indexes in it, or [].
  function cruiseRows(rows) {
    var n = rows.length, steady = new Array(n), lo = 0;
    for (var i = 0; i < n; i++) {
      steady[i] = false;
      while (rows[i].t - rows[lo].t > CRUISE.window) lo++;
      if (rows[i].t - rows[lo].t < CRUISE.window - 10) continue;   // not enough history yet
      var ok = true, rMin = Infinity, rMax = -Infinity, mMin = Infinity, mMax = -Infinity, aMin = Infinity, aMax = -Infinity;
      for (var j = lo; j <= i && ok; j++) {
        var r = rows[j];
        if (j > lo && r.t - rows[j - 1].t > CRUISE.maxGap) ok = false;
        else if (r.rpm === null || r.rpm < CRUISE.minRpm || r.ias === null || r.ias < CRUISE.minIas) ok = false;
        else {
          if (r.rpm < rMin) rMin = r.rpm; if (r.rpm > rMax) rMax = r.rpm;
          if (r.map !== null) { if (r.map < mMin) mMin = r.map; if (r.map > mMax) mMax = r.map; }
          if (r.palt !== null) { if (r.palt < aMin) aMin = r.palt; if (r.palt > aMax) aMax = r.palt; }
        }
      }
      steady[i] = ok && rMax - rMin <= CRUISE.rpmRange && (mMax < mMin || mMax - mMin <= CRUISE.mapRange) &&
        (aMax < aMin || aMax - aMin <= CRUISE.altRange);
    }
    var best = [], cur = [], runStart = 0;
    var close = function () { if (cur.length > best.length) best = cur; cur = []; };
    for (var s = 0; s < n; s++) {
      if (!steady[s]) { close(); continue; }
      var joined = s > 0 && steady[s - 1] && rows[s].t - rows[s - 1].t <= CRUISE.maxGap;
      if (!joined) { close(); runStart = rows[s].t; }
      if (rows[s].t - runStart >= CRUISE.settle) cur.push(s);
    }
    close();
    if (!best.length) return [];
    return rows[best[best.length - 1]].t - rows[best[0]].t >= CRUISE.minSecs ? best : [];
  }

  // Boils one recording down to a flight summary. Returns null if the engine never ran.
  function summarize(rows) {
    var running = rows.filter(function (r) { return r.rpm !== null && r.rpm >= 300; });
    if (!running.length) return null;
    var engineSecs = 0, airSecs = 0;
    for (var i = 1; i < rows.length; i++) {
      var dt = rows[i].t - rows[i - 1].t;
      if (dt <= 0 || dt > CRUISE.maxGap) continue;
      if (rows[i].rpm !== null && rows[i].rpm >= 300) engineSecs += dt;
      if (rows[i].ias !== null && rows[i].ias >= AIRBORNE_IAS) airSecs += dt;
    }
    var flying = rows.filter(function (r) { return r.ias !== null && r.ias >= AIRBORNE_IAS; });
    var max = function (list, get) {
      var m = null;
      list.forEach(function (r) { var v = get(r); if (v !== null && (m === null || v > m)) m = v; });
      return m;
    };
    var min = function (list, get) {
      var m = null;
      list.forEach(function (r) { var v = get(r); if (v !== null && (m === null || v < m)) m = v; });
      return m;
    };
    var hobbs = null;
    rows.forEach(function (r) { if (r.hobbs !== null) hobbs = r.hobbs; });
    var six = [0, 1, 2, 3, 4, 5];
    var out = {
      id: new Date(running[0].t * 1000).toISOString().slice(0, 19) + 'Z',
      t: running[0].t,
      engineMin: round(engineSecs / 60, 1),
      airMin: round(airSecs / 60, 1),
      hobbs: hobbs,
      peak: {
        cht: six.map(function (c) { return max(running, function (r) { return r.cht[c]; }); }),
        oilT: max(running, function (r) { return r.oilT; }),
        oilPMinAir: min(flying, function (r) { return r.oilP; }),
        oilPMax: max(running, function (r) { return r.oilP; })
      },
      cruise: null
    };
    var idx = cruiseRows(rows);
    if (idx.length) {
      var pick = idx.map(function (k) { return rows[k]; });
      var med = function (get, places) { return round(median(pick.map(get)), places); };
      out.cruise = {
        secs: Math.round(pick[pick.length - 1].t - pick[0].t),
        rpm: med(function (r) { return r.rpm; }, 0),
        map: med(function (r) { return r.map; }, 1),
        palt: med(function (r) { return r.palt; }, 0),
        oat: med(function (r) { return r.oat; }, 0),
        ias: med(function (r) { return r.ias; }, 0),
        ff: med(function (r) { return r.ff; }, 1),
        oilT: med(function (r) { return r.oilT; }, 0),
        oilP: med(function (r) { return r.oilP; }, 0),
        volts: med(function (r) { return r.volts; }, 1),
        cht: six.map(function (c) { return med(function (r) { return r.cht[c]; }, 0); }),
        egt: six.map(function (c) { return med(function (r) { return r.egt[c]; }, 0); })
      };
    }
    return out;
  }

  function mean(list) {
    var s = 0, n = 0;
    list.forEach(function (v) { if (v !== null && v !== undefined) { s += v; n++; } });
    return n ? s / n : null;
  }

  // The numbers that are trended, for one flight. Cylinder temperatures are compared with the
  // average of the cylinders on the same flight, so a hot day or a high power setting moves
  // them all together and does not look like a change.
  function measures(flight, cyl) {
    var c = flight.cruise;
    if (!c) return null;
    var m = {};
    var cht = c.cht.slice(0, cyl), egt = c.egt.slice(0, cyl);
    var chtAvg = mean(cht), egtAvg = mean(egt);
    for (var i = 0; i < cyl; i++) {
      m['chtDev' + (i + 1)] = cht[i] === null || chtAvg === null ? null : round(cht[i] - chtAvg, 1);
      m['egtDev' + (i + 1)] = egt[i] === null || egtAvg === null ? null : round(egt[i] - egtAvg, 1);
    }
    m.oilP = c.oilP;
    m.oilRise = c.oilT === null || c.oat === null ? null : c.oilT - c.oat;
    m.volts = c.volts;
    return m;
  }

  // The baseline: the flights marked with a star, or the first five with a steady cruise.
  // Returns { ids, values, enough } where values holds the median of each measure.
  function baseline(flights, cyl) {
    var usable = flights.filter(function (f) { return f.cruise; }).sort(function (a, b) { return a.t - b.t; });
    var starred = usable.filter(function (f) { return f.star; });
    var set = starred.length ? starred : usable.slice(0, BASELINE_COUNT);
    var ms = set.map(function (f) { return measures(f, cyl); });
    var values = {};
    if (ms.length) Object.keys(ms[0]).forEach(function (k) { values[k] = median(ms.map(function (m) { return m[k]; })); });
    return { ids: set.map(function (f) { return f.id; }), values: values, enough: set.length >= BASELINE_MIN, starred: starred.length > 0 };
  }

  function limitFor(key, limits) {
    if (key.indexOf('chtDev') === 0) return limits.chtDev;
    if (key.indexOf('egtDev') === 0) return limits.egtDev;
    return limits[key];
  }

  var UNIT = { oilP: ' psi', oilRise: '°F', volts: ' V' };

  // What has moved on this flight, in plain words. Empty when nothing has, or when there is no baseline yet.
  function watchList(flight, base, cyl, limits) {
    limits = limits || DEFAULT_LIMITS;
    var m = measures(flight, cyl), out = [];
    if (!m || !base || !base.enough) return out;
    Object.keys(m).forEach(function (key) {
      var v = m[key], b = base.values[key], lim = limitFor(key, limits);
      if (v === null || b === null || b === undefined || !lim) return;
      var d = v - b;
      if (Math.abs(d) < lim) return;
      var amount, text, n = key.slice(-1);
      if (key.indexOf('chtDev') === 0) {
        amount = Math.round(Math.abs(d)) + '°F';
        text = 'Cylinder ' + n + ' head temperature ran ' + amount + (d > 0 ? ' hotter' : ' cooler') +
          ' compared with the other cylinders than it does in your baseline.';
      } else if (key.indexOf('egtDev') === 0) {
        amount = Math.round(Math.abs(d)) + '°F';
        text = 'Cylinder ' + n + ' exhaust temperature ran ' + amount + (d > 0 ? ' hotter' : ' cooler') +
          ' compared with the other cylinders than it does in your baseline. A different mixture setting can do this too.';
      } else if (key === 'oilP') {
        text = 'Oil pressure in cruise was ' + Math.round(Math.abs(d)) + ' psi ' + (d > 0 ? 'higher' : 'lower') +
          ' than your baseline (' + Math.round(v) + ' against ' + Math.round(b) + ').';
      } else if (key === 'oilRise') {
        text = 'Oil ran ' + Math.round(Math.abs(d)) + '°F ' + (d > 0 ? 'hotter' : 'cooler') +
          ' above the outside air than your baseline (' + Math.round(v) + '°F above against ' + Math.round(b) + '°F).';
      } else if (key === 'volts') {
        text = 'Bus voltage in cruise was ' + Math.abs(d).toFixed(1) + ' V ' + (d > 0 ? 'higher' : 'lower') +
          ' than your baseline (' + v.toFixed(1) + ' against ' + b.toFixed(1) + ').';
      } else return;
      out.push({ key: key, value: v, base: b, delta: round(d, 1), text: text });
    });
    return out;
  }

  // Adds or replaces flights by id and keeps them in date order. A star set earlier is kept.
  function mergeFlights(have, add) {
    var by = {};
    have.forEach(function (f) { by[f.id] = f; });
    add.forEach(function (f) { if (by[f.id] && by[f.id].star) f.star = true; by[f.id] = f; });
    return Object.keys(by).map(function (k) { return by[k]; }).sort(function (a, b) { return a.t - b.t; });
  }

  return {
    parseFdl: parseFdl, summarize: summarize, measures: measures, baseline: baseline, watchList: watchList,
    mergeFlights: mergeFlights, median: median, DEFAULT_LIMITS: DEFAULT_LIMITS, CRUISE: CRUISE, UNIT: UNIT,
    BASELINE_COUNT: BASELINE_COUNT, BASELINE_MIN: BASELINE_MIN
  };
});
