# lane Specification

## Purpose
Lane is a Plasma-native default-browser proxy: it discovers browsers, profiles, PWAs, and containers, routes links through rules and remembered destinations, and shows a picker overlay or hold HUD before opening.

## Requirements

### Requirement: Discover browser profiles
Lane SHALL discover Gecko and Chromium profiles from XDG desktop files plus `profiles.ini` / `Local State`.

#### Scenario: Gecko profile discovery
- **WHEN** a Gecko browser (Firefox, Zen, LibreWolf, Floorp, Waterfox) is installed with a `profiles.ini`
- **THEN** Lane lists each profile as a destination

#### Scenario: Chromium profile discovery
- **WHEN** a Chromium browser (Brave, Chrome, Edge, Vivaldi, Opera) has profiles in `Local State`
- **THEN** Lane lists each profile as a destination

#### Scenario: Desktop entry sets variables
- **WHEN** a browser's entry is `Exec=env MOZ_X11=1 firefox %u`
- **THEN** Lane launches `firefox` with `MOZ_X11=1` added to its environment

### Requirement: Discover PWAs
Lane SHALL discover firefoxpwa sites; the desktop `Name=` SHALL win over the manifest name.

#### Scenario: PWA name precedence
- **WHEN** a firefoxpwa site has both a desktop entry name and a manifest name
- **THEN** Lane uses the desktop `Name=`

### Requirement: Discover containers
Firefox/Zen containers (contextual identities) SHALL be destinations where `containers.json` exists and a protocol-handler extension is present. Containers of one profile whose names are exactly equal SHALL be one destination, the first in file order.

#### Scenario: Container target
- **WHEN** a profile has containers and a protocol-handler extension
- **THEN** Lane lists each container as a destination and launches it via `ext+container:` argv

#### Scenario: Names that differ in case
- **WHEN** a profile has the built-in "Work" and a user-made "work"
- **THEN** both are destinations

### Requirement: Route links
Lane SHALL route in order: explicit rules, path-scoped remembered destination, unique PWA scope, picker policy, default target. A saved target id that discovery merged into another target SHALL resolve to that target everywhere a target id is stored.

#### Scenario: Rule wins
- **WHEN** a URL matches an explicit rule
- **THEN** Lane opens it in the rule target immediately, with no hold

#### Scenario: Path-scoped memory
- **WHEN** the user remembers a destination for `github.com/bitskc`
- **THEN** Lane opens `github.com/bitskc/*` there, and other `github.com` paths still ask

#### Scenario: Merged duplicate container
- **WHEN** a rule, remembered destination or default names a container that was merged into another container of the same name
- **THEN** Lane opens the container that was kept, and the entry is not reported as broken

#### Scenario: Empty link
- **WHEN** Lane is asked to open an empty URL
- **THEN** it does nothing and shows no picker

### Requirement: Hold HUD on silent opens
Silent opens (remembered, PWA, default) SHALL show a hold HUD for `holdMs` unless `holdAutoOpen` is off, rendered with Qt Quick Controls.

#### Scenario: Hold cancels
- **WHEN** a silent open is held and the user presses Esc or Space
- **THEN** Lane cancels the launch and shows the picker

#### Scenario: Hold disabled
- **WHEN** `holdAutoOpen` is off
- **THEN** Lane opens immediately with no hold HUD

### Requirement: Picker overlay
The picker SHALL be a Wayland layer-shell overlay sized to the active screen, with exclusive keyboard and a 440px card that grows with the system font size. Type SHALL filter; 1-8 SHALL pick when the filter is empty; Enter, Esc, Alt+A, and Alt+P SHALL confirm, cancel, remember, and open in a private window. The overlay SHALL render using Qt Quick Controls with no Kirigami runtime dependency.

#### Scenario: Number pick
- **WHEN** the filter is empty and the user presses 1 through 8
- **THEN** Lane opens the corresponding row

#### Scenario: Remember with Alt+A
- **WHEN** the user presses Alt+A
- **THEN** Lane toggles Always for the current path scope
- **AND** if Always is enabled when the user confirms a destination, Lane remembers that destination for the current path scope and opens it

#### Scenario: Private window with Alt+P
- **WHEN** the user highlights a browser destination and presses Alt+P
- **THEN** Lane resolves the destination's private counterpart and launches it immediately without saving to remembered destinations

#### Scenario: Wayland exclusive input
- **WHEN** the picker shows on a Wayland compositor with layer-shell
- **THEN** it takes exclusive keyboard focus and dismisses on Esc

#### Scenario: Link arrives while the picker is open
- **WHEN** the picker is showing with a filter typed and another link is clicked
- **THEN** the filter is empty and the row suggested for the new link is selected

#### Scenario: Footer actions by keyboard
- **WHEN** the user presses Tab until Copy link or Email link has focus and presses Space
- **THEN** that action runs

#### Scenario: Large text
- **WHEN** the system font is larger than the platform's standard size
- **THEN** picker and hold bar text grow with it and the list scrolls rather than leaving the screen

### Requirement: Private profiles stay out of the picker
Private/incognito/Tor profiles SHALL stay available to rules but SHALL NOT clutter the picker.

#### Scenario: Incognito hidden
- **WHEN** a profile is private or incognito
- **THEN** it is not ranked in the picker but still matches explicit rules

### Requirement: Default browser is opt-in
Lane SHALL NOT take the default browser except through the settings button.

#### Scenario: Settings button
- **WHEN** the user clicks "Use Lane as default browser"
- **THEN** Lane registers as the default for http and https only

### Requirement: CLI without daemon
`lane --list` and `lane --explain URL` SHALL work without the unique daemon. `--explain` SHALL resolve the link the same way a click does and print both the URL used for matching and the URL that would open. Several URLs on one command line SHALL each be opened, in order.

#### Scenario: Explain
- **WHEN** the user runs `lane --explain https://example.com`
- **THEN** Lane prints the routing decision and exits

#### Scenario: Several URLs
- **WHEN** the user runs `lane https://a.example https://b.example` and both need the picker
- **THEN** the picker for `b.example` opens after the one for `a.example` is closed

### Requirement: Rediscover and configure
`lane --rediscover` SHALL rescan targets in the running daemon; `lane --configure` SHALL open settings.

#### Scenario: Rediscover
- **WHEN** the user runs `lane --rediscover`
- **THEN** the running daemon reloads config and rescans targets

### Requirement: Update checker
Lane SHALL check GitHub releases for updates and SHALL show the result in settings.

#### Scenario: Update available
- **WHEN** a newer release exists
- **THEN** the Overview page shows the new version

