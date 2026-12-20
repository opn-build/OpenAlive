# ADR 0021: choose the theme

- **Status:** Accepted
- **Date:** 2026-12-20
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md),
  [ADR 0007](0007-native-controls-and-gdi.md) and
  [ADR 0009](0009-validate-settings-on-load.md). It is an approved exception to parity
  with v1.3.0.

## Context

The C++ build has a light and a dark theme and follows Windows. Some users want one of
them whatever Windows uses. v1.3.0 has only a light window.

## Decision

1. The Settings tab has a list: same as Windows, light or dark. The first one is the
   default, so nothing changes for who does not touch it.
2. The choice applies when saving, without a restart, to the window, its title bar and
   the menu of the tray icon.
3. High contrast in Windows always goes first.
4. It is saved in `config.json` as `theme`: `system`, `light` or `dark`, after the keys
   of v1.3.0. Any other value counts as `system`.

## Alternatives considered

| Alternative | Why not |
|---|---|
| A check box for the dark theme | It could no longer follow Windows |
| Apply it when choosing, before saving | The other settings apply when saving |

## Consequences

- v1.3.0 ignores the new key, and drops it if it saves the file.
- Windows draws the message boxes, so they stay light.
- The window is 26 px taller, at 96 DPI.
- Four new strings in the 8 languages.
- The Go implementation is not modified.

## Affected components

`core/config`, `core/presentation`, `core/strings_added.json`, `platform/ui/theme`,
`platform/ui/main_window`, `app`.
