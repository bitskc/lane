## ADDED Requirements

### Requirement: Address and domain patterns
For plain patterns in Domain or Path scope, a host followed by "/" (an http or https scheme is allowed) SHALL match that host or a subdomain with that path or one below it, at segment boundaries. A Domain pattern with an inner dot SHALL match only whole host labels. The Rules page SHALL say when a regular expression is invalid. Clicks, --explain and Test a link SHALL use the same matcher.

#### Scenario: Owner path
- **WHEN** the pattern is github.com/bitskc
- **THEN** https://github.com/bitskc/lane matches and https://github.com/bitskc-other does not

#### Scenario: Short domain
- **WHEN** a Domain pattern is x.com
- **THEN** dropbox.com does not match