### Requirement: Legacy config migration
Lane SHALL migrate `~/.config/tern` config to `~/.config/lane` on first run.

#### Scenario: First run after rename
- **WHEN** Lane starts and finds `~/.config/tern/config.json` but no `~/.config/lane`
- **THEN** Lane copies the config and uses it

### Requirement: Security
Lane SHALL open only http and https; custom handlers SHALL run as argv, never through a shell. Lane SHALL judge a URL by a strict parse that never repairs malformed input into a different origin, SHALL classify a host as private or local on its canonical form, SHALL read a link document only when it is a regular file, and SHALL expand a URL placeholder only where the placeholder is a whole token. A Flatpak `--command` value SHALL be a bare name or a path under `/app`, never an interpreter, and the reference SHALL NOT be a runtime. A custom handler SHALL NOT be a program that only forwards links to the default browser.

#### Scenario: Refuse file URL
- **WHEN** Lane receives a `file:` or `javascript:` URL
- **THEN** it refuses to open it

#### Scenario: Shell rejected
- **WHEN** a custom handler uses `bash -c` or similar
- **THEN** Lane rejects it

#### Scenario: Windows interpreter rejected by name
- **WHEN** a custom handler's executable is `powershell.exe`, `pwsh.exe`, `python.exe`, `wscript.exe`, `cscript.exe` or `mshta.exe`
- **THEN** Lane rejects it, and an executable such as `firefox.exe` is still accepted

#### Scenario: Malformed URL is not repaired into another origin
- **WHEN** Lane receives `https://example.com..` or `http://example.com:99999/` as a click
- **THEN** after normalization the URL is still unsafe, and Lane does not open a rewritten host such as `https`

#### Scenario: Well-formed URLs still open
- **WHEN** Lane receives a URL with a literal space, `%20`, a stray `%`, an IDN host, a unicode path, an IPv6 literal or a port
- **THEN** it normalizes to a fully encoded URL that is safe to open, and `%20` is not decoded to a space

#### Scenario: Control and line-separator characters are refused
- **WHEN** a click contains CR, LF, NUL, U+2028 or U+2029
- **THEN** normalization leaves it unencoded and it is unsafe, and the sanitized form is empty

#### Scenario: Private host with a trailing dot
- **WHEN** a redirect target host is `localhost.`, `127.0.0.1.`, `2130706433.` or `metadata.google.internal.`
- **THEN** Lane treats it as private and does not follow the unshortened link
- **AND** `1.1.1.1.` is still public

#### Scenario: Private host in an IPv6 transition address
- **WHEN** a redirect target host is a NAT64 address such as `[64:ff9b::7f00:1]` or a 6to4 address such as `[2002:7f00:1::]` that embeds a private or loopback IPv4
- **THEN** Lane treats it as private
- **AND** `[64:ff9b::101:101]` (public 1.1.1.1) is not treated as private

#### Scenario: Link document is a decoy
- **WHEN** a `.webloc` file has a `URL` key and a separate note string containing `URL=https://evil.example/`
- **THEN** Lane routes the `URL` key's value and not the note

#### Scenario: Link document is not a regular file
- **WHEN** a `.webloc` or `.url` path is a fifo or a symlink to `/dev/zero`
- **THEN** Lane ignores it without blocking

#### Scenario: Link document entities
- **WHEN** a `.webloc` URL contains `&amp;`
- **THEN** Lane routes the URL with `&`

#### Scenario: Placeholder inside a longer token
- **WHEN** a custom argument is `--user-data-dir=%user`
- **THEN** it is passed unchanged, while `%u` and `--url=%u` expand to the URL

#### Scenario: Flatpak command outside the app
- **WHEN** a target runs `flatpak run --command=/tmp/evil com.brave.Browser`
- **THEN** Lane refuses to launch it, while `--command=brave` still launches

#### Scenario: Handler that forwards to the default browser
- **WHEN** the user adds `xdg-open $url` as a custom handler
- **THEN** Lane rejects it and says why
- **AND** a hand-edited one is not launched while Lane is the default browser

#### Scenario: Versioned interpreter
- **WHEN** a custom handler's executable is `python3.12`
- **THEN** Lane rejects it

#### Scenario: Refused handler already in the configuration
- **WHEN** config.json holds a custom handler Lane refuses, and Lane saves its settings
- **THEN** the handler is never offered or launched, and its entry is still in config.json

### Requirement: Strip tracking parameters
When tracking parameter stripping is enabled (`stripTrackingParams: true`), Lane SHALL remove well-known surveillance and campaign query parameters from HTTP and HTTPS URLs before matching rules or routing to a destination. Non-tracking query parameters SHALL remain unmodified in their exact byte order and encoding. The rest of the URL (scheme, host, path, fragment) SHALL NOT be re-encoded or altered. Parameters are separated by `&` only; `;` is data.

Lane SHALL remove identity keys, which landing pages read to recognise the reader, from `matchUrl` only and SHALL keep them in `openUrl`. Every other listed key is removed from both.

The stripping rule SHALL match:
1. Any query parameter whose percent-decoded key starts with `utm_` (case-insensitive).
2. Known global tracker keys (case-insensitive): `fbclid`, `gclid`, `gbraid`, `wbraid`, `msclkid`, `twclid`, `_ga`, `_gl`, `dclid`, `yclid`, `ttclid`, `li_fat_id`, `rb_clickid`, `s_cid`, `wickedid`, `igshid`; plus any key with prefix `hsa_` (case-insensitive). `ref` is NOT a tracker and is never stripped.
3. Host-scoped tracker keys: `si` SHALL be stripped only when the host is `youtube.com`, `youtu.be`, `music.youtube.com`, or `open.spotify.com`.
4. Identity keys (case-insensitive, `matchUrl` only): `mkt_tok`, `mc_eid`, `mc_cid`, `_hsenc`, `_hsmi`, `oly_enc_id`, `oly_anon_id`, `vero_id`.

#### Scenario: Campaign tracking parameters stripped
- **WHEN** Lane processes a URL containing `https://example.com/article?utm_source=twitter&id=42&fbclid=xyz`
- **AND** `stripTrackingParams` is `true`
- **THEN** Lane sets `matchUrl` to `https://example.com/article?id=42`; because the link is not a wrapped/shortened URL, `openUrl` equals that same clean `matchUrl`

#### Scenario: Stripping must not re-encode parameters or path
- **WHEN** Lane processes `https://bücher.de/café?token=YWJj==&utm_source=x#section?utm_source=y`
- **AND** `stripTrackingParams` is `true`
- **THEN** Lane produces `https://bücher.de/café?token=YWJj==#section?utm_source=y`
- **AND** the host is NOT converted to punycode, the path `/café` is NOT re-encoded, and `token=YWJj==` does NOT have `=` replaced by `%3D`

