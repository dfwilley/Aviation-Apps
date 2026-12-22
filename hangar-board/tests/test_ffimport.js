// Checks the ForeFlight logbook reader on a made-up export in ForeFlight's published layout. Run: node hangar-board/tests/test_ffimport.js
const ff = require('../HangarBoard/web/ffimport.js');
let failed = 0;
function check(name, ok) { if (!ok) { failed++; console.log('FAILED: ' + name); } }
const HEAD = 'Date,AircraftID,From,To,Route,TimeOut,TimeOff,TimeOn,TimeIn,OnDuty,OffDuty,TotalTime,PIC,SIC,Night,Solo,CrossCountry,NVG,NVGOps,Distance,DayTakeoffs,DayLandingsFullStop,NightTakeoffs,NightLandingsFullStop,AllLandings,ActualInstrument,SimulatedInstrument,HobbsStart,HobbsEnd,TachStart,TachEnd,Holds,Approach1,DualGiven,DualReceived,SimulatedFlight,GroundTraining,InstructorName,InstructorComments,Person1,FlightReview,Checkride,IPC,PilotComments';
const cols = HEAD.split(',');
function row(o) { return cols.map(c => { const v = o[c] == null ? '' : String(o[c]); return /[",\n]/.test(v) ? '"' + v.replace(/"/g, '""') + '"' : v; }).join(','); }
function file(flights) {
  return 'ForeFlight Logbook Import,,,\r\n,,,\r\nAircraft Table,,,\r\nText,Text,Text,YYYY\r\nAircraftID,EquipmentType,TypeCode,Year\r\nN123AB,Aircraft,C172,1978\r\nN9XY,Aircraft,PA28,1969\r\n,,,\r\nFlights Table,,,\r\n' +
    cols.map(c => c === 'Date' ? 'Date' : 'Text').join(',') + '\r\n' + HEAD + '\r\n' + flights.map(row).join('\r\n') + '\r\n';
}
const flights = [
  { Date: '2025-03-14', AircraftID: 'N123AB', AllLandings: 2, DayLandingsFullStop: 2, HobbsEnd: 1500.2, FlightReview: 'x', PilotComments: 'Flight review, with "commas", and quotes' },
  { Date: '2026-09-01', AircraftID: 'N123AB', AllLandings: 1, DayLandingsFullStop: 1, HobbsEnd: 1611.4 },
  { Date: '2026-10-10', AircraftID: 'N9XY', AllLandings: 1, DayLandingsFullStop: 1, HobbsEnd: 3020.0 },
  { Date: '2026-11-02', AircraftID: 'N123AB', AllLandings: 1, NightLandingsFullStop: 1, HobbsEnd: 1613.0, PilotComments: 'line one\nline two' },
  { Date: '2026-11-20', AircraftID: 'n123ab', AllLandings: 2, DayLandingsFullStop: 2, HobbsEnd: 1614.6 },
];
const r = ff.importForeFlight(file(flights), { tail: 'N123AB' });
check('every flight is read, past the column-type row and the aircraft table', r.flights === 5 && r.newest === '2026-11-20');
check('Hobbs is the highest ending Hobbs for this aircraft only', r.hobbs && r.hobbs.value === 1614.6 && r.hobbs.date === '2026-11-20');
check('flight review is due at the end of the 24th month', r.review && r.review.date === '2025-03-14' && r.review.due === '2027-03-31' && r.items[0].name === 'Flight review' && r.items[0].dueDate === '2027-03-31');
// newest first: Nov 20 (2), Nov 2 (1) -> the third landing back is on Nov 2, so current through Jan 31, 2027
check('passenger currency runs 90 days from the flight with the third landing back', r.items[1].name === 'Passengers' && r.items[1].dueDate === '2027-01-31' && !r.items[1].none);
check('one night landing is not night current', r.items[2].name === 'Night passengers' && r.items[2].none && r.items[2].dueDate === '');
const n = ff.importForeFlight(file(flights.concat([{ Date: '2026-12-01', AircraftID: 'N9XY', AllLandings: 2, NightLandingsFullStop: 2 }])), { tail: 'N123AB' });
check('three night full-stop landings make night currency', n.items[2].dueDate === '2027-01-31' && !n.items[2].none);
const us = ff.importForeFlight(file([{ Date: '11/20/2026', AircraftID: 'N123AB', AllLandings: 3, HobbsEnd: '1,614.6' }]), { tail: 'N123AB' });
check('month/day/year dates and a comma in a number are read', us.newest === '2026-11-20' && us.hobbs.value === 1614.6 && us.items.length === 2 && us.notes.length === 1);
const other = ff.importForeFlight(file(flights), { tail: 'N555' });
check('no Hobbs is taken from another aircraft', other.hobbs === null && other.notes.some(t => /N555/.test(t)));
let threw = ''; try { ff.importForeFlight('a,b\n1,2\n', {}); } catch (e) { threw = e.message; }
check('a file that is not a ForeFlight export is refused', /not a ForeFlight/.test(threw));
threw = ''; try { ff.importForeFlight(file([]), {}); } catch (e) { threw = e.message; }
check('an export with no flights is refused', /no flights/.test(threw));
check('end of month across a year end and a leap year', ff.endOfMonthAfter('2026-12-15', 12) === '2027-12-31' && ff.endOfMonthAfter('2026-02-10', 24) === '2028-02-29');
console.log(failed ? failed + ' check(s) failed' : 'All ForeFlight import checks passed');
process.exit(failed ? 1 : 0);
