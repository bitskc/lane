## Decisions

- **Replay the pipeline.** `runPipeline` takes a synchronous lookup. The
  Controller gives it the answers it has, notes the first link it has none for,
  asks for that one and runs the pipeline again. The shortener, safety, private
  host, loop and hop-limit checks stay in the one existing loop.
- **Reuse the hold window** for the card: it already means "Lane is about to
  open this, Esc to choose". No third window.
- **Second click while expanding:** queued by `ClickGate`, so no click is lost
  and each keeps its own activation token. It stays queued while the earlier
  click has a picker up or a launch waiting for its token. Each is bounded by
  four hops and can be cancelled.
- **Late answers:** every finished, cancelled or abandoned click bumps a
  generation number and destroys the object that owns its requests.
- **Activation token:** the click's inbound token is kept until the launch.
  If the card was on screen it holds the keyboard, so a token is requested from
  it first, with the inbound one as fallback.
