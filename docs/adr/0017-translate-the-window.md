# ADR 0017: all the text of the window is translated

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves the part of PD-17 about the window.

## Context

In v1.3.0 the header `activity`, the words `work` and `lunch` in the time error, the
key names and the donate button, which is a picture, are the same in every language.

## Decision

1. The header and the button use texts that were already translated and unused:
   `status.activity` and `support.donate_btn`.
2. The time error names the part of the schedule with the labels of the summary.
3. Keys are shown with the name that keyboards have, in the list and in the log. Four
   strings are added: `key.shift`, `key.scroll_lock`, `key.num_lock` and
   `key.caps_lock`. They differ in Spanish and French; `Ctrl`, `Alt` and the function
   keys are the same everywhere.
4. `config.json` keeps the names of v1.3.0, such as `capslock`.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Keep the picture of the button | It is in English, does not follow the theme and cannot be reached with the keyboard |

## Consequences

- The installer part of PD-17 stays open for phase 5.
- The Go implementation is not modified.

## Affected components

`core/presentation` and `platform/ui`.
