// Page Keeper: the page that shows what has been kept.
(function () {
  "use strict";
  var Core = self.PKCore;
  var pages = {}, settings = {}, openId = null, noteTimer = null;
  var $ = function (id) { return document.getElementById(id); };

  // Make an element; text always goes in as text, never as HTML, because it comes from web pages.
  function el(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text != null) e.textContent = text;
    return e;
  }

  function load() {
    return chrome.storage.local.get(["pages", "settings", "status"]).then(function (d) {
      pages = d.pages || {};
      settings = d.settings || {};
      showStatus(d.status);
      render();
    });
  }

  function showStatus(s) {
    var box = $("status");
    if (!s || Date.now() - s.at > 10 * 60 * 1000) { box.hidden = true; return; }
    box.hidden = false;
    box.textContent = s.text;
    box.className = "status " + s.kind;
  }

  function render() {
    $("setup").hidden = !!settings.apiKey && location.hash !== "#key";
    $("changeKey").hidden = $("forgetKey").hidden = !settings.apiKey;
    if (openId && pages[openId]) { renderDetail(pages[openId]); return; }
    openId = null;
    $("detail").hidden = true;
    $("listView").hidden = false;
    renderList();
  }

  function renderList() {
    var total = Object.keys(pages).length;
    var found = Core.search(pages, $("q").value);
    var list = $("list");
    list.textContent = "";
    $("count").textContent = total ? ($("q").value.trim() ? found.length + " of " + total + " pages" : total + (total === 1 ? " page kept" : " pages kept")) : "";
    $("empty").hidden = found.length > 0;
    $("empty").textContent = total ? "Nothing you have kept has those words." :
      "Nothing kept yet. Go to a web page you want to remember and press the hotkey, or click the Page Keeper button in the toolbar.";
    found.forEach(function (f) {
      var p = f.page, r = Core.latest(p);
      var li = el("li");
      var b = el("button", "row");
      b.appendChild(el("span", "title", p.title));
      var meta = el("span", "k", Core.site(p.url) + " · reviewed " + Core.dateText(r.at));
      if (r.changed) meta.appendChild(el("span", "tag", "Changed"));
      b.appendChild(meta);
      b.appendChild(el("span", "sum", f.snippet || r.summary));
      b.addEventListener("click", function () { openId = p.id; render(); window.scrollTo(0, 0); });
      li.appendChild(b);
      list.appendChild(li);
    });
  }

  function reviewBlock(r, heading) {
    var d = el("div", "card");
    d.appendChild(el("h3", null, heading));
    if (r.changed) {
      d.appendChild(el("h4", null, "What changed since the review before"));
      d.appendChild(el("p", "changed", r.changed));
    }
    d.appendChild(el("p", null, r.summary));
    if (r.points.length) {
      d.appendChild(el("h4", null, "Worth remembering"));
      var ul = el("ul", "points");
      r.points.forEach(function (x) { ul.appendChild(el("li", null, x)); });
      d.appendChild(ul);
    }
    var bits = [];
    if (r.selection) bits.push("Only the part you highlighted was reviewed.");
    if (r.truncated) bits.push("The page was too long to send whole; only the first " + r.chars.toLocaleString("en-US") + " characters were reviewed.");
    if (bits.length) d.appendChild(el("p", "k", bits.join(" ")));
    return d;
  }

  function renderDetail(p) {
    var d = $("detail");
    // Don't redraw under the user's fingers while a note is being typed.
    if (!d.hidden && d.dataset.id === p.id && document.activeElement && document.activeElement.id === "note") return;
    d.textContent = "";
    d.dataset.id = p.id;
    $("listView").hidden = true;
    d.hidden = false;

    var back = el("button", null, "← All pages");
    back.addEventListener("click", function () { openId = null; render(); });
    d.appendChild(back);
    d.appendChild(el("h2", null, p.title));
    var a = el("a", null, p.url);
    a.href = p.url; a.target = "_blank"; a.rel = "noopener noreferrer";
    var pa = el("p", "addr"); pa.appendChild(a); d.appendChild(pa);
    d.appendChild(el("p", "k", "First kept " + Core.dateText(p.first) + ". Last checked " + Core.dateText(p.checked) +
      ". To review it again, open the page and press the hotkey."));

    d.appendChild(reviewBlock(p.reviews[0], "Reviewed " + Core.dateText(p.reviews[0].at)));

    var nb = el("div", "card");
    nb.appendChild(el("h3", null, "My notes"));
    var ta = el("textarea");
    ta.id = "note"; ta.rows = 4; ta.value = p.note || "";
    ta.addEventListener("input", function () {
      p.note = ta.value;
      clearTimeout(noteTimer);
      noteTimer = setTimeout(function () { chrome.storage.local.set({ pages: pages }); }, 500);
    });
    nb.appendChild(ta);
    d.appendChild(nb);

    if (p.reviews.length > 1) {
      var det = el("details");
      det.appendChild(el("summary", null, "Earlier reviews (" + (p.reviews.length - 1) + ")"));
      p.reviews.slice(1).forEach(function (r) { det.appendChild(reviewBlock(r, "Reviewed " + Core.dateText(r.at))); });
      d.appendChild(det);
    }

    var del = el("button", "danger", "Delete this page from Page Keeper");
    del.addEventListener("click", function () {
      if (!confirm("Delete \"" + p.title + "\" and its notes from Page Keeper? This can't be undone.")) return;
      delete pages[p.id];
      openId = null;
      chrome.storage.local.set({ pages: pages }).then(render);
    });
    d.appendChild(del);
  }

  $("q").addEventListener("input", renderList);

  $("saveKey").addEventListener("click", function () {
    var k = $("key").value.trim();
    if (!/^sk-ant-\S{20,}$/.test(k)) { alert("That doesn't look like an Anthropic API key. It starts with sk-ant- and is one long run of letters and numbers."); return; }
    settings.apiKey = k;
    $("key").value = "";
    history.replaceState(null, "", location.pathname);
    chrome.storage.local.set({ settings: settings }).then(render);
  });
  $("changeKey").addEventListener("click", function () { location.hash = "#key"; render(); $("key").focus(); });
  $("forgetKey").addEventListener("click", function () {
    if (!confirm("Remove the API key from this browser? Kept pages stay, but new pages can't be reviewed until a key is saved again.")) return;
    delete settings.apiKey;
    chrome.storage.local.set({ settings: settings }).then(render);
  });

  $("shortcuts").addEventListener("click", function () {
    var edge = /Edg\//.test(navigator.userAgent);
    chrome.tabs.create({ url: (edge ? "edge" : "chrome") + "://extensions/shortcuts" });
  });

  $("backup").addEventListener("click", function () {
    var blob = new Blob([Core.makeBackup(pages, Date.now())], { type: "application/json" });
    var a = el("a");
    a.href = URL.createObjectURL(blob);
    a.download = "Page Keeper backup " + new Date().toISOString().slice(0, 10) + ".json";
    a.click();
    setTimeout(function () { URL.revokeObjectURL(a.href); }, 1000);
  });
  $("restore").addEventListener("click", function () { $("file").click(); });
  $("file").addEventListener("change", function () {
    var f = $("file").files[0];
    if (!f) return;
    f.text().then(function (t) {
      var m = Core.mergePages(pages, Core.readBackup(t));
      pages = m.pages;
      return chrome.storage.local.set({ pages: pages }).then(function () {
        alert(m.added ? m.added + (m.added === 1 ? " page" : " pages") + " brought in from the backup." : "Everything in that backup is already here.");
        render();
      });
    }).catch(function (e) { alert(e.message); });
    $("file").value = "";
  });

  chrome.storage.onChanged.addListener(function (ch) {
    if (ch.pages) pages = ch.pages.newValue || {};
    if (ch.settings) settings = ch.settings.newValue || {};
    if (ch.status) showStatus(ch.status.newValue);
    if (ch.pages || ch.settings) render();
  });

  chrome.commands.getAll(function (list) {
    var c = (list || []).filter(function (x) { return x.name === "keep-page"; })[0];
    $("hotkey").textContent = c && c.shortcut
      ? "On any web page, press " + c.shortcut + " and Claude reviews it and keeps it here. Highlight part of a page first to keep just that part."
      : "No hotkey is set yet (another program may already use Alt+Shift+K). Press \"Change the hotkey\" below to pick one, or use the Page Keeper button in the toolbar.";
  });

  $("version").textContent = "version " + Core.VERSION;
  load();
})();
