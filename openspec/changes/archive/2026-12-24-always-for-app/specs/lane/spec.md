## ADDED Requirements

### Requirement: Always for links from an app
When the sender of a link is known, the picker SHALL offer, in its key list and as Alt+F, to always open links from that app in the chosen destination, and SHALL show a checkbox line for it only while it is on. Choosing it SHALL add a program rule that goes above broader program rules and below link rules already listed, shown on the Rules page, and SHALL notify the user naming the app and destination without claiming it overrides higher rules. It SHALL NOT be checked together with "Always for" the site. A private-window pick or an action SHALL NOT add a rule.

#### Scenario: Next link from the app
- **WHEN** the user ticks it and picks a browser
- **THEN** the next link from that app opens there without the picker