#### Scenario: Host-scoped tracker parameter (si)
- **WHEN** Lane processes `https://youtu.be/dQw4w9WgXcQ?si=abcdef123456&t=10`
- **THEN** Lane normalizes the URL to `https://youtu.be/dQw4w9WgXcQ?t=10`
- **AND WHEN** Lane processes `https://example.com/?si=search_idx&lang=en`
- **THEN** `si` is preserved as `https://example.com/?si=search_idx&lang=en`

#### Scenario: Case-insensitive and prefix utm stripping
- **WHEN** Lane processes `https://example.com/?UTM_Source=twitter&utm_id=GA123&q=query`
- **THEN** Lane normalizes the URL to `https://example.com/?q=query`

#### Scenario: Non-HTTP schemes ignored
- **WHEN** Lane processes a non-HTTP URL like `mailto:test@example.com?subject=Hello&utm_source=test`
- **THEN** the URL is left unmodified

#### Scenario: Safelinks (O365) wrapped links
- **WHEN** Lane processes an O365-wrapped link containing tracking parameters in the inner target
- **AND** `openUnwrapped` is `false`
- **THEN** trackers are stripped from `matchUrl` for rule evaluation, but `openUrl` remains the original O365 wrapper

#### Scenario: Identity key survives in the opened URL
- **WHEN** Lane processes `https://example.com/lp?mkt_tok=abc&utm_source=x`
- **THEN** `matchUrl` is `https://example.com/lp` and `openUrl` is `https://example.com/lp?mkt_tok=abc`

#### Scenario: Semicolon is data
- **WHEN** Lane processes `https://example.com/?q=foo;utm_source=bar`
- **THEN** the URL is left unmodified

### Requirement: Open in private window shortcut
While the picker overlay is displayed and a target is selected, pressing `Alt+P` SHALL resolve that target's exact private counterpart and launch it without saving to remembered destinations. If the target has no private counterpart, Lane SHALL fail closed.

#### Scenario: Alt+P pairs to exact profile counterpart
- **WHEN** the picker has `Firefox · Work` (`browser:firefox:work`) highlighted
- **AND** the host also has `Firefox · Personal` and `Firefox · Work (Private)`
- **AND** the user presses `Alt+P`
- **THEN** Lane launches `Firefox · Work (Private)` (`browser:firefox:work:private`)
- **AND** Lane does NOT launch `Personal (Private)` or Brave Tor

#### Scenario: Alt+P on container row maps to profile private window
- **WHEN** the picker has a container row highlighted (`browser:firefox:default:container:1`)
- **AND** the user presses `Alt+P`
- **THEN** Lane resolves the base profile ID and launches `browser:firefox:default:private`

#### Scenario: Alt+P on unsupported target fails closed
- **WHEN** the picker has a PWA, custom action, or generic target highlighted that lacks a private counterpart
- **AND** the user presses `Alt+P`
- **THEN** Lane does NOT launch a normal window
- **AND** the picker remains open and displays an inline notice "No private mode for <target>"

#### Scenario: Alt+P ephemeral privacy invariant
- **WHEN** a target is launched via `Alt+P`
- **THEN** Lane does NOT write to `config.remembered` regardless of `alwaysForHost` state
- **AND** the launch toast/notification does NOT disclose the host name in notification history

#### Scenario: Alt+P on a hidden target resolves its private counterpart anyway
- **WHEN** the highlighted target is marked `hidden` but still appears in the picker (hidden targets stay reachable via Alt+P)
- **AND** the user presses `Alt+P`
- **THEN** Lane resolves the private counterpart by exact id regardless of the counterpart's `hidden` flag, and launches it

#### Scenario: Alt+P fail-closed notice clears on selection or filter change
- **WHEN** the "No private mode for <target>" notice is shown
- **AND** the user moves the selection to a different target OR types in the filter box
- **THEN** the notice is cleared so a stale private-mode warning never sits under a different, private-capable target

### Requirement: Plasma Activity-scoped rules and defaults
Lane SHALL recognize the currently active KDE Plasma Activity. A rule MAY specify an `activity` filter matching either the Activity ID or Activity Name. When set, the rule SHALL only match when the specified Activity is active. In addition, Lane SHALL support per-Activity default destinations that override the global default when no explicit rule or path memory matches.

#### Scenario: Activity-specific rule match
- **WHEN** the current Plasma Activity is "Work"
- **AND** a rule specifies `activity: "Work"` and destination `Brave Work`
- **THEN** matching URLs route to `Brave Work`

#### Scenario: Activity rule mismatch
- **WHEN** the current Plasma Activity is "Personal"
- **AND** a rule specifies `activity: "Work"`
- **THEN** the rule does not match, and fallback evaluation continues

#### Scenario: Activity default destination fallback
- **WHEN** no rule or remembered path matches the incoming URL
- **AND** the current Activity has an assigned default destination in `activityDefaults`
- **THEN** Lane routes to the Activity's default destination instead of the global default

---

### Requirement: Default browser watchdog and restore notification
Lane SHALL periodically verify whether it remains the registered default handler for `x-scheme-handler/http` and `x-scheme-handler/https` in user associations. If an external process changes the association away from Lane, Lane SHALL issue a desktop notification identifying the new default browser and providing an action to restore Lane as the default browser.

#### Scenario: External takeover detection
- **WHEN** an external browser update sets `mimeapps.list` default for `x-scheme-handler/http` to another browser
- **AND** Lane's watchdog is enabled
- **THEN** Lane presents a notification with the message identifying the current default and an action button labeled "Restore Lane"

#### Scenario: User restores default via notification
- **WHEN** the user activates the "Restore Lane" action on the watchdog notification
- **THEN** Lane re-registers itself as the default handler for http and https

---

### Requirement: Empty picker recovery and guidance
When the picker overlay contains zero selectable destinations, it SHALL present explicit actionable feedback distinguishing between a search filter miss and an empty target discovery state.

#### Scenario: Search filter produces no matches
- **WHEN** the user types a search query that matches zero destinations
- **THEN** the picker displays "No matching destinations — press Esc or Backspace to clear"
- **AND** pressing `Esc` clears the search text instead of dismissing the picker

#### Scenario: Zero discovered browsers on system
- **WHEN** target discovery finds zero valid browser targets on the host
- **THEN** the picker displays "No browsers discovered — press Alt+S for Settings or Alt+R to Rediscover"
- **AND** pressing `Alt+S` opens the Settings window

