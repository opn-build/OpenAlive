# OpenAlive in C++23

Work in progress, see the [migration plan](../docs/MIGRATION.md). So far it has
the logic (`core/`) and the Windows layer (`platform/`); there is no application
yet.

| Folder | Content |
|---|---|
| `core/` | Settings, schedule, strings, engine and presentation. No Windows headers |
| `platform/` | Files, registry, instances, input, clock, timer thread, hidden window and tray icon |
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
| `shell` with `tools/behavior.ps1` | Tray, menu, second instance, system notices, and no growth after 100 menus | No |
| `shell` with `tools/measure.ps1` | Memory and CPU in the tray | No |
| `real_input_check --send` | Cursor, lock keys and engine with real input, 45 s. `--send-moves` only moves the mouse, 5 s. **Nobody may use the PC** | Yes |

The test shell uses its own mutex, window class and registry key.

Still to check by hand: suspend and resume, locking the session, changing the clock,
restarting Explorer, several monitors with different scaling, and Windows 10. The
notices of the first four are only simulated.

Results with real input, on one PC with Windows 11: the cursor returns to the exact
position, lock keys keep their state, and the engine is not delayed by its own
input. A move of 1 px sometimes does not move the cursor (1 of 4 tries), while 2 px
or more always did. Pointer acceleration, which was on, is the likely reason.
v1.3.0 also sends relative moves, so it should do the same.

Known limit of ADR 0006: Windows does not say when it blocks input to a program that
runs as administrator, so that case is still logged as done.

## Memory and CPU

The test shell in the tray, **without the main window**, which will add to these
numbers. v1.3.0 was measured in the same session.

| | v1.3.0 | Test shell | Goal |
|---|---|---|---|
| Private memory | 19.2 MB | 1.6 MB | 9.5 MB |
| Private working set | 7.28 MB | 1.17 MB | 3.6 MB |
| CPU when off | 0.329 M cycles/s | 0 | 0.405 |
| CPU when on, every 5 s | not measured | 0.209 M cycles/s | |
| Executable | 6.74 MB | 0.23 MB | 1.5 MB |

## Size

Release build, over a 126 KB program that uses only `string` and `vector`:

| Added | KB |
|---|---|
| Settings with the JSON reader in `core/json` | 24 |
| The same with nlohmann/json 3.12.0 | 122 |
| All of `core`, with the 8 languages | 90 |
