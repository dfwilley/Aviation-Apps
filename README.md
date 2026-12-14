# Aviation Apps

N721NE and flying-related apps, kept together in one place. Each app lives in its own folder.

| App | Folder | Kind | How to get it |
|---|---|---|---|
| Hangar Voice Log | `hangar-voice-log/` | Native iPhone | The `.ipa` on the Releases page with Sideloadly (see `hangar-voice-log/INSTALL.md`) |
| Homebuilt W&B (weight and balance) | `weight-and-balance/` | Native iPhone and web | TestFlight, the `.ipa` on the Releases page, or the web app: https://dfwilley.github.io/Aviation-Apps/weight-and-balance/web/ |
| Cruise Perf | `cruise-performance/` | Native iPhone | TestFlight, or for Sideloadly: Actions → *Cruise Perf - build iPhone app (run by hand)* → Run workflow |
| Electrical System | `electrical-system/` | Native iPhone | The `.ipa` on the Releases page, installed with Sideloadly |
| Engine Ear | `engine-ear/` | Native iPhone | [iPhone .ipa](https://github.com/dfwilley/Aviation-Apps/releases/download/engine-ear-latest/EngineEar.ipa), installed with Sideloadly |
| RV CAD Catalog | `rv-cad-catalog/` | Native iPhone | [iPhone .ipa](https://github.com/dfwilley/Aviation-Apps/releases/download/rv-cad-catalog-latest/RVCADCatalog.ipa), installed with Sideloadly |
| Fuel Planner | `fuel-planner/` | Web app | https://dfwilley.github.io/Aviation-Apps/fuel-planner/ |
| N721NE To Do List | `N721NE-To-Do-List/` | Web app | https://dfwilley.github.io/Aviation-Apps/N721NE-To-Do-List/ |
| Explain This Airplane | `explain-this-airplane/` | Web app | https://dfwilley.github.io/Aviation-Apps/explain-this-airplane/ |
| KTUS Greenie Board | `greenie-board/` | Web app, plus an iPhone app (`greenie-board/ios/`) for Sideloadly | https://dfwilley.github.io/Aviation-Apps/greenie-board/ · [iPhone .ipa](https://github.com/dfwilley/Aviation-Apps/releases/download/greenie-board-latest/GreenieBoard.ipa) |
| Engine Trend Monitor | `engine-trends/` | Web app | https://dfwilley.github.io/Aviation-Apps/engine-trends/ |
| Page Keeper | `page-keeper/` | Add-on for Chrome, Edge or Firefox on the PC | [PageKeeper.zip](https://github.com/dfwilley/Aviation-Apps/releases/download/page-keeper-latest/PageKeeper.zip) for Chrome and Edge, installed by the steps in `page-keeper/README.md`; [PageKeeper-Firefox.zip](https://github.com/dfwilley/Aviation-Apps/releases/download/page-keeper-latest/PageKeeper-Firefox.zip) for Firefox, steps in `page-keeper/FIREFOX.md` |
| Hangar Board | `hangar-board/` | ESP32 e-paper board | Installer page: https://dfwilley.github.io/Aviation-Apps/hangar-board/ |

## Builds

The build setups are in `.github/workflows/`. Each one runs only when files in its own app folder change, so editing one app doesn't rebuild the others. Release tags start with the app's folder name (for example `hangar-voice-log-build-12`).

The TestFlight uploads need four repository secrets: `ASC_KEY_ID`, `ASC_ISSUER_ID`, `ASC_KEY_P8`, `APPLE_TEAM_ID`.

## Help pages

Hangar Voice Log's privacy and help pages (linked from the app's Settings) are `hangar-voice-log/privacy.html` and `hangar-voice-log/support.html`, served at https://dfwilley.github.io/Aviation-Apps/hangar-voice-log/.

## History

These apps used to be separate repositories (Hangar-Voice-Log, Hangar-Board, Weight-And-Balance, Cruise-Performance, Fuel-Planner). Their full commit history was brought over.