### Requirement: System tray presence
Lane SHALL show a tray icon on platforms with a status-icon mechanism; activating it SHALL open the Settings window, and its context menu SHALL offer Settings and Rediscover browsers. On Linux the tray SHALL NOT offer Quit (the resident daemon owns link routing). On macOS the status-item menu SHALL additionally offer Quit Lane, because LaunchServices relaunches Lane on the next link click while Lane is the registered handler and a status item without Quit is not discoverable there.

#### Scenario: Tray activation
- **WHEN** the user clicks Lane's tray icon on Linux
- **THEN** the Settings window opens or raises

#### Scenario: Status-item activation on macOS
- **WHEN** the user clicks Lane's status item on macOS
- **THEN** the status-item menu opens, and choosing Settings opens or raises the Settings window

#### Scenario: Tray menu
- **WHEN** the user opens the tray context menu on Linux
- **THEN** it offers "Settings" and "Rediscover browsers" and no Quit entry

#### Scenario: Status-item menu on macOS
- **WHEN** the user opens the status-item menu on macOS
- **THEN** it offers "Settings", "Rediscover browsers" and "Quit Lane"

#### Scenario: Clipboard entry follows the clipboard
- **WHEN** the user copies a URL in another app and then opens the tray menu on Linux or Windows
- **THEN** "Open clipboard URL" is enabled
- **AND** Lane does not read the clipboard before the user opens the menu or asks for the clipboard URL

#### Scenario: Clipboard entry on macOS
- **WHEN** the user opens the status-item menu on macOS
- **THEN** "Open clipboard URL" is enabled and Lane does not read the clipboard
- **AND** choosing it with no URL on the clipboard shows a notification that says so

### Requirement: Application metadata
Lane SHALL set its application name, version, organization, and desktop-file identity directly on the application object without KDE metadata classes. The displayed version SHALL equal the CMake project version and the Overview page SHALL continue to show the PolyForm Noncommercial license notice.

#### Scenario: Version string
- **WHEN** the user runs `lane --version` or reads the Overview page
- **THEN** the displayed version equals the CMake project version

### Requirement: Crash log
Lane SHALL NOT depend on KDE's crash dialog. On fatal failure it SHALL write a crash log containing the terminating reason and recent log output to a file in the application data directory.

#### Scenario: Fatal log
- **WHEN** Lane aborts or hits an unhandled exception
- **THEN** a timestamped crash log exists under the application data directory

### Requirement: Settings window
The settings window SHALL present the same page model (Overview, Browsers & apps, Rules, Preferences) implemented with Qt Quick Controls and grouped card delegates inside scrollable pages, without Kirigami or kirigami-addons at runtime. Its section navigation SHALL be reachable and operable by keyboard alone, and its lists SHALL keep their rows alive across unrelated settings changes.

#### Scenario: Drag reorder persists
- **WHEN** the user drags a browser row to a new position in Browsers & apps while not filtering
- **THEN** `targetOrder` updates in config.json and the picker order follows

#### Scenario: Private windows are not orderable
- **WHEN** the Private windows section is shown in Browsers & apps
- **THEN** its rows show no drag handle and cannot be reordered

#### Scenario: Keyboard section navigation
- **WHEN** the user presses Tab until the section list has focus and then presses Down and Enter
- **THEN** the next section becomes current and its page is shown

#### Scenario: Section list exposes its state
- **WHEN** a screen reader inspects the section list
- **THEN** each entry has a name and a selected state, and the current entry is focusable

#### Scenario: Divider is visible
- **WHEN** the Settings window is shown
- **THEN** the divider between the section list and the page is one pixel wide

#### Scenario: Lists survive a settings change
- **WHEN** the user hides, renames or moves a target while another row is mid-drag-settle
- **THEN** unaffected rows are not destroyed and recreated, and the settle animation completes

#### Scenario: Two renames in one tick
- **WHEN** two rename edits finish in the same millisecond
- **THEN** both renames persist

#### Scenario: Keyboard reorder
- **WHEN** the user focuses a row's drag handle in Browsers & apps and presses Up or Down
- **THEN** the row moves one place, keeps focus, and the new order is saved

### Requirement: Platform styling without KDE QML runtime
The UI SHALL use the Fusion Qt Quick Controls style for its widgets and SHALL take its colors, fonts, and icons from the platform theme; it SHALL NOT require any KDE QML module at runtime.

#### Scenario: Plasma appearance
- **WHEN** Lane runs on Plasma with the KDE platformtheme plugin
- **THEN** controls render in Fusion with the user's Plasma colors and fonts

#### Scenario: No KDE modules loaded
- **WHEN** Lane runs on any host without Kirigami installed
- **THEN** the UI renders fully usable with zero `org.kde` imports resolved at runtime

#### Scenario: Icon missing from the theme
- **WHEN** the system icon theme has no icon by the requested name
- **THEN** Lane draws its own symbol in the text color instead of a blank gap

#### Scenario: Semantic text contrast
- **WHEN** a warning or error text is shown on a light or dark window background
- **THEN** its contrast is at least 4.5:1

### Requirement: Single in-flight click
Lane SHALL resolve one click at a time. The daemon SHALL expand short links without blocking its event loop. While a link is being expanded, Lane SHALL queue later opens and SHALL defer `--rediscover` and `--settings` until that click is applied. A queued link SHALL NOT replace a picker the earlier click left up, nor launch ahead of it. An older picker keeps acting on its own link until the "Expanding link" card replaces it, because the newest click wins. A D-Bus `Open` carrying several URIs SHALL give each URI the activation token it arrived with. When Lane is quitting, it SHALL NOT route, launch or drain queued links.

#### Scenario: Second link during expansion
- **WHEN** another link is clicked while a short link is being expanded
- **THEN** the first is routed when its answer arrives, and the second after it

#### Scenario: Second link while the first ends in the picker
- **WHEN** a second link is queued and the first leaves the picker up
- **THEN** the second opens after that picker closes

#### Scenario: Input during unshorten
- **WHEN** the user presses Return on an older picker before the "Expanding link" card replaces it
- **THEN** the previous link opens, as shown, and the new link is still routed when its answer arrives

#### Scenario: Quit during unshorten
- **WHEN** Lane is asked to quit while it is resolving a link
- **THEN** it does not open a window or launch a browser for that link

#### Scenario: SIGTERM
- **WHEN** the daemon receives SIGTERM
- **THEN** it exits through the normal shutdown path and runs the controller destructor

