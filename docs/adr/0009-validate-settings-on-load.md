# ADR 0009: invalid settings take their default on load

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-12.

## Context

v1.3.0 uses the values of `config.json` without checking them
([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-12). An invalid work time
means "always within hours"; an unknown key is never pressed; an unknown key or
language shows the first entry of its list and marks the tab as edited.

## Decision

**On load, a value that the window would not accept is replaced by the default of
that setting.**

| Setting | Valid |
|---|---|
| `work_start`, `work_end`, `lunch_start`, `lunch_end` | Any time the parser accepts, including the loose forms of PD-09 |
| `mouse_move_pixels` | 1 to 500 |
| `mouse_interval_seconds` | 5 to 3600 |
| `keystroke_key` | The ten names, in lower case |
| `language` | The eight codes, or empty |

1. Every setting is checked on its own; the others keep their values.
2. Times that are valid but do not fit together, such as a lunch outside the work
   hours, are kept and behave as in v1.3.0.
3. Nothing is shown, and the file is not changed until the next save.
4. The default for `language` is empty, which means English.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | The app ignores part of the settings without any sign |
| Use the nearest limit for numbers | Two rules instead of one; a value like 0 says nothing about what was wanted |
| Tell the user | New texts in 8 languages for a case that needs a hand-edited file |

## Consequences

- Numbers out of range now give 25 px and 30 s. v1.3.0 raised low ones to 1 px and
  5 s, and accepted high ones.
- A lunch time saved as invalid text while lunch is off, which the window allows,
  shows its default after a restart.
- The Go implementation is not modified.

## Affected components

`core/config` in the [architecture](../ARCHITECTURE_PROPOSAL.md).
