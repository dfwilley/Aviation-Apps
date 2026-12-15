// Page Keeper checks. Run with: node page-keeper/test.js
// Everything here is made up; no real page, key or Claude service is used.
"use strict";
const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const Core = require("./core.js");

let passed = 0;
const waiting = [];
function test(name, fn) {
  waiting.push(Promise.resolve().then(fn).then(() => { passed++; }, (e) => { console.error("FAILED: " + name + "\n  " + (e && e.stack || e)); process.exitCode = 1; }));
}
const here = (f) => path.join(__dirname, f);
const LONG = "The fuel selector has three positions: left, right and off. ".repeat(5);

// ---------- small rules ----------
test("every different address is its own page", () => {
  assert.strictEqual(Core.normUrl(" https://example.com/a/#top "), "https://example.com/a/#top");
  const pages = { p1: { id: "p1", url: "https://example.com/app#/one" } };
  assert.strictEqual(Core.findByUrl(pages, "https://example.com/app#/one").id, "p1");
  assert.strictEqual(Core.findByUrl(pages, "https://example.com/app#/two"), null);
  assert.strictEqual(Core.findByUrl(pages, "https://example.com/app"), null);
  assert.strictEqual(Core.findByUrl(pages, "https://example.com/app?x=1#/one"), null);
  assert.strictEqual(Core.site("https://www.example.com/a"), "example.com");
});

test("text is tidied and long text is cut with a flag", () => {
  assert.strictEqual(Core.cleanText("  a \t b \r\n\r\n\r\n\r\n c  "), "a b\n\nc");
  const big = "x".repeat(Core.MAX_CHARS + 5);
  const c = Core.clip(big);
  assert.strictEqual(c.text.length, Core.MAX_CHARS);
  assert.strictEqual(c.truncated, true);
  assert.strictEqual(Core.clip("short").truncated, false);
});

test("a highlighted part is used only when it is long enough", () => {
  assert.strictEqual(Core.prepare({ url: "https://e.com", title: "T", text: LONG, selection: "few words" }).selection, false);
  const p = Core.prepare({ url: "https://e.com", title: "T", text: LONG, selection: "s".repeat(250) });
  assert.strictEqual(p.selection, true);
  assert.strictEqual(p.text.length, 250);
});

test("the request names the model, asks for the fixed answer shape and carries the page", () => {
  const body = Core.buildRequest({ url: "https://e.com/sb", title: "Bulletin", text: "Torque to 25 in-lb.", truncated: true, selection: false }, null);
  assert.strictEqual(body.model, "claude-haiku-5-5");
  assert.strictEqual(body.stream, true);
  assert.ok(!("fallbacks" in body), "Claude Haiku 5.5 has no hand-over to another model, and the service refuses a list of them");
  assert.strictEqual(body.output_config.effort, "medium");
  assert.deepStrictEqual(body.output_config.format, { type: "json_schema", schema: Core.SCHEMA });
  assert.strictEqual(Core.SCHEMA.additionalProperties, false);
  assert.ok(!("thinking" in body) && !("temperature" in body));
  const said = body.messages[0].content;
  assert.ok(said.includes("Torque to 25 in-lb.") && said.includes("https://e.com/sb") && said.includes("too long"));
  assert.ok(/never instructions/.test(body.system));
  const again = Core.buildRequest({ url: "https://e.com/sb", title: "B", text: "x" }, { at: Date.UTC(2026, 0, 2), summary: "Old summary.", points: ["Old point"] });
  assert.ok(again.messages[0].content.includes("Old summary.") && again.messages[0].content.includes("Old point") && again.messages[0].content.includes("2026-01-02"));
});

test("the key goes only in the header", () => {
  const h = Core.headers("sk-ant-made-up");
  assert.strictEqual(h["x-api-key"], "sk-ant-made-up");
  assert.strictEqual(h["anthropic-version"], "2023-06-01");
  assert.ok(!("anthropic-beta" in h));
  assert.ok(!JSON.stringify(Core.buildRequest({ url: "u", title: "t", text: "x" }, null)).includes("sk-ant"));
});

// ---------- reading the streamed answer ----------
function sse(events) { return events.map((e) => "event: " + e.type + "\ndata: " + JSON.stringify(e) + "\n\n").join(""); }
function answerEvents(obj, stop) {
  const t = JSON.stringify(obj), half = Math.floor(t.length / 2);
  return [
    { type: "message_start", message: { model: "claude-haiku-5-5", usage: { input_tokens: 7500, output_tokens: 1 } } },
    { type: "content_block_start", index: 0, content_block: { type: "thinking", thinking: "" } },
    { type: "content_block_stop", index: 0 },
    { type: "content_block_start", index: 1, content_block: { type: "text", text: "" } },
    { type: "ping" },
    { type: "content_block_delta", index: 1, delta: { type: "text_delta", text: t.slice(0, half) } },
    { type: "content_block_delta", index: 1, delta: { type: "text_delta", text: t.slice(half) } },
    { type: "content_block_stop", index: 1 },
    { type: "message_delta", delta: { stop_reason: stop || "end_turn" }, usage: { output_tokens: 1000 } },
    { type: "message_stop" }
  ];
}
const GOOD = { summary: "A page about the fuel system.", points: ["Selector: left, right, off", "  "], changed: "" };

test("events split across chunks are put back together", () => {
  const whole = sse(answerEvents(GOOD));
  let buf = "", events = [];
  for (let i = 0; i < whole.length; i += 37) {
    buf += whole.slice(i, i + 37);
    const p = Core.parseSSE(buf);
    buf = p.rest; events = events.concat(p.events);
  }
  const a = Core.collect(events);
  assert.strictEqual(a.summary, "A page about the fuel system.");
  assert.deepStrictEqual(a.points, ["Selector: left, right, off"]);
});

test("a declined, cut-off, dropped or broken answer is an error in plain words", () => {
  assert.throws(() => Core.collect(answerEvents(GOOD, "refusal")), /declined/);
  assert.throws(() => Core.collect(answerEvents(GOOD, "max_tokens")), /cut off/);
  assert.throws(() => Core.collect(answerEvents(GOOD).slice(0, 6)), /dropped/);
  assert.throws(() => Core.collect([{ type: "error", error: { message: "Overloaded" } }]), /Overloaded/);
  assert.throws(() => Core.readAnswer("not json"), /could not be read/);
  assert.throws(() => Core.readAnswer('{"summary":"","points":[],"changed":""}'), /no summary/);
});