#### Scenario: Command during a click
- **WHEN** `lane --rediscover` reaches the daemon while a click is being resolved
- **THEN** discovery runs after that click is applied, not in the middle of routing it

#### Scenario: Several URIs in one Open
- **WHEN** a D-Bus `Open` carries three URIs and an activation token
- **THEN** each URI is opened with that token

#### Scenario: Queue overflow is visible
- **WHEN** more than four links arrive during one resolution
- **THEN** the oldest is dropped and a warning names it

### Requirement: Plist scan budget
Lane SHALL parse a macOS `Info.plist` within a fixed budget and SHALL drop a bundle that exceeds it instead of using a partial result. A binary plist converted for parsing SHALL be capped.

#### Scenario: Deeply nested plist
- **WHEN** an `Info.plist` nests dictionaries more than 32 levels deep
- **THEN** its bundle is not discovered, and a sibling bundle with a normal plist is

#### Scenario: Very wide plist
- **WHEN** an `Info.plist` has more than 20,000 elements
- **THEN** its bundle is not discovered

### Requirement: Default-handler state is derived from both schemes
Lane SHALL report that it handles only part of the links when exactly one of http and https resolves to Lane. It SHALL report it as the default only when both do, and SHALL report an unknown state when a query fails, never a partial one.

#### Scenario: Another browser owns both
- **WHEN** http and https both resolve to `firefox.desktop`
- **THEN** the state is unknown and the current handler is `firefox.desktop`

#### Scenario: Lane owns one
- **WHEN** http resolves to Lane and https resolves to `firefox.desktop`
- **THEN** the state is partial

#### Scenario: Query failure
- **WHEN** the handler query for either scheme fails
- **THEN** the state is not partial and Lane is not reported as the default

### Requirement: First-run onboarding opens Settings once
Lane SHALL open Settings for first-run onboarding at most once. An explicit Settings open SHALL consume the first-run state. On macOS, `--rediscover` and `--pick` SHALL NOT trigger onboarding.

#### Scenario: Settings opened explicitly on first run
- **WHEN** the user opens Settings before the first link launch completes
- **THEN** the later launch does not open Settings again

### Requirement: QML load failure is recoverable
When a Lane window's QML fails to load, Lane SHALL discard the failed engine so the next request to show that window retries, and SHALL notify the user.

#### Scenario: Retry after failure
- **WHEN** the picker QML fails to load once and is then fixed
- **THEN** the next picker request loads it without restarting Lane

### Requirement: Cross-thread discovery state
State read by Qt's image-loader thread SHALL be published as a complete value and SHALL NOT be mutated in place. Icons that call into the platform file-icon provider SHALL load on the GUI thread.

#### Scenario: Rediscover during icon load
- **WHEN** Rediscover runs while bundle icons are loading
- **THEN** no icon request observes a partially built path table

### Requirement: macOS key hints match the real shortcuts
On macOS the picker key list, tooltips, empty-state hints and the accessible names and descriptions of the picker controls SHALL show the macOS key names for the shortcuts that actually fire, taken from one per-platform table that also drives the shortcuts, so hint and shortcut cannot drift. Linux strings SHALL be unchanged. Escape SHALL still clear a non-empty field before cancelling, and digit keys, Return and arrows SHALL behave as on Linux.

#### Scenario: Copy shortcut
- **WHEN** the picker has focus on macOS and the user presses Command+C
- **THEN** the current URL is copied and the key list and accessible description name Command+C, not Control+C

#### Scenario: Letter shortcuts with a focused text field
- **WHEN** the filter field has focus and the user presses each macOS letter shortcut shown in the key list
- **THEN** its action fires and no stray character appears in the field

#### Scenario: Accessible names follow the table
- **WHEN** an accessibility client reads the email or private-window control on macOS
- **THEN** the shortcut it announces is the same one shown in the key list

#### Scenario: Escape ladder
- **WHEN** the filter field is non-empty and the user presses Escape twice
- **THEN** the first press clears the field and the second cancels the picker

#### Scenario: Linux hints unchanged
- **WHEN** the picker runs on Linux
- **THEN** it shows the existing `alt+...` and `^C` strings

### Requirement: macOS Dock presence, quit and Settings window
On macOS Lane SHALL run as an accessory app with no Dock icon. The status-item Quit Lane entry and the standard Quit shortcut in the Settings, picker and Hold windows SHALL share one quit path: if a pick is pending in the picker or Hold, the request SHALL cancel that pick and Lane SHALL keep running; otherwise Lane SHALL quit. When no `config.json` exists at launch, Lane SHALL open the Settings Overview, except that a first launch caused by a link SHALL route that link first and open Settings only after the pick or launch completes. Closing the Settings window SHALL hide it and leave routing running. The status-item icon SHALL be a template image that follows light and dark appearance.

#### Scenario: Quit with nothing pending
- **WHEN** the user chooses Quit Lane from the status item and no pick is pending
- **THEN** Lane quits

#### Scenario: Quit with a pending pick
- **WHEN** a URL is pending in the picker or Hold and a quit is requested by shortcut or menu
- **THEN** that pick is cancelled and Lane keeps running

#### Scenario: Relaunch after quit
- **WHEN** Lane is the registered handler, has quit, and the user clicks a link
- **THEN** the system starts Lane and the link is routed once

#### Scenario: First launch
- **WHEN** Lane starts on macOS with no `config.json` and no link to route
- **THEN** the Settings Overview opens

#### Scenario: First launch caused by a link
- **WHEN** Lane starts on macOS with no `config.json` because the user clicked a link
- **THEN** the link is routed first and the Settings Overview opens only after that pick or launch completes

#### Scenario: Close Settings
- **WHEN** the user closes the Settings window
- **THEN** the window hides, Lane keeps running, and choosing Settings from the status item shows it again

#### Scenario: No Dock icon
- **WHEN** Lane is running
- **THEN** no Dock icon is shown

### Requirement: macOS default-handler states in Settings
The Overview page on macOS SHALL show the current http and https handler by application name, SHALL show distinct states for Registering, Registered, Declined, Partial and another copy of Lane, and SHALL never display Registered until both schemes re-query to the running Lane. When notifications are denied, Overview SHALL show the notifications-off banner with a button that opens system notification settings.

#### Scenario: State shown while the system prompt is open
- **WHEN** the user pressed the default-browser button and the system prompt has not been answered
- **THEN** Overview shows Registering and the button is disabled

#### Scenario: Current handler named
- **WHEN** another application is the handler
- **THEN** Overview names that application before any button press

### Requirement: macOS appearance and displays
On macOS the picker, Hold and Settings SHALL follow the system light or dark appearance live, SHALL disable Hold ring and dim animations when the system reduced-motion preference is on, and SHALL open the picker on the display containing the pointer even when the frontmost app is on another display.

