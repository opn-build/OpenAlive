# ADR 0008: work hours may cross midnight

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-07.

## Context

In v1.3.0 the window rejects work hours that end before they start, such as
22:00 to 06:00. Written by hand in `config.json`, they leave the app always
"outside hours" ([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-07). People
who work at night cannot use the schedule.

## Decision

**Work hours that end before they start end on the next day.**

1. Both limits are inclusive, as in any other schedule (PD-08).
2. Start and end at the same time are still rejected by the window, with the same
   message.
3. Lunch may be before, after or across midnight. It must be in order and within
   the work hours, counted from their start; the window rejects it otherwise.
4. Lunch in the wrong order, only possible by editing the file, never happens, as in
   v1.3.0.
5. The next event is announced across midnight.
6. No new setting, text or visible mark is added.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | Night shifts stay without a schedule |
| A "next day" option | One more control and text for something the times already say |

## Consequences

- Swapping the two times by mistake is no longer an error: 18:00 to 08:00 is saved
  as a night shift. The status and the next event show it.
- v1.3.0 reads a file with such hours, and is then always outside hours, as it
  would be today.
- Schedules within one day behave exactly as in v1.3.0.
- The Go implementation is not modified.

## Affected components

`core/schedule` and `core/presentation` in the
[architecture](../ARCHITECTURE_PROPOSAL.md).
