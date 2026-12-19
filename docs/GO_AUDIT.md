# OpenAlive v1.3.0: audit of the Go implementation

This document describes how OpenAlive **v1.3.0** works. v1.3.0 is the official
functional and performance baseline for the C++23 migration.

- Source: tag `v1.3.0`, commit `82b4ad6`. Every `path:line` below refers to it.
- What each feature must do: [FEATURE_MATRIX.md](FEATURE_MATRIX.md)
- Settings and strings: [CONFIGURATION_SCHEMA.md](CONFIGURATION_SCHEMA.md)
- Measurements: [baseline.md](baseline.md)

## 1. Provenance

| Item | Evidence |
|---|---|
| Portable zip | 2,479,257 bytes, SHA-256 `fd64da7f4086cc62f7f4efbb314728bef951375243776eaa8e313d3330e44e8d`, equal to the digest of the published asset |
| Installer | 3,929,074 bytes, SHA-256 `662dfef5de6204aed848c709314760c0dd67f676b46b1568adef421c745b86b7`, equal to the digest of the published asset |
| Executable (from the zip) | 6,743,552 bytes, SHA-256 `9691c540ab3401d15fdf85f8a3eeb05f06dc96fed01654150e15094004a8f409` |
| Executable matches the tag | Yes. Building the tag's tree with Go 1.26.4, under the same Git metadata the executable embeds, gives a byte-identical file |

Notes:

- The executable embeds revision `10fa8a2` with uncommitted changes, because it
  was built before the tag was created. The rebuild above shows its source is
  the tag's tree.
- **`main` is not v1.3.0.** It still declares version 1.3.0, but includes
  `0491d91` (memory and size work), committed after the tag and never released.
- The executable inside the installer was not extracted, so it has not been
  compared with the one in the zip.

## 2. Architecture

```
cmd/openalive ── wiring, single instance, autostart
 ├─ internal/ui ─────── window with 4 tabs, validation, unsaved-changes guard
 │   ├─ config, schedule, i18n, icons
 ├─ internal/tray ───── tray icon, menu, balloon
 │   ├─ i18n, icons
 ├─ internal/engine ─── activity loop
 │   ├─ config, schedule, i18n, winput
 ├─ internal/schedule ─ status and next-event text
 │   ├─ config, i18n
 ├─ internal/config ─── settings store
 └─ internal/i18n ───── string table
```

`ui` and `tray` use the `lxn/walk` toolkit. `winput` calls `SendInput` directly
and has a non-Windows stub (`internal/winput/winput_other.go`).

| Module | Responsibility | Public functions |
|---|---|---|
| `cmd/openalive` | Entry point and callbacks (`main.go:27`, `main.go:50`) | none |
| `config` | Settings and persistence | `Defaults`, `Path`, `Load`, `Snapshot`, `Apply`, `Save` |
| `schedule` | Status from settings, clock and manual switch | `New`, `Status`, `ToggleManual`, `ManualActive`, `NextEvent` |
| `engine` | Periodic activity | `New`, `Start`, `Stop` |
| `winput` | Mouse and keyboard injection | `Available`, `MoveMouse`, `TapKey` |
| `i18n` | Localized strings | `Available`, `SetLang`, `Lang`, `T` |
| `icons` | Window icon, donate image, status circles | `AppIcon`, `PaypalDonate`, `Circle` |
| `tray` | Notification area icon | `New`, `Update`, `Notify`, `Retranslate`, `IsActive`, `Dispose` |
| `ui` | Main window | `New`, `SetVersion`, `Run`, `Show`, `Hide`, `Exit`, `SafeUpdate`, `UpdateStatus`, `AddLog`, `Retranslate`, `Form` |

### Startup and shutdown

1. Create the mutex. If it exists, show a message box and exit (`main.go:28`).
2. Load `config.json`, then select the language (`main.go:33`).
3. Build the window, hidden, then the tray icon (`main.go:51`, `main.go:67`).
4. Start the engine, push the first status, show the window (`main.go:73`).
5. Quit stops the engine and waits for it, removes the tray icon, releases GDI
   objects and leaves the message loop (`main.go:149`).

A failure in step 3 shows the error in a message box and exits.

### Threads and shared state

| Goroutine | Work |
|---|---|
| UI (message loop) | Window, tray, settings changes, language changes |
| Engine | Wakes every 2 s, computes the status, acts when due (`engine.go:72`) |
| Refresh | Wakes every 10 s and posts a UI refresh, also while hidden (`window_windows.go:377`) |

