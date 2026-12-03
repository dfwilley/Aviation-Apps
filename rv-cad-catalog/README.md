# RV CAD Catalog

An iPhone app for finding reusable RV fabrication models: jigs, mounts, shop organizers, printable tools and CAD models that other builders have already drawn. It does three things:

- **Catalog.** A starter list of 20 known-good places and models (the Van's Air Force 3D printing list, an RV-14 tank cradle, torque tube drill guides, a dimple die holder, Van's own panel CAD models, and so on). Search it, or filter by kind, aircraft, favorites or status. Tap an entry to read what it is and open its page.
- **Search.** Type what you need once ("cleco holder", "pitot cover") and tap a site. Printables, MakerWorld, Thingiverse, Thangs, GrabCAD, Cults3D, the Van's Air Force forum or the whole web opens in Safari with the search already run.
- **My finds.** When you find a good one, copy its address in Safari and tap **+** to keep it. Every entry, yours or the catalog's, can be starred and given a status (Want to make, Made it, Made it and it works, Didn't work out) and your own notes, such as print settings and what fit.

Installed with Sideloadly only. Shows on the phone as "RV CAD". Bundle ID `com.dfwilley.rvcadcatalog`.

## Status

Built December 3, 2026. Not yet tried on the phone.

**About the links.** The starter entries point to other people's pages, which can move or disappear. Every address in the catalog came from a web search on December 3, 2026, but the pages themselves could not be opened and read from the build session, so the descriptions are from the search summaries. Five entries open a search for the item's name instead of its exact page, because the exact address wasn't confirmed; the app says so on those entries. If a link is dead, use the Search tab.

**Before you print.** Printed and home-made parts are shop aids. Whether anything belongs on or in the airplane is the builder's decision. Check a model's dimensions against the plans before relying on it.

## Adding entries without reinstalling

The starter catalog is the file `RVCADCatalog/catalog.json`. It ships inside the app, and it is also published on the website. Each time the app opens (and when you pull down on the list, or tap "Check for new entries" under About) it looks for a newer copy and uses it. So Claude can add entries by editing that file and raising its `version` number; they show up on the phone with no new install. With no internet the app uses the copy it already has.

## What is saved

Your finds, favorites, statuses and notes are kept in a file on the phone (`rv-cad-catalog-mine.json` in the app's Documents). About has a button to save a backup copy. Nothing is sent anywhere; the only thing the app downloads is the catalog file.

## Building

XcodeGen from `project.yml`. `.github/workflows/rv-cad-catalog-build.yml` runs the tests on every branch that touches this folder, and on `main` it then publishes the unsigned `RVCADCatalog.ipa` to the fixed release `rv-cad-catalog-latest`, so the download link never changes:

https://github.com/dfwilley/Aviation-Apps/releases/download/rv-cad-catalog-latest/RVCADCatalog.ipa

The release title carries the build number, which the app also shows under About.

## Tests

`RVCADCatalogTests/CatalogTests.swift` runs on an iPhone simulator in GitHub Actions (it needs a Mac). It checks that the shipped catalog reads, that every entry is complete with an https link and no repeated ids, that each site's search address is built and encoded correctly, the filtering and sort order, that a downloaded catalog is used only when it is newer, and that finds and marks are saved and read back.

## Files

| File | What it holds |
|---|---|
| `RVCADCatalog/catalog.json` | The starter catalog. Raise `version` whenever it changes. |
| `RVCADCatalog/CatalogModels.swift` | Entries, filtering, the list of search sites and how their addresses are built. Uses nothing from the phone, so the tests can run it. |
| `RVCADCatalog/CatalogStore.swift` | Loads the catalog, checks the website for a newer one, and saves the owner's finds and marks. |
| `RVCADCatalog/CatalogView.swift`, `ItemDetailView.swift`, `AddFindView.swift` | The Catalog tab. |
| `RVCADCatalog/SearchView.swift`, `SettingsView.swift` | The Search and About tabs. |
