## ADDED Requirements

### Requirement: Recent links
The tray menu SHALL list the last 10 links that reached Lane, newest first and without repeats, and choosing one SHALL show the picker for it. The list SHALL be held in memory only, SHALL NOT be written to disk, config or logs, and labels SHALL NOT contain user info or a query string. The menu SHALL offer "Clear", and Preferences SHALL be able to turn the list off, which empties it. A blocked link SHALL NOT be listed. A link opened in a private window, by any route, SHALL be removed from the list.

#### Scenario: Reopen a link
- **WHEN** the user chooses a recent link
- **THEN** the picker opens for that link

#### Scenario: Secrets left out of the label
- **WHEN** a link with a query string is listed
- **THEN** its label shows the host and path only

#### Scenario: Opened privately
- **WHEN** a listed link is opened in a private window
- **THEN** it is no longer listed

#### Scenario: Turned off
- **WHEN** the user turns recent links off
- **THEN** the list is emptied and the menu entry is hidden
