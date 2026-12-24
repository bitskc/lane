## ADDED Requirements

### Requirement: Choose again after a silent open
When a link opens without the picker because of a saved choice, a rule, a web
app or the fallback, the launch notification SHALL say why and SHALL offer
"Choose again", which shows the picker for that link. Where notifications have
no buttons, clicking the message SHALL do it. Lane SHALL keep only the newest
such link, in memory only, and SHALL drop it once used. A private open SHALL
NOT offer the action or state a reason. With notifications off nothing SHALL be
kept.

#### Scenario: Wrong browser from a saved choice
- **WHEN** a link opens because of a saved choice and the user chooses "Choose again"
- **THEN** the picker shows that link and nothing opens until a destination is picked

#### Scenario: Older notification
- **WHEN** a newer link has opened silently since
- **THEN** the older notification's action does nothing
