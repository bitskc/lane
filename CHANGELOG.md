# Changelog

All notable changes to Lane are documented here. The format follows
[Keep a Changelog 1.1](https://keepachangelog.com/en/1.1.0/), and Lane
uses [Semantic Versioning](https://semver.org/): while the major
version is 0, minor releases may still contain breaking changes.

## [Unreleased]

### Fixed

- macOS: Lane reads the clipboard only when you pick "Open clipboard URL" (or
  run `lane --clipboard`), not when the menu opens, which could raise a privacy
  prompt. The entry is always enabled, and a notification says when the
  clipboard holds no URL.

## [0.4.0] - 2026-12-24

### Added

- When a link opens without asking, the notification says why (your saved
  choice, a rule, a web app or the fallback) and has "Choose again", which
  shows the picker for that link. On Windows, click the message. Private opens
  have no such action.
- The picker says when a choice is already stored for the link, with "Forget".
  Ticking "Always" replaces it.
- Remembered destinations under Rules can be sent somewhere else.
- A browser you install or remove shows up in Lane a few seconds later,
  without Rediscover. A new profile inside a browser still needs Rediscover or
  opening Settings.
- Import rules from Hurl: give "Import settings" Hurl's UserSettings.json and
  its rules are added after yours. You see each rule, any program it would
  run, and everything that cannot be imported before anything changes.
- When Lane knows which app a link came from, Alt+F or the "?" list in the
  picker ticks "Always for links from" that app. It adds a rule, shown on the
  Rules page, and says so in a notification.
- Windows: rules by the app a link came from, so links from Slack can open in
  your work profile. Choose "The app it came from" on the Rules page. When the
  app cannot be told for certain, for example when Explorer passed the link on,
  no such rule matches. `lane --explain --from slack.exe <link>` tries one.
- The Rules page says when a rule can never apply because one above it
  always matches first, and offers to move it up.
- A new install shows a short checklist on the Overview page: make Lane the
  default browser, start at login, turn off browsers you do not use, and try
  the picker. Skip it at any time. Nothing changes until you press a button.
- Select several destinations under Browsers & apps to show, hide or move
  them together. Shift+click selects a range, and dragging one selected row
  moves them all. The per-row Default button is gone: choose the fallback
  target in the list above.
- Export and import settings under Preferences. Import shows what the file
  brings, including every command it would run, changes nothing until you
  confirm, and keeps your old settings as a backup.
- Alt+N (Option+N on macOS) in the picker opens the highlighted browser
  profile in a new window. Containers, web apps and custom apps say they
  have no such option.
- Alt+L (Option+L) or "Edit" in the picker changes the link before it is
  opened.
- "Recent links" in the tray menu lists the last 10 links, and choosing one
  shows the picker for it. Links opened in a private window are left out. The
  list is never saved, and Preferences can turn it off.
- macOS and Windows: hold Shift while clicking a link to get the picker, even
  when a rule or a remembered choice would open it. Apps that use Shift-click
  themselves (a browser opens a new window) never hand the link to Lane.
- Turn a whole browser off under Browsers & apps. All its profiles,
  containers and private windows leave the picker and the lists, and your
  per-row choices come back when you turn it on again.
- Lane runs on Windows. It finds the browsers Windows lists under Default
  apps with their Chromium and Firefox profiles, shows the picker over the
  current window, and sits in the notification area with a Quit entry.
  "Use Lane as default browser" adds Lane to the Default apps page and opens
  it, because Windows lets only you make that choice. Releases carry an
  unsigned `lane-<version>-windows-x86_64.zip`; there is no installer yet.
- "Test a link" on the Rules page shows where a link would go and why, the
  same way `lane --explain` decides it. It opens nothing and makes no
  network request.
- Rules can be moved up and down on the Rules page. Each rule is a one-line
  summary that opens for editing, and Add rule starts with an empty, focused
  field instead of `example.com`.
- The picker says when Lane changed a link ("Removed 3 tracking parameters",
  "Unwrapped Outlook link", "Expanded short link"). Alt+O or "Open original"
  opens the link as you clicked it.
- Clicking a short link no longer freezes Lane while it is expanded. If it
  takes more than a moment, a small "Expanding link" card appears; Esc stops
  waiting and asks where to open the short link itself.
- Profiles of the Firefox and Chromium snaps (Ubuntu's defaults) are found
  under `~/snap`, and stay separate from deb and Flatpak installs.
- Profiles of Helium and Yandex Browser are listed.
- All profiles made with Firefox's profile manager are listed under their
  own names, not only the one last in use, and they keep their place when
  you switch profile in Firefox. Lane reads Firefox's profile database and
  never writes to it.
- Release builds for Linux on x86_64 and aarch64. Pushing a `v*` tag now
  builds and tests Lane on GitHub's x86_64 and native Arm runners (inside
  a Fedora container) and attaches `lane-<version>-linux-x86_64.tar.gz`
  and `lane-<version>-linux-aarch64.tar.gz`, each with a `.sha256` file, to
  the GitHub Release. The same build runs on every pull request as the
  `package-linux` CI job, and `packaging/PKGBUILD` now lists `aarch64`.
- Native macOS app (`Lane.app`) for Apple Silicon: menu-bar status item
  (`LSUIElement`, no Dock icon), AppKit URL delivery and reopen-to-Settings,
  `NSWorkspace` default-handler registration for http/https, User
  Notifications, `SMAppService` login item, overlay that follows the
  active Space, and a monochrome tray glyph separate from the color app
  icon. Install via `packaging/mac/bundle.sh` into `/Applications`.
- Clipboard-to-Lane: "Open clipboard URL" in the tray/status-item menu
  (greyed when the clipboard holds no URL), `lane --clipboard`, and a
  Linux desktop Action (right-click Lane in the KDE menu). The clipboard
  text goes through the same rules/remembered/picker pipeline as a click.
  On Plasma Wayland, Lane reads via Klipper when the unfocused process
  cannot see the selection. On macOS, `lane://open?url=<encoded>` is a
  registered scheme, so a Shortcuts "Get clipboard -> Open URL" flow or
  `open "lane://open?url=..."` routes through Lane too.
- Lane now watches the default-browser association and notifies you when
  a browser update or another app takes it over, with a one-click
  "Restore Lane" action. It only speaks up if Lane was the default
  before, so it never nags a setup that left it off. Turn it off in
  Preferences (watchdogEnabled).
- The picker now shows an explicit empty state instead of a blank list.
  A filter that matches nothing explains that Esc clears the text, and
  when no destinations exist at all the card offers Alt+S to open
  Settings and Alt+R to rescan.
- An `Alt+P` shortcut in the picker opens the highlighted destination's
  private or incognito window instead of its normal one. It matches the
  exact sibling profile Lane already discovers (a Gecko profile's
  `:private` twin, a Chromium profile's `:incognito` twin), so a
  multi-profile browser never opens the wrong person's private window,
  and a Brave user hitting `Alt+P` never ends up in Brave's separate
  Tor window by mistake. Picking a container tab resolves to its parent
  profile's private window. If the highlighted destination has no
  private counterpart (a PWA, a custom action, some other app), Lane
  shows "No private mode for <name>" inline and leaves the picker open
  instead of opening anything. These launches never get written to
  "always use this for this site" memory and never show the site's
  host in the Plasma notification, since the whole point is to leave
  no trace of which site you visited privately.
- Optional per-Activity routing on Plasma. A new "Enable per-Activity
  routing" switch in Preferences (off by default) lets rules be limited
  to a specific Plasma Activity, so a Work rule never fires while a
  Personal Activity is on top. When a link does not match any rule,
  remembered destination, or PWA, a per-Activity fallback target
  (`activityDefaults` in config.json) wins over the global default.
  The current Activity is tracked from a cached signal, so clicking a
  link never waits on D-Bus, and on a desktop without Plasma Activities
  the switch simply does nothing: scoped rules apply everywhere and the
  global default still wins.

### Changed

- Lane rereads Firefox and Zen containers when they have been edited, so new
  and renamed ones show at the next click.
- The filter in the picker and the search on Browsers & apps match every word
  you type, in any order: "zen bank" finds "Zen · Banking".
- "Always for this site" no longer narrows to the first part of an address
  when that part is a number, one or two characters, or a language such as
  `en-us`: it offers the whole site. GitHub, GitLab, Bitbucket and Codeberg
  keep short owner names. Saved entries stay as they are.
- The picker is quieter. The footer shows Copy, Email, "? more" and "esc
  close"; press ? or click "more" for every action and its key, including
  Private window, which now has something to click. "Always for" stays on one
  line. No shortcut changed.
- When several rules match a link and point to different places, the first one
  now wins, so the order on the Rules page decides. Lane still asks if the
  picker is set to "Ask also when rules disagree" or "Ask only when rules
  disagree".
- A rule whose destination is gone says so in words, and the "Test a link"
  result lines up with its card. Screen readers hear which rule, row or
  setting each control belongs to.
- Overview shows the default browser as one clear button, and names the app
  that opens your links ("Brave Web Browser", not a file name).
- The picker is easier to read: a row no longer repeats its name on a
  second line, the selected row keeps readable text, a scroll bar shows
  when destinations are hidden, the "Always for" text wraps instead of
  being cut off, and the widen and narrow keys sit on their buttons.
- Settings follow the system font size, rows that accept the keyboard show
  a focus ring, and the wording on the Rules and Preferences pages is
  plainer. Remembered destinations say "Forget" on the row.
- Lane now strips common tracking parameters (`utm_*`, `fbclid`,
  `gclid`, and friends, plus YouTube/Spotify's `si`) before matching a
  link against rules and before the browser opens it, and this is on
  by default. Only the tracking parameters are removed; every other
  byte is kept, so base64 tokens, semicolon-separated values, and
  non-ASCII paths or hostnames are never re-encoded. Outlook Safe Links
  still open as the original wrapper unless `openUnwrapped` is set.
  Existing rules written against a tracking
  parameter itself (matching on `utm_source=`, for example) may need
  updating, since that parameter is now gone by the time matching
  happens. Turn off the new "Clean links before routing" switch in
  Preferences to go back to matching on the raw, unstripped link.
- One list, one order. The picker used to group rows into sections and
  always pinned its suggestion on top, which meant the order you set on
  the Settings page only applied inside each group. Now the picker shows
  a single flat list in exactly the order you arranged on Settings, the
  matching web app or remembered destination carries a "Suggested" badge
  wherever it sits, and the Settings page itself is one "Destinations"
  list where a browser can be dragged above a container or a web app
  below a custom app. Private windows stay in their own section since
  the picker never shows them.
- Lane's application layer no longer links KDE Frameworks (KF6): single
  instance, D-Bus activation, tray, and crash logging now run on stock
  Qt6 (`QLocalServer`, a hand-rolled `org.freedesktop.Application` D-Bus
  adaptor, `QSystemTrayIcon`, and an async-signal-safe crash logger)
  instead of `KDBusService`/`KStatusNotifierItem`/`KCrash`. The UI no
  longer loads Kirigami or kirigami-addons FormCard at runtime — it's
  Qt Quick Controls 2 in the Fusion style; on Plasma, KDE's
  platformtheme plugin still supplies native-ish colors and fonts with
  zero `org.kde` QML imports. Trade-offs: the tray icon has no KDE
  "Passive" auto-hide state anymore (it's always visible), and the
  crash dialog is now a log file under the app-data directory instead
  of KDE's crash reporter; there is no About dialog since Overview's
  Information card already showed version and license. Build:
  `extra-cmake-modules` is still required (KDE install-path
  conventions, not KF6 itself); no KF6 development package is required
  except optionally `kwindowsystem` (Wayland activation-token handoff).
  The packaged build now declares `kwindowsystem` and `plasma-activities`
  as real runtime dependencies (not just optional/build-time), since
  Lane links and uses both when present.

### Fixed

- The "?" list no longer pushes the picker off a short screen with large text.
- A container renamed or deleted in Firefox or Zen no longer comes back as a
  new, empty one. A renamed one opens by its new name, and a deleted one is not
  opened: the picker asks again.
- When two containers have the same name, Browsers & apps now says so and what
  to do, instead of listing one without a word.
- Starting a new copy of Lane while the old one runs now says which version is
  running, from which folder, and to quit it first. README has the update steps.
- "Suggested" now marks what Lane would really open: a rule, then your stored
  choice, then a web app.
- "Always for ..." in the picker is greyed out, with the reason, for local
  addresses and for links a rule already decides. It saved nothing useful there.
- "Always ask" is now "Ask also when rules disagree": remembered sites and web
  apps have always opened without asking.
- A browser that fails to start no longer takes the link with it: Lane looks
  for browsers again and shows the picker for the same link, with "Could not
  open in" and its name. It opens nothing by itself.
- Unticked checkboxes and switches that are off can be seen on a dark theme.
- Overview counts the same destinations as Browsers & apps, without private
  windows or the copy and email actions.
- Export and Import have their own icons where the system has no icon theme.
- A large system font no longer cuts off the text in drop-down boxes.
- A screen reader is told when the picker's list of actions opens (Qt 6.8 or
  later), and the list no longer promises keys 1 to 8 when there are fewer rows.
- A screen reader's press on the picker's "Always for" box, and on the switches
  and checkboxes under Browsers & apps, now changes the setting and not only
  the drawing.
- Rules: an address such as `github.com/bitskc` now works with "Look at"
  Domain or Path, including a pasted `https://` link. It means that site
  and that path or anything below it. Before, it never matched.
- Rules: a Domain pattern with a dot now matches whole parts of a site name
  only, so some rules match less. `x.com` no longer catches `dropbox.com`,
  `hub.com` no longer catches `github.com`, and `google.co` no longer
  catches `google.com`.
- Rules: in Path scope a pattern with a dot before the first `/` (such as
  `v1.0/api`) is now read as a site and path, not as text anywhere in the
  path. Start it with `/` to match part of a path.
- The Rules page says when a regular expression is not valid.
- Browsers & apps follows the system font size like the other settings pages,
  its lists sit in the same bordered cards, and a name too long for its row ends
  in an ellipsis and shows in full on hover.
- When the Lane that is already running does not take a link, a window now says
  so and keeps the link for you to copy. It used to vanish without a word.
  Lane opens no browser by itself.
- The Windows package ships only the SQLite database driver Lane uses, and
  the package test fails if it is missing.
- Long destination names show their start, and the section arrows under
  Browsers & apps are drawn on macOS and Windows.
- Chrome and Edge Beta, Dev and Canary, and Opera GX on macOS, list their own
  profiles instead of those of the stable browser.
- Icons are drawn on systems without a full icon theme, such as macOS,
  instead of leaving blank gaps.
- "Open Clipboard URL in Picker" and "Open Lane Settings" no longer claim
  global shortcuts by default. `Ctrl+Alt+S` and `Ctrl+Alt+Shift+V` are common
  inside applications. Assign your own in System Settings.
- Rules that look at a window title or program say in Settings that they
  cannot apply. A regular expression that backtracks without end no longer
  hangs Lane.
- Card borders and separators in Settings are visible in dark themes.
- Lane reports a window that fails to load, and a destination that vanished
  while the picker was open, instead of doing nothing.
- A link that arrives while the picker is open starts with an empty filter
  and the suggested row selected. Enter could open the previous choice.
- Copy and Email in the picker can be reached with Tab and pressed with
  Space. Rows in Browsers & apps can be reordered with Up and Down on the
  drag handle.
- The picker and hold bar grow with a larger system font. Warnings and hints
  are readable on light and dark themes.
- The tray icon no longer disappears when the icon theme lacks it, and
  starting at login works when Lane's path contains spaces.
- Settings, "Use Lane as default browser" and the takeover check no longer
  freeze Lane while `xdg-mime` runs. Reading the clipboard from Klipper no
  longer blocks either.
- The tray's "Open clipboard URL" is checked when the menu opens, so it is
  right on macOS and Plasma Wayland. Lane no longer reads the clipboard at
  startup, which could raise a privacy prompt on macOS.
- An unknown D-Bus action name now returns an error instead of doing nothing.
- Raycast commands start Lane as its own process, so Raycast unloading a
  command cannot take Lane down with it. Lane also survives its log output
  being closed.
- On macOS, a failure to take keyboard focus for the picker is now logged.
- A browser whose desktop entry sets variables (`Exec=env MOZ_X11=1 firefox`)
  is now launched with them. They used to be dropped.
- Custom handlers can no longer be `xdg-open`, `gio`, `kde-open` and similar
  programs, which hand the link to the default browser and so back to Lane.
  An existing one in config.json still works while another browser is the
  default; while Lane is, it reports why it cannot open.
- Flatpak handlers may only name a program inside the app with `--command`,
  and cannot run a bare runtime. Versioned interpreters such as
  `python3.12` are refused like `python3`. A saved handler that is refused
  stays in config.json instead of being deleted at the next save.
- Clean links no longer breaks preference, unsubscribe and gated pages.
  Newsletter keys the page itself reads (`mkt_tok`, `mc_eid`, `mc_cid`,
  `_hsenc`, `_hsmi`, `oly_enc_id`, `oly_anon_id`, `vero_id`) are still
  ignored when matching rules but stay in the URL that opens. A `;` in a
  query is now left alone as part of the value. `lane --explain` prints the
  URL that would open and resolves short links like a real click.
- `lane url1 url2` opens every URL, one after the other. Only the last one
  used to open.
- Rules, remembered sites and defaults that pointed at a duplicate
  Firefox/Zen container keep working after Lane merges the duplicates, and
  containers whose names differ only in case are no longer merged.
- The Rules page says when a rule or remembered site points at a hidden
  destination, and names an unknown Plasma Activity instead of showing "Any
  activity".
- "Open clipboard URL" no longer treats a copied file name or version number
  (`invoice.zip`, `main.cpp`, `v1.2`) as a web address.
- Settings lists Brave's Tor window with Brave's other private windows.
  Reordering destinations no longer adds an "Email link" row to the picker. A
  `holdMs` outside 400 to 5000 in config.json is brought into range.
- Plasma Wayland: the browser Lane launches from the picker (or the hold
  bar) came up behind the window you were using instead of in front of
  it. Lane never asked the compositor for an
  activation token: the build flags that enable the request were set on
  the `lane` executable instead of on the library holding the code, so
  the request was compiled out and every launch went out with no
  `XDG_ACTIVATION_TOKEN`. The flags now apply to the code that uses them,
  and the launched browser receives the token and is raised. The same
  change turns on the optional per-Activity integration wherever Plasma
  Activities is installed, which was likewise compiled out.
- macOS: with Qt Quick's threaded render loop the picker and hold
  overlays could come up mostly transparent because the fade-in froze
  partway. Lane now uses the basic render loop on macOS. Set
  `QSG_RENDER_LOOP` to override.
- The Settings section list is reachable from the keyboard. Tab lands on
  it, Up and Down move, and Enter or Space opens the section. Each
  entry exposes its name and whether it is selected.
- A Settings, picker, or hold window that fails to load is tried again
  the next time you open it, instead of staying blank for the rest of
  the session.
- NAT64 (`64:ff9b::/96`) and 6to4 (`2002::/16`) addresses are classified
  by the IPv4 they reach. A public address is not treated as local. A
  loopback, private, or link-local address still is.
- A link whose address contains an encoded space (`%20`) now opens with
  the space still encoded. The browser launch used to get a literal
  space, which Lane's own safety check then refused when the result
  came back around. A shortened link that redirects to a path like
  `Shared%20Documents/a.docx` is now followed to its real host, so rules
  for that host match instead of the shortener's. A Microsoft SafeLinks
  wrapper around such a link is unwrapped, and a bare host with a URL in
  its query (`example.com/login?next=https://example.com/home`) is no
  longer blocked as relative.
- Number badges, the Ctrl/Cmd+C label, and the comma/period ladder
  hints in the picker now hide when Tab moves focus off the filter
  field. Those keys only work while the field is focused, so leaving
  the hints up advertised dead shortcuts.
- Remembered destinations that point at a missing browser are no longer
  deleted by reload, Rediscover, or opening Settings. A discovery miss
  that lasts for the daemon's lifetime looked identical to an uninstall,
  so the old grace period still wiped routing decisions. Broken entries
  stay on the Rules page until Clear dead is pressed. A remembered entry
  for a deeper path (like `github.com/bitskc`) that points at an
  uninstalled browser no longer shadows a working entry for the site:
  routing now falls through to the next matching remembered key instead
  of stopping at the dead one.
- The picker's Ctrl/Cmd+C label now stays up while the filter has text
  (the key still works there) and only hides when the filter loses
  focus. Screen readers no longer announce the shortcut after focus
  moves off the field.
- In the picker, comma and period at either end of the destination
  ladder are no longer typed into the filter. Hovering a row no longer
  dismisses the "no private mode" notice. The empty-list shortcut hint
  uses the same per-platform labels as the other hints, and it appears
  when the destination list is actually empty.
- Duplicate same-name containers in a Firefox/Zen profile's
  containers.json (stale rows left when a container is re-created) no
  longer flood the picker. Discovery now keeps the first of each name
  and reports the dropped duplicates once.
- The rules list delegate declared an `enabled` property that shadowed
  Qt Quick's own `enabled` member; renamed to `ruleEnabled` to silence
  the runtime warning and remove a possible crash trigger.
- Browser drag handles now have a usable hit area. Slow animated drags
  keep the correct row identity, and canceled drags restore the order.
- Clicking a Settings switch now persists the change and keeps its
  binding to the underlying preference or rule.
- Rule and custom-app editors keep captions separate from typed text.
  Editing rules and adding custom apps work again.
- Nested fields scroll into view when focused.
- Crash logging no longer takes Qt locks or formats paths inside a fatal
  signal handler. Logs retain up to 200 recent lines, use private 0600
  permissions, and support main-thread stack overflow via an alternate
  signal stack. The unused Kirigami localization shim is removed.
- Closing Settings leaves the daemon running. QML engines are destroyed
  before their controller/models, avoiding shutdown binding errors.
- Concurrent startup no longer replaces a live routing socket. Framed
  IPC waits for acknowledgment and reports ambiguous delivery failures
  instead of replaying a URL or silently losing it.
- Default-browser registration and watchdog restoration change only
  HTTP/HTTPS handlers. HTML, mail, PDF and other schemes stay with their
  existing apps; takeover detection checks both web schemes.
- Theme icons no longer apply display scaling twice.
- The ECM tooling floor is separate from the optional WindowSystem API
  floor, and Qt 6.8-only QML policy setup is guarded. CI also builds with
  both optional KDE integrations disabled.
- The Flatpak container profile test now checks that `--profile` carries
  the sandbox-spelled path, not just that the host path is missing.
  Before, a container plumbing bug that fed in a wrong but non-host path
  would have passed silently.
- The comment on the Flatpak `--profile` translation now names its
  assumption: it expects the app's default persist layout. That holds
  even under `flatpak override --persist`, which only bind-mounts a
  homedir path to the same subpath; the residual risk is a profile store
  that is not reached through a persist bind mount at all.
- A bare `env -` prefix (POSIX-compat shorthand for `env --`) is now
  treated as an options terminator, matching real `env`. Previously
  Lane kept scanning tokens after it for more options, so
  `env - --debug --ignore-environment firefox` could resolve to the
  wrong program instead of stopping option parsing at the `-`.
- `env`'s signal-handling long options (`--block-signal`,
  `--default-signal`, `--ignore-signal`, `--list-signal-handling`) are
  now recognized, so `Exec=env --list-signal-handling firefox %u` and
  similar entries resolve to firefox instead of being dropped as an
  unparseable wrapper.
- A field code left over after an `env` prefix (for example
  `Exec=env --chdir=/tmp %u` with no real program token) is no longer
  mistaken for the program. The entry is correctly dropped instead of
  resolving to the literal `%u`.
- `env --verbose=x` (and other no-value long options given a `=value`
  they cannot take) is now rejected the same way real `env` rejects
  it, instead of silently accepting the option and discarding the
  value.
- `env` long options can now be abbreviated the way real `env` allows,
  as long as the abbreviation is unambiguous. `env --ignore-env firefox`
  and `env --chd /tmp firefox` now resolve to firefox instead of being
  dropped, matching `getopt_long`'s prefix matching. An abbreviation
  that could mean more than one option, like `env --i` (which could be
  `--ignore-environment` or `--ignore-signal`), is still rejected, the
  same way real `env` rejects it as ambiguous.
- `--verbose` is gone from the list of `env` options Lane recognizes.
  It was never a real GNU `env` option; the actual verbose/debug flag
  is `-v` or `--debug`, which Lane already handled. `env --verbose`
  now fails closed like any other option Lane doesn't recognize,
  instead of being silently treated as valid.
- When Lane drops a desktop entry because its `env` wrapper uses an
  option it can't parse, it now logs the entry's id and the offending
  Exec line, so the drop is visible instead of silent.
- Lane no longer deletes a remembered host the first time its browser
  goes missing from one discovery pass. A single missed discovery can
  happen for reasons that have nothing to do with the browser being
  gone, like a Flatpak export directory still being written mid-update
  or a systemd unit starting with a bare `XDG_DATA_DIRS`. Lane now
  waits for a target to be missing across several reloads in a row
  before it forgets which browser you picked for a site. Manually
  clearing dead entries from the Rules page still happens right away,
  since that's something you asked for directly.
- CI's merge-conflict-marker and trailing-newline guards now scan the
  whole tree (excluding review notes and the workflow file itself)
  instead of a fixed path allowlist, so a violation outside the
  allowlisted directories can no longer slip through unnoticed. The
  newline guard also flags an unexpected binary file instead of
  silently skipping it.

## [0.3.0] - 2026-09-28

### Added

- Browsers installed as Flatpaks (Zen, Firefox, LibreWolf, Floorp,
  Waterfox, Brave, Chrome, Chromium, Edge, Vivaldi, Opera, Thorium) are
  discovered correctly. Lane now finds their real profile store under
  `~/.var/app/<app-id>/...` instead of falling back to a fake default
  profile with no containers, and launches them with the Flatpak
  wrapper's own `run --branch=... --command=... <app-id>` arguments
  kept in front of its own `--profile`/`--new-tab` flags, instead of
  handing those flags to `flatpak` itself.

- `lane --list` includes a fourth `kind` column (`browser`, `container`,
  `pwa`, `action`, `app`) for agent inspection.

- CI rejects tracked files that still contain merge-conflict markers or
  agent conflict-tool output, leaked tool-artifact text (a pagination
  footer or internal artifact reference pasted into a file by mistake),
  or a missing trailing newline, and CONTRIBUTING now documents the
  install step `ctest` needs plus Flatpak fixture layout and openSUSE
  packages.

### Fixed

- The picker's top suggestion is always the first row again. Section
  grouping no longer buries the ranked pick below the first Web app or
  container, and the suggestion carries a "Suggested" badge.

- Flatpak Edge desktop entries whose `Name=` is "Microsoft Edge" are
  fingerprinted as Chromium/Edge again, so profile discovery no longer
  falls through to a generic default.
- Comments in `launcher.cpp` and `config.cpp` now describe the real
  flatpak argv gate and unknown-key warning behavior.
- Short-link unshorten requests send `User-Agent: Lane/<version>` from the
  build version instead of a hardcoded `Lane/0.1`.
- The config schema documents that `title` and `process` rule locations
  are compat-only and cannot match on Wayland.
- README's hold-bar tutorial now says the pause is opt-in via
  Preferences, matching the `holdAutoOpen` default.

- A second link clicked while Lane was still asking the compositor for
  an activation token could open in the right browser but with the
  wrong URL (the newer click's). The URL is now captured when the
  routing decision is made and carried through the async launch, so
  target and URL can no longer be mixed between clicks.
- Opening a link in a Flatpak browser profile (Zen, Firefox, and
  friends) no longer trips the "already running, but is not
  responding" dialog. Lane passed the host's
  `~/.var/app/<app-id>/...` profile path to `--profile`, but inside
  the sandbox the store is mounted at its persist path (`~/.zen` for
  Zen) and the running instance's remoting name is derived from that
  spelling, so the new launch could never find it. The `--profile`
  argument now uses the in-sandbox path.
- A queued click that decided to launch or hold left the picker
  showing the previous click's rows; picking one would then open the
  new URL in a stale destination. The picker now closes whenever a
  click's decision is not to pick.
- Removed the `recentTargetIds` and `toastMs` config keys. Both were
  written and loaded but never read, and `recentTargetIds` meant every
  link open rewrote the config file.
- `lane` invoked over D-Bus no longer guesses at argv[0] by matching
  the name "lane"; the program name is always stripped, so a renamed
  binary can no longer be mistaken for a URL.
- A burst of links arriving while Lane was busy expanding a short URL
  queued without bound and could open a train of stale windows later.
  The queue now keeps only the four most recent clicks.
- The hold duration range is now 400-5000 ms in all three places that
  define it: the config schema, the Preferences spinbox, and the
  settings setter (previously 400+, 400-5000, and 200-10000).
- Picker section order is fixed (Web apps, Containers, Browsers, …) so
  Firefox/Zen containers are not buried below every browser profile when
  `targetOrder` lists Brave/Firefox/Edge first.
- Opening Settings rescans installed browsers so the daemon is not stuck
  on a pre-upgrade or pre-install target list until Rediscover is clicked.

- Native browser desktop entries no longer leak their own Exec= flags
  into launch arguments. An entry like `Exec=/usr/bin/firefox
  --new-window %u` used to put `--new-window` in front of Lane's
  `--profile` flag, so the browser opened the profile directory as a URL.
  Only Flatpak entries keep their `flatpak run ... <app-id>` prefix now.
- Desktop entries whose Exec= line starts with `env VAR=...` (for example
  `Exec=env MOZ_X11=1 firefox %u`) are unwrapped to the real program at
  discovery instead of producing a target that silently failed every
  launch. Entries that unwrap to nothing are dropped.
- A hand-edited custom target can no longer reach a shell through
  `flatpak run --command=sh <app-id>`: flatpak launches now require the
  `run` subcommand and a real app id, reject a blocked interpreter in
  `--command`, and apply the same checks when exec is a symlink to
  flatpak under another name.
- Chromium profiles still listed in Local State after their directory was
  deleted no longer appear as dead targets.
- Quoted arguments in Exec= lines (like `--command="zen browser"`) are
  kept as a single argument instead of being split apart.
- Picker and hold overlay no longer require the optional layer-shell QML
  module; they failed to load entirely on systems without it.
- Default target buttons on the Browsers & apps page now show which
  destination is currently selected.
- Picker filter with no matches shows a "No matching destinations"
  message instead of an empty row, and Enter no longer tries to pick
  from an empty list.
- Picker card height counts only section headers visible in the eight-row
  viewport, not every section in the filtered model.
- Drag reorder on Browsers & apps clears its pending move id when a drop
  is cancelled, so the next drag does not move the wrong target.
- Browsers & apps search shows "No matches" when the filter hides every
  row. Section collapse controls, picker section headers, and destination
  ladder buttons now have accessibility names. Rename fields show a hover
  underline so they read as editable.
- Flatpak-only browser installs (no native desktop file anywhere
  `XDG_DATA_DIRS` points) are now discovered. Lane also scans both
  Flatpak export directories
  (`~/.local/share/flatpak/exports/share/applications` and
  `/var/lib/flatpak/exports/share/applications`), and warns once if
  flatpak is installed but neither directory contributed a desktop file.
- Opening Settings from the tray no longer rescans and resets browser
  models every time the window is activated. The rescan could prune a
  remembered host on a transient discovery miss while the user was mid
  edit; it now only runs when the settings window is not already open.
- The flatpak run-options gate no longer blocks legitimate launches that
  pass `--filesystem`, `--env`, `--socket`, or `--device`. Those
  sandbox-widening options were checked against the interpreter
  blocklist by the option value's basename, so `--env=SHELL=/bin/bash`
  read as basename `bash` and falsely blocked a launch that never runs a
  shell. Only `--command`, which actually replaces the sandboxed entry
  point, is policed now.
- `env`-wrapped Exec= lines no longer unwrap to a wrong or ghost program
  when the wrapper uses `-a`/`--argv0`, bundles short options like
  `-iu`, or uses `-S`/`--split-string`. `-a`/`--argv0` is now recognized
  as taking a value, and any option this parser cannot resolve
  (including `-S`/`--split-string`, which takes a whole shell-syntax
  string as one argument) drops the entry instead of guessing at the
  next token as the program.

## [0.2.0] - 2026-09-12

### Added

- Firefox and Zen contextual identities (containers) show up as
  destinations, one row per container per profile, e.g.
  "Zen · Default · Work". Launch wraps the http(s) URL in an
  `ext+container:name=...&url=...` argument passed to the browser;
  Lane itself still only ever opens `http`/`https` links, and does not
  register `ext+container` as anything it handles. Containers only
  show up for profiles where Lane can tell a protocol-handler
  extension is installed (Open URL in Container, Default Container
  Handler, or similar); without one, the browser has nothing to act
  on an `ext+container` link with.
- Picker rows are grouped under section headers (Browsers, Containers,
  Web apps, Actions). Container rows show their container color.
  Unmapped colors fall back to a neutral dot instead of black.
- Browsers & apps settings page has a search field and collapsible
  sections with counts in each header. Private windows start collapsed.
- Rules page warns when a rule's destination no longer exists, and
  offers a button to clear remembered destinations pointing at targets
  that are gone. Dead remembered entries are also pruned when config
  reloads.
- Hold duration is adjustable in Preferences (0.4 to 5 seconds), not
  just on or off.
- Picker and hold overlays expose accessibility roles and names, so a
  screen reader announces each destination and its number shortcut.
- Settings has a new Information section at the bottom of Overview,
  showing the running version, the license (PolyForm Noncommercial
  1.0.0, with a link to the full text), and a link to the project
  page on GitHub.
- "Check for updates" button in that same section asks GitHub for the
  latest release and tells you whether you're current, whether a
  newer version is out (with a link to it), or that the check failed.
  It only runs when you press the button. Lane never checks in the
  background or on startup, and it never downloads or installs
  anything itself; at most it offers to open the release page in your
  browser.
- Test coverage for the update checker's response handling and for the
  unshorten gates. Each update-check failure cause is proven to map to
  its own message, and the unshorten safety checks are exercised.

### Changed

- Picker shows eight rows instead of six.
- Overlay tints the desktop instead of dimming it out. (Picker/hold
  no longer blur the whole screen.)
- README and PKGBUILD build dependency lists now include
  `kcolorscheme` and `kcrash`, which a clean configure actually needs.
- PKGBUILD fetches the GitHub release tarball with a real checksum,
  installs the license file, and runs tests with
  `QT_QPA_PLATFORM=offscreen`.
- CLI docs in README and AGENTS.md list every option the binary
  accepts, including `--version`, `--settings`, `-p`, and
  `--rediscover`.
- `docs/config.schema.json` documents `kind` and `browserName` on
  `customTargets` entries (written on save; `kind` is ignored on load).
- Copy link moved out of the picker's destination list and into a
  small control in the footer, next to the `esc` hint. It no longer
  consumes a row or a number shortcut; the underlying action and its
  Ctrl+C binding are unchanged.
- The hold bar is now opt-in. `holdAutoOpen` defaults to off; turn it
  on in Preferences if you want the pause before silent opens. The
  `holdMs` schema minimum is 400 ms to match the Preferences slider.
- The Always checkbox now names the target it pins to. The picker
  footer shows `,` and `.` hints for the destination ladder, and the
  settings sidebar navigation has accessibility labels.

### Fixed

- Picker and hold overlays failed to load on current Kirigami (6.28),
  because they set `borderColor`/`borderWidth` directly instead of the
  grouped `border.color`/`border.width` properties. This made link
  clicks bounce in the taskbar and then do nothing. Fixed in
  `Picker.qml` and `Hold.qml`.
- Firefox-family browsers (Firefox, Zen, LibreWolf, Floorp, Waterfox)
  were launched with `-P <internal name>`, and on Zen that internal
  name is often `Default Profile` or `Default (release)`, which don't
  round-trip cleanly as a launch argument. Lane now launches with
  `--profile <folder>`, using the profile's real directory instead.
  Discovery also picks whichever config folder actually holds a
  browser's `profiles.ini` (instead of guessing based on folder
  order), skips profiles whose folder is gone or was never opened,
  and no longer lists a browser twice when two `.desktop` files point
  at the same install. Zen's install-default profile is now labeled
  "Default" instead of its raw internal name.
- The picker bound a number shortcut for a ninth row it never drew,
  so pressing 9 could open a destination that was not visible. Number
  shortcuts now match the eight visible rows.
- A failed launch (missing browser, bad custom command) did nothing
  and looked like Lane was broken. Lane now shows a notification
  naming the destination.
- Notifications never appeared. None of the `KNotification` call sites
  set a component name, so Plasma looked for `Lane.notifyrc` instead of
  the installed `app.lane.Lane.notifyrc` and dropped every toast. This
  affected the existing "Opened in" notice as well as the new
  launch-failure notice.
- Two conflicting rules combined with "never show the picker" honored
  neither rule and fell through to the default target. First match now
  wins, matching the documented decision order.
- Blocked links (`javascript:`, `file:`, credentials in the URL) used
  to show a normal picker whose rows could not open anyway. Lane now
  explains that it refused the link.
- A rejected custom app command showed nothing and the row never
  appeared. The error now shows inline in the add form.
- Link unshortening followed only one redirect, so a chained shortener
  left rules and the picker looking at an intermediate domain. Lane
  now follows up to four hops and stops on a loop.
- Picker number shortcuts (1 through the number of visible rows) and
  the `,`/`.` destination-ladder keys did nothing: the filter field
  held keyboard focus and swallowed the plain keypress before the
  `Shortcut` bound to it ever fired, so pressing a digit just typed
  into the filter. Ctrl+C had the same problem. These are now handled
  directly on the filter field instead of via `Shortcut`, so they work
  while the field has focus (as it always does) and the badges shown
  in the picker are honest about what pressing a key does. Return,
  Enter, Escape, Up, Down, and Alt+A were unaffected (the filter field
  does not claim those keys) and are unchanged.
- Opening a destination from the picker, the hold bar, or a silent
  rule/remembered open launched the target but never gave it focus,
  because Lane launched with no XDG activation token and the picker
  and hold overlays hold exclusive keyboard input at the moment of
  launch, which Wayland's focus-stealing prevention correctly refused
  to hand to an unauthorized process. Lane now requests a fresh
  activation token from the overlay that was on screen (or reuses
  whatever token this click's `openUrl()` call itself arrived with, for
  a silent open with no overlay involved) and hands it to the launched
  process via `XDG_ACTIVATION_TOKEN`, dismissing the overlay only after
  the token request is issued. A launch still proceeds immediately if
  no token can be obtained; it is just not raised.
- "Check for updates" always showed the same "Could not check for
  updates. Try again later." for every failure, whether the cause was
  no network connection, a rate limit, a 404, or an unparseable
  response, so a real problem (the GitHub repo slug changed ahead of
  the actual rename, and currently 404s) looked identical to being
  offline. Each cause now has its own message: DNS/connection/timeout
  failures say so, a rate limit names roughly when it resets, a 404
  names the repo slug and says releases were not found there (which
  covers both a missing repo and one with no releases yet, since
  GitHub's API answers both the same way), and a malformed 200
  response is called out as a bug rather than a network problem. A
  last-checked time is now shown next to the result, so pressing the
  button twice is visibly different from doing nothing.
- The picker window's height budgeted space for exactly two section
  headers regardless of how many were actually shown. With three or
  more kinds of destination present (containers, web apps, and custom
  apps, say), rows that should have been visible within the first few
  slots, including ones with a number-key shortcut, could be pushed
  below the scrollable fold. The picker now sizes itself from the
  real number of sections being shown.
- Dragging a row to reorder browsers or apps while a search filter was
  active could save an order different from what was visually
  dragged, because a filtered-out row keeps its slot in the underlying
  list even though it is drawn at zero height. Drag-reorder is now
  disabled while a filter is active; clearing the search box restores
  it.
- The picker footer put the Always checkbox, the destination ladder,
  and the key hints on one row, so a long target name pushed the
  footer past the card edge. The footer is now two rows and nothing
  clips (user-reported).
- A second click while a first link was still being unshortened could
  overwrite the in-flight click and cancel its hold. The in-flight
  click is now protected from re-entrancy.
- Lane segfaulted on X11 and non-wlroots compositors because the
  layer-shell surface could be null. A null check now skips the
  overlay instead of crashing.
- `lane --rediscover` and `lane --configure` were documented but the
  binary rejected them as Unknown option. Both are registered and
  work.
- Renaming, reordering, or hiding a target in settings triggered a
  full browser re-scan, which could reshuffle rows and lose the
  user's place. Cosmetic mutations now save without rediscovering.
- Remembered destinations pointing at targets that no longer exist
  were kept forever and could never match. They are now pruned when
  the config loads.
- Rules that match on window title or source process can never match
  on Wayland, because Lane cannot see the caller's identity there.
  They now warn once instead of silently never firing.
- A PWA scope like `/bits` matched any path that merely started with
  those characters, so `/bitskc` was wrongly treated as in scope.
  Scope matching now compares path segments.
- Unknown top-level keys in `config.json` were silently ignored, which
  hid typos and stale keys. They now log a warning naming the key.
- The settings page spawned `xdg-settings` on every read to check
  whether Lane is the default browser. The result is now cached and
  refreshed only when it can change, and refreshed every time Settings
  is opened, so an external change (e.g. via System Settings) is picked
  up without a restart.
- Every row on the Browsers & apps page (browsers, containers, web
  apps, custom apps, private windows) showed a drag handle, a toggle,
  and a "Default" button, but no name or icon. Each `ListView`'s
  `delegate` was a `Loader` whose `sourceComponent` pointed at a
  `Component` declared elsewhere in the file; objects a `Loader`
  creates from `sourceComponent` do not inherit the row's `model`/
  `index` context the way a `Component` used directly as `delegate`
  does, so every `model.name`/`model.iconName`/`model.hidden` binding
  inside the loaded delegate silently resolved to nothing. Each
  draggable section's delegate is now a plain `Item` wrapper (assigned
  directly as `ListView.delegate`, no `Loader`) holding the row's
  `ItemDelegate` as an ordinary child: plain children inherit `model`/
  `index` normally, and `Kirigami.ListItemDragHandle.listItem` still
  points at the inner `ItemDelegate`, not the wrapper, so the wrapper
  keeps the row's layout slot in the `ListView` while the delegate
  handle reparents the `ItemDelegate` during a drag, matching
  `ListItemDragHandle`'s documented contract. The private-windows
  section has no drag handle and keeps its `ItemDelegate` as the
  direct delegate.

### Security

- Custom targets loaded from `config.json` now go through the same
  shell and interpreter blocklist the settings window enforces.
  `launchTarget()` refuses a blocked interpreter, and `targetFromJson()`
  drops a bad entry at load time with a warning naming the id, keeping
  the rest of the config. Before this, a hand-edited or agent-edited
  `customTargets` entry pointing at `bash` or `python3` would run on
  the next matching click with no check.
- The blocklist above checked only the exec path's own basename, which
  two bypasses got past: an absolute exec that was itself a symlink to
  a blocked interpreter under an unrelated name, and a wrapper like
  `env` re-execing a blocked interpreter through its own args rather
  than being one itself. `isBlockedInterpreterChain()` now walks the
  full symlink chain from exec to whatever it actually resolves to,
  checking every hop's basename, and the blocklist itself now also
  covers re-exec wrappers (`env`, `xargs`, `sudo`, `pkexec`, `ssh`,
  `find`, and others that can run a different program than the one
  named in exec). This remains a blocklist, not a privilege boundary:
  editing `config.json` already requires write access to the user's
  home directory, so it is defense in depth against a hand-edited or
  agent-edited config, not protection against a locally compromised
  account.
- `Controller::persist()` (every settings, rule, target-order, and
  remembered-destination change) used to discard `saveConfig()`'s
  result. A failed atomic write (disk full, permissions, read-only
  `~/.config/lane`) was a silent no-op: the change looked saved and
  was gone on the next restart. Lane now shows a notification when a
  save fails.
- Config writes are atomic (`QSaveFile`, temp file plus rename). A
  crash or power loss mid-write can no longer truncate `config.json`.
- A config file that does not parse is moved aside to
  `config.json.corrupt-<timestamp>` with a warning instead of being
  silently replaced by defaults. Rules and remembered destinations are
  never discarded without a copy.

## [0.1.0] - 2026-09-11

First public release.

### Added

- Picker overlay: pick a target by number, filter by typing, or press
  Alt+A to remember a destination.
- Hold bar: a short pause (about 1.6 seconds) before a silent open, so
  you can stop it with Esc or Space. Explicit rules skip the hold.
- Two-pane settings window with Overview, Browsers & apps, Rules, and
  Preferences pages.
- Drag-reorder and rename for browsers and apps on the Browsers & apps
  page. Private/incognito windows are excluded from the drag order for
  their parent browser.
- Path-scoped memory for remembered destinations. `github.com/bitskc`
  can go somewhere different from `github.com`. Comma narrows the
  remembered path, period widens it.
- "Always for" now defaults to the path, not the whole host.
- Rules engine: match by URL with optional regex, scoped to
  any/domain/path. First match wins. Rule objects also accept
  `"title"` and `"process"` locations for compatibility, but those
  cannot match on Wayland because caller identity is not available.
- Discovery for Gecko profiles (Firefox, Zen, LibreWolf, Floorp,
  Waterfox), Chromium-family profiles (Brave, Chrome, Edge, Vivaldi,
  Opera), and `firefoxpwa` sites.
- Outlook safe-link unwrapping and optional link unshortening.
- Agent-friendly `~/.config/lane/config.json` with a published JSON
  schema (`docs/config.schema.json`), plus `lane --list`,
  `lane --explain URL`, and `lane --config-path` for inspecting
  config without the GUI. See `AGENTS.md`.
- `KStatusNotifierItem` tray icon with Settings and Rediscover actions.
- systemd user unit for autostart, installed to the systemd user unit
  search path.

### Changed

- Desktop entry, D-Bus service, and autostart files now use absolute
  paths to the installed binary, so Plasma's app menu and D-Bus
  activation find `lane` even when `~/.local/bin` is not on `PATH`.
- Lane claims a real D-Bus name, `app.lane.Lane`, instead of a
  placeholder, so the app menu can start it and duplicate launches
  hand off to the running instance.
- Project license switched to the PolyForm Noncommercial License 1.0.0.
  Personal and hobby use is free; commercial use needs a separate
  license. See `COMMERCIAL.md`.

### Security

- Lane only ever opens `http` and `https` URLs. It rejects `file`,
  `javascript`, `data`, and URLs with embedded credentials. Custom
  handlers run as argv, never through a shell.

[Unreleased]: https://github.com/bitskc/lane/compare/v0.4.0...HEAD
[0.4.0]: https://github.com/bitskc/lane/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/bitskc/lane/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/bitskc/lane/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/bitskc/lane/releases/tag/v0.1.0
