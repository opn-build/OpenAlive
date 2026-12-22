# ADR 0029: package for the Microsoft Store

- **Status:** Accepted
- **Date:** 2026-12-22
- **Relation to earlier decisions:** complements
  [ADR 0014](0014-update-autostart-path.md),
  [ADR 0025](0025-new-version-notice.md) and
  [ADR 0026](0026-installer.md), which stay as they are for the installer and the
  portable build. It is an approved exception to parity with v1.3.0.

## Context

The files on GitHub are not signed and have few downloads, so SmartScreen warns about
them. Nothing in the code can avoid it. Microsoft signs the MSIX packages of its Store,
and what is installed from there never shows that warning.

A package cannot write in its own folder, its changes to the registry are private, so
Windows does not see a `Run` entry, and the Store already updates it.

## Decision

1. A third way to get the app, besides the installer and the portable zip. **The same
   executable**, which asks Windows at startup whether it runs from a package.
2. In the package, `config.json` is in its `LocalState` folder. `setup.json` is not read.
3. In the package, starting with Windows is a `StartupTask`, off until the user checks
   the box. The `Run` entry is neither read nor written. The app takes the state from
   Windows when it opens, and when it saves the settings with the box unchanged, so it
   does not undo what the user chose in the settings of Windows.
4. In the package there is no notice of new versions: no card in the Support tab, no
   request.
5. Windows 10 version 1809 or later, x64, with `runFullTrust`.
6. `tools/package_store.sh` builds the package. It does not publish it.

## Alternatives considered

| Alternative | Why not |
|---|---|
| An EV certificate | It no longer avoids the warning |
| Azure Artifact Signing | For individuals, only in the United States and Canada |
| SignPath Foundation | The warning may stay until there is reputation. Still possible later for the files on GitHub |
| The installer in the Store | The Store does not sign it: it needs a certificate |
| A separate build for the Store | Two executables to test |

## Consequences

- **The files on GitHub still show the warning.**
- What the user turns off in the settings of Windows, only they can turn on there. If
  they check the box in the app, it reports error 5 and saves the other settings.
- While the app is open, the box may be out of date until the settings are saved or the
  app opens again.
- If Windows does not tell the state in 3 seconds, the saved setting is used, as with the
  installer.
- The settings of the installer are not copied to the package, and uninstalling the
  package deletes its own.
- The mutex is the same, so only one of the builds runs at a time.
- The libraries of WinRT are loaded only in the package, at each start. Their memory is
  still to be measured there.
- The executable grows from 377.5 to 386.5 KB.

## Affected components

`core/autostart`, `core/presentation`, `platform/package`, `platform/startup_task`,
`platform/ui/main_window`, `app/`, `installer/msix/`, `tools/package_store.sh`.
