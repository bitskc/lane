## MODIFIED Requirements

### Requirement: System tray presence
Lane SHALL show a tray icon on platforms with a status-icon mechanism; activating it SHALL open the Settings window, and its context menu SHALL offer Settings and Rediscover browsers. On Linux the tray SHALL NOT offer Quit (the resident daemon owns link routing). On macOS the status-item menu SHALL additionally offer Quit Lane, because LaunchServices relaunches Lane on the next link click while Lane is the registered handler and a status item without Quit is not discoverable there.

#### Scenario: Tray activation
- **WHEN** the user clicks Lane's tray icon on Linux
- **THEN** the Settings window opens or raises

#### Scenario: Status-item activation on macOS
- **WHEN** the user clicks Lane's status item on macOS
- **THEN** the status-item menu opens, and choosing Settings opens or raises the Settings window

#### Scenario: Tray menu
- **WHEN** the user opens the tray context menu on Linux
- **THEN** it offers "Settings" and "Rediscover browsers" and no Quit entry

#### Scenario: Status-item menu on macOS
- **WHEN** the user opens the status-item menu on macOS
- **THEN** it offers "Settings", "Rediscover browsers" and "Quit Lane"

#### Scenario: Clipboard entry follows the clipboard
- **WHEN** the user copies a URL in another app and then opens the tray menu
- **THEN** "Open clipboard URL" is enabled
- **AND** Lane does not read the clipboard before the user opens the menu or asks for the clipboard URL
