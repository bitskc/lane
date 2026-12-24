# firefox-profile-groups Specification

## Purpose
List every profile made with Firefox's own profile manager, which `profiles.ini` names only one of, without ever writing to the data of Firefox.

## Requirements

### Requirement: List all profiles of a Firefox profile group
Lane SHALL list every profile in the group database of a Gecko browser that
has one, under its name there, without writing to the database.

#### Scenario: Three profiles, one in profiles.ini
- **WHEN** `profiles.ini` names one profile of a group of three
- **THEN** all three are listed, each with its private window and containers

#### Scenario: The user switches profile in Firefox
- **WHEN** `profiles.ini` now names another profile of the group
- **THEN** the ids and order of the listed profiles do not change

#### Scenario: The database cannot be read
- **WHEN** it is missing, corrupt or busy
- **THEN** Lane lists what `profiles.ini` names

#### Scenario: A path that leaves the data directory
- **WHEN** a row holds an absolute path or one with `..` that escapes
- **THEN** that row is ignored
