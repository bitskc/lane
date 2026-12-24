## ADDED Requirements

### Requirement: The picker reports link changes
When the URL the picker will open differs from the clicked one because Lane removed tracking parameters, unwrapped an Outlook link or expanded a short link, the picker SHALL show one line saying which, and SHALL offer "Open original" (Alt+O), which opens the clicked link in the selected destination under the same safety checks. Otherwise it SHALL show neither.

#### Scenario: Cleaned link
- **WHEN** the picker shows a link Lane removed two tracking parameters from
- **THEN** it says "Removed 2 tracking parameters", and Alt+O opens the link with them

#### Scenario: Wrapper opened as it is
- **WHEN** an Outlook link is unwrapped for matching only
- **THEN** the picker shows no change line