- `config.Store` is guarded by a read/write lock. `Save` copies under the lock
  and writes outside it (`config.go:104`).
- The manual switch is guarded by a mutex in `Scheduler` (`schedule.go:29`).
- The current language is an atomic value (`i18n.go:23`).
- Other goroutines reach the UI only through `SafeUpdate`, which queues a
  function on the UI thread without waiting (`window_windows.go:251`).
- Modal loops (tray menu, message boxes) do not stop the engine, because it has
  its own goroutine.

### Activity timing

The engine checks at start and then on a 2 s grid (`engine.go:23`,
`engine.go:72`). The first action waits 5 s, so it lands on the 6 s tick.

The next due time is *end of action + interval*, and an action takes at least
80 ms. The due time is therefore always just past a tick when the interval is
even, and the real spacing is longer than configured:

| Configured interval | Real spacing |
|---|---|
| Even, N seconds | about N + 2 s (30 s gives 32 s) |
| Odd, N seconds | about N + 1 s (5 s gives 6 s) |

This follows from the code; it has not been timed on the executable.

The due time is kept while inactive. Switching on after it has passed acts on
the next tick, within 2 s.

## 3. External contracts

These are visible outside the process and must not change.

| Contract | Value | Where |
|---|---|---|
| Single-instance mutex | `OpenAliveSingleInstance_v1` | `main.go:187` |
| Autostart | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, value `OpenAlive`, data is the quoted executable path | `main.go:163` |
| Executable name | `OpenAlive.exe` | `installer/setup.iss:9` |
| Settings file | `config.json` next to the executable | `config.go:67` |
| Installer identity | `AppId` `{6F4E2A1B-8C3D-4E5F-9A7B-2C1D3E4F5A6B}` | `installer/setup.iss:12` |
| Install location | `%LOCALAPPDATA%\OpenAlive`, no admin rights | `installer/setup.iss:21` |
| Minimum system | Windows 10 | `installer/setup.iss:26` |
| Packages | Installer and portable zip | `OpenAlive_Setup_v<version>.exe`, `OpenAlive_Portable_v<version>.zip` |
| Network | None | no network code in the tag |

## 4. Behavior supplied by the toolkit

A native implementation has to provide these itself:

- Re-adding the tray icon when Explorer restarts (`TaskbarCreated`).
- Tab and arrow key navigation between controls (`IsDialogMessage`).
- Layout from the size of translated text.
- Scaling at the system DPI. The manifest declares system DPI awareness, not
  per-monitor (`assets/app.manifest`).
- Common Controls v6, enabled in the manifest. Without it the window fails to
  start.
- Parsing the `<a href>` link inside `support.body`.

## 5. Tests in the tag

| Package | Tests | Result |
|---|---|---|
| `config` | 4 | pass |
| `i18n` | 3 | pass |
| `schedule` | 13 | pass |
| `engine`, `winput`, `tray`, `ui`, `icons`, `cmd/openalive` | none | not covered |

`go vet` for Windows reports nothing.

## 6. Pending decisions

Each entry is a defect or oddity of v1.3.0. **The default is to reproduce
v1.3.0.** Changing any of them needs explicit approval by the project owner.

Approved so far: **PD-01**, see [ADR 0002](adr/0002-act-only-when-user-is-idle.md),
**PD-02**, see [ADR 0003](adr/0003-pause-while-session-is-locked.md),
**PD-03**, see [ADR 0004](adr/0004-restore-exact-cursor-position.md),
**PD-04** for the lock keys, see [ADR 0005](adr/0005-keep-lock-key-state.md),
**PD-05**, see [ADR 0006](adr/0006-report-input-failures.md),
**PD-07**, see [ADR 0008](adr/0008-overnight-work-hours.md),
**PD-12**, see [ADR 0009](adr/0009-validate-settings-on-load.md),
**PD-06**, see [ADR 0011](adr/0011-show-running-instance.md),
**PD-10**, see [ADR 0012](adr/0012-safe-settings-file.md),
**PD-11**, see [ADR 0013](adr/0013-report-save-errors.md),
**PD-15**, see [ADR 0014](adr/0014-update-autostart-path.md),
**PD-22**, see [ADR 0015](adr/0015-tray-keyboard.md),
**PD-14** and **PD-16**, see [ADR 0016](adr/0016-unsaved-changes.md),
**PD-17** for the window, see [ADR 0017](adr/0017-translate-the-window.md),
**PD-19** and **PD-20**, see [ADR 0018](adr/0018-fixed-window-per-monitor-dpi.md), and
**PD-21**, see [ADR 0019](adr/0019-report-real-language-changes.md).
PD-08, PD-09 and PD-13 are kept by decision, see
[ADR 0010](adr/0010-keep-timing-and-time-format.md).
All others are open.

