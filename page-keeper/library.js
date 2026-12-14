// Page Keeper: the page that shows what has been kept.
(function () {
  "use strict";
  var Core = self.PKCore;
  var chrome = self.browser || self.chrome;   // Firefox says "browser", Chrome and Edge say "chrome"
  var FIREFOX = /Firefox\//.test(navigator.userAgent);
  // Watching pages for changes needs the browser's timer, which only the Firefox version asks for.
  var WATCH = !!chrome.alarms;
  var pages = {}, settings = {}, spend = null, openId = null, noteTimer = null;
  // Picking several pages to delete: `picking` is on while the tick boxes show, `picked` holds the ticked page ids.
  var picking = false, picked = {}, shown = [], anchor = null;
  var $ = function (id) { return document.getElementById(id); };

  // Make an element; text always goes in as text, never as HTML, because it comes from web pages.
  function el(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text != null) e.textContent = text;
    return e;
  }

  function load() {
    return chrome.storage.local.get(["pages", "settings", "status", "spend"]).then(function (d) {
      spend = d.spend || null;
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
    $("spend").textContent = Core.spendText(spend, Date.now());
    $("spendNote").textContent = "Worked out from the amount of text Claude read and wrote, at Anthropic's published prices on " + Core.PRICES_DATE +
      ". It is an estimate and starts with version 1.7; the Usage page of the Anthropic Console has the real bill.";
    $("watchSet").hidden = !WATCH;
    if (WATCH) $("watchEvery").value = Core.WATCH_EVERY[settings.watchEvery] ? settings.watchEvery : "day";
    if (openId && pages[openId]) { renderDetail(pages[openId]); return; }
    openId = null;
    $("detail").hidden = true;
    $("listView").hidden = false;
    renderList();
  }

  function renderList() {
    var total = Object.keys(pages).length;
    var searching = !!$("q").value.trim();
    var sc = Core.showChoices(pages, settings.show);
    var found = Core.filterShow(Core.sortFound(Core.search(pages, $("q").value), settings.sort, searching), sc.chosen);
    var list = $("list");
    var showSel = $("show");
    showSel.textContent = "";
    sc.choices.forEach(function (c) { var o = el("option", null, c.name); o.value = c.key; showSel.appendChild(o); });
    showSel.value = sc.chosen;
    var narrowed = sc.chosen !== "all";
    $("views").hidden = !total;
    $("sort").value = Core.SORTS[settings.sort] ? settings.sort : "newest";
    $("groupBy").value = Core.GROUPS[settings.groupBy] ? settings.groupBy : "none";
    list.textContent = "";
    $("count").textContent = total ? (searching || narrowed ? found.length + " of " + total + " pages" : total + (total === 1 ? " page kept" : " pages kept")) : "";
    $("empty").hidden = found.length > 0;
    $("empty").textContent = total ? (narrowed ? (searching ? "Nothing in this group has those words. Choose All pages under Show to search everything." : "No pages here.") : "Nothing you have kept has those words.") :
      "Nothing kept yet. Go to a web page you want to remember and press the hotkey, or click the Page Keeper button in the toolbar.";
    shown = [];
    // A page deleted elsewhere, or all of them gone, must not stay ticked.
    Object.keys(picked).forEach(function (id) { if (!pages[id]) delete picked[id]; });
    if (!total) picking = false;
    $("pick").hidden = !total || picking;
    $("pickBar").hidden = !picking;
    Core.groupFound(found, settings.groupBy).forEach(function (g) {
      if (g.name) {
        var h = el("h3", "grouphead", g.name);
        h.appendChild(el("span", "k", " " + g.items.length));
        list.appendChild(h);
      }
      var ul = el("ul", "list");
      list.appendChild(ul);
      g.items.forEach(function (f) { shown.push(f.page.id); ul.appendChild(rowFor(f)); });
    });
    var n = Object.keys(picked).length;
    $("pickCount").textContent = n ? n + " selected" : "Click the pages you want. Hold Shift and click to take a run of them.";
    $("pickDelete").disabled = $("pickGroup").disabled = !n;
    $("pickDelete").textContent = n ? "Delete selected (" + n + ")" : "Delete selected";
  }

  function rowFor(f) {
      var p = f.page, r = Core.latest(p);
      var li = el("li");
      var b = el("button", "row" + (picking ? " picking" : "") + (picked[p.id] ? " picked" : ""));
      if (picking) {
        var box = el("input");
        box.type = "checkbox"; box.checked = !!picked[p.id]; box.tabIndex = -1;
        box.setAttribute("aria-hidden", "true");
        b.appendChild(box);
        b.setAttribute("role", "checkbox");
        b.setAttribute("aria-checked", picked[p.id] ? "true" : "false");
      }
      var words = el("span", "words");
      words.appendChild(el("span", "title", p.title));
      var meta = el("span", "k", Core.site(p.url) + " · reviewed " + Core.dateText(r.at));
      if (p.group && settings.groupBy !== "mine") meta.appendChild(el("span", "tag grp", p.group));
      if (p.watch && p.watch.on) meta.appendChild(el("span", "tag watch", p.watch.error ? "Watch problem" : "Watching"));
      if (p.watch && p.watch.unseen ? true : r.changed && !r.auto) meta.appendChild(el("span", "tag", "Changed"));
      words.appendChild(meta);
      words.appendChild(el("span", "sum", f.snippet || r.summary));
      b.appendChild(words);
      // Holding Shift while clicking would otherwise highlight the words in between.
      b.addEventListener("mousedown", function (e) { if (e.shiftKey) e.preventDefault(); });
      b.addEventListener("click", function (e) {
        // Shift-click ticks every page from the last one clicked to this one, and starts selecting if it wasn't on.
        if (e.shiftKey && !picking) { picking = true; picked = {}; anchor = null; }
        if (picking) {
          if (e.shiftKey && anchor) Core.rangeIds(shown, anchor, p.id).forEach(function (id) { picked[id] = true; });
          else if (picked[p.id]) delete picked[p.id]; else picked[p.id] = true;
          anchor = p.id;
          renderList();
          return;
        }
        openId = p.id; render(); window.scrollTo(0, 0);
      });
      li.appendChild(b);
      return li;
  }

  function reviewBlock(r, heading) {
    var d = el("div", "card");
    d.appendChild(el("h3", null, heading + (r.auto ? " (by itself, because the page changed)" : "")));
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
    if (Core.costLine(r)) bits.push(Core.costLine(r));
    if (bits.length) d.appendChild(el("p", "k", bits.join(" ")));
    return d;
  }

  function watchCard(p) {
    var w = p.watch && p.watch.on ? p.watch : null;
    var card = el("div", "card");
    var lab = el("label", "check");
    var box = el("input"); box.type = "checkbox"; box.id = "watch"; box.checked = !!w;
    lab.appendChild(box); lab.appendChild(el("span", null, " Watch this page for changes"));
    card.appendChild(lab);
    var said = el("p", "k", w
      ? (w.error ? "The last check did not work: " + w.error + " It will be tried again. " : "") + "Last checked " + new Date(w.checked).toLocaleString("en-US", { month: "long", day: "numeric", hour: "numeric", minute: "2-digit" }) + "."
      : "Page Keeper fetches the page by itself from time to time. When its words have changed, Claude reviews it and says what is different.");
    if (w && w.error) said.className = "k warn";
    card.appendChild(said);
    box.addEventListener("change", function () {
      if (!box.checked) {
        delete p.watch;
        chrome.storage.local.set({ pages: pages }).then(function () { chrome.runtime.sendMessage({ type: "badge" }).catch(function () {}); });
        return;
      }
      // Firefox asks the owner whether Page Keeper may fetch this one site. It has to be asked straight from the click.
      var asked;
      try { asked = chrome.permissions.request({ origins: [Core.originPattern(p.url)] }); } catch (e) { asked = Promise.resolve(false); }
      box.disabled = true;
      said.className = "k"; said.textContent = "Fetching the page once to see how it reads...";
      asked.then(function (ok) {
        if (!ok) return { ok: false, error: "Firefox was not given permission to fetch this site, so the page is not being watched." };
        return chrome.runtime.sendMessage({ type: "watchStart", id: p.id });
      }).then(function (r) {
        if (r && r.ok) return;   // storage has changed, which redraws this card
        box.disabled = false; box.checked = false;
        said.className = "k warn"; said.textContent = (r && r.error) || "The page could not be watched.";
      }, function () {
        box.disabled = false; box.checked = false;
        said.className = "k warn"; said.textContent = "The page could not be watched.";
      });
    });
    return card;
  }

  function renderDetail(p) {
    var d = $("detail");
    // Don't redraw under the user's fingers while a note is being typed.
    if (!d.hidden && d.dataset.id === p.id && document.activeElement && (document.activeElement.id === "note" || document.activeElement.id === "group")) return;
    if (!d.hidden && d.dataset.id === p.id && $("watch") && $("watch").disabled && !(p.watch && p.watch.on)) return;   // waiting for the first fetch
    d.textContent = "";
    d.dataset.id = p.id;
    $("listView").hidden = true;
    d.hidden = false;
    // Opening the page counts as having seen its change, which takes it off the toolbar button's count.
    if (p.watch && p.watch.unseen) {
      p.watch.unseen = false;
      chrome.storage.local.set({ pages: pages }).then(function () { chrome.runtime.sendMessage({ type: "badge" }).catch(function () {}); });
    }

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

    if (WATCH && !p.selection) d.appendChild(watchCard(p));

    var gb = el("div", "card");
    var gl = el("label", null, "Group ");
    var gi = el("input");
    gi.id = "group"; gi.type = "text"; gi.maxLength = 60; gi.value = p.group || ""; gi.placeholder = "None. Type a name, such as Service bulletins";
    gi.setAttribute("list", "groupList");
    var dl = el("datalist"); dl.id = "groupList";
    Core.groupNames(pages).forEach(function (g) { var o = el("option"); o.value = g; dl.appendChild(o); });
    gi.addEventListener("change", function () {
      Core.setGroup(pages, [p.id], gi.value);
      gi.value = p.group || "";
      chrome.storage.local.set({ pages: pages });
    });
    gl.appendChild(gi); gb.appendChild(gl); gb.appendChild(dl);
    d.appendChild(gb);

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

  Object.keys(Core.SORTS).forEach(function (k) { var o = el("option", null, Core.SORTS[k]); o.value = k; $("sort").appendChild(o); });
  Object.keys(Core.GROUPS).forEach(function (k) { var o = el("option", null, Core.GROUPS[k]); o.value = k; $("groupBy").appendChild(o); });
  $("sort").addEventListener("change", function () { settings.sort = $("sort").value; chrome.storage.local.set({ settings: settings }); renderList(); });
  $("groupBy").addEventListener("change", function () { settings.groupBy = $("groupBy").value; chrome.storage.local.set({ settings: settings }); renderList(); });

  $("pickGroup").addEventListener("click", function () {
    var ids = Object.keys(picked), n = ids.length;
    if (!n) return;
    var names = Core.groupNames(pages);
    var name = prompt("Group for " + n + (n === 1 ? " page" : " pages") + ". Type a new name or one you already use" +
      (names.length ? ":\n  " + names.join("\n  ") : ".") + "\n\nLeave it empty to take them out of their group.", "");
    if (name === null) return;
    Core.setGroup(pages, ids, name);
    picking = false; picked = {};
    if (Core.cleanGroup(name) && settings.groupBy !== "mine") { settings.groupBy = "mine"; chrome.storage.local.set({ settings: settings }); }
    chrome.storage.local.set({ pages: pages }).then(render);
  });

  $("pick").addEventListener("click", function () { picking = true; picked = {}; anchor = null; renderList(); });
  $("pickDone").addEventListener("click", function () { picking = false; picked = {}; anchor = null; renderList(); });
  $("pickNone").addEventListener("click", function () { picked = {}; anchor = null; renderList(); });
  $("show").addEventListener("change", function () { settings.show = $("show").value; chrome.storage.local.set({ settings: settings }); renderList(); });
  // "All shown" means the pages in the list right now, so a search can be used to pick a group.
  $("pickAll").addEventListener("click", function () { shown.forEach(function (id) { picked[id] = true; }); renderList(); });
  $("pickDelete").addEventListener("click", function () {
    var ids = Object.keys(picked), n = ids.length;
    if (!n) return;
    var names = ids.slice(0, 5).map(function (id) { return "  " + pages[id].title; }).join("\n") + (n > 5 ? "\n  and " + (n - 5) + " more" : "");
    if (!confirm("Delete " + n + (n === 1 ? " page" : " pages") + " and their notes from Page Keeper? This can't be undone.\n\n" + names)) return;
    Core.removePages(pages, ids);
    picking = false; picked = {};
    chrome.storage.local.set({ pages: pages }).then(render);
  });

  $("saveKey").addEventListener("click", function () {
    var k = $("key").value.trim();
    if (!/^sk-ant-\S{20,}$/.test(k)) { alert("That doesn't look like an Anthropic API key. It starts with sk-ant- and is one long run of letters and numbers."); return; }
    settings.apiKey = k;
    $("key").value = "";
    // Firefox may not have allowed the add-on to reach Claude's service at install; ask now, while the button press counts as permission to ask.
    try { chrome.permissions.request({ origins: ["https://api.anthropic.com/*"] }).catch(function () {}); } catch (e) { /* already allowed */ }
    history.replaceState(null, "", location.pathname);
    chrome.storage.local.set({ settings: settings }).then(render);
  });
  $("changeKey").addEventListener("click", function () { location.hash = "#key"; render(); $("key").focus(); });
  $("forgetKey").addEventListener("click", function () {
    if (!confirm("Remove the API key from this browser? Kept pages stay, but new pages can't be reviewed until a key is saved again.")) return;
    delete settings.apiKey;
    chrome.storage.local.set({ settings: settings }).then(render);
  });

  if (WATCH) {
    Object.keys(Core.WATCH_EVERY).forEach(function (k) { var o = el("option", null, Core.WATCH_EVERY[k].name.toLowerCase()); o.value = k; $("watchEvery").appendChild(o); });
    $("watchEvery").addEventListener("change", function () { settings.watchEvery = $("watchEvery").value; chrome.storage.local.set({ settings: settings }); });
    $("watchNow").addEventListener("click", function () {
      $("watchNow").disabled = true;
      $("watchSaid").textContent = "Checking...";
      chrome.runtime.sendMessage({ type: "watchNow" }).then(function (r) {
        $("watchNow").disabled = false;
        if (!r || !r.ok) { $("watchSaid").textContent = (r && r.error) || "The check could not be run."; return; }
        var y = r.tally;
        $("watchSaid").textContent = !y.checked ? "No pages are being watched yet." :
          y.checked + (y.checked === 1 ? " page" : " pages") + " checked: " + y.changed + " changed" +
          (y.failed ? ", " + y.failed + " could not be fetched (open a page marked Watch problem to see why)" : "") +
          (y.held ? ", " + y.held + " left for tomorrow because of the daily limit" : "") + ".";
      }, function () { $("watchNow").disabled = false; $("watchSaid").textContent = "The check could not be run."; });
    });
  }

  $("shortcuts").addEventListener("click", function () {
    if (FIREFOX) {
      // Firefox does not let an add-on open its own settings pages by address.
      if (chrome.commands.openShortcutSettings) { chrome.commands.openShortcutSettings(); return; }
      alert("To change the hotkey in Firefox: open the menu, choose Add-ons and themes, click the gear at the top right, then Manage Extension Shortcuts.");
      return;
    }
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
    if (ch.spend) spend = ch.spend.newValue || null;
    if (ch.pages || ch.settings || ch.spend) render();
  });

  chrome.commands.getAll().then(function (list) {
    var c = (list || []).filter(function (x) { return x.name === "keep-page"; })[0];
    $("hotkey").textContent = c && c.shortcut
      ? "On any web page, press " + c.shortcut + " and Claude reviews it and keeps it here. Highlight part of a page first to keep just that part."
      : "No hotkey is set yet (another program may already use Alt+Shift+K). Press \"Change the hotkey\" below to pick one, or use the Page Keeper button in the toolbar.";
  });

  $("version").textContent = "version " + Core.VERSION;
  load();
})();
