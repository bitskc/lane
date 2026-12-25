# Lane

Lane is a link router. It becomes your default browser, then sends each
click to the right browser profile, web app, or custom handler. It runs
on KDE Plasma (Linux), macOS and Windows.

If you run Zen for personal stuff, Firefox for work, and a GitHub PWA
for repos, Lane sorts that out without you thinking about it.

It is a Qt 6 Quick app that stays running in the background, so the
picker shows up instantly. Same idea as Browser Tamer, Choosy,
or Velja, but native to Plasma (and now macOS).

![Picker overlay](docs/screenshots/picker.png)
*The overlay you get when Lane does not already know where to send a link.*

![Hold bar](docs/screenshots/hold.png)
*The hold bar when enabled in Preferences. Press Enter to go now, Esc or Space to pick instead.*

![Settings overview](docs/screenshots/settings.png)
*Overview page: default browser, autostart, and discovered targets.*

## Releases

The version you have lives in [GitHub Releases](https://github.com/bitskc/lane/releases).
What changed between versions is in [CHANGELOG.md](CHANGELOG.md). Run
`lane --version` to check what's installed.

## What it does

Lane discovers Gecko profiles (Firefox, Zen, LibreWolf, Floorp, Waterfox)
and Chromium profiles (Brave, Chrome, Edge, Vivaldi, Opera, Helium,
Yandex), plus `firefoxpwa` sites. Flatpak-installed browsers are discovered too; their
profiles live under `~/.var/app/<app-id>/`. Desktop `Name=` wins over the
PWA manifest name.

Zen and Firefox containers (contextual identities) show up as
destinations too, wherever `containers.json` exists and the browser
has a protocol-handler extension installed to act on them.

Profiles made with Firefox's own profile manager are read from the
database under `Profile Groups/`, which Lane opens read-only. This needs
Qt's SQLite driver; Debian and Ubuntu package it as `libqt6sql6-sqlite`.

Decision order: rules first, then remembered destination, then unique
PWA if you prefer PWAs, then picker policy, then default.

Remembered destinations are path-scoped, not just host.
`github.com/bitskc` can go somewhere different from `github.com`. PWA
auto-open respects scope, so an origin-wide PWA scope like
`https://github.com/` does not grab tenant paths like `github.com/bitskc`.

Optional hold bar: when enabled in Preferences, Lane pauses for about 1.6
seconds before opening from a remembered choice, a unique PWA, or the default
target, so you can stop it. Explicit rules skip the hold and open immediately.

Opt-in default browser. Lane does not take mailto or PDF. Security: http
and https only. Lane rejects `file`, `javascript`, `data`, and URLs with
embedded credentials. Custom handlers run as argv, not through a shell.

## Tutorials

### First run

After you build and install:

1. Open Lane from your app menu. The settings window opens on the
   Overview page.
2. Turn on "Start Lane when I log in". This keeps the daemon running so
   the picker shows up instantly.
3. Click "Use Lane as default browser" when you are ready. Lane takes
   http and https only. mailto and PDF stay with their own apps.
4. Not ready to commit? Click "Try the picker" on the Overview page. It
   opens the overlay with a sample URL so you can see how it works
   without making Lane your default.
5. Click "Rediscover" if you install or remove a browser after the first
   run.

### Pick a destination

Say you click a link to `https://github.com/bitskc/lane`. Lane does not
know where you want it yet, so the picker overlay appears.

1. Press 1 through 8 to pick a target by number. Or type to filter the
   list, then press Enter to confirm.
2. Press Esc to cancel and do nothing.
   Alt+N (Option+N on macOS) opens a browser profile in a new window.
3. To remember this choice, press Alt+A or check "Always for
   github.com/bitskc". Next time you open a link to that destination,
   Lane skips the picker and opens it there directly.
   The box is greyed out, with the reason, where it would do nothing: local
   addresses and links a rule already decides.
   When a choice is already stored for the link, the picker says "Always opens
   in ..." with a "Forget" button, and ticking the box replaces it.
4. The checkbox remembers the path, not just the host. Checking "Always
   for github.com/bitskc" remembers `github.com/bitskc` by default, not
   all of `github.com`. Press comma to narrow the path further, for
   example down to a specific repo. Press period to widen it back out.
   The chevrons beside the checkbox do the same thing with the mouse.
5. When Lane changed the link (removed tracking parameters, unwrapped an
   Outlook link or expanded a short link), a line under the address says so.
   Press Alt+O or click "Open original" to open the link as you clicked it
   in the selected destination.

Every picker shortcut (on macOS, Option replaces Alt and Command replaces Ctrl).
Press ? on an empty filter, or click "more", to see this list in the picker and
run any of it with the mouse.

| Key | Action |
| --- | --- |
| 1 to 8 | Open that row (empty filter) |
| Up, Down, Enter | Move and open |
| Alt+P | Open in a private window |
| Alt+N | Open a browser profile in a new window |
| Alt+A | Always for this site |
| Alt+F | Always for links from this app (Windows, when the app is known) |
| Comma, period | Narrow or widen what "Always" remembers |
| Ctrl+C | Copy the link |
| Alt+E | Email the link |
| Alt+L | Edit the link |
| Alt+O | Open the original link |
| Alt+S, Alt+R | Settings, rescan (when no browsers are listed) |
| ? | Show or hide this list |
| Esc | Close the list, clear the filter, then cancel |

On macOS and Windows, hold Shift while you click a link to get the picker even
when a rule, a remembered choice or the default target would open it. Keep
Shift down until the picker appears. Some apps use Shift-click for something
else (a browser opens its own new window, an editor extends the selection), so
the link never reaches Lane there. Linux cannot do this: Wayland does not let
a background app see which keys are down.

### Open a recent link again

"Recent links" in the tray menu lists the last 10 links, newest first.
Choosing one shows the picker for it. The list shows the address without user
name or query string, is kept in memory only and is gone when Lane quits.
"Clear" empties it, and Preferences can turn it off. Blocked links are not
listed, and a link opened in a private window is left out or removed.

### Edit a link before opening it

Press Alt+L (Option+L on macOS) or click "Edit" to turn the address into a
text field. Enter applies the new address, which goes through the same
cleaning, expanding and safety checks as a clicked link, and the picker shows
it. Esc restores the old one. Only http and https addresses without a user
name or password are accepted.

### Stop a silent open

When "Pause before opening" is enabled in Preferences, Lane shows a hold
bar for about 1.6 seconds before launching from a remembered choice, a
unique PWA, or the default target.

1. The bar says "Opening in" followed by the target name, with a
   progress bar underneath.
2. Press Enter to open now, without waiting.
3. Press Esc or Space to cancel the hold and show the picker instead.
4. Written rules skip the hold and open immediately.
5. The hold is off by default. Turn it on in Preferences with "Pause
   before opening" if you want the countdown before each silent open.

### Teach it a rule

Rules send a link to a specific target without asking. You can add them
in the settings window or by editing the config file.

To add a rule in the UI:

1. Open Settings and go to the Rules page in the sidebar.
2. Click "Add rule".
3. Set "When the link matches" to `github.com/bitskc`.
4. Set "Look at" to "Path". This also covers everything below it, such as
   `github.com/bitskc/lane`, but not `github.com/bitskc-other`.
5. Set "Open in" to your work profile.
6. Make sure "Enabled" is on.

Now any link to `github.com/bitskc` opens in that profile. No picker, no
hold.

To add a rule by hand:

1. Run `lane --list` to get the target ID for your work profile.
2. Edit `~/.config/lane/config.json` and add a rule object to the
   `rules` array with the pattern, scope `"path"`, and the target ID.
3. Run `lane --explain https://github.com/bitskc/lane` to confirm the
   URL matches your pattern: the `reason` line says `rule`.
4. Run `lane --rediscover` so the running daemon reloads the file. Or
   restart the daemon if you prefer a clean process:

```bash
lane --rediscover
# or:
pkill -f "lane --daemon"
lane --daemon &
```

`lane --rediscover` is not a lightweight one-shot command. It goes through
the same D-Bus entry point as opening a link: if a daemon is already
running, the new process hands off to it and exits; if not, it starts the
full background process, reloads config, rescans targets, and stays
resident.

For Claude Code, Codex, and similar agents, see `AGENTS.md` for the full
config shape and CLI inspection commands.

## Config

`~/.config/lane/config.json` is the source of truth. The settings window
writes the same file. If you edit it by hand, run `lane --rediscover` to
reload the file and rescan targets in the running daemon (via D-Bus when
one is already up; otherwise it starts the full background process).
Restarting the daemon (`pkill -f "lane --daemon"` then `lane --daemon &`)
still works if you want a clean process.
Export and Import under Preferences save these settings to a file and load
them back. Import shows what the file brings before it replaces anything,
and keeps the old file as `config.json.backup-<time>`.

Coming from [Hurl](https://github.com/U-C-S/Hurl)? Give Import its
`%APPDATA%\Hurl\UserSettings.json`: its rules are added after yours, and
anything that cannot be carried over is listed.

## CLI

```
lane                              # open settings
lane --version                    # print the installed version
lane --help                       # print usage
lane --daemon                     # run in background, no window
lane https://example.com          # route a URL
lane -p https://example.com       # force the picker
lane --pick https://example.com   # force the picker
lane --explain https://claude.ai  # print the routing decision
lane --explain --from slack.exe https://claude.ai  # as if Slack sent it (Windows rules)
lane --config-path                # print the config file path
lane --list                       # print discovered targets
lane --settings                   # open settings
lane --configure                  # alias for --settings
lane --rediscover                 # reload config/rescan via running daemon (starts full process if none)
lane --clipboard                  # route the URL on the clipboard
```

The tray menu's "Open clipboard URL" does the same thing, greyed out when
the clipboard holds no URL. On macOS the entry is always enabled: Lane reads
the clipboard only when you pick it, and says so if there is no URL. On macOS you can route from Shortcuts or a
script with `open "lane://open?url=<encoded-url>"`.

### KDE Plasma Actions & Shortcuts

On KDE Plasma, Lane exposes desktop actions (accessible via right-click in
Kickoff / Task Manager, searchable in KRunner, and customizable in System
Settings → Shortcuts → Applications → Lane):

- **Open Clipboard URL** (`Ctrl+Alt+V`): routes the URL on the clipboard
- **Open Clipboard URL in Picker**: forces the picker open for the clipboard URL
- **Open Lane Settings**: opens the Settings window
- **Rescan Browser Targets**: reloads config and re-scans browser profiles

Only the first has a default shortcut. A global shortcut takes its keys away
from every application, so assign the others yourself if you want them.

### Raycast (macOS)

Two ways to control Lane from Raycast (especially helpful when a crowded
menu bar hides the status item):

#### 1. Native Raycast Extension (recommended)

A full TypeScript extension lives in `packaging/mac/raycast-extension/`.
To install it in one command:

```bash
packaging/mac/raycast-extension/install.sh
```

Raycast registers it immediately under Developer Extensions. The extension
stays installed in Raycast permanently.

Or manually: `cd packaging/mac/raycast-extension && npm install && npm run dev`.

Commands:
- **Open Clipboard URL in Lane**: routes the clipboard URL through Lane
- **Open URL in Lane**: native Raycast prompt with argument field (bare hosts auto-promote to `https://`)
- **Open Lane Settings**: brings up the Lane Settings window
- **Rescan Lane Targets**: reload config and re-scan browser profiles with HUD confirmation

#### 2. Standalone Script Commands (zero dependencies)

If you don't want Node/npm: ready-made bash scripts live in
`packaging/mac/raycast/`. Add that directory in Raycast → Settings →
Extensions → "Add Script Directory".

## Prebuilt Linux packages (x86_64, aarch64)

Releases after 0.3.0 carry `lane-<version>-linux-x86_64.tar.gz` and
`lane-<version>-linux-aarch64.tar.gz` (with `.sha256` files; 0.3.0 and
earlier have no tarballs), built on Fedora against its Qt 6, KDE Frameworks and
libstdc++ (Fedora 44 today). The binary uses Qt private API through its
compiled QML, so it runs on that Fedora release, or on a distro with the same
Qt 6 minor version and a libstdc++ and glibc at least as new. Install the matching
runtime packages (Fedora names: `qt6-qtbase`, `qt6-qtdeclarative`, `qt6-qtsvg`,
`layer-shell-qt`, `kf6-kwindowsystem`, `plasma-activities`), then extract at
`/`. On Arch, build from `packaging/PKGBUILD` instead. The `.sha256` files sit
next to the tarballs, so they catch a corrupted download but do not prove who
built the file.

```bash
sha256sum -c lane-<version>-linux-aarch64.tar.gz.sha256
sudo tar -C / -xzf lane-<version>-linux-aarch64.tar.gz
sudo update-desktop-database
```

To build a tarball yourself (its checksum will differ from a published
one), run `packaging/linux/build-tarball.sh`.

## Build (CachyOS / Arch)

For a system-wide install, use the PKGBUILD in `packaging/`:
`cd packaging && makepkg -si`. An AUR package is planned.

To install under `$HOME/.local` instead:

```bash
sudo pacman -S --needed cmake extra-cmake-modules ninja qt6-base qt6-declarative qt6-svg \
  kwindowsystem layer-shell-qt
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
ctest --test-dir build --output-on-failure
update-desktop-database "$HOME/.local/share/applications"
```

`kwindowsystem` is optional: without it, Lane still works, it just skips the
xdg-activation token handoff when launching a browser on Wayland (the
launched browser may open unfocused instead of raised).

`appstreamtest` only runs after `cmake --install`; before that it reports
"Not installed yet, skipping". Install to the same prefix you passed to
CMake so the manifest paths exist.

The install prefix is baked into the desktop and service files, so the
launcher finds the binary even when `$HOME/.local/bin` is not on PATH.
Run `update-desktop-database` after installing so the menu picks up the
new entry.

Launch Lane from the app menu, then click "Use Lane as default browser".
Turn on "Start Lane when I log in" so the first click is instant.

## Windows

Unpack `lane-<version>-windows-x86_64.zip` to a folder you will keep, such as
`%LOCALAPPDATA%\Programs\Lane`, and start `bin\lane.exe`. The program is not
signed, so SmartScreen warns the first time. Click "Use Lane as default
browser"; Windows Settings opens, where you choose Lane for HTTP and HTTPS.
Turn on "Start Lane when I log in" so the first click is instant. If you move
the folder, click the button and turn on "Start Lane when I log in" again.

To update:

1. Quit Lane from its tray icon.
2. Unzip the new version.
3. If the folder changed, click "Use Lane as default browser" and turn on
   "Start Lane when I log in" again.

A rule can look at the app a link came from: on the Rules page set "Match" to
"The app it came from" and enter its program name, for example `slack.exe`.
Windows names the app only when the app itself opened the link; when Explorer
or another system program passed it on, or for web views such as the new
Outlook, no such rule matches. When the app is known, the picker can also be
told to always open links from it: press Alt+F, or pick it in the "?" list.
That adds the rule for you; link rules higher on the Rules page still come
first. Window title rules do not work. The configuration is in
`%LOCALAPPDATA%\lane\config.json`.

To build it, install Visual Studio with the C++ workload and Qt 6 for MSVC:

```powershell
cmake -S . -B build -A x64 "-DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64"
cmake --build build --config Release
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
ctest --test-dir build -C Release --output-on-failure
cpack --config build/CPackConfig.cmake -G ZIP -C Release -B dist
```

## Build (macOS)

The macOS app is a plain Qt 6 bundle: `Lane.app`, `LSUIElement`, lives in
the menu bar, no Dock icon. Requires macOS 13 or newer on Apple Silicon.

```bash
brew install qt cmake ninja
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
ctest --test-dir build --output-on-failure
packaging/mac/bundle.sh build /Applications
```

`bundle.sh` renders `Lane.icns` from the SVG, runs `macdeployqt`, rewrites
Homebrew library paths to `@rpath`, and ad-hoc signs the bundle (set
`LANE_SIGN_IDENTITY` for an Apple Development identity). Installing to
`/Applications` matters: the System Settings default-browser list only
scans `/Applications`, not `~/Applications`.

On first run Lane asks for notification permission and offers "Use Lane
as default browser", which triggers the macOS consent prompt for
http/https. Lane stays in the menu bar; open it again (or click the
status item) to reach Settings. ⌘Q and the status-item "Quit Lane" both
quit the app.

## License

Source is available under the PolyForm Noncommercial License 1.0.0.
Personal and hobby use is free. Using Lane in a product you sell needs a
commercial license. See [COMMERCIAL.md](COMMERCIAL.md) for details.
