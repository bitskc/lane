# Tasks: platform-async

- [x] 1. Default-handler callbacks (D1). Test in `test_pickerhints` with a stand-in `xdg-mime`.
- [x] 2. Clipboard callback and tray refresh (D2). Not covered by a test: needs a clipboard manager and a real tray.
- [x] 3. InvalidArgs reply. Test in `test_kde_actions` over a private bus.
- [x] 4. Raycast helper, SIGPIPE, AppleScript log. No CI covers the extension.
- [x] 5. CHANGELOG.
- [ ] 6. On a Mac: copy a URL in another app, open the status menu, entry is enabled. No clipboard prompt at login.
