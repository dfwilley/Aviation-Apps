# Page Keeper

A small add-on for Chrome, Edge or Firefox on the PC. Press a hotkey on any web page and Claude reviews the page, then Page Keeper keeps a summary and the facts worth remembering so you can find them later.

## What it does

- **Hotkey: Alt+Shift+K** (you can change it). Press it on a web page. A small message in the corner says Claude is reading, then that the page was kept. The button in the toolbar does the same thing.
- **Highlight first** to keep only part of a page (at least a couple of sentences).
- **Open my kept pages** (from the toolbar button) lists everything, newest first, with a search box that looks through titles, summaries, your notes and the full text of each page.
- **Every different web address is kept as its own page**, even when only the end of the address differs.
- **Press the hotkey on a page you kept before** (the very same address) and it is reviewed again. If the page reads exactly the same, nothing is sent. If it has changed, Claude says what is different, and the earlier reviews stay (the newest ten).
- **Sort by** puts the list in order of date reviewed, title, website or date first kept. **Group by** puts the pages under headings: your own groups, the website, or the month first kept. Both choices are remembered.
- **Show** narrows the list to the pages in one of your groups (or the ones in no group). Search, Select all shown and the count then cover only that group. The choice is remembered; pick All pages to see everything again.
- **Shift-click** to select quickly: click one page, hold Shift and click another, and every page between them is ticked. Shift-clicking a page starts selecting even if you haven't pressed Select pages.
- **Your own groups:** open a page and type a name in the Group box (names you already use are offered), or tick several pages and press Put in a group.
- **Select pages** on the list shows a tick box on every page: tick the ones you want (or search first and press Select all shown), then Put in a group or Delete selected.
- **What each review cost** is shown under its summary, and Settings shows the total for this month and overall. These are estimates from the amount of text and Anthropic's published prices; the Anthropic Console has the real bill.
- **My notes** on each page, and a backup file you can save and restore.

## What it needs

An Anthropic API key of your own. This is billed by use and is separate from the Claude app subscription: sign in at the Anthropic Console (platform.claude.com), add a little credit and create a key. Page Keeper uses Claude Haiku 5.5, Anthropic's low-cost model: an ordinary article costs a small fraction of a cent, and the longest page it will send costs about 5 cents. The setup screen opens by itself the first time.

## Installing it in Firefox

Firefox needs different steps, because it only keeps add-ons Mozilla has signed. See [FIREFOX.md](FIREFOX.md).

## Installing it in Chrome or Edge (once)

1. Download [PageKeeper.zip](https://github.com/dfwilley/Aviation-Apps/releases/download/page-keeper-latest/PageKeeper.zip).
2. Right-click it, choose **Extract All**, and put the `PageKeeper` folder somewhere it can stay, such as Documents. The browser runs it from that folder, so don't delete it afterwards.
3. In Chrome go to `chrome://extensions` (in Edge, `edge://extensions`). Switch on **Developer mode**.
4. Press **Load unpacked** and pick the `PageKeeper` folder (the one with `manifest.json` in it).
5. The setup screen opens. Paste the API key and press Save.

To update later: download the new zip, replace the files in the same folder, and press the round-arrow button on Page Keeper's card on the extensions page. Kept pages are not lost.

If Alt+Shift+K does nothing, another program is using it. Open Page Keeper and press **Change the hotkey**.

## Watching a page for changes

Open a kept page in Page Keeper and tick **Watch this page for changes**. The browser asks whether Page Keeper may read that one website; allow it. From then on Page Keeper fetches the page by itself (once a day unless you change it under Settings, Watched pages). When the page's words differ from last time, Claude reviews it and says what changed: the page gets a **Changed** tag, and the Page Keeper button in the toolbar shows how many changed pages you haven't opened yet.

- **Cost:** Claude is asked only when a page's words differ, and each time costs the same as pressing the hotkey. A page that differs a little on every visit (today's date, a counter) is sent each time it is checked, though it is only flagged when Claude says the change matters. At most 20 such reviews are made in one day; the rest wait for the next day.
- **The browser must be running** for pages to be checked. Pages due while it was closed are checked a few minutes after it starts.
- **The page is fetched signed out and without running its scripts.** A page that needs a sign-in, or that builds itself with scripts, can't be watched; Page Keeper says so when you tick the box.
- **Check watched pages now** under Settings checks them all straight away.
- A page marked **Watch problem** could not be fetched last time; open it to see why. It is tried again at the next check.
- Pages kept from a highlighted part can't be watched, and watching is not carried in a backup file (the permission belongs to one browser).

## Privacy

- Kept pages, notes and the API key stay in the browser on that computer.
- A page's text goes to Anthropic's Claude service only when you press the hotkey or the button on that page, or when a page you ticked to watch has changed. Nothing else is sent anywhere, and the add-on cannot read a page you are looking at until you ask.
- The key is never put in a backup file.

## Limits

- It reads the words on the page. It can't read PDFs shown in the browser's PDF viewer, pictures, or the browser's own pages.
- A page behind a sign-in is read as you see it, so think before keeping a page with private details on it: its text goes to Claude.
- Pages longer than 300,000 characters are cut there, and the summary says so.
- Summaries are written by Claude and can be wrong. Check the page itself before relying on a number.
- It does not work on the iPhone.

## For whoever works on the code

`core.js` holds the rules and runs in Node; `background.js` waits for the hotkey; `library.html` and `library.js` are the kept-pages screen. Run `node page-keeper/test.js` (made-up pages and a pretend Claude). `VERSION` in `core.js` must match `version` in `manifest.json` and `manifest.firefox.json` (the Firefox build uses the second one, renamed).
