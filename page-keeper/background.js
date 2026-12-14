// Page Keeper: the part that runs behind the scenes. It waits for the hotkey (or the button in the
// toolbar pop-up), reads the text of the page in front of you, sends it to Claude with your own key,
// and files the summary. Nothing is read until you ask.
// Chrome and Edge run this file by itself, so it fetches core.js here. Firefox loads core.js first
// (see manifest.firefox.json) and has no importScripts in this kind of script.
if (typeof importScripts === "function") importScripts("core.js");
var Core = self.PKCore;
// Firefox calls the browser's functions "browser"; Chrome and Edge call them "chrome". Both answer with promises.
var chrome = self.browser || self.chrome;

function get(keys) { return chrome.storage.local.get(keys); }
function set(obj) { return chrome.storage.local.set(obj); }

// Runs inside the web page: hands back its words.
function grabPage() {
  return {
    url: location.href,
    title: document.title,
    text: document.body ? document.body.innerText : "",
    selection: String(window.getSelection ? window.getSelection() : "")
  };
}

// Runs inside the web page: a small message in the corner.
function showToast(text, kind) {
  var old = document.getElementById("page-keeper-toast");
  if (old) old.remove();
  var d = document.createElement("div");
  d.id = "page-keeper-toast";
  d.textContent = text;
  d.setAttribute("role", "status");
  d.style.cssText = "all:initial;position:fixed;z-index:2147483647;right:16px;bottom:16px;max-width:360px;padding:12px 16px;" +
    "border-radius:10px;font:14px/1.4 system-ui,'Segoe UI',sans-serif;color:#fff;box-shadow:0 4px 18px rgba(0,0,0,.35);background:" +
    (kind === "bad" ? "#a12a2a" : kind === "good" ? "#1d6b3a" : "#1f4f8a") + ";";
  document.documentElement.appendChild(d);
  if (kind !== "busy") setTimeout(function () { d.remove(); }, 7000);
}

async function toast(tabId, text, kind) {
  try { await chrome.scripting.executeScript({ target: { tabId: tabId }, func: showToast, args: [text, kind] }); } catch (e) { /* page gone or not allowed */ }
}

async function status(text, kind) {
  if (text) await set({ status: { text: text, kind: kind, at: Date.now() } });
  await chrome.action.setBadgeBackgroundColor({ color: kind === "bad" ? "#a12a2a" : "#1f4f8a" });
  var n = kind === "bad" || kind === "busy" ? 0 : Core.unseenCount((await get("pages")).pages || {});
  await chrome.action.setBadgeText({ text: kind === "bad" ? "!" : kind === "busy" ? "..." : n ? String(n) : "" });
}

// Send one request and put the streamed answer together.
async function ask(key, body) {
  var res;
  try {
    res = await fetch(Core.API_URL, { method: "POST", headers: Core.headers(key), body: JSON.stringify(body) });
  } catch (e) {
    throw new Error("Could not reach Claude. Check the internet connection and try again.");
  }
  if (!res.ok) {
    var j = null;
    try { j = await res.json(); } catch (e) { /* no details */ }
    throw new Error(Core.errorText(res.status, j));
  }
  var reader = res.body.getReader(), dec = new TextDecoder(), buf = "", events = [];
  for (;;) {
    var chunk = await reader.read();
    if (chunk.done) break;
    buf += dec.decode(chunk.value, { stream: true });
    var p = Core.parseSSE(buf);
    buf = p.rest;
    events = events.concat(p.events);
  }
  events = events.concat(Core.parseSSE(buf + "\n\n").events);
  // Note what this answer cost before anything else, so it is counted even if the answer turns out to be unusable.
  var usage = Core.usageOf(events), cost = Core.costOf(usage);
  if (cost > 0) await set({ spend: Core.addSpend((await get("spend")).spend, cost, Date.now()) });
  var a = Core.collect(events);
  a.usage = usage; a.cost = cost;
  return a;
}

var busy = false;

async function keep(tab) {
  if (!tab || tab.id == null) return;
  if (busy) { await toast(tab.id, "Page Keeper is still working on the last page. Try again in a moment.", "busy"); return; }
  var s = (await get("settings")).settings || {};
  if (!s.apiKey) { await chrome.tabs.create({ url: chrome.runtime.getURL("library.html#setup") }); return; }
  busy = true;
  // Chrome puts an idle helper to sleep; a small call every 20 seconds keeps this one awake while it works.
  var awake = setInterval(function () { chrome.runtime.getPlatformInfo().then(function () {}, function () {}); }, 20000);
  try {
    var raw;
    try {
      var got = await chrome.scripting.executeScript({ target: { tabId: tab.id }, func: grabPage });
      raw = got && got[0] && got[0].result;
    } catch (e) { raw = null; }
    if (!raw) throw new Error("This page can't be read. Page Keeper works on ordinary web pages, not the browser's own pages, its PDF viewer or the add-on store.");
    await status("Reviewing: " + (raw.title || raw.url), "busy");
    await toast(tab.id, "Page Keeper: Claude is reading this page...", "busy");
    var pages = (await get("pages")).pages || {};
    var r = await Core.review(pages, raw, function (body) { return ask(s.apiKey, body); }, Date.now());
    await set({ pages: pages });
    var said = { "new": "Kept. The summary is in Page Keeper.", changed: "This page has changed since last time. See what's different in Page Keeper.",
      same: "Reviewed again. Nothing that matters has changed.", identical: "Already kept, and the page reads exactly the same as last time." }[r.outcome];
    await status(said + " (" + r.page.title + ")", "good");
    await toast(tab.id, "Page Keeper: " + said, "good");
  } catch (e) {
    var msg = e && e.message ? e.message : "Something went wrong.";
    await status(msg, "bad");
    await toast(tab.id, "Page Keeper: " + msg, "bad");
  } finally {
    clearInterval(awake);
    busy = false;
  }
}

