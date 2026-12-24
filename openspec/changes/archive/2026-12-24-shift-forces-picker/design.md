## Where the key is read
On Windows a click starts a second `lane.exe`, which forwards the link to the running one. The running Lane acknowledges from its event loop, so by the time it sees the link the key may be up. The process the click started reads `GetAsyncKeyState` first thing in `main` and sends the answer in the forwarded payload (`shift`).

On macOS the running app receives the link itself, so it reads `NSEvent.modifierFlags` when the URL event arrives. Links queued while Lane was starting use the state read at launch.

Linux has no way for an unfocused Wayland client to read modifiers, so it always answers false and Settings does not mention Shift.

## Limits
Shift released before the read is lost. The real timing needs a person at a Mac and a Windows PC.
