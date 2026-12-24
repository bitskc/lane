## MODIFIED Requirements

### Requirement: QML load failure is recoverable
When a Lane window's QML fails to load, Lane SHALL discard the failed engine so the next request to show that window retries, and SHALL notify the user.

#### Scenario: Retry after failure
- **WHEN** the picker QML fails to load once and is then fixed
- **THEN** the next picker request loads it without restarting Lane

### Requirement: Platform styling without KDE QML runtime
The UI SHALL use the Fusion Qt Quick Controls style for its widgets and SHALL take its colors, fonts, and icons from the platform theme; it SHALL NOT require any KDE QML module at runtime.

#### Scenario: Plasma appearance
- **WHEN** Lane runs on Plasma with the KDE platformtheme plugin
- **THEN** controls render in Fusion with the user's Plasma colors and fonts

#### Scenario: No KDE modules loaded
- **WHEN** Lane runs on any host without Kirigami installed
- **THEN** the UI renders fully usable with zero `org.kde` imports resolved at runtime

#### Scenario: Icon missing from the theme
- **WHEN** the system icon theme has no icon by the requested name
- **THEN** Lane draws its own symbol in the text color instead of a blank gap

#### Scenario: Semantic text contrast
- **WHEN** a warning or error text is shown on a light or dark window background
- **THEN** its contrast is at least 4.5:1
