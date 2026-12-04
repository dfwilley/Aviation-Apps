# Handoff note for Claude Code: Aviation-Apps

Read this first, then `README.md` and the README inside the app folder you are working on. This note covers what those files don't: how the owner works, how changes reach his phone, and the traps.

## The owner and how to work with him

- The owner is a pilot and aircraft builder, not a programmer. Claude writes all the code. Explain things in plain language and define technical terms.
- He has a Windows PC and an iPhone. **There is no Mac.** Everything Apple-related is built on GitHub's cloud Macs (GitHub Actions). Never suggest opening Xcode.
- He has a paid Apple Developer account. Apps reach the phone by TestFlight (preferred) or by Sideloadly on the PC.
- Lead with the result, then limitations. Make low-risk decisions without asking. Ask first before deleting files, publishing anything new, spending money, or any change that can't be undone.
- Keep changes focused on what was asked. Don't add dependencies unless the task needs them.
- Commit messages follow the existing pattern: `App name: what changed, in plain words` (see `git log`).

## What is in this repository

All apps are for one aircraft, N721NE, a Van's RV-14.

| Folder | What it is | How it is built |
|---|---|---|
| `hangar-voice-log/` | Native iPhone app (SwiftUI). Voice notes become draft maintenance logbook entries. Shows on the phone as "Hangar Log". Bundle ID `com.dfwilley.hangarvoicelog` | XcodeGen from `project.yml` |
| `weight-and-balance/` | "Homebuilt W&B": native iPhone app (SwiftUI) for any registration, with RV model defaults, plus a matching web app in `web/`. Bundle ID `com.dfwilley.weightandbalance` | XcodeGen from `project.yml` |
| `cruise-performance/` | Native iPhone app (SwiftUI), "Cruise Perf". Bundle ID `com.n721ne.cruise` | Checked-in Xcode project in `ios/` (no XcodeGen) |
| `electrical-system/` | Native iPhone app (SwiftUI), "N721NE Elec". Live diagram of the electrical system with power paths and battery life. Bundle ID `com.dfwilley.electricalsystem` | XcodeGen from `project.yml` |
| `engine-ear/` | Native iPhone app (SwiftUI), "Engine Ear". Listens to the engine and prop during the runup, works out RPM from the sound, shows each ignition drop as a number and keeps a baseline. Bundle ID `com.dfwilley.engineear` | XcodeGen from `project.yml` |
| `rv-cad-catalog/` | Native iPhone app (SwiftUI), "RV CAD Catalog" (shows on the phone as "RV CAD"). A starter catalog of reusable RV jigs, mounts, shop organizers, printable tools and CAD models, one-tap searches of the model sites, and the owner's own finds with status and notes. Bundle ID `com.dfwilley.rvcadcatalog` | XcodeGen from `project.yml` |
| `fuel-planner/` | Web app, plain HTML and JavaScript, no build step | GitHub Pages |
| `N721NE-To-Do-List/` | Web app, one HTML file, no build step. A checklist of flight and ground test points, inspection items and records fixes. The list itself is shared by every connected device from a private repository | GitHub Pages |
| `explain-this-airplane/` | Web app, plain HTML and JavaScript, no build step. Passenger explanations of N721NE built from POH Rev 1.11; every fact carries its POH section and source text | GitHub Pages; `node explain-this-airplane/test.js` runs in `explain-this-airplane-test.yml` |
| `greenie-board/` | Web app, "KTUS Greenie Board", plain HTML and JavaScript, no build step. Reads the GRT HXr's raw `DEMO-....LOG` recordings in the browser, finds each touchdown and grades it LSO-style. Each browser keeps its own board. `ios/` wraps the same page in an iPhone app (bundle ID `com.dfwilley.greenieboard`) | GitHub Pages; `node greenie-board/test.js` runs in `greenie-board-test.yml`. The iPhone app is built by `greenie-board-ipa.yml` (XcodeGen from `ios/project.yml`) and published on every `main` push to the fixed release `greenie-board-latest` |
| `engine-trends/` | Web app, "Engine Trend Monitor", plain HTML and JavaScript, no build step. Reads the HXr's `GRT FDL ....CSV` engine data files in the browser, takes each flight's numbers in steady cruise and points out what has moved from a baseline. Each browser keeps its own flights | GitHub Pages; `node engine-trends/test.js` runs in `engine-trends-test.yml` |
| `hangar-board/` | Arduino firmware for an e-paper status board (ESP32, ESP32-S3 or Raspberry Pi Pico W), plus a web installer page | Arduino IDE, or `hangar-board-build.yml` on GitHub; compiled firmware files are checked in under `firmware/` |