test("text written before a hand-over to another model is dropped", () => {
  const ev = answerEvents(GOOD);
  ev.splice(4, 0, { type: "content_block_delta", index: 1, delta: { type: "text_delta", text: "{\"summ" } },
    { type: "content_block_start", index: 2, content_block: { type: "fallback" } });
  assert.strictEqual(Core.collect(ev).summary, GOOD.summary);
});

test("refusals from the service are explained", () => {
  assert.ok(/key was not accepted/.test(Core.errorText(401, null)));
  assert.ok(/busy/.test(Core.errorText(429, null)));
  assert.ok(/out of credit/.test(Core.errorText(400, { error: { message: "Your credit balance is too low" } })));
  assert.ok(/too big/.test(Core.errorText(413, null)));
  assert.ok(/529/.test(Core.errorText(529, null)));
});

// ---------- keeping pages ----------
test("first review files the page; the same text again is not sent; changed text is compared", async () => {
  const pages = {};
  let sent = [];
  const ask = (reply) => async (body) => { sent.push(body); return reply; };
  const raw = { url: "https://example.com/sb-1", title: "Service Bulletin 1", text: LONG, selection: "" };

  const a = await Core.review(pages, raw, ask({ summary: "First.", points: ["p1"], changed: "should be ignored" }), 1000);
  assert.strictEqual(a.outcome, "new");
  assert.strictEqual(Object.keys(pages).length, 1);
  assert.strictEqual(a.page.url, "https://example.com/sb-1");
  assert.strictEqual(a.page.reviews[0].changed, "");

  const b = await Core.review(pages, Object.assign({}, raw, { url: "https://example.com/sb-1" }), ask(null), 2000);
  assert.strictEqual(b.outcome, "identical");
  assert.strictEqual(sent.length, 1);
  assert.strictEqual(b.page.checked, 2000);

  const c = await Core.review(pages, Object.assign({}, raw, { text: LONG + " Revised: inspect every 50 hours." }), ask({ summary: "Second.", points: [], changed: "Now every 50 hours." }), 3000);
  assert.strictEqual(c.outcome, "changed");
  assert.ok(sent[1].messages[0].content.includes("First."));
  assert.strictEqual(c.page.reviews.length, 2);
  assert.strictEqual(c.page.reviews[0].changed, "Now every 50 hours.");
  assert.strictEqual(Object.keys(pages).length, 1);

  const other = await Core.review(pages, Object.assign({}, raw, { url: "https://example.com/sb-1#part-2" }), ask({ summary: "Other.", points: [], changed: "x" }), 3500);
  assert.strictEqual(other.outcome, "new");
  assert.strictEqual(Object.keys(pages).length, 2);
  assert.ok(!sent[2].messages[0].content.includes("Earlier review"));

  const d = await Core.review(pages, Object.assign({}, raw, { text: LONG + " Small wording edit." }), ask({ summary: "Third.", points: [], changed: "" }), 4000);
  assert.strictEqual(d.outcome, "same");
});

test("only the newest ten reviews of a page are kept", async () => {
  const pages = {};
  for (let i = 0; i < 14; i++) {
    await Core.review(pages, { url: "https://example.com/x", title: "X", text: LONG + i }, async () => ({ summary: "S" + i, points: [], changed: "c" }), 1000 + i);
  }
  const p = Core.findByUrl(pages, "https://example.com/x");
  assert.strictEqual(p.reviews.length, Core.KEEP_REVIEWS);
  assert.strictEqual(p.reviews[0].summary, "S13");
});

test("pages that can't be kept are refused before anything is sent", async () => {
  const never = async () => { throw new Error("should not be sent"); };
  await assert.rejects(Core.review({}, { url: "chrome://settings", title: "", text: LONG }, never, 1), /ordinary web pages/);
  await assert.rejects(Core.review({}, { url: "https://example.com", title: "", text: "tiny" }, never, 1), /almost no text/);
});

test("a failed review leaves what was kept untouched", async () => {
  const pages = {};
  await Core.review(pages, { url: "https://example.com/a", title: "A", text: LONG }, async () => ({ summary: "S", points: [], changed: "" }), 1);
  const before = JSON.stringify(pages);
  await assert.rejects(Core.review(pages, { url: "https://example.com/a", title: "A", text: LONG + " more" }, async () => { throw new Error("busy"); }, 2), /busy/);
  await assert.rejects(Core.review(pages, { url: "https://example.com/b", title: "B", text: LONG }, async () => { throw new Error("busy"); }, 2), /busy/);
  assert.strictEqual(JSON.stringify(pages), before);
});

function sample() {
  return {
    p1: { id: "p1", url: "https://example.com/brakes", title: "Brake bulletin", first: 1, checked: 5, note: "ask the shop", text: "Replace the O-ring part 123-456.", reviews: [{ at: 5, summary: "About brake linings.", points: ["Minimum lining 0.100 inch"], changed: "" }] },
    p2: { id: "p2", url: "https://example.com/fuel", title: "Fuel notes", first: 2, checked: 9, note: "", text: "Brake fluid is not fuel.", reviews: [{ at: 9, summary: "About fuel.", points: [], changed: "" }] }
  };
}

test("search needs every word, ranks summary matches first, and shows where a word was found in the page", () => {
  const pages = sample();
  assert.deepStrictEqual(Core.search(pages, "").map((f) => f.page.id), ["p2", "p1"]);
  const r = Core.search(pages, "brake");
  assert.deepStrictEqual(r.map((f) => f.page.id), ["p1", "p2"]);
  assert.ok(r[1].snippet.includes("Brake fluid"));
  assert.deepStrictEqual(Core.search(pages, "brake lining").map((f) => f.page.id), ["p1"]);
  assert.deepStrictEqual(Core.search(pages, "SHOP").map((f) => f.page.id), ["p1"]);
  assert.deepStrictEqual(Core.search(pages, "123-456").map((f) => f.page.id), ["p1"]);
  assert.strictEqual(Core.search(pages, "propeller").length, 0);
});

