# ADR 0019: "Language applied" only if the language changed

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-21.

## Context

With no language in `config.json`, the first save of the Settings tab in v1.3.0 says
"Language applied" even if the language was not touched.

## Decision

The message appears only when the language in use changes. Otherwise the usual
"Settings saved" is shown. The language is written to `config.json` in both cases.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Write the language at the first start | It would change the file without the user saving anything |

## Consequences

- The Go implementation is not modified.

## Affected components

`core/presentation`.