| ID | v1.3.0 behavior | Evidence |
|---|---|---|
| PD-01 | Moves the mouse even while the user is using the PC. **Change approved** for the C++ build | `engine.go:89`: no idle check |
| PD-02 | Keeps acting, and logging success, while the session is locked. **Change approved** for the C++ build | `engine.go:89`: no session check |
| PD-03 | Returns the cursor with a relative move, which pointer acceleration can distort. **Change approved** for the C++ build | `engine.go:130` |
| PD-04 | Caps Lock, Num Lock and Scroll Lock are tapped once, so their state flips on every action. Alt can focus the active window's menu. **Change approved** for the three lock keys; Alt stays as it is | `engine.go:137`, `winput_windows.go:76` |
| PD-05 | `SendInput` failures are ignored and logged as success. **Change approved** for the C++ build | `winput_windows.go:72` |
| PD-06 | A second launch shows a message, always in English because the language is not loaded yet. The README says it focuses the window. **Change approved** for the C++ build | `main.go:29` |
| PD-07 | Overnight schedules are rejected by the UI. Written by hand, they leave the app always "outside hours". **Change approved** for the C++ build | `tabs_windows.go:298`, `schedule.go:135` |
| PD-08 | End times are inclusive: with `18:00` the app is active until 18:00:59. **Kept** | `schedule.go:135`, `schedule.go:145` |
| PD-09 | The time parser accepts `8:5`, `+8:30` and `08:30abc` (the last one only from the file). **Kept** | `schedule.go:157`, `tabs_windows.go:434` |
| PD-10 | `config.json` is truncated before writing, so an interruption can corrupt it. A file with a syntax error or a BOM is ignored without notice and overwritten by the next save. **Change approved** for the C++ build | `config.go:113`, `config.go:83` |
| PD-11 | Errors saving settings or setting autostart are ignored, and the UI reports success. **Change approved** for the C++ build | `tabs_windows.go:325`, `tabs_windows.go:388` |
| PD-12 | Values are not validated on load. An unknown key or language shows the first list entry and marks the tab as edited. An invalid work time means "always within hours". **Change approved** for the C++ build | `config.go:78`, `tabs_windows.go:270`, `schedule.go:131` |
| PD-13 | Actions fall on a 2 s grid, so spacing exceeds the configured interval. **Kept** | section 2 |
| PD-14 | The unsaved-changes prompt is Yes/No: there is no way to cancel and keep editing. **Change approved** for the C++ build | `window_windows.go:325` |
| PD-15 | Moving the portable folder leaves the autostart entry pointing to the old path. **Change approved** for the C++ build | `main.go:163` |
| PD-16 | Quitting discards unsaved edits without asking. **Change approved** for the C++ build | `window_windows.go:267` |
| PD-17 | Some text is not translated: the `activity` header, `work`/`lunch` in the time error, key names, and Spanish text in the installer. **Change approved** for the window of the C++ build; the installer is open | `window_windows.go:465`, `tabs_windows.go:295`, `setup.iss:59`, `setup.iss:64` |
| PD-18 | The installer does not detect a running copy, leaves `config.json` behind on uninstall, and links to a different repository | `setup.iss:8`, `setup.iss:11` |
| PD-19 | Windows scales the window as a bitmap on monitors whose DPI differs from the system's. **Change approved** for the C++ build | `assets/app.manifest` |
| PD-20 | The window can be resized, although only the maximize button was meant to go. **Change approved** for the C++ build | `window_windows.go:146` |
| PD-21 | The first save of Settings with no saved language reports "Language applied" even if it did not change. **Change approved** for the C++ build | `tabs_windows.go:374` |
| PD-22 | Enter and the space bar do nothing on the tray icon. The menu key opens its menu, but at the mouse pointer (from reading the code, not tested). **Change approved** for the C++ build | `tray_windows.go:58` |

PD-07, PD-09, PD-10 and PD-12 were confirmed with throwaway tests against the
tag's `config` and `schedule` packages. The rest come from reading the code.