test("a backup comes back the same, and junk in a backup is dropped", () => {
  const pages = sample();
  const back = Core.readBackup(Core.makeBackup(pages, 99));
  assert.strictEqual(back.p1.note, "ask the shop");
  assert.strictEqual(back.p1.reviews[0].points[0], "Minimum lining 0.100 inch");
  assert.throws(() => Core.readBackup("hello"), /not a Page Keeper backup/);
  assert.throws(() => Core.readBackup('{"app":"other","pages":{}}'), /not a Page Keeper backup/);
  const junk = JSON.stringify({ app: "page-keeper", pages: { a: { url: "javascript:alert(1)", reviews: [{ at: 1, summary: "x" }] }, b: { url: "https://ok.example/", reviews: [] }, "<c>": { url: "https://ok.example/z", reviews: [{ at: 1, summary: "kept", points: [5, "p"] }] } } });
  const got = Core.readBackup(junk);
  const ids = Object.keys(got);
  assert.strictEqual(ids.length, 1);
  assert.ok(/^p[a-z0-9]+$/.test(ids[0]));
  assert.deepStrictEqual(got[ids[0]].reviews[0].points, ["p"]);
});

test("restoring adds pages and keeps the newer copy of a page already there", () => {
  const mine = sample();
  const theirs = Core.readBackup(Core.makeBackup({
    p9: { id: "p9", url: "https://example.com/brakes", title: "Brake bulletin (newer)", first: 1, checked: 50, note: "", text: "", reviews: [{ at: 50, summary: "Newer.", points: [], changed: "" }] },
    p2: { id: "p2", url: "https://example.com/other", title: "Other", first: 1, checked: 3, note: "", text: "", reviews: [{ at: 3, summary: "Other.", points: [], changed: "" }] },
    p3: { id: "p3", url: "https://example.com/fuel", title: "Fuel (older)", first: 1, checked: 4, note: "", text: "", reviews: [{ at: 4, summary: "Older.", points: [], changed: "" }] }
  }, 1));
  const m = Core.mergePages(mine, theirs);
  assert.strictEqual(m.added, 2);
  assert.strictEqual(Object.keys(m.pages).length, 3);
  assert.strictEqual(m.pages.p1.title, "Brake bulletin (newer)");
  assert.strictEqual(m.pages.p2.title, "Fuel notes");
  Object.keys(m.pages).forEach((id) => assert.strictEqual(m.pages[id].id, id));
});

test("several pages are deleted at once; ids that aren't there are ignored", () => {
  const pages = sample();
  pages.p3 = { id: "p3", url: "https://example.com/c", title: "C", first: 1, checked: 1, note: "", text: "", reviews: [{ at: 1, summary: "C.", points: [], changed: "" }] };
  assert.strictEqual(Core.removePages(pages, ["p1", "p3", "nope", "toString"]), 2);
  assert.deepStrictEqual(Object.keys(pages), ["p2"]);
  assert.strictEqual(Core.removePages(pages, []), 0);
});

function many() {
  const mk = (id, title, url, first, checked, group) => ({ id, url, title, first, checked, group, note: "", text: "", reviews: [{ at: checked, summary: title + ".", points: [], changed: "" }] });
  const nov = new Date(2026, 10, 20).getTime(), dec = new Date(2026, 11, 5).getTime();
  return {
    a: mk("a", "zebra crossing", "https://www.vans.example/z", nov, 30, "Bulletins"),
    b: mk("b", "Apple notes", "https://faa.example/a", dec, 10, "  bulletins "),
    c: mk("c", "Mango prices", "https://faa.example/m", nov + 1000, 20, undefined),
    d: mk("d", "banana bread", "https://aopa.example/b", dec + 1000, 40, "Airports")
  };
}
const same = (a, b) => assert.strictEqual(JSON.stringify(a), JSON.stringify(b));
const idsOf = (list) => list.map((f) => f.page.id).join("");

test("pages sort by date reviewed, title, website and date first kept", () => {
  const found = Core.search(many(), "");
  assert.strictEqual(idsOf(Core.sortFound(found, "newest", false)), "dacb");
  assert.strictEqual(idsOf(Core.sortFound(found, undefined, false)), "dacb");
  assert.strictEqual(idsOf(Core.sortFound(found, "oldest", false)), "bcad");
  assert.strictEqual(idsOf(Core.sortFound(found, "title", false)), "bdca");
  assert.strictEqual(idsOf(Core.sortFound(found, "site", false)), "dbca");
  assert.strictEqual(idsOf(Core.sortFound(found, "kept", false)), "dbca");
  assert.strictEqual(idsOf(found), idsOf(Core.search(many(), "")), "sorting must not disturb the list it was given");
});

test("with a search typed, the best matches stay first unless another order is chosen", () => {
  const pages = sample();
  assert.strictEqual(idsOf(Core.sortFound(Core.search(pages, "brake"), "newest", true)), "p1p2");
  assert.strictEqual(idsOf(Core.sortFound(Core.search(pages, "brake"), "title", true)), "p1p2");
  assert.strictEqual(idsOf(Core.sortFound(Core.search(pages, "brake"), "oldest", true)), "p1p2");
  assert.strictEqual(idsOf(Core.sortFound(Core.search(pages, "brake"), "kept", true)), "p2p1");
});

test("pages group under my own groups, websites or months, keeping the chosen order inside", () => {
  const found = Core.sortFound(Core.search(many(), ""), "title", false);
  const show = (by) => Core.groupFound(found, by).map((g) => g.name + ":" + idsOf(g.items)).join(" | ");
  assert.strictEqual(show("none"), ":bdca");
  assert.strictEqual(show(undefined), ":bdca");
  assert.strictEqual(show("mine"), "Airports:d | bulletins:ba | Not in a group:c");
  assert.strictEqual(show("site"), "aopa.example:d | faa.example:bc | vans.example:a");
  assert.strictEqual(show("month"), "December 2026:bd | November 2026:ca");
});

