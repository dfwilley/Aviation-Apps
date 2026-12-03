# Engine Ear

An iPhone app for N721NE. The phone listens to the engine and prop during the runup and works out the RPM from the sound, so you can:

- **cross-check the tach** (type what the tach shows and see the difference),
- **see each ignition drop as a number** (tap BOTH, then each ignition alone), and
- **keep a baseline** so a drop that has changed stands out.

It is a cross-check, not an instrument. The tach, the engine monitor and the engine maker's limits are what count. The app sets no pass or fail limits of its own.

Installed with Sideloadly only (owner's instruction, December 3, 2026). Shows on the phone as "Engine Ear". Bundle ID `com.dfwilley.engineear`.

## Status

Built December 3, 2026. The math is tested on made-up engine sounds only. **It has not yet been tried on the real airplane.** Real engine sound is messier than the test sounds, so expect the first runup to show whether it needs tuning. If the RPM reads wrong, use Settings, "Record a 20-second test clip", note what the tach showed, and send both to Claude.

## How to use it

1. Open the app before the runup and put the phone somewhere it won't slide (a pocket or the seat is fine). It uses the phone's own microphone, never a headset's.
2. At runup RPM the big number should settle near the tach reading. Optionally type the tach reading in "Tach shows".
3. With both ignitions on and the RPM steady, tap **BOTH**. It listens for about 3 seconds.
4. Select ignition 1 only, let it settle, tap **ON 1**. Back to both, then the same for **ON 2**.
5. Read the two drops and the difference between them. Tap **Save this run** to keep it.

The first three saved runs become the baseline (starred in History). After that, a drop that is 25 RPM or more away from the baseline shows in orange. The 25 can be changed in Settings; it is a "something changed" notice, not a limit. Star or un-star runs in History to choose which ones count as normal.

## How it works

A running engine and prop make a hum built from one base note and its overtones. The base note is how many exhaust pulses or blade passes happen each second. A 4-cylinder engine fires twice per turn of the crankshaft and a 2-blade prop passes twice per turn, so the base note in Hz times 30 is the RPM (1,800 RPM is a 60 Hz hum).

Four times a second the app takes the last 1.4 seconds of sound, finds which pitches stand clear of the background noise, and picks the RPM whose base note and overtones explain them. It shows a number only when at least three overtones stand well clear.

**Half or double.** A hum that fits 1,800 RPM also fits 900, and sometimes 3,600, so sound alone can occasionally land on half or double the true number. The app has a rule for choosing, but if a tach reading is typed in, it only looks within 20% of that reading, which removes the doubt. The tach reading is used for nothing else, so the cross-check stays honest to within that 20%.

**Engine and prop settings.** Set for N721NE: 4 cylinders, 2 blades (Hartzell 74 inch constant-speed). Other combinations are in Settings. A 3-blade prop on a 4-cylinder engine is less proven: the test sounds read correctly at runup RPM but not at idle.

## What is saved

Runs are kept in a file on the phone (`engine-ear-runs.json` in the app's Documents). History has a Share button that sends them as a spreadsheet (CSV) file. Sound is analyzed on the phone and thrown away; nothing is recorded except a test clip you ask for, and nothing is sent anywhere.

## Building

XcodeGen from `project.yml`. `.github/workflows/engine-ear-build.yml` runs the tests on every branch that touches this folder, and on `main` it then publishes the unsigned `EngineEar.ipa` to the fixed release `engine-ear-latest`, so the download link never changes:

https://github.com/dfwilley/Aviation-Apps/releases/download/engine-ear-latest/EngineEar.ipa

The release title carries the build number, which the app also shows in Settings, under About.

## Tests

`EngineEarTests/` runs on an iPhone simulator in GitHub Actions (it needs a Mac).

- `RPMEstimatorTests.swift` makes engine sounds of known RPM (700 to 2,700), runs them through the same path the app uses, and checks the reading is within 5 RPM. It also checks a 60 RPM drop reads as 60, that hiss and silence give no reading, and that a tach hint settles a half-or-double case.
- `RunModelTests.swift` checks the drop, baseline and capture arithmetic against hand-worked numbers.

## Files

| File | What it holds |
|---|---|
| `EngineEar/RPMEstimator.swift` | The RPM-from-sound math. Uses nothing from the phone, so the tests can run it. |
| `EngineEar/AudioListener.swift` | The microphone, and the 20-second test clip. |
| `EngineEar/RunModels.swift` | A saved run, the baseline, the capture rule and the saved-runs file. |
| `EngineEar/RunupView.swift` | The main screen. |
| `EngineEar/HistoryView.swift`, `SettingsView.swift` | The other two tabs. |
