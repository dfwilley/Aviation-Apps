// The small window under the toolbar button.
var chrome = self.browser || self.chrome;   // Firefox says "browser", Chrome and Edge say "chrome"
document.getElementById("keep").addEventListener("click", function () {
  chrome.runtime.sendMessage({ type: "keep" }).then(function () { window.close(); }, function () { window.close(); });
});
document.getElementById("open").addEventListener("click", function () {
  chrome.tabs.create({ url: chrome.runtime.getURL("library.html") });
  window.close();
});
chrome.commands.getAll().then(function (list) {
  var c = (list || []).filter(function (x) { return x.name === "keep-page"; })[0];
  document.getElementById("hint").textContent = c && c.shortcut
    ? "Hotkey: " + c.shortcut
    : "No hotkey is set. Open my kept pages to set one.";
});
