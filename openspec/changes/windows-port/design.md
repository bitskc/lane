# Design: windows-port

## D1. The user makes Lane the default browser
Windows protects the default browser choice. Lane registers itself for the
current user, opens the Default apps page and checks for five minutes whether
the user chose it. Only the Settings button or the restore notice does this.

## D2. Quit is allowed
Windows starts `lane.exe` for every link, so quitting loses nothing. The tray
menu has Quit, as on macOS.

## D3. A pipe per user and session
The pipe name holds the user's SID and the session number, because every
session has its own desktop to show the picker on. A pipe name is not
protected the way a folder is, so another user could create it first. The
client therefore checks the owner before it sends a link. The server lets the
client close first, because closing a pipe discards unread data.

## D4. Foreground
Windows lets only the program the user just clicked in bring a window to the
front. That is the short-lived `lane.exe`. It passes the right to the running
Lane, which passes it to the browser it starts. No setting is changed.

## D5. Batch files are refused
Windows runs `.bat` and `.cmd` files through `cmd.exe`, which treats `&` in a
link as the start of another command. They count as blocked interpreters.

A quote in a clicked link can also end Lane's own command-line argument and
add options, some of which make Qt load code. `lane.exe` therefore refuses to
start when options follow a link. Lane's own commands put options first.

## D6. Preview channels get no profiles
Chrome Beta, Dev and Canary keep profiles in folders of their own. Profile
names from the stable channel would create empty profiles there, so these
browsers are offered as a single destination.

## D7. A zip, not an installer
The zip is what CI can build and test without a certificate. It is unsigned,
so SmartScreen warns on first start.

## Not verified by CI
Keyboard focus of the picker, foreground hand-over and the Default apps page
need a person at a Windows desktop. So does a click while Lane runs as
administrator, which Windows may keep from reaching it.
