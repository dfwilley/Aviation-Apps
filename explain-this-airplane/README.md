# Explain This Airplane

A phone web app that explains N721NE to passengers in everyday words. Every card has a plain-language explanation, then **What the airplane's handbook says**: the facts it rests on, each tagged with its POH section.

Live: https://dfwilley.github.io/Aviation-Apps/explain-this-airplane/

## Source

All facts come from the N721NE Pilot's Operating Handbook, **Revision 1.11 (November 23, 2026)**. The explanations are plain-language summaries written from those facts, not POH text. One calculation (useful load with full fuel) uses 6 lb per gallon for avgas, which is a standard figure, not a POH figure, and the card says so.

## Files

| File | What it is |
|---|---|
| `cards.js` | All content: topics, cards, the POH facts with section and source text, the pre-flight briefing list |
| `index.html` | The app (no build step) |
| `sw.js` | Offline copy. Raise `VERSION` whenever any file changes |
| `test.js` | `node test.js`: every fact must name a POH section and carry its source text, every number in a fact must appear in that source text, and the knots-to-mph conversions must be right |

## When the POH changes

1. Update `window.SOURCE` (revision and date) in `cards.js`.
2. Update the affected facts and their `src` text, and the explanations that use those numbers.
3. Run `node test.js`, raise `VERSION` in `sw.js`, push.

The **For Dale: source check** page lists every fact next to its source text so the owner can tick each one off against the book. Ticks are stored on that device only and reset when the revision changes.
