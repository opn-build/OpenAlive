# ADR 0026: installer of the C++ build

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md),
  [ADR 0012](0012-safe-settings-file.md) and
  [ADR 0017](0017-translate-the-window.md). It resolves PD-18 and the part of PD-17 that
  was open. It is an approved exception to parity with v1.3.0.

## Context

The installer of v1.3.0 has two languages, some text only in Spanish, does not notice a
running copy and links to another repository. The app starts in English whatever
language the installer used. v1.4.0 fixed it by editing `config.json` as plain text.

## Decision

1. The same `AppId` and folder, so it updates v1.3.0. Still no administrator rights.
2. The 8 languages of the app. **The one chosen is the language of the app.** Inno Setup
   has no Haitian Creole: that wizard is in English and the app in Creole.
3. An option for the notice of new versions ([ADR 0025](0025-new-version-notice.md)),
   checked, that can be unchecked. When updating it shows what the app has saved.
4. The installer never edits `config.json`. It writes the two choices in `setup.json`;
   the app reads it at the next start with its own reader, saves them and deletes it. If
   it cannot save, the file stays for the next start.
5. A silent update keeps the language and the notice of the app.
6. It asks to close a running copy, by its mutex.
7. Its links go to `opn-build/OpenAlive`.
8. Uninstalling removes the autostart entry and `setup.json`. `config.json` stays, as in
   v1.3.0.
9. The portable zip has only the executable, so its notice starts off.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Edit `config.json` from the installer | A second JSON reader, written in the script |
| Command line options for the first start | They are lost if the app is not started from the installer |

## Consequences

- `tools/package.sh` builds both packages. It does not publish them.

## Affected components

`installer/`, `core/settings_store`, `platform/config_file`, `app/main.cpp`,
`tools/package.sh`.
