// Checks the content in cards.js. Run: node explain-this-airplane/test.js
// - every card has a topic, a plain explanation and at least one POH fact
// - every fact names a POH section and carries its source text
// - every number in a fact also appears in that fact's source text
// - mph conversions in the plain text match the knots they come from
const fs = require("fs");
const path = require("path");
const window = {};
new Function("window", fs.readFileSync(path.join(__dirname, "cards.js"), "utf8"))(window);

let fails = 0, checked = 0;
function bad(msg) { fails++; console.log("FAIL: " + msg); }

const topics = new Set(window.TOPICS.map(t => t.k));
const ids = new Set();
const norm = s => s.replace(/[–—]/g, "-").replace(/−/g, "-");
const nums = s => (norm(s).match(/-?\d[\d,]*(\.\d+)?/g) || []).map(n => n.replace(/,/g, ""));

for (const c of window.CARDS) {
  if (ids.has(c.id)) bad("repeated card id " + c.id);
  ids.add(c.id);
  if (!topics.has(c.t)) bad(c.id + ": unknown topic " + c.t);
  if (!c.title || !c.plain) bad(c.id + ": missing title or plain text");
  if (!c.facts || !c.facts.length) bad(c.id + ": no POH facts");
  for (const f of c.facts || []) {
    checked++;
    if (!f.s) bad(c.id + ": fact with no POH section: " + f.f);
    if (!f.src) { bad(c.id + ": fact with no source text: " + f.f); continue; }
    const have = new Set(nums(f.src));
    for (const n of nums(f.f)) {
      const plain = n.replace(/^-/, "");
      if (!have.has(n) && !have.has(plain)) bad(c.id + ": number " + n + " in \"" + f.f + "\" is not in its POH source text");
    }
  }
}

// Knots-to-mph spot checks of the plain text (1 knot = 1.15078 mph, rounded).
const mph = kt => Math.round(kt * 1.15078);
const conv = [
  ["lights", 80, 92], ["glide", 84, 97], ["slow", 47, 54], ["slow", 51, 59],
  ["slow", 61, 70], ["slow", 66, 76], ["cruise", 178, 205]
];
for (const [id, kt, shown] of conv) {
  const c = window.CARDS.find(x => x.id === id);
  if (mph(kt) !== shown) bad(id + ": " + kt + " knots is " + mph(kt) + " mph, test expects " + shown);
  if (!c.plain.includes(String(shown))) bad(id + ": plain text does not show " + shown + " mph");
}

console.log(window.CARDS.length + " cards, " + checked + " POH facts checked" + (fails ? ", " + fails + " problem(s)" : ", all good"));
process.exit(fails ? 1 : 0);
