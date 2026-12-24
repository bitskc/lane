## ADDED Requirements

### Requirement: Bulk editing destinations
Browsers & apps SHALL offer a select mode on Destinations in which the user can show, hide and move several destinations at once. Moved destinations SHALL form one block that keeps their relative order. The selection SHALL survive the list refreshing, and SHALL drop destinations that no longer exist.

#### Scenario: Move several to the top
- **WHEN** the user selects several rows and chooses Move to top
- **THEN** they become the first rows in their current relative order

#### Scenario: Drag a selection
- **WHEN** the user drags the handle of a selected row
- **THEN** every selected row moves to the drop position

#### Scenario: Range while filtered
- **WHEN** a search filter is active and the user Shift+clicks a second row
- **THEN** only the shown rows between the two are selected

#### Scenario: Leaving
- **WHEN** the user presses Escape or Done
- **THEN** select mode ends and the selection is cleared
