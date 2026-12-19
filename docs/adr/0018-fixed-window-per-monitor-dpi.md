# ADR 0018: fixed window, sharp on every monitor

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-19 and PD-20.

## Context

v1.3.0 is scaled as a picture on monitors whose scaling differs from that of the main
one, so it looks blurred. Its window can be resized, although only removing the
maximize button was intended.

## Decision

1. The window follows the scaling of the monitor where it is (per-monitor, version 2).
   On Windows 10 before version 1703, which lacks it, it works as v1.3.0 does.
2. The window cannot be resized. Its size is calculated from its content, so every
   text fits in the 8 languages, and it changes with the language and the scaling.

## Alternatives considered

| Alternative | Why not |
|---|---|
| One size for all languages | Too wide for most of them |
| A different size for each tab | The window would jump when changing tab |

## Consequences

- The initial size is no longer 440 by 320.
- The calls that older versions of Windows 10 lack are looked up when the app starts.
- The Go implementation is not modified.

## Affected components

`platform/ui` and the manifest.
