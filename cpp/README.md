# OpenAlive in C++23

Work in progress, see the [migration plan](../docs/MIGRATION.md). So far it has
the logic without windows (`core/`); there is no application yet.

| Folder | Content |
|---|---|
| `core/` | Settings, schedule, strings, engine and presentation. No Windows headers |
| `tests/` | GoogleTest. `golden/` has results recorded from v1.3.0 |
| `tools/` | Build script and string generator |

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

## Size

Release build, over a 126 KB program that uses only `string` and `vector`:

| Added | KB |
|---|---|
| Settings with the JSON reader in `core/json` | 24 |
| The same with nlohmann/json 3.12.0 | 122 |
| All of `core`, with the 8 languages | 90 |
