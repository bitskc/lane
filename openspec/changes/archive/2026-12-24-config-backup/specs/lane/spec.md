## ADDED Requirements

### Requirement: Export and import settings
Settings SHALL export the config file format to a file the user picks and SHALL import such a file. Import SHALL refuse a file over 1 MB, one that is not a JSON object with Lane keys, or one with a value of the wrong type. Before changing anything it SHALL show the number of rules, custom destinations and remembered sites, every custom command line and link rewrite, and the rules whose destination is missing, and SHALL wait for confirmation. It SHALL keep the old file as a timestamped backup, write atomically, and SHALL NOT change the default browser or start at login.

#### Scenario: Cancel
- **WHEN** the user cancels after seeing the summary
- **THEN** nothing changes

#### Scenario: Refused file
- **WHEN** the file cannot be used
- **THEN** the page says why and the settings are as before

#### Scenario: Confirm
- **WHEN** the user confirms
- **THEN** the imported settings apply at once and the old file is kept beside the new one