`index.html` at the top is the GitHub Pages landing page (https://dfwilley.github.io/Aviation-Apps/).

## How a change reaches the phone

**A push to `main` is a release.** There is no staging step.

- Each app has workflows in `.github/workflows/` that run only when files in that app's folder change.
- Weight & Balance and Cruise Perf each have an `...-testflight.yml` workflow. Any push to `main` that touches the app's folder builds, signs and uploads a new build to TestFlight, and it installs on the testers' phones automatically.
- **Hangar Voice Log is Sideloadly only** (owner's instruction, November 28, 2026: no more TestFlight versions). Its TestFlight workflow is switched off (manual start only); don't turn it back on or upload it unless he asks. A push to `main` that touches its folder publishes a new unsigned `.ipa` on the Releases page (tag `hangar-voice-log-build-N`); give him that link after each change.
- **Electrical System is Sideloadly only.** The owner does not want it in App Store Connect or TestFlight at all (November 26, 2026). Its TestFlight workflow is switched off (manual start only); don't turn it back on or upload it unless he asks. A push to `main` publishes its unsigned `.ipa` on the Releases page.
- **Engine Ear is Sideloadly only** (owner's instruction, December 3, 2026). It has no TestFlight workflow; don't add one or put it in App Store Connect unless he asks. A push to `main` that touches its folder replaces the unsigned `.ipa` on the fixed release `engine-ear-latest`, so the download link never changes (https://github.com/dfwilley/Aviation-Apps/releases/download/engine-ear-latest/EngineEar.ipa). The release title carries the build number, the same one the app shows in Settings under About; tell him the new build number after each change.
- **RV CAD Catalog is Sideloadly only** (owner's instruction, December 3, 2026). It has no TestFlight workflow; don't add one or put it in App Store Connect unless he asks. A push to `main` that touches its folder replaces the unsigned `.ipa` on the fixed release `rv-cad-catalog-latest` (https://github.com/dfwilley/Aviation-Apps/releases/download/rv-cad-catalog-latest/RVCADCatalog.ipa). The release title carries the build number, the same one the app shows under About; tell him the new build number after each change. The app also downloads `rv-cad-catalog/RVCADCatalog/catalog.json` from GitHub Pages each time it opens, so a new catalog entry reaches the phone with no reinstall as long as the file's `version` number is raised.
- The TestFlight workflow for Weight & Balance **does not run the tests** (the same is true of Hangar Voice Log's switched-off one). The tests run in the separate `...-build.yml` workflows, so a change with failing tests can still be uploaded. Check the test run before calling work finished. Cruise Perf is the exception: its TestFlight workflow runs the math check first.
- TestFlight build numbers are the workflow run number plus 1000; don't set them by hand. Hangar Voice Log's Sideloadly file uses the build workflow's run number, the same number as in its release name ("Hangar Log build N"), and the app shows it in Settings under About.
- Signing uses four repository secrets: `ASC_KEY_ID`, `ASC_ISSUER_ID`, `ASC_KEY_P8`, `APPLE_TEAM_ID`. Never print or log them. The helper scripts are `hangar-voice-log/tools/asc_precheck.py` and `asc_signing.py`.
- Unsigned `.ipa` files for Sideloadly are published on the Releases page with tags that start with the app's folder name.
- The web pages (Fuel Planner, the N721NE To Do List, the Hangar Board installer, Hangar Log's privacy and support pages) go live on GitHub Pages as soon as they are pushed.

For anything larger than a small fix, work on a branch and merge to `main` only when it is ready, because the merge is what ships it.

**Standing instruction from the owner (November 14, 2026): once the tests pass on the branch, merge to `main` without asking.** Then confirm the `main` builds went through. Still ask first if the tests fail, if a test expectation or a flight number had to change, or if the change publishes something new.

## Tests and checks

- Greenie Board: `node greenie-board/test.js` (runs anywhere, no Mac needed). It builds made-up recordings and checks the grades. The owner's real log files are personal flight data: test against them locally, never commit them.
- Engine Trend Monitor: `node engine-trends/test.js` (runs anywhere). It builds made-up recordings in the real column layout and checks the cruise numbers and the watch list. The owner's real `GRT FDL` files are personal flight data: never commit them.
- Hangar Voice Log: `HangarVoiceLogTests/` (logbook entry wording).
- Weight & Balance: `WeightAndBalanceTests/` checks results against the web app's numbers. `web/wb-core.js` and `WBModel.swift` hold the same math and model defaults; change both together and run `node web/test.js`. Model defaults come from Van's weight and balance quick-reference sheets (sources listed in `weight-and-balance/README.md`).
- Cruise Perf: `cruise-performance/ios/ModelCheck/` compares the Swift math with `expected.json`, which was produced by the web app's own code.
- Electrical System: `ElectricalSystemTests/` checks power paths and battery times against hand-worked numbers, and `ElectricalSystemUITests/` runs the app on a simulator and touches the diagram. Its build workflow runs the tests on every branch, and on `main` it runs them before publishing the `.ipa`.
- Engine Ear: `EngineEarTests/` makes engine sounds of known RPM and checks the reading, plus the drop and baseline arithmetic. Its build workflow runs the tests on every branch, and on `main` it runs them before publishing the `.ipa`.
- RV CAD Catalog: `RVCADCatalogTests/` checks the shipped catalog (complete entries, https links, no repeated ids), the search addresses, filtering, and saving. Its build workflow runs the tests on every branch, and on `main` it runs them before publishing the `.ipa`.
- These need a Mac, so they run in GitHub Actions, not locally on Linux or Windows. To test before merging, push to a branch and run the build workflow by hand on that branch (it has a "Run workflow" button).

## Things that are easy to get wrong

- **The numbers matter.** Weight & Balance and Cruise Perf are flight-planning aids, and Electrical System is an in-flight reference. Do not change limits, arms, weights, performance math or the test expectations unless the owner asks for that specific change. If a test disagrees with the code, stop and ask; don't edit the expected values to make it pass.
- **Hangar Log's data comes from outside this repository.** A daily Claude scheduled task (set up in the Claude app, not here) runs `hangar-voice-log/tools/make_hangar_data.py` against the owner's Access maintenance database and saves a `Hangar Log Data <date>.json` file in his Dropbox. The app reads the newest file from a folder the owner picks. Finished entries are written to `Claude Logbook Import.txt` in that folder for an Access import routine. If you change the JSON layout or the import file layout, the app, the Python tool and the Access side must all change together. Tell the owner, because the scheduled task and Access are his to update.
- The Access database is read-only to all of this code. Keep it that way.
- Hangar Log has a demo mode (`-demo` launch argument, fictional aircraft N512PT) used only for screenshots. Don't let demo data show in normal use.
- Hangar Log was submitted to the App Store once and rejected (see `hangar-voice-log/INSTALL.md`). The owner now installs it with Sideloadly only. Don't resubmit or change App Store settings unless asked.
- Hangar Board: after editing anything in `hangar-board/HangarBoard/web/`, run `python3 tools/embed.py` to regenerate `web_assets.h`. `hangar-board-build.yml` compiles the firmware for all three boards on every push that touches it and, on a work branch, commits the new Pico W file (`firmware/hangarboard-picow.uf2`) back to that branch, so pull before pushing again. The ESP32 `.bin` files are not updated automatically: take them from the workflow run's saved files or compile in the Arduino IDE, then check them in. The board can read the Hobbs time from the owner's MyFlightbook logbook (read-only). `hangar-board/mfb.html` is the address registered with MyFlightbook as the callback, so don't rename or move it. Keep the board's requests to MyFlightbook rare (it asks every six hours), and never test against the live MyFlightbook site from a session. The board can also fetch its maintenance list from a Hangar Board Data file in a private GitHub repository of the owner's, using a link and a read-only access key pasted on the settings page; never put that key or the file's contents in this repository. With the same link and key the board also reads the To Do List's `list.json` from that repository for its To Do page (read-only; it never writes there). The daily scheduled task writes that file with `make_hangar_data.py --board`, whose due-date rules must match `hangar-board/HangarBoard/web/dbimport.js`.
- **The To Do List's data is not in this repository.** It is `list.json` in the owner's private repository `dfwilley/N721NE-To-Do-Data`, which holds nothing else. The page reads and saves that file through GitHub from each device where the owner has pasted an access key, and a device without a key shows only its own copy. The key is limited to that repository on purpose; never point the page back at this repository or ask for a key that can reach it. To check off, add or edit an item from a Claude session, that repository has to be added to the session: edit `list.json` and set the item's `updated` to the current time in milliseconds, because the newest `updated` wins when devices merge. To remove an item, delete it and add its id with a time to `deleted`, or a device will put it back. The `SEED` and `DONE_UPDATES` lists inside `index.html` are only the starting list for a browser that has never connected; don't add new items there, because this repository is public.
- Engine Ear's listening math has only been tested on made-up sounds until the owner reports back from a real runup. If he sends a test clip (Settings has a button that records 20 seconds), tune `RPMEstimator.swift` against it locally and never commit the clip. The app is a cross-check and sets no pass or fail limits; don't add any unless he asks.
- RV CAD Catalog's entries link to other people's pages. Only add an address that a search or the owner has actually given you; never make one up. If the exact page isn't known, add the entry with `linkIsSearch` set to true and a search address, as five of the starter entries do. The model sites were not reachable from the session that built it, so the starter descriptions come from search summaries.
- Engine Trend Monitor's "Look" amounts (15 degrees for a cylinder head, 40 for an exhaust, 8 psi of oil pressure and so on) are Claude's starting points, not engine limits. Don't present them as limits, and don't add pass or fail limits unless the owner asks. It had only been run on made-up recordings when built (the session could not download his files), so treat his first report from real files as the test.
- Explain This Airplane quotes the POH. Only change a fact when the POH changes, keep its `src` text matching the book, and update the revision in `cards.js`. The test checks every number in a fact against its source text.
- Fuel Planner's prices are a fixed snapshot (dated in its README). They do not update themselves.
- This repository is public. Never commit personal data, the Access database, Dropbox contents, or anything secret.

## Background

These apps were separate repositories until November 5, 2026 (Hangar-Voice-Log, Hangar-Board, Weight-And-Balance, Cruise-Performance, Fuel-Planner). Their history was brought over. The old standalone Hangar-Board repository still exists; this folder is the current copy.

The owner keeps a running list of app ideas in the Claude app. New apps for the airplane belong in this repository, each in its own folder with its own workflows.