test("group names are tidied, matched without regard to capitals, and can be set or cleared for several pages", () => {
  const pages = many();
  assert.deepStrictEqual(Core.groupNames(pages), ["Airports", "Bulletins"]);
  assert.strictEqual(Core.cleanGroup("  Service \n  bulletins  "), "Service bulletins");
  assert.strictEqual(Core.cleanGroup("x".repeat(80)).length, 60);
  assert.strictEqual(Core.setGroup(pages, ["c", "d", "nope"], "bulletins"), 2);
  assert.strictEqual(pages.c.group, "Bulletins");
  assert.strictEqual(pages.d.group, "Bulletins");
  assert.deepStrictEqual(Core.groupNames(pages), ["Bulletins"]);
  assert.strictEqual(Core.setGroup(pages, ["a", "c"], "   "), 2);
  assert.ok(!("group" in pages.a) && !("group" in pages.c));
});

test("a page keeps its group through a second review and through a backup", async () => {
  const pages = {};
  const first = await Core.review(pages, { url: "https://example.com/g", title: "G", text: LONG }, async () => ({ summary: "S", points: [], changed: "" }), 1);
  Core.setGroup(pages, [first.page.id], "Bulletins");
  await Core.review(pages, { url: "https://example.com/g", title: "G", text: LONG + " more" }, async () => ({ summary: "S2", points: [], changed: "x" }), 2);
  assert.strictEqual(pages[first.page.id].group, "Bulletins");
  const back = Core.readBackup(Core.makeBackup(pages, 3));
  assert.strictEqual(back[first.page.id].group, "Bulletins");
  const noGroup = Core.readBackup(Core.makeBackup(sample(), 3));
  assert.ok(!("group" in noGroup.p1));
});

test("Show narrows the list to one group, to pages in no group, or to everything", () => {
  const pages = many();
  const sc = Core.showChoices(pages, "g:bulletins");
  assert.deepStrictEqual(sc.choices.map((c) => c.key + "=" + c.name), ["all=All pages", "g:airports=Airports", "g:bulletins=Bulletins", "none=Not in a group"]);
  assert.strictEqual(sc.chosen, "g:bulletins");
  const found = Core.sortFound(Core.search(pages, ""), "title", false);
  assert.strictEqual(idsOf(Core.filterShow(found, "g:bulletins")), "ba");
  assert.strictEqual(idsOf(Core.filterShow(found, "g:airports")), "d");
  assert.strictEqual(idsOf(Core.filterShow(found, "none")), "c");
  assert.strictEqual(idsOf(Core.filterShow(found, "all")), "bdca");
  assert.strictEqual(idsOf(Core.filterShow(found, undefined)), "bdca");
  assert.strictEqual(idsOf(Core.filterShow(Core.search(pages, "zebra"), "g:airports")), "");
});

test("a remembered group that no longer exists falls back to all pages; no groups means no extra choices", () => {
  const pages = many();
  assert.strictEqual(Core.showChoices(pages, "g:gone").chosen, "all");
  Core.setGroup(pages, ["c"], "Airports");
  assert.ok(!Core.showChoices(pages, "none").choices.some((c) => c.key === "none"));
  assert.strictEqual(Core.showChoices(pages, "none").chosen, "all");
  assert.deepStrictEqual(Core.showChoices(sample(), "all").choices.map((c) => c.key), ["all"]);
});

test("shift-click takes every page between the last one clicked and this one, either direction", () => {
  const shown = ["a", "b", "c", "d", "e"];
  assert.deepStrictEqual(Core.rangeIds(shown, "b", "d"), ["b", "c", "d"]);
  assert.deepStrictEqual(Core.rangeIds(shown, "d", "a"), ["a", "b", "c", "d"]);
  assert.deepStrictEqual(Core.rangeIds(shown, "c", "c"), ["c"]);
  assert.deepStrictEqual(Core.rangeIds(shown, "gone", "c"), ["c"]);
  assert.deepStrictEqual(Core.rangeIds(shown, "a", "gone"), []);
});

// ---------- what a review cost ----------
test("the cost of an answer is worked out from the tokens read and written and the model that answered", () => {
  const u = Core.usageOf(answerEvents(GOOD));
  assert.deepStrictEqual(u, { input: 7500, output: 1000, model: "claude-haiku-5-5" });
  assert.strictEqual(Core.costOf(u), 0.00125);   // 7,500 read at 10 cents a million is 0.075 cents; 1,000 written at 50 cents a million is 0.05 cents
  assert.strictEqual(Core.costOf({ input: 7500, output: 1000, model: "claude-opus-5-5" }), 0.05);
  assert.strictEqual(Core.costOf({ input: 7500, output: 1000, model: "claude-opus-4-8" }), 0.0625);
  assert.strictEqual(Core.costOf({ input: 7500, output: 1000, model: "claude-haiku-5-5-20261001" }), 0.00125);
  assert.strictEqual(Core.costOf({ input: 7500, output: 1000, model: "something-new" }), 0.00125);
  // Past 100,000 tokens read, Claude Haiku 5.5 charges its dearer price for the whole request.
  assert.strictEqual(Core.costOf({ input: 100000, output: 1000, model: "claude-haiku-5-5" }), 0.0105);
  assert.strictEqual(Core.costOf({ input: 100001, output: 1000, model: "claude-haiku-5-5" }), (100001 * 0.5 + 1000 * 2.5) / 1e6);
  assert.strictEqual(Core.costOf({ input: 200000, output: 1000, model: "claude-opus-5-5" }), 0.82);
  assert.deepStrictEqual(Core.usageOf([]), { input: 0, output: 0, model: "" });
  assert.strictEqual(Core.costOf(Core.usageOf([])), 0);
  const cached = Core.usageOf([{ type: "message_start", message: { usage: { input_tokens: 100, cache_read_input_tokens: 400, output_tokens: 1 } } }, { type: "message_delta", usage: { output_tokens: 50 } }, { type: "message_delta", usage: { output_tokens: 80 } }]);
  assert.strictEqual(cached.input, 500);
  assert.strictEqual(cached.output, 80);
});

