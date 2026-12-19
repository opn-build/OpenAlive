# ADR 0004: return the cursor to its exact position

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md) and
  [ADR 0002](0002-act-only-when-user-is-idle.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-03.

## Context

v1.3.0 moves the cursor out and back with two relative moves. Windows applies
pointer acceleration to relative moves, so the cursor can end up displaced
([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-03). At a screen edge the
first move is also cut short, while the second is not.

## Decision

**After each action the cursor is exactly where it was.**

Rules that define it:

1. Read the cursor position before acting.
2. The outward move stays as in v1.3.0: a relative, simulated input of the
   configured size. This is the move that counts as activity.
3. After the same 80 ms pause, set the saved position directly, as an absolute
   screen position.
4. If the user moved the mouse during the pause, leave the cursor where it is.
5. If the position could not be read, return with a relative move, as v1.3.0 does.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | The cursor drifts |
| Turn off pointer acceleration during the action | Changes a system setting of the user |
| Set the position without simulated input | May not count as activity |

## Consequences

- The input interface also reads and sets the cursor position.
- Tests: exact return, screen edges, several monitors with different scaling,
  user movement during the pause, position not readable.
- How to tell the user's movement from the app's own must be proven in the
  prototype, because the simulated move may not be visible at once.
- No setting or external contract changes. The Go implementation is not modified.

## Affected components

`core/engine` and `platform/winput` in the
[architecture proposal](../ARCHITECTURE_PROPOSAL.md).
