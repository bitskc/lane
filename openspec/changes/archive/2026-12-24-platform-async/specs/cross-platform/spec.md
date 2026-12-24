## MODIFIED Requirements

### Requirement: Platform default-handler, overlay, activation and autostart seam
The platform backend SHALL expose default-handler query and default-handler registration, each with an asynchronous result, a clipboard read with an asynchronous result, a flag stating whether handler changes are observable by file watch, overlay-window configuration, and instance-activation registration. `Controller` and `main` SHALL reach autostart, default-handler, overlay and activation behavior only through these methods and SHALL NOT spawn `xdg-mime`, include LayerShellQt, call D-Bus registration, or call the free autostart functions directly. Exactly one backend implementation SHALL be compiled per operating system. `DefaultBrowserWatcher` SHALL be constructed only when the backend reports file-watchable handler changes.

#### Scenario: Linux behavior preserved through the seam
- **WHEN** Lane on Linux queries or sets the default browser, registers D-Bus activation, toggles autostart, or opens the picker on Wayland
- **THEN** the result is identical to the behavior before the seam existed (same `xdg-mime` queries for `x-scheme-handler/http` and `/https`, same D-Bus names and fatal-on-collision behavior, same autostart file, same layer-shell configuration, same fallback to a normal window when layer-shell is unavailable)

#### Scenario: Controller has no OS-specific calls
- **WHEN** `Controller.cpp`, `Controller.h` and `main.cpp` are inspected
- **THEN** they contain no `LayerShellQt` include, no `xdg-mime` spawn, no direct D-Bus registration call, and no call to the free `setAutostart` or `autostartEnabled`

#### Scenario: One backend per OS
- **WHEN** the project is configured for Linux and for macOS
- **THEN** each configuration compiles exactly one `Platform` implementation file

#### Scenario: Watcher only where it can work
- **WHEN** the backend reports that handler changes are not file-watchable
- **THEN** no `DefaultBrowserWatcher` is constructed and takeover detection uses the backend's polling path

#### Scenario: Slow handler query on Linux
- **WHEN** `xdg-mime` takes a second to answer while Settings opens or the user makes Lane the default
- **THEN** the interface stays responsive and shows the state once the answer arrives
- **AND** an older answer that arrives late does not replace a newer one

### Requirement: Activation token relay
When the platform supports activation tokens, a click received through any handoff transport (local socket, D-Bus Activate/Open/CommandLine) SHALL carry the caller's activation token through to the launched browser's environment.

#### Scenario: Token survives D-Bus activation
- **WHEN** a desktop launches Lane via `org.freedesktop.Application.Open` with an activation token in platform_data
- **THEN** the launched browser receives that token and the compositor may focus it

#### Scenario: Token survives local-socket handoff
- **WHEN** a second `lane <url>` invocation forwards to the running daemon with `XDG_ACTIVATION_TOKEN` set in its environment
- **THEN** the daemon exports that token to the launched browser

#### Scenario: Token survives a clipboard read
- **WHEN** a shortcut runs the Clipboard action with an activation token and the clipboard text arrives later over D-Bus
- **THEN** the launched browser still receives that token
