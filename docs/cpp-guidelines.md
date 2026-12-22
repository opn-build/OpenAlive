# C++23 guidelines

Rules for the C++ build. The structure is in
[ARCHITECTURE_PROPOSAL.md](ARCHITECTURE_PROPOSAL.md). Behavior comes from v1.3.0,
plus the changes approved in an ADR.

Items marked *(to verify)* have not been checked against official documentation
yet, and must be before use.

## Tools

| Need | Requirement |
|---|---|
| Compiler | MSVC x64, "Desktop development with C++" workload |
| SDK | Windows SDK, installed with the workload |
| Build | CMake. The "Visual Studio 18 2026" generator needs 4.2 or later |
| Installer | Inno Setup 6 |

- Pin the toolset version and record it in the repository.
- **Check the real language flag.** For C++23, CMake passes `-std:c++23` from
  compiler 19.52.37029 and `-std:c++latest` to older ones, which also turns on
  experimental features. Microsoft documents `/std:c++23preview` (Visual Studio
  2022 17.13 and later) as C++23 only, without a stable ABI.
- Use a C++23 feature only after it compiles on the pinned toolset.
- Build from Windows. The release script can no longer cross-compile from Linux.
- Static C++ runtime in every target, so no redistributable is needed. It is set
  with `CMAKE_MSVC_RUNTIME_LIBRARY`.
- Warnings at `/W4` and treated as errors; `/permissive-`; release builds
  optimized for size.

## Dependencies

| Library | Use | Decision |
|---|---|---|
| Standard library, Win32 | Everything | Preferred |
| nlohmann/json | none | Rejected: 122 KB against 24 KB for `core/json`, and it drops a file with invalid UTF-8, which v1.3.0 reads |
| GoogleTest | Tests | Never in the shipped executable |
| spdlog | none | Rejected: v1.3.0 writes no log file |
| Qt, Electron, WebView2 | none | Rejected |
| GDI, native controls | Interface | Chosen in [ADR 0007](adr/0007-native-controls-and-gdi.md) |
| Direct2D, DirectWrite | none | Rejected in ADR 0007: over the memory goal |

No telemetry. The only network code is the optional notice of new versions, with WinHTTP
([ADR 0025](adr/0025-new-version-notice.md)).

## Code

- RAII for every handle: windows, GDI objects, icons, registry keys, events,
  timers and threads. No manual `new` or `delete`.
- `std::expected` for failures the caller handles. No exceptions across a window
  procedure or a thread function.
- `std::chrono` for time: monotonic for intervals, local time for schedules.
- UTF-8 in `core`, UTF-16 at the Windows boundary, converted in one place.
- `core` never includes Windows headers. Its build target must not link Win32.
- Only the threads in the proposal. No polling.
- No abstraction without a test or a second use that needs it.

## Compatibility traps

- **Settings.** v1.3.0 reads key by key: a wrong type affects only that key,
  while a syntax error drops the file. A direct conversion to a structure usually
  fails as a whole, so read each key separately. Key matching ignores case. See
  [CONFIGURATION_SCHEMA.md](CONFIGURATION_SCHEMA.md). The
  rules are in `core/json` and checked against recorded results.
- **Time fields.** Reproduce the accepted and rejected forms in the schema.
- **Modal loops.** Timed work must not depend on the UI thread.
- **Tray.** Add the icon again after `TaskbarCreated`.
- **Keyboard.** Dialog navigation is not automatic in a plain window.
- **Text size.** Eight languages: measure text, do not fix widths.

## Testing

- Write the test first. `core` tests run in seconds, with no window.
- Run ported tests with the same cases as v1.3.0.
- Compare with the v1.3.0 executable as described in
  [MIGRATION.md](MIGRATION.md#acceptance).
- Measure size and memory at the end of every phase.

## Sources

Official documentation decides: Microsoft Learn for Windows and MSVC,
cppreference for the language, then CMake and each library's own site. Indexes
and search tools help to find a page, not to settle a question. Never assume a
signature or that the installed compiler supports a feature.
