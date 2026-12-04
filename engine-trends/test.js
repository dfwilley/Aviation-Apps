// Run with: node test.js
// Builds made-up engine recordings in the same column layout as the HXr's "GRT FDL ....CSV" files,
// then checks that the reader, the cruise finder and the watch list give the expected answers.
'use strict';
const assert = require('assert');
const T = require('./trend.js');

// The header row of a real file, as the HXr writes it.
const HEADER = 'Version,Tick,Date,Time,Latitude,Longitude,Ground Speed,Track,Magnetic Variation,GPS Altitude,Desired Track,Cross Track Error,Roll,Pitch,Magnetic Heading,Magnetic Field Heading,Pressure Altitude,Indicated Altitude,Vertical Speed,Density Altitude,Indicated Airspeed,True Airspeed,Normal Acceleration,OAT,Wind Speed,Wind Direction,RPM1/N1,RPM2/N2,CHT1,CHT2,CHT3,CHT4,CHT5,CHT6,EGT1,EGT2,EGT3,EGT4,EGT5,EGT6,Fuel Flow,Fuel Total,Carb Temp,Oil Temp,Oil Pressure,Coolant Temp,Hourmeter,EIS Volts,Aux1,Aux2,Aux3,Aux4,Aux5,Aux6,Internal MAP,R-N1,R-N2,Analog1,Analog2,Analog3,Analog4,Analog5,Analog6,Analog7,Analog8,Volts1,Volts2,Volts3';
const COLS = HEADER.split(',');

function line(o) {
  const d = new Date(o.t * 1000).toISOString();
  const v = {
    Version: 2, Tick: Math.round((o.t % 100000) * 1000), Date: d.slice(0, 10), Time: d.slice(11, 19),
    Latitude: '32.000000', Longitude: '-111.000000', 'Pressure Altitude': o.palt, 'Indicated Airspeed': o.ias === null ? '' : o.ias,
    OAT: o.oat, 'RPM1/N1': o.rpm, 'RPM2/N2': 0, 'Fuel Flow': o.ff, 'Oil Temp': o.oilT, 'Oil Pressure': o.oilP,
    Hourmeter: o.hobbs, 'EIS Volts': o.volts, 'Internal MAP': o.map
  };
  for (let c = 0; c < 6; c++) { v['CHT' + (c + 1)] = o.cht[c]; v['EGT' + (c + 1)] = o.egt[c]; }
  return COLS.map(k => (k in v ? v[k] : '')).join(',');
}

// One made-up flight: start and taxi, climb, a steady cruise, a descent and taxi in.
// "want" holds what the cruise should read; the climb is deliberately hotter.
function flight(startUtc, want, opt) {
  opt = opt || {};
  const w = Object.assign({
    rpm: 2400, map: 22.0, palt: 7500, oat: 50, ias: 150, ff: 9.5, oilT: 185, oilP: 75, volts: 14.2, hobbs: 20.0,
    cht: [340, 350, 345, 335, 55, 55], egt: [1350, 1370, 1340, 1360, 54, 54]
  }, want);
  const rows = [];
  let t = Date.parse(startUtc) / 1000;
  const push = (secs, make) => { for (let i = 0; i < secs; i++, t++) rows.push(line(Object.assign({ t: t }, w, make(i, secs)))); };
  push(300, () => ({ rpm: 1000, ias: null, palt: 2500, map: 12, ff: 2, oilP: 60, cht: w.cht.map(c => c - 150), oilT: 120 }));
  if (opt.patternOnly) {
    // Never settles: the power changes every 60 seconds.
    push(600, i => ({ rpm: 2000 + 300 * (Math.floor(i / 60) % 2), ias: 90, palt: 3500 }));
  } else {
    push(420, (i, n) => ({ rpm: 2650, map: 26, ias: 110, palt: 2500 + (w.palt - 2500) * i / n, ff: 16, cht: w.cht.map(c => c + 45), oilT: w.oilT + 20 }));
    push(opt.cruiseSecs || 1200, i => ({ rpm: w.rpm + (i % 2 ? 6 : -6), palt: w.palt + (i % 3) * 10 }));
    push(420, (i, n) => ({ rpm: 2000, map: 15, ias: 130, palt: w.palt - (w.palt - 2600) * i / n, ff: 5, cht: w.cht.map(c => c - 60) }));
  }
  push(180, () => ({ rpm: 900, ias: null, palt: 2500, map: 11, ff: 1.5, oilP: 45, cht: w.cht.map(c => c - 120), hobbs: w.hobbs + 0.6 }));
  return HEADER + '\r\n' + rows.join('\r\n') + '\r\n';
}
const summary = (startUtc, want, opt) => T.summarize(T.parseFdl(flight(startUtc, want, opt)).rows);

let n = 0;
const check = (name, fn) => { fn(); n++; console.log('ok  ' + name); };

