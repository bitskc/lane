# Proposal: platform-async

## Why

| Issue | Root cause | Fix |
|---|---|---|
| #132 | `xdg-mime` runs through blocking `QProcess` calls on the GUI thread | Query and set through callbacks |
| #139 | The Klipper fallback is a blocking D-Bus call | Asynchronous call with a one second limit |
| #125 | The tray entry is updated from a change signal that unfocused apps do not get, plus a read at startup | Read when the menu opens |
| #129 | An unknown action is mapped to a plain activation | Reply with InvalidArgs |
| #122 | Raycast commands start Lane with its output piped to a process that goes away | Detached start, and Lane ignores SIGPIPE |
| #121 | The AppleScript error is discarded | Log it |

#128 asked for an audit. `openUrl` takes the activation token out of the environment on entry and passes it by value through the click queue to the launch, so no deferred step loses it. The asynchronous clipboard read would have, so it carries the token (D2).

## Capabilities
- `cross-platform`: MODIFIED default-handler seam, Activation token relay.
- `lane`: MODIFIED System tray presence.
