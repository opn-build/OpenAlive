# ADR 0002: act only when the user is idle

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements [ADR 0001](0001-cpp23-future-direction.md).
  It is an approved exception to parity with v1.3.0 and resolves PD-01.

## Context

v1.3.0 moves the mouse at every interval, even while the user is working
([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-01). That interferes with
the user and adds nothing: real input already keeps the session active.

## Decision

**The C++ build does not move the mouse while the user is using the PC.**

Rules that define it:

1. "Using the PC" means real mouse or keyboard input within the configured
   action interval. No new setting is added.
2. The whole action is skipped: the mouse move and the optional key press.
3. The action is postponed to *last user input + interval*, rounded to the same
   2 s grid.
4. The app's own simulated input does not count as user activity.
5. The first action follows the same rule, so it may come later than 5 s after
   start.
6. If the time since the last input cannot be read, the app assumes the user is
   active and does not act.
7. Skipping writes nothing to the log and does not change the status.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | Keeps interfering with the user |
| Fixed idle time or a new setting | More to explain and store; the interval already says how long without input is acceptable |
| Skip only the mouse move | A simulated key can also disturb typing |

## Consequences

- The input interface also reports the time since the last input.
- Tests: user active, user idle, own input ignored, first action, reading failure.
- Timing is compared with v1.3.0 only while nobody uses the PC.
- `config.json` and the other external contracts do not change.
- The Go implementation is not modified.
- A locked session (PD-02) and every other pending decision stay open.

## Affected components

`core/engine` and `platform/winput` in the
[architecture proposal](../ARCHITECTURE_PROPOSAL.md).