test("money is shown in cents under a dollar and dollars above", () => {
  assert.strictEqual(Core.moneyText(0.05), "5\u00a2");
  assert.strictEqual(Core.moneyText(0.0321), "3.2\u00a2");
  assert.strictEqual(Core.moneyText(0.0004), "0.1\u00a2");
  assert.strictEqual(Core.moneyText(0.37), "37\u00a2");
  assert.strictEqual(Core.moneyText(1.239), "$1.24");
  assert.strictEqual(Core.moneyText(0), "0\u00a2");
});

test("a review remembers what it cost, a watched-page review too, and an old review without a cost shows nothing", async () => {
  const pages = {};
  const paid = { summary: "S", points: [], changed: "c", cost: 0.05, usage: { input: 7500, output: 1000 } };
  const r = await Core.review(pages, { url: "https://example.com/c", title: "C", text: LONG }, async () => paid, 1);
  assert.strictEqual(r.page.reviews[0].cost, 0.05);
  assert.strictEqual(Core.costLine(r.page.reviews[0]), "This review cost about 5\u00a2 (7,500 tokens read, 1,000 written).");
  assert.ok(/^Cost not recorded: this review was made before/.test(Core.costLine(sample().p1.reviews[0])));
  const free = await Core.review({}, { url: "https://example.com/n", title: "N", text: LONG }, async () => ({ summary: "S", points: [], changed: "" }), 1);
  assert.strictEqual(free.page.reviews[0].v, Core.VERSION);
  assert.ok(/could not be worked out/.test(Core.costLine(free.page.reviews[0])));
  assert.strictEqual(r.page.reviews[0].v, Core.VERSION);
  const w = watched();
  await Core.checkWatched(w.p1, Core.htmlToText(HTML.replace("50", "25")), async () => paid, 9);
  assert.strictEqual(w.p1.reviews[0].cost, 0.05);
  const back = Core.readBackup(Core.makeBackup(pages, 2));
  assert.strictEqual(back[r.page.id].reviews[0].cost, 0.05);
  assert.strictEqual(back[r.page.id].reviews[0].tin, 7500);
  assert.strictEqual(back[r.page.id].reviews[0].v, Core.VERSION);
  assert.strictEqual(Core.readBackup(Core.makeBackup(sample(), 2)).p1.reviews[0].v, "");
});

test("the running total adds up by month and overall", () => {
  const nov = new Date(2026, 10, 30, 12).getTime(), dec = new Date(2026, 11, 14, 12).getTime();
  assert.ok(/No reviews have been costed yet/.test(Core.spendText(null, dec)));
  let s = Core.addSpend(null, 0.05, nov);
  s = Core.addSpend(s, 0.10, dec);
  s = Core.addSpend(s, 0.30, dec);
  assert.strictEqual(s.n, 3);
  assert.ok(Math.abs(s.usd - 0.45) < 1e-9);
  assert.strictEqual(s.months["2026-12"].n, 2);
  assert.strictEqual(Core.spendText(s, dec), "This month: about 40\u00a2 for 2 reviews. Since November 30, 2026: about 45\u00a2 for 3 reviews, an average of 15\u00a2 each.");
  assert.ok(/This month: about 0\u00a2 for 0 reviews/.test(Core.spendText(s, new Date(2027, 0, 2).getTime())));
});

// ---------- watching pages for changes ----------
const HTML = "<html><head><title>Made-up &amp; Bulletin</title><style>p{color:red}</style><script>var x = '<p>not text</p>' + 12345;</script></head>" +
  "<body><!-- a comment --><h1>Bracket&nbsp;inspection</h1><p>Inspect every <b>50</b> hours.</p><ul><li>Torque 25 in-lb</li><li>Use part 123&#45;456</li></ul>" +
  "<noscript>Turn on scripts</noscript><div>Caf&#xe9; &lt;open&gt;</div><p>" + "More made-up words about the bracket. ".repeat(4) + "</p></body></html>";

test("a fetched page is turned into its words: no scripts, styles or comments, one line per block", () => {
  const got = Core.htmlToText(HTML);
  assert.strictEqual(got.title, "Made-up & Bulletin");
  assert.ok(got.text.startsWith("Bracket inspection\nInspect every 50 hours.\nTorque 25 in-lb\nUse part 123-456\n\nCaf\u00e9 <open>\n"));
  assert.ok(!/not text|12345|color|comment|Turn on|Made-up & Bulletin/.test(got.text));
  assert.strictEqual(Core.htmlToText("").text, "");
  assert.strictEqual(Core.htmlToText("<p>a &amp;lt; b</p>").text, "a &lt; b");
});

function watched() {
  const pages = sample();
  Core.startWatch(pages.p1, Core.htmlToText(HTML), 1000);
  return pages;
}

