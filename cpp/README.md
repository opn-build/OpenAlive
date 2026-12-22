# OpenAlive in C++23

The application since version 2.0.0, with its installer and portable zip
(`tools/package.sh`). See the [migration plan](../docs/MIGRATION.md) for how it was made.

![The Status, Schedule and Settings tabs in both themes](captures/window.png)

| Folder | Content |
|---|---|
| `core/` | Settings, schedule, strings, engine and presentation. No Windows headers |
| `platform/` | Files, registry, instances, input, clock, timer thread, hidden window and tray icon |
| `platform/ui/` | Main window, themes and scaling |
| `app/` | Joins everything; the executable |
| `tests/` | GoogleTest. `golden/` has results recorded from v1.3.0 |
| `tools/` | Build script, string generator and checks of the test shell |

`tools/build.sh` builds and tests from WSL with Visual Studio 2026 and toolset
14.51. The first run downloads GoogleTest, which is used only by the tests.

## Comparison with v1.3.0

`tests/golden/make.sh` extracts the tag to a temporary folder, runs its Go code and
records the results. The C++ tests must give the same.

| Area | Cases |
|---|---|
| `config.json`, loaded and saved again | 512 files: wrong types, broken files, letter case, damaged text |
| Times written by hand | 76 |
| Status and next event text | 2112 combinations of schedule and time |
| Engine, with a simulated clock and nobody using the PC | 19 scenarios: moments, order, sizes, keys and log |

Differences, all expected:

- The changes approved in ADR 0002 to 0006.
- Work hours across midnight, which never work in v1.3.0 (ADR 0008). Their recorded
  cases are left out and have their own tests.
- Values of `config.json` that the window would not accept (ADR 0009). The recorded
  files are compared before that check.

`presentation` has no recorded data, because in v1.3.0 that logic is inside the
window code. Its tests come from reading it; the next event text is the exception.

## Checks on Windows

| Program | What it checks | Sends input |
|---|---|---|
| `platform_test` | Files, registry, instances, events, clock and thread. Part of the build | No |
| `window_test` | The real window, hidden: forms, unsaved changes, and that every text fits in 8 languages and 4 scalings. Part of the build | No |
| `shell` with `tools/behavior.ps1` | The whole application: keyboard, settings file, autostart, tray, second instance, activity with a menu or a question open, and no growth after 100 repetitions | No |
| `shell` with `tools/capture.ps1` | Pictures of each tab, by language and theme | No |
| `real_update_check` | Asks GitHub for the latest release, for real | No |
| `real_input_check --send` | Cursor, lock keys and engine with real input, 45 s. `--send-moves` only moves the mouse, 5 s. **Nobody may use the PC** | Yes |

`shell` is the same application with its own mutex, registry key and `config.json`.
`capture.ps1` sometimes catches a label half drawn, because taking the picture makes
the window draw again.

Still to check by hand: suspend and resume, locking the session, changing the clock,
restarting Explorer, several monitors with different scaling, the real high contrast
mode, screen readers, and Windows 10. The notices of the first four and the change of
scaling are only simulated.

Results with real input, on one PC with Windows 11: the cursor returns to the exact
position, lock keys keep their state, and the engine is not delayed by its own
input. A move of 1 px sometimes does not move the cursor (1 of 4 tries), while 2 px
or more always did. Pointer acceleration, which was on, is the likely reason.
v1.3.0 also sends relative moves, so it should do the same.

Known limit of ADR 0006: Windows does not say when it blocks input to a program that
runs as administrator, so that case is still logged as done.

## Memory and CPU

Both measured in the same session, with the activity off and the method of
[baseline.md](../docs/baseline.md). Windows 11, 96 DPI.

| | v1.3.0 | C++ | Goal |
|---|---|---|---|
| Tray: private memory | 19.07 MB | 2.56 MB | 9.5 MB |
| Tray: private working set | 7.19 MB | 1.93 MB | 3.6 MB |
| Visible: private memory | 19.02 MB | 2.50 MB | |
| Visible: private working set | 7.16 MB | 1.89 MB | |
| Tray: CPU | 0.483 M cycles/s | 0.084 M cycles/s | 0.405 |
| Visible: CPU | 0.498 M cycles/s | 0.026 M cycles/s | |
| First launch | 583 ms | 253 ms | 660 ms |
| Next launches | 182 and 167 ms | 141 and 143 ms | 165 ms |
| Executable | 6.74 MB | 0.30 MB | 1.5 MB |

Memory and size of the C++ build were measured again after adding the choice of theme;
the rest did not change beyond the variation between runs.

## Size

Release build, over a 126 KB program that uses only `string` and `vector`:

| Added | KB |
|---|---|
| Settings with the JSON reader in `core/json` | 24 |
| The same with nlohmann/json 3.12.0 | 122 |
| All of `core`, with the 8 languages | 90 |
