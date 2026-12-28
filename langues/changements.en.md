# Changes

<!-- English release notes. Same versions and same lines as CHANGEMENTS.md, in the same order. Categories: New, Improvements, Bug fixes, Performance, Interface. -->

## Version 1.49.0
### New
- Three languages: all of SublyCount is available in French, English and Spanish. So are the installer, the extension, the help and the release notes.
- Automatic language: on first start, SublyCount uses the Windows language. If it is not available, it stays in French.
- Language setting: choose your language by hand in the settings, or follow Windows. The change is immediate, no restart.
### Improvements
- Numbers: the thousands separator follows the language, in the app and in OBS. The exact number does not change.
- YouTube Studio in Spanish: the counter reading also recognizes a page in Spanish.

## Version 1.48.0
### New
- Release notes: after an update, a small window shows what changed. It appears only once per version.
- Update history: all versions are in Settings, Updates row. No internet needed.
### Bug fixes
- Forgotten OBS pause: the "Show the numbers in OBS" setting came back by itself after a restart. It is now kept, and the paused state is shown at the top.
- Figures of the day: at startup, yesterday's figures were shown as today's until the first reading.
- Window chosen by hand: quitting SublyCount or disconnecting the account closed the whole browser window, with your other tabs. It now stays open.
- Browser reopening: it did not work if the extension had opened the pages, or if the account had just been connected.
### Performance
- Hidden animation: it kept running when you opened the settings while a number was changing.
- Disk space: the installer downloaded by an update is deleted at the next start.

## Version 1.47.0
### New
- Six browsers: Brave, Chrome, Edge, Opera, Vivaldi and Firefox are found through the Windows registry. Firefox is shown as not compatible.
- Browser reopening: if it closes while the app is running, it reopens by itself, with a growing delay.
### Improvements
- Interruptions shown: no internet and an expired Google session are clearly shown. The pages resume after an outage or sleep.
- Fewer reloads: a Studio page that still receives data is no longer reloaded for checking.
- Full close: all the processes of the app stop when you quit, relays included.
### Performance
- Immediate window: it appears right away with the last known number, marked "updating". The rest is prepared meanwhile.
- Lighter OBS: OBS gets a message only when a number changes, instead of asking three times per second.
- Lighter reading: a new number arrives in less than a second. The page is checked every 3 seconds, with less work for the browser.
- Preview and animation: the closed preview goes back to a small size and frees its memory. The number animation needs less computing and stops when the window is minimized.

## Version 1.46.0
### Improvements
- File name: the file to download now has the name and the version, `SublyCount-1.46.0.exe`. The version is also written at the top of the installer.
- Log: it records the time of the first number at each start.
### Performance
- Shorter startup: the browser works even before the window appears, and the first number is confirmed twice as fast.

## Version 1.45.0
### Bug fixes
- Close then reopen: the pages come back right away. The extension blocked them for 20 seconds.
- Start again while closing: starting SublyCount again while it is closing now works the first time.
- Startup without a network: the pages reload by themselves if the PC starts without internet.
### Performance
- Browser already open: the extension is told as soon as the app starts, and the window is embedded before YouTube Studio loads.
- Reading the number: it is read as soon as it appears, without waiting for the page to finish loading.

## Version 1.44.0
### Performance
- Browser closed: it opens right away with your page, without the 11 seconds of waiting.
- YouTube Studio pages: they enter the app while loading, both at the same time.

## Version 1.43.3
### Improvements
- Extension window: it now says that the name of the latest public subscriber is sent to the app, on this PC.
- Project page: the images are redone with the current version.

## Version 1.43.2
### Improvements
- Automatic update: turned on with the 1.43 features. Install it by hand once.

## Version 1.43.1
### Bug fixes
- Counter waiting: after an update made with the browser closed, the counter could keep waiting. The app restarts the extension by itself.

## Version 1.43.0
### New
- Latest public subscriber: it replaces the last refresh time. Extension 2.16 also reads the "Recent subscribers" card of YouTube Studio.
### Interface
- Reading time: it moves under the number.

## Version 1.42.1
### New
- Automatic update: this version is signed. Install it by hand once, the next ones will be offered in the app.

## Version 1.42.0
### New
- Animation in OBS: the digits roll with each subscriber gained or lost, like in YouTube Studio.
### Improvements
- OBS source: it reloads by itself after an update of the app.

## Version 1.41.0
### New
- New installer: update, repair, uninstall and rollback if there is an error.
- Signed updates: the app looks for them, if the published version contains the key.

## Version 1.40
### Performance
- App rewritten in C++: it no longer uses .NET, to take less memory.
### Interface
- Simpler settings: one row per setting.