check('reads the right columns from a row in the real layout', () => {
  const row = '2,36930,2024-09-18,13:40:10,32.000000,-111.000000,6.0,95.3,0.0,-1282,,,-1.5,5.3,358.7,359.3,2508,2508,5,3853,,,0.993,71.0,,,1010,0,301,302,303,304,55,56,1201,1202,1203,1204,54,53,3.1,31.7,-50,171,63,59,7.7,13.9,0,0,-4,27.4,35,0,13.8,0,0,9.30,0.00,9.72,0.32,0.19,4.04,3.81,9.31,11.84,0.06,11.76';
  const p = T.parseFdl(HEADER + '\r\n' + row + '\r\n');
  assert.strictEqual(p.rows.length, 1);
  const r = p.rows[0];
  assert.strictEqual(r.t, Date.UTC(2024, 8, 18, 13, 40, 10) / 1000);
  assert.strictEqual(r.rpm, 1010);
  assert.deepStrictEqual(r.cht, [301, 302, 303, 304, 55, 56]);
  assert.deepStrictEqual(r.egt, [1201, 1202, 1203, 1204, 54, 53]);
  assert.strictEqual(r.ff, 3.1);
  assert.strictEqual(r.oilT, 171);
  assert.strictEqual(r.oilP, 63);
  assert.strictEqual(r.hobbs, 7.7);
  assert.strictEqual(r.volts, 13.9);
  assert.strictEqual(r.map, 13.8);
  assert.strictEqual(r.palt, 2508);
  assert.strictEqual(r.oat, 71);
  assert.strictEqual(r.ias, null);       // blank on the ground
});

check('turns away files that are not engine recordings', () => {
  assert.strictEqual(T.parseFdl('\u0001\u0000binary stuff').error, 'not-csv');
  assert.strictEqual(T.parseFdl('Name,Amount\r\nFuel,40\r\n').error, 'not-fdl');
});

check('a recording where the engine never ran gives no flight', () => {
  const rows = T.parseFdl(HEADER + '\r\n' + line({ t: 1.7e9, rpm: 0, ias: null, palt: 2500, oat: 60, ff: 0, oilT: 60, oilP: 0, volts: 12, map: 27, hobbs: 5, cht: [60, 60, 60, 60, 55, 55], egt: [60, 60, 60, 60, 55, 55] })).rows;
  assert.strictEqual(T.summarize(rows), null);
});

check('cruise numbers come from the steady stretch, not the climb', () => {
  const f = summary('2026-01-10T15:00:00Z');
  assert.strictEqual(f.id, '2026-01-10T15:00:00Z');
  assert.ok(f.cruise, 'found a cruise');
  assert.ok(Math.abs(f.cruise.rpm - 2400) <= 6);
  assert.strictEqual(f.cruise.map, 22);
  assert.ok(Math.abs(f.cruise.palt - 7510) <= 10);
  assert.deepStrictEqual(f.cruise.cht.slice(0, 4), [340, 350, 345, 335]);
  assert.deepStrictEqual(f.cruise.egt.slice(0, 4), [1350, 1370, 1340, 1360]);
  assert.strictEqual(f.cruise.oilT, 185);
  assert.strictEqual(f.cruise.oilP, 75);
  assert.strictEqual(f.cruise.ff, 9.5);
  assert.strictEqual(f.cruise.volts, 14.2);
  // 1200 seconds of cruise, less the 2-minute look-back and the 2 minutes of settling.
  assert.ok(f.cruise.secs > 900 && f.cruise.secs < 1000, 'cruise seconds ' + f.cruise.secs);
  // The whole-flight peaks do see the hot climb.
  assert.deepStrictEqual(f.peak.cht.slice(0, 4), [385, 395, 390, 380]);
  assert.strictEqual(f.peak.oilT, 205);
  assert.strictEqual(f.peak.oilPMinAir, 75);
  assert.strictEqual(f.hobbs, 20.6);
  assert.ok(Math.abs(f.airMin - 34) < 0.2, 'air minutes ' + f.airMin);
  assert.ok(Math.abs(f.engineMin - 42) < 0.2, 'engine minutes ' + f.engineMin);
});

check('a flight that never settles is kept, with no cruise numbers', () => {
  const f = summary('2026-01-11T15:00:00Z', {}, { patternOnly: true });
  assert.ok(f);
  assert.strictEqual(f.cruise, null);
  assert.strictEqual(f.peak.cht[1], 350);
});

check('a cruise too short to settle is not used', () => {
  assert.strictEqual(summary('2026-01-12T15:00:00Z', {}, { cruiseSecs: 200 }).cruise, null);
});

// Five ordinary flights to stand as the baseline.
const base5 = [1, 2, 3, 4, 5].map(d => summary('2026-02-0' + d + 'T15:00:00Z', { hobbs: 20 + d }));

check('the first five flights with a cruise are the baseline', () => {
  const b = T.baseline(base5, 4);
  assert.strictEqual(b.ids.length, 5);
  assert.ok(b.enough);
  assert.strictEqual(b.values.chtDev1, -2.5);    // 340 against an average of 342.5
  assert.strictEqual(b.values.chtDev2, 7.5);
  assert.strictEqual(b.values.oilP, 75);
  assert.strictEqual(b.values.oilRise, 135);     // 185 oil, 50 outside
  assert.strictEqual(b.values.volts, 14.2);
});

