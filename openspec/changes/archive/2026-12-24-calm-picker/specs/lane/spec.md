## ADDED Requirements

### Requirement: Picker key list
The picker SHALL keep its footer to the Copy and Email buttons, a button that opens the key list, and the Escape hint. Pressing "?" with an empty filter field, or that button, SHALL show in place of the destinations every picker action with its shortcut, each operable by mouse, keyboard and screen reader. While the list is shown, number keys and Return in the filter field SHALL NOT open a destination, and Escape SHALL return to the destinations.

#### Scenario: Open and close
- **WHEN** the filter is empty and the user presses "?" and then Escape
- **THEN** the key list appears and then the destinations return with the picker still open

#### Scenario: No invisible pick
- **WHEN** the key list is shown and the user presses 1
- **THEN** the destinations return and nothing is opened

#### Scenario: Private window by mouse
- **WHEN** the user opens the key list and clicks "Private window"
- **THEN** it acts on the selected destination as Alt+P does

### Requirement: Checkboxes and switches answer a screen reader
A screen reader's toggle or press action on a checkbox or switch SHALL change the setting it shows, as a click does.

#### Scenario: Press the Always checkbox
- **WHEN** an accessibility client presses "Always for" in the picker
- **THEN** the box is ticked and the choice will be remembered

## MODIFIED Requirements

### Requirement: macOS key hints match the real shortcuts
On macOS the picker key list, tooltips, empty-state hints and the accessible names and descriptions of the picker controls SHALL show the macOS key names for the shortcuts that actually fire, taken from one per-platform table that also drives the shortcuts, so hint and shortcut cannot drift. Linux strings SHALL be unchanged. Escape SHALL still clear a non-empty field before cancelling, and digit keys, Return and arrows SHALL behave as on Linux.

#### Scenario: Copy shortcut
- **WHEN** the picker has focus on macOS and the user presses Command+C
- **THEN** the current URL is copied and the key list and accessible description name Command+C, not Control+C

#### Scenario: Letter shortcuts with a focused text field
- **WHEN** the filter field has focus and the user presses each macOS letter shortcut shown in the key list
- **THEN** its action fires and no stray character appears in the field

#### Scenario: Accessible names follow the table
- **WHEN** an accessibility client reads the email or private-window control on macOS
- **THEN** the shortcut it announces is the same one shown in the key list

#### Scenario: Escape ladder
- **WHEN** the filter field is non-empty and the user presses Escape twice
- **THEN** the first press clears the field and the second cancels the picker

#### Scenario: Linux hints unchanged
- **WHEN** the picker runs on Linux
- **THEN** it shows the existing `alt+...` and `^C` strings
