# ADR 0013: errors when saving are shown

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-11.

## Context

v1.3.0 ignores errors when saving settings or setting autostart, and says that they
were saved.

## Decision

1. If `config.json` cannot be saved, the tab shows an error in red with the Windows
   error code, instead of "saved". The new settings stay active until the app
   closes.
2. If autostart cannot be changed, the tab shows its own error. The other settings
   are saved, and `start_with_windows` keeps its earlier value.
3. If both fail, the first error is shown.
4. Two texts are added in the 8 languages: `settings.err_save` and
   `settings.err_autostart`.
5. If saving fails when leaving an edited tab, the app stays on it, so the error can
   be seen.
6. A failure to save that the tray balloon was shown is not reported: the only
   effect is that the balloon appears again.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Undo the settings if they cannot be saved | In a folder that is read-only the app could not be configured at all |
| A message box | The tabs already have a place for messages |

## Consequences

- Point 5 belongs to the window, in phase 4.
- The Go implementation is not modified.

## Affected components

`core/presentation`, `core/settings_store` and `platform/run_entry`.
