# Design: leftovers

## D1. #130: bus-triggered actions stay as they are
Any program that can call Lane on the session bus runs as the user and can start `lane <url>` or the browser directly. A confirmation or a required token would stop no such program, and it would put a step in front of the clipboard shortcut people use on purpose. The URL still goes through the http and https check and the rules.

## D2. Icons
The symbols are used only when the theme has no such icon. The text color is part of the image address, so they follow a theme change.

## D3. #143, item by item
Fixed here: ReDoS, localized-only names, stale picker rows, SIGINT, silent QML load failures, hold progress name, card borders in dark themes.

Fixed earlier: empty URL, `lane://` drop, email row after reorder, `holdMs` range, `--explain`.

No change needed:
- Email parameters on Linux: the URL is one argument after `--body`, and `xdg-email` encodes it.
- DNS rebinding: Lane connects only to the fixed list of shorteners and never to the address they name.
- Activity lookup: `KActivities::Consumer` answers from its cache.
- D-Bus readiness: the name is claimed after the Controller is built.
- Socket squatting: covered by the socket trust boundary requirement. A squatter on the session bus runs as the user, as in D1.
- Case-sensitive remembered paths: paths are case-sensitive.

Left open: the X11 fallback window in the taskbar, which needs an X11 session to check.
