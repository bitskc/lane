# Design: platform-async

## D1. Default handler
`queryDefaultHandler(done)` replaces the blocking getter. The Controller numbers its questions and applies only the answer to the newest, so a slow query from before "make default" cannot undo it. The takeover alert is a flag consumed by the next applied answer; otherwise a Settings open during a watchdog check would swallow the alert.

The two `xdg-mime default` writes run one after the other because both rewrite `mimeapps.list`. Their limit stays 30 seconds, since killing one could leave the file half written. Queries are killed after 1.5 seconds as before. A second "make default" during the first is ignored, so two pairs of writes never overlap.

A killed query is not an answer: the last known state and a pending alert stay. Until the first answer, link forwarders are refused, since the link that starts Lane is routed before it arrives.

## D2. Clipboard
`readClipboard(done)` answers at once when Qt has the text and later when Klipper does. `openClipboardUrl` takes the activation token before the read and restores it for `openUrl`.

If a desktop shows the menu without announcing it, the entry stays enabled and choosing it reports "No URL on the clipboard".