// ---------- watching pages for changes ----------
// The manifest asks for "alarms" (a timer) and lets the owner allow one site at a time (Firefox since 1.6, Chrome and Edge since 1.9).
// A watched page is fetched by itself, signed out, and compared with how it read last time. Claude is asked
// only when the words differ.
var WATCH = !!chrome.alarms;

async function fetchPage(url) {
  var stop = new AbortController(), timer = setTimeout(function () { stop.abort(); }, 25000);   // Chrome stops a background script whose request has had no answer for 30 seconds
  try {
    var res = await fetch(url, { credentials: "omit", cache: "no-store", redirect: "follow", signal: stop.signal });
    if (!res.ok) throw new Error("The site answered with error " + res.status + ".");
    var type = res.headers.get("content-type") || "";
    if (type && !/html|text\/plain|xml/i.test(type)) throw new Error("The address no longer gives a web page (it gives " + type.split(";")[0] + ").");
    return Core.htmlToText(await res.text());
  } catch (e) {
    if (e && e.name === "AbortError") throw new Error("The site took too long to answer.");
    if (e instanceof TypeError) throw new Error("The page could not be fetched. The site may be down, or Page Keeper may no longer be allowed to reach it.");
    throw e;
  } finally { clearTimeout(timer); }
}

// Change one page in storage without disturbing edits made elsewhere in the meantime.
async function savePage(id, change) {
  var pages = (await get("pages")).pages || {};
  if (!pages[id]) return null;
  change(pages[id]);
  await set({ pages: pages });
  return pages[id];
}

async function watchStart(id) {
  var pages = (await get("pages")).pages || {}, p = pages[id];
  if (!p) return { ok: false, error: "That page is no longer kept." };
  try {
    var got = await fetchPage(p.url);
    Core.startWatch(p, got, Date.now());
    await set({ pages: pages });
    return { ok: true };
  } catch (e) { return { ok: false, error: e.message }; }
}

// Look at every watched page whose turn it is (or all of them when `all` is set).
async function watchRun(all) {
  if (!WATCH || busy) return { ok: false, error: "Page Keeper is busy with another page. Try again in a moment." };
  var s = (await get("settings")).settings || {};
  var pages = (await get("pages")).pages || {}, now = Date.now();
  var due = Core.watchDue(pages, all ? Infinity : now, s.watchEvery);
  var tally = { checked: 0, changed: 0, failed: 0, held: 0 };
  if (!due.length) return { ok: true, tally: tally };
  if (!s.apiKey) return { ok: false, error: "Save an API key first." };
  busy = true;
  var awake = setInterval(function () { chrome.runtime.getPlatformInfo().then(function () {}, function () {}); }, 20000);
  try {
    for (var i = 0; i < due.length; i++) {
      var id = due[i], page = ((await get("pages")).pages || {})[id];
      if (!page || !page.watch || !page.watch.on) continue;
      tally.checked++;
      try {
        var got = await fetchPage(page.url), held = false;
        var out = await Core.checkWatched(page, got, async function (body) {
          var count = (await get("auto")).auto, ok = Core.autoAllowed(count, Date.now());
          if (!ok.ok) { held = true; throw new Error("held"); }
          await set({ auto: ok.count });
          return ask(s.apiKey, body);
        }, Date.now()).catch(function (e) { if (held) return "held"; throw e; });
        if (out === "held") { tally.held++; continue; }   // left as it was, so it is looked at again tomorrow
        if (out === "changed") tally.changed++;
        var fresh = page;
        await savePage(id, function (p) { p.watch = fresh.watch; p.reviews = fresh.reviews; });
      } catch (e) {
        tally.failed++;
        var msg = e && e.message ? e.message : "Something went wrong.";
        await savePage(id, function (p) { if (p.watch) { p.watch.error = msg; p.watch.checked = Date.now(); } });
      }
    }
  } finally { clearInterval(awake); busy = false; }
  var said = tally.changed ? tally.changed + (tally.changed === 1 ? " watched page has" : " watched pages have") + " changed. Look for the Changed tag." : "";
  if (tally.held) said += (said ? " " : "") + tally.held + " changed but were not reviewed, because " + Core.AUTO_CAP + " reviews without the hotkey is the most allowed in one day.";
  if (said) await status(said, "good"); else await status("", "quiet");
  return { ok: true, tally: tally };
}

if (WATCH) {
  chrome.alarms.onAlarm.addListener(function (a) { if (a.name === "watch") watchRun(false); });
  chrome.alarms.get("watch").then(function (a) { if (!a) chrome.alarms.create("watch", { delayInMinutes: 5, periodInMinutes: 60 }); });
}

chrome.commands.onCommand.addListener(function (command, tab) {
  if (command === "keep-page") keep(tab);
});

chrome.runtime.onMessage.addListener(function (msg, sender, reply) {
  if (msg && msg.type === "keep") {
    chrome.tabs.query({ active: true, lastFocusedWindow: true }).then(function (tabs) { keep(tabs[0]); });
    reply({ ok: true });
    return;
  }
  // The kept-pages screen asks for these and waits for the answer.
  if (msg && msg.type === "watchStart") { watchStart(msg.id).then(reply); return true; }
  if (msg && msg.type === "watchNow") { watchRun(true).then(reply); return true; }
  if (msg && msg.type === "badge") { status("", "quiet").then(function () { reply({ ok: true }); }); return true; }
});

chrome.runtime.onInstalled.addListener(function (d) {
  if (d.reason === "install") chrome.tabs.create({ url: chrome.runtime.getURL("library.html#setup") });
});
