## ADDED Requirements

### Requirement: Windows application build
Lane SHALL build on 64-bit Windows with Qt 6 and MSVC, without KDE libraries, and SHALL be packed as a zip that runs without an installed Qt.

#### Scenario: The packed program runs
- **WHEN** CI unpacks the zip on a machine without Qt on the path
- **THEN** `lane --list` prints the installed browsers, and a daemon draws the picker and Settings when a second process asks for them

#### Scenario: Output in a terminal
- **WHEN** `lane --list`, `--explain` or `--config-path` runs in a terminal or with redirected output
- **THEN** the result is printed there although Lane is a GUI program

### Requirement: Windows browser discovery
Lane SHALL discover browsers from the `Clients\StartMenuInternet` registry keys of the user and the machine, and their profiles from the local and roaming AppData folders. It SHALL skip Lane itself, Internet Explorer and programs that no longer exist.

#### Scenario: Same browser registered twice
- **WHEN** a browser is registered for both the user and the machine
- **THEN** each of its profiles is offered once

#### Scenario: Zen under Firefox's key
- **WHEN** Zen Browser is registered under a key that starts with `Firefox-`
- **THEN** it is offered as Zen with the profiles of Zen

#### Scenario: User folder resembles a browser name
- **WHEN** a browser is installed under a user folder whose name contains the name of another browser
- **THEN** the browser is still recognized by its program and registered name

#### Scenario: Preview channel
- **WHEN** Chrome Beta, Dev or Canary is registered
- **THEN** it is offered without the profiles of the stable channel

### Requirement: Windows default browser registration
Lane SHALL register itself for the current user as a handler of http and https only, and only when the user asks for it. It SHALL then open the Default apps page of Windows Settings and SHALL NOT try to change the choice itself.

#### Scenario: User asks for Lane as default
- **WHEN** the user clicks "Use Lane as default browser"
- **THEN** Lane appears in Default apps, that page opens, and Settings shows the new state once the user has chosen Lane

#### Scenario: Lane was moved
- **WHEN** Windows opens links with Lane but from another folder
- **THEN** Settings does not show this copy as the default, and the button updates the path

### Requirement: Windows instance pipe
On Windows the instance endpoint SHALL be a named pipe whose name is unique per user and session. Before sending a link, the client SHALL check that the pipe belongs to the same user or to the administrators.

#### Scenario: Another user created the pipe
- **WHEN** the owner of the pipe is a different user
- **THEN** the link is not sent and the invocation exits nonzero

#### Scenario: Foreground hand-over
- **WHEN** a link is forwarded to the running Lane
- **THEN** the forwarding process lets the running Lane take the foreground, and Lane lets the browser it starts take it

### Requirement: Windows command safety
On Windows Lane SHALL refuse batch files and script hosts as custom destinations, in addition to the interpreters refused elsewhere. It SHALL refuse to start when options follow a link on its command line.

#### Scenario: Link that adds options
- **WHEN** a link contains a quote that ends the argument and adds options
- **THEN** Lane exits nonzero before Qt reads them

#### Scenario: Batch file
- **WHEN** a custom destination names a `.bat` or `.cmd` file
- **THEN** it is refused, because cmd.exe would interpret characters of the link

### Requirement: Windows login item and notices
Lane SHALL start at login through the user's Run key and SHALL report an entry that was turned off in Task Manager. Notices SHALL appear at the tray icon, where a click on the message performs its action.

#### Scenario: Turned off in Task Manager
- **WHEN** the user disables Lane under Startup apps
- **THEN** Settings shows autostart as off and says where to turn it on