#### Scenario: Appearance changes while open
- **WHEN** the system switches from light to dark while the picker is open
- **THEN** the picker recolors without restarting

#### Scenario: Reduced motion
- **WHEN** reduce motion is enabled in system settings
- **THEN** the Hold ring and the dim fade do not animate

#### Scenario: Pointer on the second display
- **WHERE** a second display is attached and the pointer is on it when a link opens the picker
- **THEN** the picker appears on that display

### Requirement: Rules page tells the truth about unusable references
The Rules page SHALL show when a rule or remembered destination cannot take effect, and SHALL NOT display a different value in place of one it does not recognise.

#### Scenario: Hidden destination
- **WHEN** a rule or remembered destination points at a target the user hid
- **THEN** the page says the target is hidden, and "Clear broken entries" does not remove it

#### Scenario: Unknown Activity
- **WHEN** a rule names an Activity that no running Activity has as id or name
- **THEN** the page shows that value as unknown, not "Any activity"

### Requirement: Clipboard host detection
Lane SHALL treat scheme-less clipboard text as a link only when its host is a public IPv4 address or ends in a TLD-shaped label, and SHALL refuse a bare name ending in a common file extension.

#### Scenario: File name
- **WHEN** the clipboard holds `invoice.zip`, `main.cpp` or `v1.2`
- **THEN** Lane does not offer to open it

#### Scenario: Deliberate address
- **WHEN** the clipboard holds `example.zip/x`
- **THEN** Lane opens `https://example.zip/x`

### Requirement: Rule order is priority
Lane SHALL use the first rule in the saved order that matches a link and has a usable target. When the picker policy is `conflict` or `always` and matching rules name different targets, Lane SHALL show the picker instead. Settings SHALL let the user move a rule up or down by keyboard and mouse and SHALL save the order. A rule with an empty pattern SHALL match nothing.

#### Scenario: First match
- **WHEN** two rules match a link, name different targets, and the picker policy is `no-rule`
- **THEN** Lane opens the link in the target of the upper rule

#### Scenario: Move a rule
- **WHEN** the user presses Move down on a rule
- **THEN** the rule and focus move together and the new order is saved

#### Scenario: New rule
- **WHEN** the user presses Add rule
- **THEN** an empty rule appears with its pattern field focused, and it matches no link

### Requirement: Excluding a browser
Lane SHALL let the user turn off an installed browser as a whole. Every target of that browser, including ones discovered later, SHALL behave as a hidden target and SHALL be left out of the Destinations and Private windows lists. Per-target hidden choices SHALL NOT change.

#### Scenario: Turn a browser off
- **WHEN** the user switches Firefox off in the Browsers section
- **THEN** none of its profiles, containers or private windows appear in the picker or the lists, and Firefox stays in the Browsers section

#### Scenario: Turn it back on
- **WHEN** the user switches it on again
- **THEN** its targets return with the hidden choices they had before

#### Scenario: The fallback target belongs to it
- **WHEN** the chosen fallback target is in a turned-off browser
- **THEN** Settings states that it is not used and names the target used instead

### Requirement: Test a link in Settings
The Rules page SHALL show where an entered link would go and why, deciding it the same way as `lane --explain`, and SHALL NOT open anything or make a network request while doing so.

#### Scenario: Rule
- **WHEN** the user enters a link that a rule matches
- **THEN** the page names the destination and the rule

#### Scenario: Refused link
- **WHEN** the user enters a link Lane would not open
- **THEN** the page says it is refused

#### Scenario: Short link
- **WHEN** the user enters a short link and expansion is on
- **THEN** the page says a real click expands it first, without expanding it

### Requirement: Short link expansion is visible and cancellable
When expanding a short link takes longer than about 150 ms, Lane SHALL show an "Expanding link" card, and Esc SHALL cancel the expansion and open the picker for the short link itself. Rules SHALL apply to the expanded link. A redirect answer that arrives after cancel or quit SHALL be ignored.

#### Scenario: Fast answer
- **WHEN** the shortener answers within 150 ms
- **THEN** no card is shown

#### Scenario: Cancel
- **WHEN** the card is showing and the user presses Esc
- **THEN** the picker opens for the short link, and a later answer changes nothing

### Requirement: The picker reports link changes
When the URL the picker will open differs from the clicked one because Lane removed tracking parameters, unwrapped an Outlook link or expanded a short link, the picker SHALL show one line saying which, and SHALL offer "Open original" (Alt+O), which opens the clicked link in the selected destination under the same safety checks. Otherwise it SHALL show neither.

#### Scenario: Cleaned link
- **WHEN** the picker shows a link Lane removed two tracking parameters from
- **THEN** it says "Removed 2 tracking parameters", and Alt+O opens the link with them

#### Scenario: Wrapper opened as it is
- **WHEN** an Outlook link is unwrapped for matching only
- **THEN** the picker shows no change line

### Requirement: Bulk editing destinations
Browsers & apps SHALL offer a select mode on Destinations in which the user can show, hide and move several destinations at once. Moved destinations SHALL form one block that keeps their relative order. The selection SHALL survive the list refreshing, and SHALL drop destinations that no longer exist.

#### Scenario: Move several to the top
- **WHEN** the user selects several rows and chooses Move to top
- **THEN** they become the first rows in their current relative order

#### Scenario: Drag a selection
- **WHEN** the user drags the handle of a selected row
- **THEN** every selected row moves to the drop position

#### Scenario: Range while filtered
- **WHEN** a search filter is active and the user Shift+clicks a second row
- **THEN** only the shown rows between the two are selected

#### Scenario: Leaving
- **WHEN** the user presses Escape or Done
- **THEN** select mode ends and the selection is cleared

### Requirement: Shift asks for the picker
On macOS and Windows, a web link that arrives while Shift is held SHALL show the picker, whatever rules, remembered choices, the default target or the pause before opening would do. The key SHALL be read by the process the click reached first. Where the OS cannot report it, Lane SHALL NOT mention it in Settings.

#### Scenario: Rule overridden once
- **WHEN** a link that matches a rule arrives with Shift held
- **THEN** the picker is shown and nothing is launched

#### Scenario: Forwarded between processes
- **WHEN** a second Lane process started with Shift held forwards its link
- **THEN** the running Lane treats the link as held with Shift

#### Scenario: Unsafe link
- **WHEN** an unsafe link arrives with Shift held
- **THEN** the picker still shows the blocked warning

