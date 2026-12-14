// The small window under the toolbar button.
document.getElementById("keep").addEventListener("click", function () {
  chrome.runtime.sendMessage({ type: "keep" }, function () { window.close(); });
});
document.getElementById("open").addEventListener("click", function () {
  chrome.tabs.create({ url: chrome.runtime.getURL("library.html") });
  window.close();
});
chrome.commands.getAll(function (list) {
  var c = (list || []).filter(function (x) { return x.name === "keep-page"; })[0];
  document.getElementById("hint").textContent = c && c.shortcut
    ? "Hotkey: " + c.shortcut
    : "No hotkey is set. Open my kept pages to set one.";
});
