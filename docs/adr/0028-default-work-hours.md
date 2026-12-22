# ADR 0028: work hours by default

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md) and
  [ADR 0009](0009-validate-settings-on-load.md). It is an approved exception to parity
  with v1.3.0.

## Context

v1.3.0 suggests work from 08:00 to 18:00 with lunch from 13:00 to 14:00: 9 hours of work.

## Decision

1. Work goes from 09:00 to 18:00 by default, with lunch from 13:00 to 14:00: 8 hours of
   work. Only `work_start` changes.
2. The schedule stays off by default, and every time can be changed.
3. A saved `config.json` keeps its hours. Both versions write every key when saving.

## Consequences

- A file without `work_start`, or with one that is not valid, gets 09:00 and not 08:00.
- The tests that compare with v1.3.0 allow for this difference; the reference files do
  not change.

## Affected components

`core/config`.
