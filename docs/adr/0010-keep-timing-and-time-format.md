# ADR 0010: keep PD-08, PD-09 and PD-13 as in v1.3.0

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md).

## Decision

After comparing the C++ core with v1.3.0, these three behaviors are **kept**. They
are no longer pending.

| ID | Behavior | Why it stays |
|---|---|---|
| PD-08 | End times are inclusive: with 18:00 the app is active until 18:00:59 | Hardly noticeable |
| PD-09 | Loose times such as `8:5` or `08:30abc` are accepted | Harmless, and existing files may have them |
| PD-13 | Actions fall on a 2 s grid, so the real interval can be up to about 2 s longer | Changing it would move every action and prevent comparing with v1.3.0 |

## Consequences

- The C++ tests require these behaviors.
- Changing one later needs a new ADR.
