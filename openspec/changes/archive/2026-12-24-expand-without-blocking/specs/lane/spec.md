## MODIFIED Requirements

### Requirement: Single in-flight click
Lane SHALL resolve one click at a time. The daemon SHALL expand short links without blocking its event loop. While a link is being expanded, Lane SHALL queue later opens and SHALL defer `--rediscover` and `--settings` until that click is applied. A queued link SHALL NOT replace a picker the earlier click left up, nor launch ahead of it. An older picker keeps acting on its own link until the "Expanding link" card replaces it, because the newest click wins. A D-Bus `Open` carrying several URIs SHALL give each URI the activation token it arrived with. When Lane is quitting, it SHALL NOT route, launch or drain queued links.

#### Scenario: Second link during expansion
- **WHEN** another link is clicked while a short link is being expanded
- **THEN** the first is routed when its answer arrives, and the second after it

#### Scenario: Second link while the first ends in the picker
- **WHEN** a second link is queued and the first leaves the picker up
- **THEN** the second opens after that picker closes

#### Scenario: Input during unshorten
- **WHEN** the user presses Return on an older picker before the "Expanding link" card replaces it
- **THEN** the previous link opens, as shown, and the new link is still routed when its answer arrives

#### Scenario: Quit during unshorten
- **WHEN** Lane is asked to quit while it is resolving a link
- **THEN** it does not open a window or launch a browser for that link

#### Scenario: SIGTERM
- **WHEN** the daemon receives SIGTERM
- **THEN** it exits through the normal shutdown path and runs the controller destructor

#### Scenario: Command during a click
- **WHEN** `lane --rediscover` reaches the daemon while a click is being resolved
- **THEN** discovery runs after that click is applied, not in the middle of routing it

#### Scenario: Several URIs in one Open
- **WHEN** a D-Bus `Open` carries three URIs and an activation token
- **THEN** each URI is opened with that token

#### Scenario: Queue overflow is visible
- **WHEN** more than four links arrive during one resolution
- **THEN** the oldest is dropped and a warning names it

## ADDED Requirements

### Requirement: Short link expansion is visible and cancellable
When expanding a short link takes longer than about 150 ms, Lane SHALL show an "Expanding link" card, and Esc SHALL cancel the expansion and open the picker for the short link itself. Rules SHALL apply to the expanded link. A redirect answer that arrives after cancel or quit SHALL be ignored.

#### Scenario: Fast answer
- **WHEN** the shortener answers within 150 ms
- **THEN** no card is shown

#### Scenario: Cancel
- **WHEN** the card is showing and the user presses Esc
- **THEN** the picker opens for the short link, and a later answer changes nothing