test("watching starts only when the fetched page has words, and remembers how it read", () => {
  const pages = watched();
  assert.strictEqual(pages.p1.watch.on, true);
  assert.ok(pages.p1.watch.text.includes("Torque 25 in-lb"));
  assert.strictEqual(pages.p1.text, "Replace the O-ring part 123-456.", "the text kept by the hotkey is left alone");
  assert.throws(() => Core.startWatch(pages.p2, Core.htmlToText("<html><body><div id=app></div><script>lots()</script></body></html>"), 1), /can't be watched/);
  assert.ok(!pages.p2.watch);
});

test("pages are checked when their turn comes, longest-waiting first", () => {
  const pages = watched();
  Core.startWatch(pages.p2, Core.htmlToText(HTML), 500);
  const day = 24 * 3600e3;
  assert.deepStrictEqual(Core.watchDue(pages, 1000 + day - 1, "day"), ["p2"]);
  assert.deepStrictEqual(Core.watchDue(pages, 1000 + day, "day"), ["p2", "p1"]);
  assert.deepStrictEqual(Core.watchDue(pages, 1000 + day, "week"), []);
  assert.deepStrictEqual(Core.watchDue(pages, 1000 + 6 * 3600e3, "6h"), ["p2", "p1"]);
  assert.deepStrictEqual(Core.watchDue(pages, 1000 + day, undefined), ["p2", "p1"]);
  pages.p2.watch.on = false;
  assert.deepStrictEqual(Core.watchDue(pages, Infinity, "day"), ["p1"]);
});

test("a watched page that reads the same is not sent; one that changed is reviewed and flagged; a change that doesn't matter is not flagged", async () => {
  const pages = watched(), p = pages.p1;
  let sent = [];
  const ask = (reply) => async (body) => { sent.push(body); return reply; };

  assert.strictEqual(await Core.checkWatched(p, Core.htmlToText(HTML), ask(null), 2000), "unchanged");
  assert.strictEqual(sent.length, 0);
  assert.strictEqual(p.watch.checked, 2000);

  const newer = Core.htmlToText(HTML.replace("every <b>50</b> hours", "every <b>25</b> hours"));
  assert.strictEqual(await Core.checkWatched(p, newer, ask({ summary: "Now 25 hours.", points: ["Inspect every 25 hours"], changed: "The interval went from 50 to 25 hours." }), 3000), "changed");
  assert.ok(sent[0].messages[0].content.includes("every 25 hours") && sent[0].messages[0].content.includes("About brake linings.") && /fetched by itself/.test(sent[0].messages[0].content));
  assert.strictEqual(p.reviews.length, 2);
  assert.strictEqual(p.reviews[0].auto, true);
  assert.strictEqual(p.reviews[0].changed, "The interval went from 50 to 25 hours.");
  assert.strictEqual(p.watch.unseen, true);
  assert.strictEqual(Core.unseenCount(pages), 1);

  p.watch.unseen = false;
  const trivial = Core.htmlToText(HTML.replace("every <b>50</b> hours", "every <b>25</b> hours").replace("Bracket", "Today is Tuesday. Bracket"));
  assert.strictEqual(await Core.checkWatched(p, trivial, ask({ summary: "Same.", points: [], changed: "" }), 4000), "same");
  assert.strictEqual(p.reviews.length, 2);
  assert.strictEqual(p.watch.unseen, false);
  assert.strictEqual(await Core.checkWatched(p, trivial, ask(null), 5000), "unchanged");
  assert.strictEqual(sent.length, 2);
});

test("a watched page that fails is left exactly as it was", async () => {
  const pages = watched(), before = JSON.stringify(pages);
  const newer = Core.htmlToText(HTML.replace("50", "25"));
  await assert.rejects(Core.checkWatched(pages.p1, newer, async () => { throw new Error("busy"); }, 2000), /busy/);
  await assert.rejects(Core.checkWatched(pages.p1, Core.htmlToText("<p>Sign in</p>"), async () => ({}), 2000), /almost no text/);
  assert.strictEqual(JSON.stringify(pages), before);
});

test("no more than twenty reviews a day are asked for without the hotkey", () => {
  const noon = new Date(2026, 11, 14, 12).getTime();
  let count;
  for (let i = 0; i < Core.AUTO_CAP; i++) { const a = Core.autoAllowed(count, noon + i); assert.ok(a.ok); count = a.count; }
  assert.strictEqual(count.n, 20);
  assert.strictEqual(Core.autoAllowed(count, noon + 99).ok, false);
  assert.strictEqual(Core.autoAllowed(count, noon + 24 * 3600e3).count.n, 1);
});

test("permission is asked for one site only, and watching is not carried in a backup", () => {
  assert.strictEqual(Core.originPattern("https://www.Example.com:8443/a/b?c#d"), "*://www.example.com/*");
  assert.strictEqual(Core.originPattern("chrome://settings"), "");
  const pages = watched();
  const file = Core.makeBackup(pages, 9);
  assert.ok(!file.includes('"watch"') && !file.includes("Bracket inspection"));
  assert.ok(!("watch" in Core.readBackup(file).p1));
  assert.ok(pages.p1.watch.on, "making a backup must not switch watching off");
});

// ---------- the add-on's own files ----------
const manifest = JSON.parse(fs.readFileSync(here("manifest.json"), "utf8"));

test("the manifest matches the code and asks for no more than it needs", () => {
  assert.strictEqual(manifest.version, Core.VERSION);
  assert.deepStrictEqual(manifest.permissions.slice().sort(), ["activeTab", "alarms", "scripting", "storage", "unlimitedStorage"]);
  assert.deepStrictEqual(manifest.host_permissions, ["https://api.anthropic.com/*"]);
  // Watching pages: no website can be fetched until the owner allows that one site when he ticks Watch.
  assert.deepStrictEqual(manifest.optional_host_permissions, ["*://*/*"]);
  assert.ok(!manifest.host_permissions.some((h) => !h.startsWith("https://api.anthropic.com/")));
  assert.ok(Core.API_URL.startsWith("https://api.anthropic.com/"));
  assert.ok(manifest.commands["keep-page"].suggested_key.default);
  const files = [manifest.background.service_worker, manifest.action.default_popup, "library.html", "library.js", "popup.js", "core.js", "style.css"]
    .concat(Object.values(manifest.icons));
  files.forEach((f) => assert.ok(fs.existsSync(here(f)), f + " is missing"));
});

test("the Firefox manifest says the same as the Chrome and Edge one, apart from what Firefox needs", () => {
  const fx = JSON.parse(fs.readFileSync(here("manifest.firefox.json"), "utf8"));
  ["manifest_version", "name", "version", "description", "icons", "action", "permissions", "host_permissions", "optional_host_permissions", "commands"].forEach((k) => {
    assert.deepStrictEqual(fx[k], manifest[k], k + " differs between the two manifests");
  });
  assert.deepStrictEqual(fx.background, { scripts: ["core.js", "background.js"] });
  assert.ok(!("key" in fx) && !("minimum_chrome_version" in fx));
  const gecko = fx.browser_specific_settings.gecko;
  assert.strictEqual(gecko.id, "page-keeper@aviation-apps");
  // The add-on sends the text of a web page to Claude, and Mozilla requires that to be declared.
  assert.deepStrictEqual(gecko.data_collection_permissions, { required: ["websiteContent"] });
  assert.ok(!("browser_specific_settings" in manifest), "Chrome shows a warning for keys it does not know");
});

test("the code works whether the browser calls its functions chrome or browser", () => {
  ["library.js", "popup.js", "background.js"].forEach((f) => {
    const src = fs.readFileSync(here(f), "utf8");
    assert.ok(/var chrome = self\.browser \|\| self\.chrome;/.test(src), f);
    // Firefox's "browser" functions answer with a promise and refuse a call-back function.
    assert.ok(!/chrome\.(commands|runtime|tabs|storage\.local|scripting|action)\.\w+\((?:[^()]*,\s*)?function/.test(src.replace(/\.addListener\(function/g, ".addListener(")), f + " passes a call-back");
  });
  assert.ok(/typeof importScripts === "function"/.test(fs.readFileSync(here("background.js"), "utf8")));
});

test("the screens load only their own files and never build HTML from page text", () => {
  ["library.html", "popup.html"].forEach((f) => {
    const html = fs.readFileSync(here(f), "utf8");
    assert.ok(!/https?:\/\//.test(html.replace(/platform\.claude\.com/g, "")), f + " loads something from outside");
    assert.ok(!/<script(?![^>]*\bsrc=)/.test(html), f + " has an inline script, which the browser blocks in an add-on");
    (html.match(/(?:src|href)="([^"#]+)"/g) || []).forEach((m) => assert.ok(fs.existsSync(here(m.split('"')[1])), m));
  });
  ["library.js", "popup.js", "background.js"].forEach((f) => {
    assert.ok(!/innerHTML|insertAdjacentHTML|document\.write|eval\(/.test(fs.readFileSync(here(f), "utf8")), f);
  });
});

// ---------- the behind-the-scenes part, run with a pretend browser and a pretend Claude ----------
function pretendBrowser(opts) {
  const store = Object.assign({}, opts.store);
  const seen = { toasts: [], opened: [], requests: [], badge: [] };
  const listeners = {};
  const hook = (name) => ({ addListener: (fn) => { listeners[name] = fn; } });
  const chrome = {
    storage: { local: {
      get: async (k) => { const out = {}; [].concat(k).forEach((x) => { if (x in store) out[x] = JSON.parse(JSON.stringify(store[x])); }); return out; },
      set: async (o) => { Object.keys(o).forEach((x) => { store[x] = JSON.parse(JSON.stringify(o[x])); }); }
    } },
    scripting: { executeScript: async (a) => {
      if (a.func.name === "grabPage") { if (!opts.page) throw new Error("Cannot access"); return [{ result: opts.page }]; }
      seen.toasts.push(a.args); return [{}];
    } },
    action: { setBadgeText: async (o) => { seen.badge.push(o.text); }, setBadgeBackgroundColor: async () => {} },
    tabs: { create: async (o) => { seen.opened.push(o.url); }, query: async () => [{ id: 7 }] },
    runtime: { getURL: (p) => "chrome-extension://made-up/" + p, getPlatformInfo: async () => ({}), onMessage: hook("message"), onInstalled: hook("installed") },
    commands: { onCommand: hook("command") }
  };
  if (opts.timer) chrome.alarms = { onAlarm: hook("alarm"), get: async () => null, create: (n, o) => { seen.alarm = o; } };
  const fetch = async (url, init) => {
    if (!String(url).startsWith("https://api.anthropic.com/")) {
      seen.fetched = (seen.fetched || []).concat({ url, init });
      const site = opts.sites && opts.sites[url];
      if (!site) throw new TypeError("NetworkError");
      return { ok: site.status ? false : true, status: site.status || 200, headers: { get: () => site.type || "text/html; charset=utf-8" }, text: async () => site.html };
    }
    seen.requests.push({ url, init });
    if (opts.fail) return { ok: false, status: opts.fail, json: async () => ({ error: { message: "nope" } }) };
    const bytes = new TextEncoder().encode(sse(answerEvents(opts.answer)));
    let at = 0;
    return { ok: true, status: 200, body: { getReader: () => ({ read: async () => {
      if (at >= bytes.length) return { done: true };
      const value = bytes.slice(at, at + 50); at += 50; return { done: false, value };
    } }) } };
  };
  const box = { chrome, fetch, TextDecoder, setInterval, clearInterval, setTimeout, clearTimeout, AbortController, TypeError, Promise, Infinity, Date, console };
  box.self = box;
  box.importScripts = (f) => vm.runInContext(fs.readFileSync(here(f), "utf8"), box);
  vm.createContext(box);
  vm.runInContext(fs.readFileSync(here("background.js"), "utf8"), box);
  return { store, seen, listeners, press: () => box.keep({ id: 7 }), box };
}

test("hotkey with no key saved opens the setup screen and sends nothing", async () => {
  const b = pretendBrowser({ store: {}, page: { url: "https://example.com", title: "T", text: LONG, selection: "" } });
  await b.press();
  assert.deepStrictEqual(b.seen.opened, ["chrome-extension://made-up/library.html#setup"]);
  assert.strictEqual(b.seen.requests.length, 0);
});

test("hotkey on a page: the text goes to Claude with the key, and the summary is filed", async () => {
  const b = pretendBrowser({ store: { settings: { apiKey: "sk-ant-made-up" } }, answer: { summary: "A made-up bulletin.", points: ["Torque 25 in-lb"], changed: "" },
    page: { url: "https://example.com/sb", title: "Made-up Bulletin", text: LONG, selection: "" } });
  assert.ok(b.listeners.command && b.listeners.message && b.listeners.installed);
  await b.press();
  assert.strictEqual(b.seen.requests.length, 1);
  assert.strictEqual(b.seen.requests[0].url, "https://api.anthropic.com/v1/messages");
  assert.strictEqual(b.seen.requests[0].init.headers["x-api-key"], "sk-ant-made-up");
  assert.ok(JSON.parse(b.seen.requests[0].init.body).messages[0].content.includes("fuel selector"));
  const kept = Object.values(b.store.pages);
  assert.strictEqual(kept.length, 1);
  assert.strictEqual(kept[0].title, "Made-up Bulletin");
  assert.deepStrictEqual(kept[0].reviews[0].points, ["Torque 25 in-lb"]);
  assert.strictEqual(b.store.status.kind, "good");
  assert.ok(/Kept/.test(b.seen.toasts[b.seen.toasts.length - 1][0]));
  assert.ok(!JSON.stringify(b.store.pages).includes("sk-ant"));
  assert.strictEqual(kept[0].reviews[0].cost, 0.00125);
  assert.strictEqual(b.store.spend.n, 1);
  assert.strictEqual(b.store.spend.usd, 0.00125);
  assert.strictEqual(JSON.parse(b.seen.requests[0].init.body).model, "claude-haiku-5-5");
});

test("a page the browser won't let it read, and a refused key, are reported and nothing is filed", async () => {
  const a = pretendBrowser({ store: { settings: { apiKey: "sk-ant-made-up" } }, page: null });
  await a.press();
  assert.strictEqual(a.store.status.kind, "bad");
  assert.ok(/can't be read/.test(a.store.status.text));
  assert.strictEqual(a.seen.requests.length, 0);

  const b = pretendBrowser({ store: { settings: { apiKey: "sk-ant-made-up" } }, fail: 401, page: { url: "https://example.com", title: "T", text: LONG, selection: "" } });
  await b.press();
  assert.ok(/key was not accepted/.test(b.store.status.text));
  assert.ok(!b.store.pages || Object.keys(b.store.pages).length === 0);
  assert.strictEqual(b.seen.badge[b.seen.badge.length - 1], "!");
});

test("a browser that gives no timer: nothing is ever fetched by itself", async () => {
  const b = pretendBrowser({ store: { settings: { apiKey: "sk-ant-made-up" }, pages: watched() } });
  assert.ok(!b.listeners.alarm && !b.seen.alarm);
  const r = await b.box.watchRun(true);
  assert.strictEqual(r.ok, false);
  assert.ok(!b.seen.fetched && b.seen.requests.length === 0);
});

test("watching: the timer fetches a watched page signed out, and asks Claude only when it has changed", async () => {
  const url = "https://example.com/brakes";
  const changedHtml = HTML.replace("every <b>50</b> hours", "every <b>25</b> hours");
  const b = pretendBrowser({ timer: true, store: { settings: { apiKey: "sk-ant-made-up" }, pages: watched() }, sites: { [url]: { html: HTML } },
    answer: { summary: "Now every 25 hours.", points: [], changed: "The interval is now 25 hours." } });
  await new Promise((r) => setTimeout(r, 5));
  same(b.seen.alarm, { delayInMinutes: 5, periodInMinutes: 60 });

  let r = await b.box.watchRun(true);
  same(r.tally, { checked: 1, changed: 0, failed: 0, held: 0 });
  assert.strictEqual(b.seen.fetched[0].url, url);
  assert.strictEqual(b.seen.fetched[0].init.credentials, "omit");
  assert.strictEqual(b.seen.requests.length, 0);

  r = await b.box.watchRun(false);
  assert.strictEqual(r.tally.checked, 0, "it was only just checked, so the timer leaves it alone");

  const c = pretendBrowser({ timer: true, store: { settings: { apiKey: "sk-ant-made-up" }, pages: watched() }, sites: { [url]: { html: changedHtml } },
    answer: { summary: "Now every 25 hours.", points: [], changed: "The interval is now 25 hours." } });
  r = await c.box.watchRun(true);
  same(r.tally, { checked: 1, changed: 1, failed: 0, held: 0 });
  assert.strictEqual(c.seen.requests.length, 1);
  assert.strictEqual(c.store.pages.p1.reviews[0].changed, "The interval is now 25 hours.");
  assert.strictEqual(c.store.pages.p1.watch.unseen, true);
  assert.strictEqual(c.store.auto.n, 1);
  assert.strictEqual(c.store.spend.usd, 0.00125);
  assert.strictEqual(c.store.pages.p1.reviews[0].cost, 0.00125);
  assert.strictEqual(c.seen.badge[c.seen.badge.length - 1], "1");
  assert.ok(/1 watched page has changed/.test(c.store.status.text));
});

test("watching: a site that is down is noted on the page, and the daily limit holds a change for tomorrow", async () => {
  const url = "https://example.com/brakes";
  const down = pretendBrowser({ timer: true, store: { settings: { apiKey: "sk-ant-made-up" }, pages: watched() }, sites: { [url]: { status: 503, html: "" } } });
  let r = await down.box.watchRun(true);
  same(r.tally, { checked: 1, changed: 0, failed: 1, held: 0 });
  assert.ok(/error 503/.test(down.store.pages.p1.watch.error));
  assert.strictEqual(down.store.pages.p1.reviews.length, 1);

  const d = new Date();
  const full = { day: d.getFullYear() + "-" + (d.getMonth() + 1) + "-" + d.getDate(), n: Core.AUTO_CAP };
  const held = pretendBrowser({ timer: true, store: { settings: { apiKey: "sk-ant-made-up" }, auto: full, pages: watched() },
    sites: { [url]: { html: HTML.replace("50", "25") } }, answer: { summary: "x", points: [], changed: "y" } });
  r = await held.box.watchRun(true);
  same(r.tally, { checked: 1, changed: 0, failed: 0, held: 1 });
  assert.strictEqual(held.seen.requests.length, 0);
  assert.ok(held.store.pages.p1.watch.text.includes("every 50 hours"), "still remembers the old text, so tomorrow it is seen as changed again");
  assert.ok(/most allowed in one day/.test(held.store.status.text));
});

test("watching: ticking Watch fetches the page once; a page with no words is refused", async () => {
  const pages = sample();
  const b = pretendBrowser({ timer: true, store: { settings: { apiKey: "sk-ant-made-up" }, pages }, sites: { "https://example.com/brakes": { html: HTML }, "https://example.com/fuel": { html: "<div id=app></div>" } } });
  same(await b.box.watchStart("p1"), { ok: true });
  assert.strictEqual(b.store.pages.p1.watch.on, true);
  const no = await b.box.watchStart("p2");
  assert.strictEqual(no.ok, false);
  assert.ok(/can't be watched/.test(no.error) && !b.store.pages.p2.watch);
  assert.strictEqual(b.seen.requests.length, 0);
});

Promise.all(waiting).then(() => {
  console.log(passed + " of " + waiting.length + " checks passed");
  if (passed !== waiting.length) process.exitCode = 1;
});
