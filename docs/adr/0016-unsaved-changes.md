# ADR 0016: unsaved changes can be kept, also when quitting

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-14 and PD-16.

## Context

v1.3.0 asks before leaving a tab with unsaved changes, but only offers to save or to
discard them. Quitting discards them without asking.

## Decision

1. The question has three answers: **Yes** saves, **No** discards, **Cancel** stays on
   the tab with the changes as they were.
2. The same question appears when quitting, from the window or from the tray. Cancel
   does not quit. If saving fails, the app stays open and shows the error.
3. Hiding the window in the tray does not ask: the changes are still there when it
   opens again, as in v1.3.0.
4. When Windows ends the session nothing is asked, so the app never delays it.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Save without asking | A half-typed value would be applied |
| Own texts for the buttons | The system message box already has them in the language of Windows |

## Consequences

- The buttons follow the language of Windows and the text the one of the app, as in
  v1.3.0.
- The Go implementation is not modified.

## Affected components

`platform/ui` and `app`.
