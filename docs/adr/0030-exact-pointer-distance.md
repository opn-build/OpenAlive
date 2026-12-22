# ADR 0030: the pointer moves the distance of the setting

- **Status:** Accepted
- **Date:** 2026-12-22
- **Relation to earlier decisions:** changes rule 2 of
  [ADR 0004](0004-restore-exact-cursor-position.md); its other rules stay. It is an
  approved exception to parity with v1.3.0.

## Context

Rule 2 of ADR 0004 kept the outward move relative, as in v1.3.0. Windows applies the
speed and the acceleration of the pointer to relative moves. With the speed at the
maximum and acceleration on, a setting of 25 px moved the pointer from 67 to 107 px on
each axis.

## Decision

**The outward move goes to the current position plus the distance of the setting.**

1. It is still simulated input, sent with `SendInput`, because that is what counts as
   activity. Now it is absolute, over the whole desktop with all its monitors
   (`MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK`).
2. The coordinates point at the middle of the pixel, so that rounding does not give the
   one next to it.
3. The edges of the desktop cut the move, as before.
4. If the position or the size of the desktop cannot be read, the move is relative, as in
   v1.3.0.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Keep the relative move and change the text of the setting | The distance would still depend on each PC |
| Turn off the acceleration during the action | Changes a system setting of the user, as in ADR 0004 |
| `SetCursorPos` | May not count as activity, as in ADR 0004 |

## Consequences

- The same setting moves the pointer the same distance on every PC. With a fast pointer
  that is less than before.
- `tests/real_input_check` also checks the distance, on every monitor, and that a move
  against a corner of the desktop still counts as activity.
- The engine and the interface do not change.

## Affected components

`platform/system_input`, `tests/`.
