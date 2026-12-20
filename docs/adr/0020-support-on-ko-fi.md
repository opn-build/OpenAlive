# ADR 0020: support on Ko-fi

- **Status:** Accepted
- **Date:** 2026-12-20
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md) and
  [ADR 0017](0017-translate-the-window.md). It is an approved exception to parity with
  v1.3.0.

## Context

The Support tab of v1.3.0 opens a PayPal page. Contributions move to Ko-fi.

## Decision

1. The button of the Support tab opens `https://ko-fi.com/openalive`, and PayPal is
   removed from the C++ build.
2. `support.donate_btn` has a new text in the 8 languages. It stays a native button,
   without a logo.
3. A text in `core/strings_added.json` replaces the one of v1.3.0 with the same key, so
   the old one is not in the executable.
4. The README links to Ko-fi too.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Both services | The owner wants only Ko-fi |
| Change `internal/i18n/strings.json` | The Go implementation is not modified |
| The Ko-fi image as the button | It adds size, and its text is not translated |

## Consequences

- The Go implementation is not modified and still opens PayPal.
- The README of `main` shows PayPal until this branch is integrated.

## Affected components

`platform/ui/main_window`, `core/strings_added.json`, `tools/generate_strings`,
`README.md`.
