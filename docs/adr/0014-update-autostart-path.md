# ADR 0014: autostart follows the program

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-15.

## Context

With the portable version, moving the folder leaves the autostart entry of v1.3.0
pointing to a program that is no longer there.

## Decision

**At startup, if the autostart entry exists and has another path, it is changed to
the path of the running program.**

1. The entry is never created at startup, so autostart that is off stays off.
2. The value name and format do not change: `OpenAlive`, with the path in quotes.
3. An error is ignored, because the user did not ask for anything at that moment.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Change it only if the old program is missing | A folder that was copied, not moved, would keep starting the old copy |
| Follow `start_with_windows` of `config.json` | It could turn on autostart that the user removed in Windows |

## Consequences

- With two copies of the app, the last one opened is the one that starts with
  Windows.
- The Go implementation is not modified.

## Affected components

`platform/run_entry` and `app`.
