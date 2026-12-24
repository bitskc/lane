# Design: launch-safety

## D1. Environment
`launchTarget` uses a `QProcess` instance. Its `startDetached()` honours `setProcessEnvironment`, so the activation token and the desktop entry's variables go to the child without touching Lane's own environment. `env -i` and `env -u` stay ignored, as before.

## D2. Link forwarders
Rejected when a handler is added. A hand-edited one is a loop only while Lane is the default, so the Controller, which knows that, checks at launch. `www-browser` is judged by what it links to.

## D3. #136: no trust boundary to defend
The scenario needs an attacker who can already write to the user's home. The same attacker can edit Lane's `config.json`, put a program first in `PATH`, or replace the browser's own launcher. The desktop entry specification gives user entries priority on purpose, and per-user Flatpak installs depend on it. Gating them would break those browsers and stop nobody. A malicious package's install script runs as root, with the system directories open to it.
