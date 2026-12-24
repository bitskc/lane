# Lane roadmap

Goal: the best browser chooser there is. Researched 2026-12-24. Pick from the
top: the order is value for effort. Sizes: S under half a day, M one to a few
days. Platforms: L = Linux, M = macOS, W = Windows.

Already being built, so not listed: excluding a whole browser, multi-select bulk
edit and moving several destinations, the Windows port (PR 165). Already shipped:
clean links, private window (Alt+P), Activity routing, default-browser watchdog,
clipboard routing, path-scoped memory, containers, hold bar.

"Tests" means what can be checked without a real desktop (CTest, offscreen QML).

## Backlog

### 1. Find profiles made by Firefox's new profile manager (M; L M W)
- Problem: profiles created from Firefox's own profile switcher never appear in Lane.
- Evidence: Lane reads only `profiles.ini` (`src/core/discovery.cpp`). The new
  manager stores them in `Profile Groups/<StoreID>.sqlite`
  (https://github.com/no-faff/Silo/issues/18, a report, not checked on a real
  profile). Velja supports the new style (https://sindresorhus.com/velja).
- Done: a fixture data dir with a `StoreID` and a sqlite `Profiles` table lists
  each profile once, with its name, containers and private twin. A missing,
  locked or corrupt database falls back to `profiles.ini` only.
- Risks: needs the Qt Sql module and its SQLite plugin in all three packages.
  Open read-only; Firefox may hold the file. Keep IDs stable for existing rules.
- Tests: fixture database in `test_discovery`.

### 2. Show the picker before a short link has expanded (M; L M W)
- Problem: clicking a t.co or bit.ly link does nothing visible, and ignores keys,
  for up to 1.8 s per redirect hop.
- Evidence: `unshortenSync` runs a nested loop with `ExcludeUserInputEvents`
  before routing (`src/core/unshorten.cpp`, `Controller::openUrl`). Velja lists
  slow short-link services as a known complaint (https://sindresorhus.com/velja).
  Speed of opening is an open topic in Finicky
  (https://github.com/johnste/finicky/issues/579).
- Done: with a resolver stubbed to take 2 s, the picker or an "Expanding link"
  state shows within 100 ms, Esc cancels, and rules apply to the expanded URL.
- Risks: a second click during expansion (ClickGate); never route on the short
  URL and then switch destination under the user's finger.
- Tests: fake resolver in `test_clickpath`.

### 3. Reorder rules and test a link in Settings (S; L M W)
- Problem: the first matching rule wins, but rules cannot be reordered, and
  checking a rule needs the command line.
- Evidence: `RuleModel` has add and remove only. Velja has sample URL testing
  (https://sindresorhus.com/velja). Browser Picker for Mac has a tester, drag
  priority and shadowed-rule warnings (https://github.com/mertizci/browser-picker).
- Done: move up and down by keyboard and mouse, saved in order. A "Test a link"
  field shows the destination and the rule or memory that chose it, using the
  same code as `lane --explain`. "Add rule" starts empty or with the last link,
  not `example.com`.
- Risks: row-index bindings in `RulesPage.qml` after a move.
- Tests: `test_rulemodel`, `test_qml`.

### 4. Rules by the app a link came from, macOS first (M; M, then W)
- Problem: "links from Slack go to my work profile" is impossible in Lane.
- Evidence: the most asked-for routing feature:
  https://github.com/mortenn/BrowserPicker/issues/76, Velja
  (https://sindresorhus.com/velja), OpenIn (https://loshadki.app/openin4/), a
  Choosy user (https://news.ycombinator.com/item?id=40627970). `activeSource()`
  returns nothing on every platform (`src/app/SourceInfo.cpp`).
- Done: macOS fills the sender app from the URL Apple event; Windows uses the
  parent or foreground process. Existing "program" rules match it, `--explain`
  accepts a source for testing, and Settings offers the field only where it works.
  Unknown source matches no source rule.
- Risks: helper processes (Electron, `open`) may be the reported sender. Both
  APIs are my inference and need confirmation on hardware. Not possible on Plasma
  Wayland; do not fake it there.
- Tests: injected `SourceInfo` in `test_clickpath`; the OS lookup needs hardware.

### 5. Hold Shift while clicking to force the picker (S; M W)
- Problem: when a rule or memory picks wrong for one link, there is no way to say
  "ask me this time".
- Evidence: Velja prompts while Fn is held (https://sindresorhus.com/velja);
  OpenIn rules read modifier keys (https://loshadki.app/openin4/).
- Done: Shift held when the link arrives sets `forcePicker`, skipping rules and
  hold. A footer or Preferences line says so.
- Risks: the key may mean something in the source app; it may be released before
  Lane reads it. Linux is out (I could not confirm any way to read modifiers
  while unfocused on Wayland).
- Tests: injected modifier state in `test_clickpath`; real timing needs hardware.

### 6. Recent links (S; L M W)
- Problem: a link sent to the wrong place, or dismissed by accident, is lost.
- Evidence: https://github.com/will-stone/browserosaurus/issues/149,
  https://github.com/U-C-S/Hurl/issues/237, Velja has a history window
  (https://sindresorhus.com/velja).
- Done: tray submenu with the last 10 links; choosing one opens the picker.
  Kept in memory only, never written or logged; userinfo never shown.
- Risks: privacy. Persisting it is an owner decision (below).
- Tests: controller test on the list, its cap and the menu actions.

### 7. Show what Lane changed about a link (S; L M W)
- Problem: users cannot tell that a link was cleaned or unwrapped, so when a page
  breaks they cannot recover or trust the tool.
- Evidence: `Click::removedTrackingParams` is printed by `--explain` but not shown
  in the picker. Cleaning already broke preference and gated pages once
  (CHANGELOG, "Fixed").
- Done: one quiet line ("Removed 3 tracking parameters", "Unwrapped Outlook
  link") and a keyboard action to open the original instead.
- Risks: clutter in a 440 px card; long parameter lists.
- Tests: `test_qml`, `test_pickerhints`.

### 8. Snap browsers and their profiles (S; L)
- Problem: Ubuntu's default Firefox is a Snap, and Lane does not look for its
  profiles under `~/snap`.
- Evidence: no Snap path in `discovery.cpp`; Silo, a new Linux picker, handles
  Snap (https://github.com/no-faff/Silo). Not reproduced on a Snap system.
- Done: fixtures for Firefox and Chromium Snaps list each profile and launch
  through the snap with that profile.
- Risks: confinement may refuse a profile path; verify on a real system.
- Tests: `test_discovery` fixtures.

### 9. Profiles for newer browsers: Helium, Dia, Comet, Mullvad, Yandex (S; L M W)
- Problem: these show as a single entry with no profiles.
- Evidence: not in the fingerprint table in `discovery.cpp`; requests at
  https://github.com/mertizci/browser-picker/issues/15; Silo lists Helium, Yandex
  and Mullvad (https://github.com/no-faff/Silo).
- Done: one table row and one fixture per browser whose data directory is
  confirmed from the vendor or a real install. Skip any that cannot be confirmed.
- Risks: guessed paths; Dia may ignore `--profile-directory` (unconfirmed).
- Tests: `test_discovery`, `test_discovery_mac`.

### 10. "Always for links from this app" in the picker (S, after 4; M W)
- Problem: writing an app rule means visiting Settings.
- Evidence: rule-from-the-prompt is praised in Velja
  (https://sindresorhus.com/velja) and asked for in
  https://github.com/U-C-S/Hurl/issues/183.
- Done: when the source is known, a second choice beside "Always for site"
  creates an app rule and it appears in Rules.
- Risks: a broad rule made by one stray keypress; show it in the toast.
- Tests: `test_clickpath`, `test_qml`.

### 11. Back up, export and import Lane's config (S; L M W)
- Problem: moving machines or undoing a bad edit means knowing where the JSON is.
- Evidence: Velja has rule import and export (https://sindresorhus.com/velja).
- Done: Export and Import in Settings. Import validates, keeps a backup of the old
  file, and lists rules whose destination does not exist here for remapping.
- Risks: custom targets run commands: show them and confirm before import.
- Tests: `test_config` round trip and hostile input.

### 12. Open in a new window from the picker (S; L M W)
- Problem: some links should not land among the tabs already open.
- Evidence: https://github.com/johnste/finicky/issues/282.
- Done: Alt+N (Option+N) on Gecko and Chromium rows passes `--new-window`; other
  rows say it is unavailable, like Alt+P does.
- Risks: Gecko containers and `--new-window` together are unconfirmed.
- Tests: `test_launcher` argv.

### 13. Edit the link before opening it (S; L M W)
- Problem: fixing a wrapped, truncated or over-specific link means copy, paste,
  edit in the browser, after it has already loaded.
- Evidence: a listed Junction feature (https://apps.gnome.org/Junction/).
- Done: Alt+L turns the URL line into a field; Enter applies it and re-runs
  checks; anything but safe http(s) is refused with a visible reason.
- Risks: keyboard handling against type-to-filter.
- Tests: `test_qml`, `test_url`.

### 14. First-run checklist (S; L M W)
- Problem: a new user has to find default browser, autostart, hiding and a test
  run across Settings.
- Evidence: Finicky users question an unexplained first launch
  (https://github.com/johnste/finicky/issues/581); Silo has a Welcome page
  (https://github.com/no-faff/Silo).
- Done: first run shows four steps with live ticks (make default, start at login,
  hide what you do not use, try the picker), skippable, never shown again.
- Risks: keep it on the Overview page; no wizard window.
- Tests: `test_firstrun`, `test_qml`.

### 15. Import rules from other choosers (M; W and M)
- Problem: switching means retyping every rule.
- Evidence: none of the pickers surveyed advertises this (absence, not proof).
  Browserosaurus is archived (https://github.com/will-stone/browserosaurus), but
  it had no rules to import.
- Done: start with one format for which a real sample file is in the fixtures
  (Hurl or BrowserPicker on Windows are candidates). Unmappable entries are listed.
- Risks: formats not confirmed; do not write a parser from guesswork. Finicky
  configs are JavaScript and will not be executed.
- Tests: fixture files.

## Needs a person at real hardware
- macOS: sender app seen for links from Slack, Mail, Terminal, VS Code (item 4).
- macOS and Windows: Shift timing at click (item 5, built); focus on picker open.
- Windows: everything that PR 165 cannot prove in CI: default-app registration,
  elevated source apps, high-DPI and multi-monitor picker placement.
- Linux: Snap launch (item 8); a real new-style Firefox profile (item 1);
  fractional scaling and multi-monitor with the layer-shell picker.
- A screen reader pass with Orca, VoiceOver and Narrator.

## Needs an owner decision
- Open Teams, Zoom, Slack and Figma links in their desktop apps, as Velja does.
  Passing https to an app is fine; app schemes break the http/https-only rule.
- Signing, notarization and channels (Homebrew, winget, AUR, Flathub). Probably
  the biggest first-run win, and costs money and accounts.
- Keep recent links across restarts.
- Picker beside the pointer on macOS and Windows
  (https://github.com/rgdevment/LinkUnbound does this).
- Per-destination letter hotkeys, which compete with type-to-filter.
- A browser extension to send the current tab to another browser (Choosy, Velja,
  OpenIn have one). A second product to maintain.

## Deliberately not building
- Lua or JavaScript scripting: DESIGN.md non-goal. Rules, regex and substitutions
  cover the common cases.
- mailto, PDF and file-type handling: DESIGN.md non-goal
  (asked for in https://github.com/mortenn/BrowserPicker/issues/153).
- Source-app or window-title rules on Wayland: the data is not available.
- Running arbitrary commands from rules: security
  (https://github.com/johnste/finicky/issues/89).
- Safe Browsing, WHOIS, favicons in the picker (Linkquisition has them,
  https://github.com/Strobotti/linkquisition): each sends the link or host to a
  third party before the user chose to open it.
- QR codes (https://github.com/U-C-S/Hurl/issues/24): a dependency for a rare need.
- Accounts, cloud sync, telemetry: trust is the product.
- Recent-browser-first or auto-sorting: the list stays in the user's order.
- Safari or Arc profiles: no launch interface known to me; Velja asks users to
  file Apple feedback for Safari and reports Arc stopping
  (https://sindresorhus.com/velja).

## Research limits
Could not load Browser Tamer's repository (https://github.com/aloneguid/bt, 404)
or Braus's, so no claims rest on them. Choosy was read from its home page only
(https://choosy.app/). Reddit sentiment was not covered. The Hacker News,
Junction, KDE and new-picker claims are from one reading each, not reproduced.
