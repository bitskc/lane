# Proposal: windows-port

## Why

Lane does not build on Windows (#74). The routing core is plain Qt, but the
platform layer, instance socket, crash log, discovery and launching assume
Linux or macOS.

## What changes

- `platform_windows.cpp` implements the `Platform` seam.
- Browsers come from the registry list behind Windows' Default apps page, and
  profiles from the AppData folders.
- The instance endpoint is a named pipe. Links pass the right to take the
  foreground along with them.
- The crash log is written from an unhandled-exception filter.
- CI builds, tests and packs a zip, then runs the packed program. Releases
  attach the zip.

## Not included

- An installer, code signing and an update feed.
- Rules on the program or window a link came from. Such rules never apply on
  Windows, as on Wayland and macOS, and Settings says so.
- Notification buttons. A click on the message is the action.

## Capabilities

- `cross-platform`: ADDED Windows requirements.
