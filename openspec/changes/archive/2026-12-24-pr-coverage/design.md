# Design: pr-coverage

## D1. Hosted runner instead of trusted refs
Letting some pull requests reach the self-hosted Mac needs a rule about who to trust, and a mistake in it runs a stranger's code on that machine. A hosted runner needs no such rule. The self-hosted job stays push-only.

## D2. Warnings stay warnings
A new compiler release adds new warnings. As errors they would break builds nobody changed.

## D3. Not done
Splitting `lane-core` out so it builds without the UI toolchain: it has one consumer. Signing and notarizing in CI: it needs a certificate in repository secrets, which is the owner's call.
