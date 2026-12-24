## ADDED Requirements

### Requirement: Containers edited in the browser
Lane SHALL offer a profile's containers as they are at the time of the click, SHALL keep their ids across renames, and SHALL NOT open a container that was deleted.

#### Scenario: Renamed while Lane is running
- **WHEN** a container is renamed in the browser and a link goes to it
- **THEN** it is opened by its new name, and what was saved for it still applies

#### Scenario: Deleted while the picker is open
- **WHEN** a deleted container is picked
- **THEN** nothing is created and the picker returns for the same link

#### Scenario: The file cannot be read
- **WHEN** containers.json is missing or half written
- **THEN** the containers last read stay listed