### Requirement: Recent links
The tray menu SHALL list the last 10 links that reached Lane, newest first and without repeats, and choosing one SHALL show the picker for it. The list SHALL be held in memory only, SHALL NOT be written to disk, config or logs, and labels SHALL NOT contain user info or a query string. The menu SHALL offer "Clear", and Preferences SHALL be able to turn the list off, which empties it. A blocked link SHALL NOT be listed. A link opened in a private window, by any route, SHALL be removed from the list.

#### Scenario: Reopen a link
- **WHEN** the user chooses a recent link
- **THEN** the picker opens for that link

#### Scenario: Opened privately
- **WHEN** a listed link is opened in a private window
- **THEN** it is no longer listed

#### Scenario: Secrets left out of the label
- **WHEN** a link with a query string is listed
- **THEN** its label shows the host and path only

#### Scenario: Turned off
- **WHEN** the user turns recent links off
- **THEN** the list is emptied and the menu entry is hidden

### Requirement: Edit the link in the picker
The picker SHALL let the user edit the link (Alt+L). The field SHALL hold the address as it was before link rewrites, so that applying it never rewrites it twice while a newly typed address is still rewritten. While an edited short link is being expanded the picker SHALL be hidden. Enter SHALL run the edited address through the same pipeline as a clicked link and show the picker for the result without opening it. Esc SHALL restore the previous link. An address that is not a safe http or https URL SHALL be refused with a visible reason. While editing, controls that would open or share the previous link SHALL be disabled.

#### Scenario: Edited address
- **WHEN** the user applies an edited address with a tracking parameter
- **THEN** the picker shows it cleaned and nothing is launched

#### Scenario: Refused address
- **WHEN** the user applies a file or javascript address
- **THEN** the picker says why and keeps the previous link

#### Scenario: Escape
- **WHEN** the user presses Esc while editing
- **THEN** the field closes and the picker stays open with the previous link

### Requirement: Discover snap browser profiles
Lane SHALL read the profiles of the Firefox and Chromium snaps from
`~/snap/<name>/common/`, and SHALL keep them separate from native and Flatpak
installs of the same browser.

#### Scenario: Snap beside a native install
- **WHEN** both a deb Firefox and the Firefox snap have profiles
- **THEN** each desktop entry lists only its own profiles
- **AND** a saved `browser:firefox_firefox:default` id opens the snap's default profile

### Requirement: Discover profiles of more Chromium browsers
Lane SHALL list the profiles of Helium, Yandex Browser and the Beta, Dev and
Canary channels of Chrome and Edge from each one's own user data directory, and
of Opera GX on macOS.

#### Scenario: Chrome Beta beside stable Chrome
- **WHEN** both are installed
- **THEN** each lists only its own profiles

### Requirement: Export and import settings
Settings SHALL export the config file format to a file the user picks and SHALL import such a file. Import SHALL refuse a file over 1 MB, one that is not a JSON object with Lane keys, or one with a value of the wrong type. Before changing anything it SHALL show the number of rules, custom destinations and remembered sites, every custom command line and link rewrite, and the rules whose destination is missing, and SHALL wait for confirmation. It SHALL keep the old file as a timestamped backup, write atomically, and SHALL NOT change the default browser or start at login.

#### Scenario: Cancel
- **WHEN** the user cancels after seeing the summary
- **THEN** nothing changes

#### Scenario: Refused file
- **WHEN** the file cannot be used
- **THEN** the page says why and the settings are as before

#### Scenario: Confirm
- **WHEN** the user confirms
- **THEN** the imported settings apply at once and the old file is kept beside the new one

### Requirement: Open in a new window
Pressing Alt+N (Option+N on macOS) in the picker SHALL open the link in a new window of the highlighted Gecko or Chromium profile, with the URL as one argument, and SHALL honour "Always for this site". For any other destination, containers included, the picker SHALL stay open and say the option is unavailable.

#### Scenario: Profile
- **WHEN** the user highlights a browser profile and presses Alt+N
- **THEN** the browser is asked for a new window with that profile

#### Scenario: Unsupported
- **WHEN** the user presses Alt+N on a container, web app or custom app
- **THEN** nothing opens and the picker says why

### Requirement: Picker key list
The picker SHALL keep its footer to the Copy and Email buttons, a button that opens the key list, and the Escape hint. Pressing "?" with an empty filter field, or that button, SHALL show in place of the destinations every picker action with its shortcut, each operable by mouse, keyboard and screen reader. While the list is shown, number keys and Return in the filter field SHALL NOT open a destination, and Escape SHALL return to the destinations.

#### Scenario: Open and close
- **WHEN** the filter is empty and the user presses "?" and then Escape
- **THEN** the key list appears and then the destinations return with the picker still open

#### Scenario: No invisible pick
- **WHEN** the key list is shown and the user presses 1
- **THEN** the destinations return and nothing is opened

#### Scenario: Private window by mouse
- **WHEN** the user opens the key list and clicks "Private window"
- **THEN** it acts on the selected destination as Alt+P does

### Requirement: Checkboxes and switches answer a screen reader
A screen reader's toggle or press action on a checkbox or switch SHALL change the setting it shows, as a click does.

#### Scenario: Press the Always checkbox
- **WHEN** an accessibility client presses "Always for" in the picker
- **THEN** the box is ticked and the choice will be remembered

### Requirement: Failed hand-off keeps the link
When a Lane process cannot hand its command to the running instance and cannot
become the running instance, it SHALL show a window that names the problem,
shows any link it was given and offers to copy it. It SHALL NOT open a browser,
SHALL NOT end another process and SHALL NOT log the link. Failures that follow
while the window is open SHALL add their links to it. A start with --daemon
SHALL show nothing.

#### Scenario: Running instance does not answer
- **WHEN** a link is opened and the running Lane does not acknowledge it
- **THEN** a window shows the link with a button that copies it

#### Scenario: More clicks while the window is open
- **WHEN** another link fails the same way
- **THEN** it appears in the same window

#### Scenario: Background start
- **WHEN** lane --daemon cannot reach the running instance
- **THEN** it exits without a window

### Requirement: Rules by sending app
On Windows a program rule SHALL match the file name of the app that opened the link. Lane SHALL treat the sender as unknown when it cannot be certain: the parent is a shell, a broker, a shared web view or Lane itself, its process id was reused, or it cannot be read. An unknown sender SHALL match no program rule. The sender SHALL NOT be written to logs or disk. The Rules page SHALL offer program rules only where the sender can be seen, and `lane --explain` SHALL accept a sender with `--from`.

#### Scenario: Link from an app
- **WHEN** a program rule names `slack` and Slack opens a link
- **THEN** the link opens in the rule's destination

