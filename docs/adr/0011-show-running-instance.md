# ADR 0011: opening the app again shows the running window

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-06.

## Context

In v1.3.0 a second launch shows a message, always in English, and exits. The README
says that it focuses the window.

## Decision

**There is still only one instance. A second launch shows the window of the first
one and exits without a message.**

1. The mutex keeps its name, `OpenAliveSingleInstance_v1`, so the C++ build and
   v1.3.0 never run together.
2. The second instance looks for the hidden window of the first one, for up to 2 s
   in case it is still starting, and posts it a registered message.
3. If no window answers, for example because v1.3.0 is the one running, the message
   of v1.3.0 appears, in the language of `config.json`.
4. A mutex that exists but may not be opened, because the first instance runs as
   administrator, also counts as running.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Keep the message | It tells the user to do what the app can do |
| Look for the main window by its title | It is translated, and may not exist while the app is in the tray |

## Consequences

- The first instance must accept the message also from programs with fewer rights.
- The Go implementation is not modified.

## Affected components

`platform/single_instance`, `platform/host_window` and `app`.
