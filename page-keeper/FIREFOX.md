# Page Keeper in Firefox

Page Keeper for Firefox does the same things as the Chrome and Edge one. The difference is installing it: Firefox only keeps add-ons that Mozilla has signed (signing is Mozilla's stamp that the file is the one it was shown). There are two ways.

**Status:** Mozilla's own checking tool passes this version with no errors, but it had not been run in a real Firefox when it was built. Try way 1 first to see that it works before spending time on way 2.

Download: [PageKeeper-Firefox.zip](https://github.com/dfwilley/Aviation-Apps/releases/download/page-keeper-latest/PageKeeper-Firefox.zip). Do not unzip it for way 2.

## Way 1: try it now (lasts until Firefox closes)

1. Download PageKeeper-Firefox.zip.
2. In Firefox's address bar type `about:debugging` and press Enter, then click **This Firefox** on the left.
3. Press **Load Temporary Add-on...** and pick the zip file.
4. The setup screen opens. Paste your Anthropic API key and press Save. If Firefox asks whether Page Keeper may reach api.anthropic.com, allow it.
5. Open a web page and press Alt+Shift+K.

Firefox removes a temporary add-on every time it closes, so this is for trying it, not for keeping it.

## Way 2: install it for good (Mozilla signs it, free)

You do this once, and again for each new version.

1. Go to https://addons.mozilla.org/developers/ and sign in (or create a free Mozilla account).
2. Choose **Submit a New Add-on**.
3. When asked how to distribute it, choose **On your own**. This keeps it unlisted: nobody else can find or install it.
4. Upload PageKeeper-Firefox.zip and wait for the automatic checks. Warnings are fine; errors are not (tell Claude what they say).
5. If asked whether the code was built with tools that change it (minified, bundled or machine-generated), answer **No**. The files are plain.
6. Finish. After a few minutes the Developer Hub offers a signed file ending in `.xpi`. Download it.
7. In Firefox, open the menu, **Add-ons and themes**, click the gear at the top right, **Install Add-on From File...**, and pick the `.xpi`. Approve the questions Firefox asks.

The wording on Mozilla's pages changes from time to time; the choices to look for are "on your own" (not "on this site") and the signed `.xpi` file at the end.

**Updating later:** in the Developer Hub open Page Keeper, choose to upload a new version, upload the new zip, download the new `.xpi` and install it the same way. Kept pages stay. Mozilla refuses a version number it has already signed, so each update must be a newer version than the last one you uploaded.

## Watching a page for changes

This works the same as in Chrome and Edge; see the section in [README.md](README.md).

## Differences from Chrome and Edge

- **Changing the hotkey:** menu, Add-ons and themes, gear, **Manage Extension Shortcuts**. The button in Page Keeper opens that for you in recent Firefox versions and otherwise tells you these steps.
- **At install Firefox says the add-on sends website content.** That is the page text going to Claude when you press the hotkey; Mozilla requires it to be declared.
- **Kept pages are separate in each browser.** Use Save a backup file in one and Restore from a backup file in the other to copy them across.
- It needs Firefox 140 or newer.
