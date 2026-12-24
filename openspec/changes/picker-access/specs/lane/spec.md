## MODIFIED Requirements

### Requirement: Picker overlay
The picker SHALL be a Wayland layer-shell overlay sized to the active screen, with exclusive keyboard and a 440px card that grows with the system font size. Type SHALL filter; 1-8 SHALL pick when the filter is empty; Enter, Esc, Alt+A, and Alt+P SHALL confirm, cancel, remember, and open in a private window. The overlay SHALL render using Qt Quick Controls with no Kirigami runtime dependency.

#### Scenario: Number pick
- **WHEN** the filter is empty and the user presses 1 through 8
- **THEN** Lane opens the corresponding row

#### Scenario: Remember with Alt+A
- **WHEN** the user presses Alt+A
- **THEN** Lane toggles Always for the current path scope
- **AND** if Always is enabled when the user confirms a destination, Lane remembers that destination for the current path scope and opens it

#### Scenario: Private window with Alt+P
- **WHEN** the user highlights a browser destination and presses Alt+P
- **THEN** Lane resolves the destination's private counterpart and launches it immediately without saving to remembered destinations

#### Scenario: Wayland exclusive input
- **WHEN** the picker shows on a Wayland compositor with layer-shell
- **THEN** it takes exclusive keyboard focus and dismisses on Esc

#### Scenario: Link arrives while the picker is open
- **WHEN** the picker is showing with a filter typed and another link is clicked
- **THEN** the filter is empty and the row suggested for the new link is selected

#### Scenario: Footer actions by keyboard
- **WHEN** the user presses Tab until Copy link or Email link has focus and presses Space
- **THEN** that action runs

#### Scenario: Large text
- **WHEN** the system font is larger than the platform's standard size
- **THEN** picker and hold bar text grow with it and the list scrolls rather than leaving the screen

### Requirement: Settings window
The settings window SHALL present the same page model (Overview, Browsers & apps, Rules, Preferences) implemented with Qt Quick Controls and grouped card delegates inside scrollable pages, without Kirigami or kirigami-addons at runtime. Its section navigation SHALL be reachable and operable by keyboard alone, and its lists SHALL keep their rows alive across unrelated settings changes.

#### Scenario: Drag reorder persists
- **WHEN** the user drags a browser row to a new position in Browsers & apps while not filtering
- **THEN** `targetOrder` updates in config.json and the picker order follows

#### Scenario: Private windows are not orderable
- **WHEN** the Private windows section is shown in Browsers & apps
- **THEN** its rows show no drag handle and cannot be reordered

#### Scenario: Keyboard section navigation
- **WHEN** the user presses Tab until the section list has focus and then presses Down and Enter
- **THEN** the next section becomes current and its page is shown

#### Scenario: Section list exposes its state
- **WHEN** a screen reader inspects the section list
- **THEN** each entry has a name and a selected state, and the current entry is focusable

#### Scenario: Divider is visible
- **WHEN** the Settings window is shown
- **THEN** the divider between the section list and the page is one pixel wide

#### Scenario: Lists survive a settings change
- **WHEN** the user hides, renames or moves a target while another row is mid-drag-settle
- **THEN** unaffected rows are not destroyed and recreated, and the settle animation completes

#### Scenario: Two renames in one tick
- **WHEN** two rename edits finish in the same millisecond
- **THEN** both renames persist

#### Scenario: Keyboard reorder
- **WHEN** the user focuses a row's drag handle in Browsers & apps and presses Up or Down
- **THEN** the row moves one place, keeps focus, and the new order is saved

### Requirement: Platform styling without KDE QML runtime
The UI SHALL use the Fusion Qt Quick Controls style for its widgets and SHALL take its colors, fonts, and icons from the platform theme; it SHALL NOT require any KDE QML module at runtime.

#### Scenario: Plasma appearance
- **WHEN** Lane runs on Plasma with the KDE platformtheme plugin
- **THEN** controls render in Fusion with the user's Plasma colors and fonts

#### Scenario: No KDE modules loaded
- **WHEN** Lane runs on any host without Kirigami installed
- **THEN** the UI renders fully usable with zero `org.kde` imports resolved at runtime

#### Scenario: Semantic text contrast
- **WHEN** a warning or error text is shown on a light or dark window background
- **THEN** its contrast is at least 4.5:1
