# Feature matrix: v1.3.0

The parity checklist for the C++23 migration. A feature is done when its
acceptance check gives the same result in the C++ build and in the **v1.3.0
executable** (see [baseline.md](baseline.md) for its hash).

- Paths refer to the tag `v1.3.0`. `PD-nn` entries are defined in
  [GO_AUDIT.md](GO_AUDIT.md#6-pending-decisions).
- Approved exceptions to parity: A10, from [ADR 0002](adr/0002-act-only-when-user-is-idle.md),
  A11, from [ADR 0003](adr/0003-pause-while-session-is-locked.md), A12, from
  [ADR 0004](adr/0004-restore-exact-cursor-position.md), A13, from
  [ADR 0005](adr/0005-keep-lock-key-state.md), A14, from
  [ADR 0006](adr/0006-report-input-failures.md), S2 and the hour checks, from
  [ADR 0008](adr/0008-overnight-work-hours.md), and the values read from `config.json`,
  from [ADR 0009](adr/0009-validate-settings-on-load.md). A3 and A4 are
  compared with v1.3.0 while nobody uses the PC and the session is unlocked.
- *Test*: what covers the feature in the tag. "none" means a side-by-side
  comparison with the v1.3.0 executable is required.

## Activity

| ID | Feature and exact behavior | Source | Test | Acceptance against v1.3.0 |
|---|---|---|---|---|
| A1 | Moves the cursor by ±N px on each axis, random sign per axis, waits 80 ms, moves back by the opposite amount | `engine.go:110` `performAction`, `winput` `MoveMouse` | none | Same outward move and pause; the return follows A12 |
| A2 | N is `mouse_move_pixels`, at least 1 | `engine.go:117` | none | Same amounts for 0, 1, 25, 500 |
| A3 | First action no earlier than 5 s after start | `engine.go:78` | none | Same tick as v1.3.0 |
| A4 | Later actions use `mouse_interval_seconds`, at least 5, on a 2 s grid (PD-13) | `engine.go:91` | none | Same spacing for 5, 30 and 31 s |
| A5 | Optional key press after the move, as separate down and up events | `engine.go:135`, `winput` `TapKey` | none | Same events for the 7 keys that are not lock keys; the others follow A13 |
| A6 | Ten keys: shift, ctrl, alt, f13, f14, f15, f16, scrolllock, numlock, capslock. An unknown key is skipped | `winput_windows.go:24`, `window_windows.go:25` | none | Same virtual-key codes |
| A7 | Each action writes one log line, with the key when one was pressed | `engine.go:142` | none | Same text in all 8 languages for successful actions; failures follow A14 |
| A8 | `Available` is always true on Windows; the "simulated" message belongs to the non-Windows stub | `winput_windows.go:62` | none | Not applicable on Windows |
| A9 | `Start` is idempotent; `Stop` waits for the loop to end | `engine.go:48`, `engine.go:61` | none | Quitting during an action exits cleanly |
| A10 | **Approved change, not in v1.3.0:** no mouse or key action while the user is using the PC | [ADR 0002](adr/0002-act-only-when-user-is-idle.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |
| A11 | **Approved change, not in v1.3.0:** no mouse or key action while the session is locked | [ADR 0003](adr/0003-pause-while-session-is-locked.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |
| A12 | **Approved change, not in v1.3.0:** the cursor returns to its exact position | [ADR 0004](adr/0004-restore-exact-cursor-position.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |
| A13 | **Approved change, not in v1.3.0:** Caps, Num and Scroll Lock keep their state | [ADR 0005](adr/0005-keep-lock-key-state.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |
| A14 | **Approved change, not in v1.3.0:** a failed simulation is logged as an error, never as done | [ADR 0006](adr/0006-report-input-failures.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |

## Schedule and status

| ID | Feature and exact behavior | Source | Test | Acceptance against v1.3.0 |
|---|---|---|---|---|
| S1 | Status priority: `manual_off`, then `active` if the schedule is disabled, then `outside_hours`, `lunch`, `active` | `schedule.go:39` `Status` | `TestStatus*` | Ported tests pass |
| S2 | Work and lunch limits are inclusive (PD-08) | `schedule.go:128`, `schedule.go:138` | `TestWorkHourBoundariesInclusive` | Ported tests pass |
| S3 | The manual switch starts from `start_active` and is not saved | `schedule.go:34`, `ToggleManual`, `ManualActive` | `TestToggleManual` | Same state after a restart |
| S4 | Next-event text: work start, lunch end, lunch start or work end; whole minutes, rounded down | `schedule.go:78` `NextEvent` | `TestNextEvent*` | Ported tests pass |
| S5 | Under one hour, only minutes are shown | `schedule.go:118` | `TestNextEventLunchIn` | Ported tests pass |
| S6 | After today's work start, the next start is tomorrow | `schedule.go:89` | none | New test with a fixed clock |
| S7 | Time format `H:MM` or `HH:MM`, 0–23 and 0–59, with the leniency in PD-09 | `schedule.go:157` | `TestParseTimeBoundaries` | Same result for the cases in the schema document |

## Window

| ID | Feature and exact behavior | Source | Test | Acceptance against v1.3.0 |
|---|---|---|---|---|
| W1 | Title `OpenAlive <version>`, initial size 440×320, no maximize button, always shown at start | `window_windows.go:116` `New`, `SetVersion`, `main.go:77` | none | Screenshot and style bits |
| W2 | Four tabs: Status, Schedule, Settings, Support (☕) | `window_windows.go:134` | none | Same order and titles |
| W3 | Status badge: green active, orange paused, red off; click toggles and writes a log line | `window_windows.go:424`, `window_windows.go:285` | none | Same colors, text and log |
| W4 | Next-event line, and a schedule summary when the schedule is enabled | `UpdateStatus`, `window_windows.go:528` | none | Same text |
| W5 | Activity log with three lines: previous, current with time, next event | `window_windows.go:448`, `AddLog` | none | Same content |
| W6 | Text refreshed every 10 s | `window_windows.go:377` | none | Countdown advances alike |
| W7 | Schedule tab: master switch, work start/end, lunch switch, lunch start/end; groups disabled when off | `tabs_windows.go:87` | none | Same enabled states |
| W8 | Schedule validation: format, end after start, lunch inside work hours. Work times are checked even if the schedule is off; lunch only if enabled | `tabs_windows.go:288` | none | Same message for each error |
| W9 | Settings tab: pixels 1–500, interval 5–3600, key, language, minimize, autostart, start active | `tabs_windows.go:148` | none | Same limits and messages |
| W10 | Saving applies at once; the language changes without a restart | `tabs_windows.go:344`, `Retranslate` | none | Every visible text changes |
| W11 | Leaving an edited tab asks to save (Yes/No); failed validation stays on the tab | `window_windows.go:305` | none | Same outcomes |
| W12 | Support tab: text with license link, donate button; both open the browser. The button changed by [ADR 0020](adr/0020-support-on-ko-fi.md) | `tabs_windows.go:198`, `PaypalDonate` | none | Same license link; the button opens Ko-fi |
| W13 | Minimizing hides to the tray, with no taskbar button | `window_windows.go:259`, `Hide` | none | Same state |
| W14 | Closing hides to the tray, or quits if `minimize_on_close` is false | `window_windows.go:267`, `Exit` | none | Same for both values |
| W15 | Window icon; message loop and cross-thread updates | `AppIcon`, `Run`, `SafeUpdate`, `Form` | none | Icon comparison; the rest is internal |
| W16 | **Approved change, not in v1.3.0:** theme same as Windows, light or dark | [ADR 0021](adr/0021-choose-the-theme.md) | none | Not compared with v1.3.0; checked against the rules in the ADR |

## Tray

| ID | Feature and exact behavior | Source | Test | Acceptance against v1.3.0 |
|---|---|---|---|---|
| T1 | Circle icon: green active, orange paused, red off | `tray` `New`, `Update`, `Circle` | none | Screenshot in each state |
| T2 | Tooltip with the translated status | `main.go:110` | none | Same text |
| T3 | Menu: Show, Enable / Disable, separator, Exit | `tray_windows.go:51` | none | Same entries and actions |
| T4 | Left click shows and focuses the window | `tray_windows.go:58`, `Show` | none | Same result |
| T5 | Balloon the first time the window hides while active, once ever (`tray_hint_shown`) | `main.go:128`, `Notify` | none | Shown once across restarts |
| T6 | Menu follows the language; icon removed on exit | `tray` `Retranslate`, `IsActive`, `Dispose` | none | Same text, no leftover icon |
| T7 | Icon returns after Explorer restarts | toolkit | none | Restart Explorer in a test machine |

## System

| ID | Feature and exact behavior | Source | Test | Acceptance against v1.3.0 |
|---|---|---|---|---|
| Y1 | One instance per session; a second launch shows a message and exits (PD-06, changed by [ADR 0011](adr/0011-show-running-instance.md)) | `main.go:186` | none | Also refuses to run beside v1.3.0 |
| Y2 | Autostart written or removed on every save of Settings | `main.go:163` | none | Same registry value |
| Y3 | Settings load, defaults and save | `config` `Defaults`, `Path`, `Load`, `Snapshot`, `Apply`, `Save` | `config_test.go` | Files exchanged both ways |
| Y4 | Eight languages with fallback to English | `i18n` `Available`, `SetLang`, `Lang`, `T` | `i18n_test.go` | Same string for every key and language |
| Y5 | No network requests and no telemetry (changed by [ADR 0025](adr/0025-new-version-notice.md)) | whole tag | none | No telemetry; no request with the notice off |

## Distribution

| ID | Feature and exact behavior | Source | Acceptance against v1.3.0 |
|---|---|---|---|
| D1 | Per-user installer, no admin rights, Spanish and English wizard, optional desktop icon (changed by [ADR 0026](adr/0026-installer.md)) | `setup.iss` | Installs over v1.3.0 and keeps `config.json` |
| D2 | Uninstalling removes the autostart entry | `setup.iss:67` | Same result |
| D3 | Portable zip with only the executable, which runs from any writable folder | release asset | Runs on a clean Windows 10 with no extra runtime |
