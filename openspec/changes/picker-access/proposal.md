# Proposal: picker-access

## Why

| Issue | Root cause | Fix |
|---|---|---|
| #66 | The picker resets its selection when it becomes visible, and a second link does not change visibility | Reset on a signal sent for every click |
| #140 footer | Copy and Email are plain items with a tap handler | Real buttons |
| #140 reorder | The drag handle only listens to the mouse | Up and Down on a focused handle |
| #140 contrast | One fixed color per meaning, for all themes | A light and a dark variant, chosen by background |
| #140 large text | Fixed pixel sizes | One scale factor from the system font |
| #140 tray, autostart | No fallback icon, unquoted path | Bundled icon, desktop entry quoting |

## Capabilities
- `lane`: MODIFIED Picker overlay, Settings window, Platform styling without KDE QML runtime.