check('a flight like the baseline raises nothing', () => {
  const f = summary('2026-03-01T15:00:00Z');
  assert.deepStrictEqual(T.watchList(f, T.baseline(base5, 4), 4), []);
});

check('a hot day that warms every cylinder and the oil together raises nothing', () => {
  const f = summary('2026-03-02T15:00:00Z', { oat: 80, oilT: 215, cht: [370, 380, 375, 365, 55, 55] });
  assert.deepStrictEqual(T.watchList(f, T.baseline(base5, 4), 4), []);
});

check('one cylinder running 25 degrees hotter is pointed out, and only that one', () => {
  const f = summary('2026-03-03T15:00:00Z', { cht: [340, 350, 370, 335, 55, 55] });
  const w = T.watchList(f, T.baseline(base5, 4), 4);
  assert.deepStrictEqual(w.map(x => x.key), ['chtDev3']);
  assert.strictEqual(w[0].delta, 18.8);          // 25 hotter, less the 6.25 it adds to the average
  assert.ok(/Cylinder 3 head temperature ran 19°F hotter/.test(w[0].text), w[0].text);
});

check('a cylinder running 18 degrees hotter stays under the threshold until it is lowered', () => {
  const f = summary('2026-03-04T15:00:00Z', { cht: [340, 350, 363, 335, 55, 55] });
  const b = T.baseline(base5, 4);
  assert.deepStrictEqual(T.watchList(f, b, 4), []);   // moves 13.5 against the others; the threshold is 15 or more
  const tight = Object.assign({}, T.DEFAULT_LIMITS, { chtDev: 10 });
  assert.deepStrictEqual(T.watchList(f, b, 4, tight).map(x => x.key), ['chtDev3']);
});

check('lower oil pressure, hotter oil, a cold exhaust and low volts are each pointed out', () => {
  const b = T.baseline(base5, 4);
  let w = T.watchList(summary('2026-03-05T15:00:00Z', { oilP: 65 }), b, 4);
  assert.deepStrictEqual(w.map(x => x.key), ['oilP']);
  assert.ok(/10 psi lower/.test(w[0].text));
  w = T.watchList(summary('2026-03-06T15:00:00Z', { oilT: 205 }), b, 4);
  assert.deepStrictEqual(w.map(x => x.key), ['oilRise']);
  assert.ok(/20°F hotter/.test(w[0].text));
  w = T.watchList(summary('2026-03-07T15:00:00Z', { egt: [1350, 1370, 1260, 1360, 54, 54] }), b, 4);
  assert.deepStrictEqual(w.map(x => x.key), ['egtDev3']);
  assert.ok(/60°F cooler/.test(w[0].text));
  w = T.watchList(summary('2026-03-08T15:00:00Z', { volts: 13.6 }), b, 4);
  assert.deepStrictEqual(w.map(x => x.key), ['volts']);
  assert.ok(/0\.6 V lower/.test(w[0].text));
});

check('nothing is pointed out until there are three baseline flights', () => {
  const odd = summary('2026-03-09T15:00:00Z', { oilP: 50 });
  const b = T.baseline(base5.slice(0, 2), 4);
  assert.strictEqual(b.enough, false);
  assert.deepStrictEqual(T.watchList(odd, b, 4), []);
});

check('starred flights replace the first five as the baseline', () => {
  const later = [6, 7, 8].map(d => Object.assign(summary('2026-04-0' + d + 'T15:00:00Z', { oilP: 68 }), { star: true }));
  const b = T.baseline(base5.concat(later), 4);
  assert.strictEqual(b.starred, true);
  assert.strictEqual(b.ids.length, 3);
  assert.strictEqual(b.values.oilP, 68);
});

check('six-cylinder setting uses cylinders 5 and 6 as well', () => {
  const six = { cht: [340, 350, 345, 335, 330, 360], egt: [1350, 1370, 1340, 1360, 1330, 1380] };
  const m = T.measures(summary('2026-05-01T15:00:00Z', six), 6);
  assert.strictEqual(m.chtDev6, 16.7);
  assert.ok('egtDev5' in m);
  assert.ok(!('chtDev5' in T.measures(summary('2026-05-01T15:00:00Z'), 4)));
});

check('loading the same recording twice keeps one copy and its star', () => {
  const a = summary('2026-06-01T15:00:00Z'); a.star = true;
  const again = summary('2026-06-01T15:00:00Z');
  const earlier = summary('2026-05-20T15:00:00Z');
  const all = T.mergeFlights([a], [again, earlier]);
  assert.deepStrictEqual(all.map(f => f.id), ['2026-05-20T15:00:00Z', '2026-06-01T15:00:00Z']);
  assert.strictEqual(all[1].star, true);
});

console.log('\n' + n + ' checks passed');
