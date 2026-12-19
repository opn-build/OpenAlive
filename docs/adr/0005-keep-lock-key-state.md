# ADR 0005: keep the state of the lock keys

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-04 for the lock keys.

## Context

When the simulated key is Caps Lock, Num Lock or Scroll Lock, v1.3.0 taps it once
per action. Each tap flips its state and its light, which the user notices while
typing ([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-04).

## Decision

**After each action, Caps Lock, Num Lock and Scroll Lock are as they were.**

Rules that define it:

1. These three keys are tapped twice per action: down, up, down, up.
2. The four events are sent together, so no other input gets between them.
3. The other seven keys are tapped once, as in v1.3.0.
4. The list of ten keys, the default (`shift`) and the saved values do not change.
5. The log line is the same as for a single tap.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | The state flips on every action |
| Remove the lock keys from the list | Drops a v1.3.0 feature and breaks saved settings |
| Read the state and correct it later | Leaves a moment with the wrong state; more work for the same result |

## Consequences

- The light may flicker briefly.
- Known limit: Windows has an option to turn Caps Lock off with Shift instead of
  Caps Lock. With it, the second tap may not restore the state. It must be tested
  and, if confirmed, documented for users.
- Tests: exact events for the ten keys, and the state before and after for the
  three lock keys, starting both on and off.
- Alt can still focus the menu of the active window, as in v1.3.0. That part of
  PD-04 was not included in the approval.
- No setting or external contract changes. The Go implementation is not modified.

## Affected components

`platform/winput` in the [architecture proposal](../ARCHITECTURE_PROPOSAL.md).
