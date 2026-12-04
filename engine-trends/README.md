# Engine Trend Monitor

N721NE's engine numbers from one flight to the next: cylinder head and exhaust temperatures, oil pressure and temperature, bus voltage and fuel flow, each taken in steady cruise. It points out anything that has moved from your normal.

Open it at https://dfwilley.github.io/Aviation-Apps/engine-trends/

## How to use it

1. Copy the `GRT FDL yyyymmdd hhmmss.CSV` files from the HXr's USB stick to the computer (or to Dropbox for the phone). The HXr writes one each time it is switched on. These are not the `DEMO-....LOG` files the Greenie Board reads; if you pick one of those by mistake the page says so.
2. Open the page, press **Choose HXr engine data files**, and pick as many as you like. A flight already loaded is not counted twice.
3. Each flight becomes one point on every chart. The box at the top says whether anything moved on the latest flight. Tap a flight in the list for its own page.

The files are read in the browser. Nothing is uploaded. The page keeps a short summary of each flight (no positions) in that browser only; **Settings and backup** has buttons to save and load a backup file, which is also how to move the flights to another device.

## What it does with a recording

The file has one row a second. The page uses these columns: Date, Time, Pressure Altitude, Indicated Airspeed, OAT, RPM1/N1, CHT1-6, EGT1-6, Fuel Flow, Oil Temp, Oil Pressure, Hourmeter, EIS Volts and Internal MAP (manifold pressure). Temperatures are shown as the HXr recorded them, which on N721NE is degrees Fahrenheit.

**Steady cruise.** It finds the longest stretch where the airplane was above 70 knots and 1,800 RPM, and over the previous two minutes RPM stayed within 50, manifold pressure within 0.6 inches and altitude within 200 ft. It then skips two more minutes so the temperatures have caught up. The cruise numbers are the middle (median) values over what is left, which must be at least a minute. A flight with no such stretch, such as pattern work, is listed with its highest and lowest readings but is not trended.

**Against the other cylinders.** A hot day or a higher power setting warms every cylinder, so raw temperatures go up and down for reasons that have nothing to do with the engine's health. Each cylinder is therefore compared with the average of all the cylinders on the same flight. The **Actual** button shows the raw temperatures instead.

**Baseline.** Your normal is the first five flights that have a steady cruise, or the flights you mark with a star. Each number's baseline is the middle value across those flights. Nothing is pointed out until there are three.

**What gets pointed out.** A flight is marked **Look** when a number is this far or more from the baseline:

| Number | Amount |
|---|---|
| A cylinder head temperature, against the other cylinders | 15 °F |
| An exhaust gas temperature, against the other cylinders | 40 °F |
| Oil pressure in cruise | 8 psi |
| Oil temperature above outside air temperature | 15 °F |
| Bus voltage in cruise | 0.4 V |

These amounts were chosen by Claude as starting points and can be changed in Settings. They are not limits from Lycoming, Van's or the POH. "Look" means only that something moved; the airplane's own limits and the HXr's alarms are what count in the air.

Fuel flow and the hottest cylinder head temperature of the whole flight are charted but never marked, because they depend on how the flight was flown.

## Limits

- When this was built it had only been run on made-up recordings in the real file's column layout. The first real files are the test: check a flight's cruise numbers against what you remember seeing on the HXr.
- Exhaust temperatures shift with the mixture setting, so a flight leaned differently can be marked Look with nothing wrong.
- Comparing flights at very different power settings is less exact for oil pressure and oil temperature. The flight list shows the RPM, manifold pressure and altitude each cruise was taken at.
- The first flights of a new engine are not a good normal. Once it has settled, star the flights you trust.
- Only the longest steady stretch of each flight is used.

## Files

| File | What it is |
|---|---|
| `index.html` | The page and its charts |
| `trend.js` | Reads the recording, finds the cruise, works out the baseline and the watch list |
| `test.js` | Tests: `node test.js`. Builds made-up recordings and checks the answers |

The owner's real recordings are personal flight data and are not in this repository.
