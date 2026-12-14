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
  await set({ status: { text: text, kind: kind, at: Date.now() } });
  await chrome.action.setBadgeBackgroundColor({ color: kind === "bad" ? "#a12a2a" : "#1f4f8a" });
  await chrome.action.setBadgeText({ text: kind === "bad" ? "!" : kind === "busy" ? "..." : "" });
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
  return Core.collect(events);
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

chrome.commands.onCommand.addListener(function (command, tab) {
  if (command === "keep-page") keep(tab);
});

chrome.runtime.onMessage.addListener(function (msg, sender, reply) {
  if (msg && msg.type === "keep") {
    chrome.tabs.query({ active: true, lastFocusedWindow: true }).then(function (tabs) { keep(tabs[0]); });
    reply({ ok: true });
  }
});

chrome.runtime.onInstalled.addListener(function (d) {
  if (d.reason === "install") chrome.tabs.create({ url: chrome.runtime.getURL("library.html#setup") });
});