#### Scenario: Handed on by the shell
- **WHEN** the parent of the started process is `explorer.exe`
- **THEN** no program rule matches

### Requirement: Address and domain patterns
For plain patterns in Domain or Path scope, a host followed by "/" (an http or https scheme is allowed) SHALL match that host or a subdomain with that path or one below it, at segment boundaries. A Domain pattern with an inner dot SHALL match only whole host labels. The Rules page SHALL say when a regular expression is invalid. Clicks, --explain and Test a link SHALL use the same matcher.

#### Scenario: Owner path
- **WHEN** the pattern is github.com/bitskc
- **THEN** https://github.com/bitskc/lane matches and https://github.com/bitskc-other does not

#### Scenario: Short domain
- **WHEN** a Domain pattern is x.com
- **THEN** dropbox.com does not match

### Requirement: Installed and removed browsers
Lane SHALL rescan by itself after a program is installed or removed, without polling, and SHALL NOT rescan while the picker is open or a link is being routed.

#### Scenario: A browser is installed while the picker is open
- **WHEN** a browser is installed while the picker is open
- **THEN** the list stays as it is until the picker closes, and then includes the new browser

#### Scenario: A browser is removed
- **WHEN** a browser is uninstalled while Lane is running
- **THEN** it leaves the list without the user choosing Rediscover

### Requirement: Rules that can never apply are pointed out
The Rules page SHALL say when an enabled rule can never apply because an enabled rule above it with a usable destination matches everything it does, and SHALL say nothing when that is not certain. Where the picker policy asks about disagreeing rules, a rule with a different destination from the one above still counts and SHALL NOT be noted.

#### Scenario: Broad above narrow
- **WHEN** "example.com" is above "docs.example.com" with another destination and the policy does not ask
- **THEN** the lower rule names the upper one and offers to move above it

#### Scenario: Asking policy
- **WHEN** the same two rules are used with the "conflict" or "always" policy
- **THEN** there is no note

### Requirement: Failed launch offers the link again
When a destination fails to start, Lane SHALL rescan destinations and show the
picker for the same link, without the failed destination, saying which one did
not open. It SHALL NOT open any destination until the user chooses one, SHALL
wait while another link has the picker or hold bar, and SHALL do this once per
link: a second failure only notifies. After a failed private open the link
SHALL NOT enter recent links.

#### Scenario: Browser is gone
- **WHEN** a rule, a remembered choice or the user picks a destination that does not start
- **THEN** the picker shows that link and says it could not open there

#### Scenario: Private open fails
- **WHEN** a private window fails to start
- **THEN** the picker returns, nothing opens and the link is not listed in recent links

### Requirement: Offered destination when the path names no owner
When the first path segment is all digits, one or two characters, or a locale such as en-us, the picker SHALL offer the host alone as the destination to remember, except on github.com, gitlab.com, bitbucket.org and codeberg.org.

#### Scenario: Section letter
- **WHEN** the link is reddit.com/r/kde
- **THEN** the offered destination is reddit.com

#### Scenario: Short owner on a code host
- **WHEN** the link is github.com/ab/repo
- **THEN** the offered destination is github.com/ab

### Requirement: Choose again after a silent open
When a link opens without the picker because of a saved choice, a rule, a web
app or the fallback, the launch notification SHALL say why and SHALL offer
"Choose again", which shows the picker for that link. Where notifications have
no buttons, clicking the message SHALL do it. Lane SHALL keep only the newest
such link, in memory only, and SHALL drop it once used. A private open SHALL
NOT offer the action or state a reason. With notifications off nothing SHALL be
kept.

#### Scenario: Wrong browser from a saved choice
- **WHEN** a link opens because of a saved choice and the user chooses "Choose again"
- **THEN** the picker shows that link and nothing opens until a destination is picked

#### Scenario: Older notification
- **WHEN** a newer link has opened silently since
- **THEN** the older notification's action does nothing

### Requirement: Always for links from an app
When the sender of a link is known, the picker SHALL offer, in its key list and as Alt+F, to always open links from that app in the chosen destination, and SHALL show a checkbox line for it only while it is on. Choosing it SHALL add a program rule that goes above broader program rules and below link rules already listed, shown on the Rules page, and SHALL notify the user naming the app and destination without claiming it overrides higher rules. It SHALL NOT be checked together with "Always for" the site. A private-window pick or an action SHALL NOT add a rule.

#### Scenario: Next link from the app
- **WHEN** the user ticks it and picks a browser
- **THEN** the next link from that app opens there without the picker

### Requirement: Always is offered only where it works
For a local or private address, and for a link a rule decides, the picker SHALL disable "Always", say why, and SHALL NOT let the shortcut tick it. Picking a destination SHALL still open the link once.

#### Scenario: Local address
- **WHEN** the picker shows for `http://localhost:3000/`
- **THEN** the box reads "Not remembered for local addresses" and Alt+A does nothing

#### Scenario: A rule matches
- **WHEN** the picker is forced for a link a rule matches
- **THEN** the box reads "A rule already decides this link" and the picked destination opens once

### Requirement: A stored choice can be seen and changed
When a remembered destination applies to the link in the picker, the picker SHALL name it and offer to forget it, and picking with "Always" ticked SHALL replace it. Otherwise the picker SHALL NOT show the line. Settings SHALL let each remembered entry be sent to another destination or forgotten.

#### Scenario: Replace
- **WHEN** `example.com` is remembered and the user ticks "Always" and picks another destination for `example.com/a/b`
- **THEN** the `example.com` entry points at the new destination and no narrower entry is added

#### Scenario: Forget
- **WHEN** the user presses Forget
- **THEN** the entry is removed and the picker stays open

### Requirement: Suggested follows routing
The suggested row SHALL be the destination of a matching rule, else the remembered destination, else a matching web app.

#### Scenario: Remembered beats a web app
- **WHEN** a site has both a remembered destination and a web app
- **THEN** the remembered destination is suggested

### Requirement: Containers edited in the browser
Lane SHALL offer a profile's containers as they are at the time of the click, SHALL keep their ids across renames, and SHALL NOT open a container that was deleted.

#### Scenario: Renamed while Lane is running
- **WHEN** a container is renamed in the browser and a link goes to it
- **THEN** it is opened by its new name, and what was saved for it still applies

#### Scenario: Deleted while the picker is open
- **WHEN** a deleted container is picked
- **THEN** nothing is created and the picker returns for the same link

#### Scenario: The file cannot be read
- **WHEN** containers.json is missing or half written
- **THEN** the containers last read stay listed
