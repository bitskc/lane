# Proposal: leftovers

## Why

| Issue | Root cause | Fix |
|---|---|---|
| #79 icons | macOS has no icon theme, so lookups return nothing | Bundled symbols as fallback. Notification ids were already unique |
| #150 | Nothing shows which render loop is in use | Log it, and warn on macOS when the workaround had no effect |
| #131 | Global shortcuts take keys away from other applications | Only "Open Clipboard URL" keeps a default |
| #138 | No source for the caller on Wayland or macOS | Settings says such a rule never applies |
| #143 | See design D3 | |
| #68 | The mid-debounce test disabled the watcher before the event arrived | Wait for the event first |

## Capabilities
- `lane`: MODIFIED QML load failure is recoverable, Platform styling without KDE QML runtime.
