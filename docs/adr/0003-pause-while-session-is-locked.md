# ADR 0003: pause while the session is locked

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md) and
  [ADR 0002](0002-act-only-when-user-is-idle.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-02.

## Context

v1.3.0 keeps trying to act while the session is locked and logs each attempt as
done ([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-02). Simulated input
cannot reach a locked desktop, so those log lines are wrong.

## Decision

**The C++ build pauses while the session is locked.**

Rules that define it:

1. While locked, the whole action is skipped: the mouse move and the optional
   key press.
2. The pause ends on unlock. Unlocking is normally user input, so the next action
   then follows ADR 0002: one full interval without use.
3. The status, the tray icon and the manual switch do not change. Schedule
   changes are still followed.
4. The pause writes nothing to the log and adds no text to translate.
5. The app reacts to the system's lock and unlock notices. It also reads the state
   at startup and at every wake-up. While locked it still wakes once per action
   interval, only to read the state, so a lost notice cannot leave it paused.
6. If the state cannot be read, the app assumes the session is unlocked, so a
   failed query never stops it.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | Useless attempts and a misleading log |
| Show a "paused" status or log line | New visible text in 8 languages, not requested |
| Rely only on notices | With the schedule off, a lost unlock notice would pause the app for good |
| Check the state every 2 s | More wake-ups than needed; once per interval is enough |

## Consequences

- The app does not keep the PC awake while it is locked; normal power settings
  apply.
- The input interface also reports whether the session is locked.
- Tests: locked at startup, lock while waiting, unlock, schedule change while
  locked, lost notice, reading failure.
- `config.json` and the other external contracts do not change.
- The Go implementation is not modified.
- PD-03 to PD-22 stay open.

## Affected components

`core/engine`, `platform/winput`, `platform/timer_thread` and `platform/ui` in
the [architecture proposal](../ARCHITECTURE_PROPOSAL.md).
