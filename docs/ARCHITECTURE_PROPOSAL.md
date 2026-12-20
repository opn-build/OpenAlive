# Target architecture in C++23

- **Status:** Accepted on 2026-12-19, with the approval of the plan for phase 2. The
  interface was accepted in [ADR 0007](adr/0007-native-controls-and-gdi.md).
- **Baseline:** v1.3.0, as described in [GO_AUDIT.md](GO_AUDIT.md).
- **Rule:** only the inside changes. Behavior and external contracts stay as in
  v1.3.0, except for PD-01 to PD-05, approved in
  [ADR 0002](adr/0002-act-only-when-user-is-idle.md),
  [ADR 0003](adr/0003-pause-while-session-is-locked.md),
  [ADR 0004](adr/0004-restore-exact-cursor-position.md),
  [ADR 0005](adr/0005-keep-lock-key-state.md) and
  [ADR 0006](adr/0006-report-input-failures.md), PD-07 in
  [ADR 0008](adr/0008-overnight-work-hours.md), PD-12 in
  [ADR 0009](adr/0009-validate-settings-on-load.md), PD-06, PD-10, PD-11, PD-15
  and PD-22 in ADR 0011 to 0015, and PD-14, PD-16, PD-17 (window) and PD-19 to PD-21
  in ADR 0016 to 0019, and Ko-fi and the choice of theme in ADR 0020 and 0021. Anything else that alters behavior is listed in
  [section 8](#8-pending-decisions) and is not part of the proposal until approved.

## 1. Where v1.3.0 stands

```
                cmd/openalive
     ┌──────────┬─────┴────┬──────────┐
     ui        tray      engine ──► winput ──► user32
     │ └─► icons ◄┘         │
     ├──────────┬───────────┤
     ▼          ▼           ▼
   config ◄─ schedule ──► i18n
```

(`ui`, `tray` and `engine` all use `i18n`; `ui` and `engine` use `config` and
`schedule`.)

What limits it:

- `engine` calls `winput` directly, so its timing and event order cannot be
  tested without moving the real mouse.
- Validation, unsaved-change checks and status presentation live inside window
  code, so they cannot be tested without a window.
- `engine`, `winput`, `tray` and `ui` have no tests.
- Settings, manual switch and language are shared between goroutines, each with
  its own lock.
- Two periodic wake-ups run forever, even when the app is off and hidden.

## 2. Layers

```
┌──────────────────────────────────────────────────────────┐
│ app        composition, startup and shutdown order       │
├──────────────────────────────────────────────────────────┤
│ platform   winput · tray · ui · autostart ·              │
│ (Win32)    single_instance · timer_thread · config_file  │
├──────────────── implements the interfaces ───────────────┤
│ core       config · schedule · i18n · engine ·           │
│            presentation                                  │
└──────────────────────────────────────────────────────────┘
```

Dependencies point down only. `core` does not include Windows headers, builds
as its own library, and its tests run without a window, a mouse or a registry.

### Core

| Module | Contains | Depends on |
|---|---|---|
| `config` | The 15 settings, defaults, JSON text to settings and back | JSON parser |
| `schedule` | Status, time parsing, next event as data (kind and minutes) | `config` |
| `i18n` | String table and lookup | none |
| `engine` | Decides when to act, builds the action, reports the result | `config`, `schedule`, input and clock interfaces |
| `presentation` | Form validation, unsaved-change checks, status to color and text, menu and log content | `config`, `schedule`, `i18n` |

### Platform

| Module | Contains |
|---|---|
| `winput` | Builds the input events and sends them |
| `tray` | Icon, menu, balloon, recovery after Explorer restarts |
| `ui` | Window, tabs, controls, painting |
| `autostart` | `HKCU` Run value |
| `single_instance` | Mutex and the second-launch message |
| `timer_thread` | Thread, waitable timer and events that drive `engine` |
| `config_file` | Reads and writes `config.json` next to the executable |

## 3. Interfaces

The core has all but the status view: no test needed to replace it, because the tests
use the real window.

Small, owned by `core`, and only where a test needs to replace something.

| Interface | Operations | Production | In tests |
|---|---|---|---|
| Input | move by offset, read and set the cursor position, tap key, time since the last input, session locked or not. Moves and taps report success or an error code | `winput` | Records the sequence; idle time, lock, cursor position and failures set by the test |
| Clock | local time, monotonic time, pause | system clock | Set by the test |
| Settings storage | read text, write text, keep a copy | `config_file` | In memory, can fail |
| Autostart | enable, disable | `autostart` | Records the calls |
| Status view | show status, add log line | `ui` and `tray` | Records the calls |
| Event sink | publish an engine event | message to the UI thread | List of events |

`ui` and `tray` stay thin: they read controls, call `presentation` and draw the
result.

## 4. Testing

| v1.3.0 module | Without tests today | How it becomes testable |
|---|---|---|
| `engine` | Timing, order, key handling | Fake clock and input; the full schedule runs in milliseconds |
| `ui` | Validation, unsaved changes, texts | Moved to `presentation`, tested as plain functions |
| `tray` | Menu, tooltip, one-time balloon | Content comes from `presentation`; the icon itself has an integration test |
| `winput` | Event building | Building is separate from sending, so the exact events are compared |

The tests of `config`, `schedule` and `i18n` are ported. What still needs Windows
is compared side by side with the v1.3.0 executable.

## 5. Threads, ownership and communication

| Thread | Owns | Sends |
|---|---|---|
| **UI**: message loop | Window, tray icon, language, settings and manual switch. It is their only writer | A copy of settings and switch, then the *wake* event |
| **Timer**: waits with `MsgWaitForMultipleObjectsEx` on a waitable timer, the *wake* event and the *exit* event | `engine`: last status, next action time. It also sends the input and makes the 80 ms pause | A posted message to the UI thread; it never waits for an answer |

```
UI thread                                   Timer thread
─────────                                   ────────────
user saves / toggles
  ├─ update own state
  ├─ publish copy ───────[short lock]─────►  (read on wake)
  └─ set wake event ─────────────────────►  take latest copy, recompute
                                              │ due: act, log result
show status, log line ◄──posted message──────┘
quit: set exit event, wait for the thread ►  finish current action, end
```

- **Why two threads.** Menus and message boxes run their own message loop. A
  timer waited on by the UI thread would stop while one is open; in v1.3.0
  activity continues.
- **Events carry data, not text.** The UI thread translates, so only one thread
  uses the language.
- **One shared item.** The published copy is replaced whole under a short lock.
  No other state is shared.
- **Shutdown cannot deadlock**: the timer thread only posts messages, and an
  action lasts about 80 ms.
- `WaitForMultipleObjects` would be enough while this thread has no windows or
  messages. `MsgWaitForMultipleObjectsEx` is the chosen call; if the thread ever
  gets a message queue, it must also empty it.

### Sleeping instead of polling

v1.3.0 wakes every 2 s. The timer thread instead computes the next useful moment
and sleeps until then:

| State | Wakes at |
|---|---|
| Switched off | Only on *wake* or *exit* |
| Active | The earlier of the next action and the next schedule change. If the user is active when an action is due, the action moves to *last user input + interval*, with no extra wake-ups |
| Lunch or outside hours | The next schedule change |
| Active, session locked | The unlock notice, the next schedule change, or once per action interval to read the lock state again |

Moments are rounded up to the **same 2 s grid that starts with the engine**, so
actions and status changes happen when v1.3.0 would make them, apart from the
postponement and the pause above.

This is the main risk. A long sleep can miss a changed clock, so the thread must
also wake on resume from suspend, system time changes, time zone or daylight
saving changes, and session lock and unlock. The UI thread receives those notices and sets the *wake* event.

The window keeps its 10 s text refresh while visible. While hidden it stops, and
the text is refreshed on showing, so the user sees no difference.

## 6. Changes compared with Go

Costs are **estimates**, except where measured, relative to a minimal
native program. Savings are not added up, because the runtime and toolkit
overlap.

| # | Change | Problem it solves | RAM and size cost | Risk | Alters behavior |
|---|---|---|---|---|---|
| 1 | Core separated from platform | Logic cannot be tested without Windows | None expected | Low: more files and build targets | No |
| 2 | Small interfaces | `engine`, `ui`, `tray` and `winput` have no tests | Negligible RAM, a few KB of code | Low: too many interfaces would add noise; limited to the six above | No |
| 3 | Dedicated timer thread | Activity must survive open menus and dialogs | One thread: tens of KB of private memory | Medium: start and stop order | No |
| 4 | Published copies instead of shared locks | Three kinds of shared state | Under 1 KB | Low | No |
| 5 | Sleep until the next event | Constant wake-ups while off | None; less CPU | **High**: clock and suspend changes | No, with the 2 s grid kept |
| 6 | Strings built into a table | JSON for 8 languages is parsed and kept in memory | About 35 KB in the file; only the pages used are loaded | Low: generated at build time from `strings.json` | No |
| 7 | Native controls, no toolkit | Toolkit size and memory | Less of both: the prototype has a 0.50 MB file and 2.49 MB of private memory in the tray | **High**: layout, keyboard use and icon recovery must be written | No; look settled in ADR 0007 |
| 8 | Static C++ runtime | Users would need to install the Visual C++ runtime | Roughly 100 to 300 KB in the file | Low: security fixes need a new release | No |
| 9 | One JSON parser, for `config.json` only | Settings compatibility | 24 KB in the file, measured; nlohmann/json would add 122 KB | Medium: must match the loading rules in the schema | No |
| 10 | Act only when the user is idle (PD-01) | The app moves the mouse while the user works | Negligible | Medium: the app's own input must not count as user activity | **Yes, approved** in ADR 0002 |
| 11 | Pause while the session is locked (PD-02) | Input cannot reach a locked desktop, yet v1.3.0 logs it as done | Negligible | Medium: a missed unlock notice would leave the app paused, so the state is read again once per interval | **Yes, approved** in ADR 0003 |
| 12 | Return the cursor to its exact position (PD-03) | Pointer acceleration can leave it displaced | Negligible | Medium: must not pull the cursor back if the user moves it during the pause | **Yes, approved** in ADR 0004 |
| 13 | Tap lock keys twice (PD-04) | Their state flips on every action | Negligible | Low: one Windows keyboard option can defeat it for Caps Lock | **Yes, approved** in ADR 0005 |
| 14 | Report input failures (PD-05) | Failed actions are logged as done | Negligible, one more string in 8 languages | Low: a key sent only in part must be released | **Yes, approved** in ADR 0006 |
| 15 | Work hours across midnight (PD-07) | Night shifts cannot use the schedule | Negligible | Low: swapped times are no longer an error | **Yes, approved** in ADR 0008 |
| 16 | Check settings on load (PD-12) | Invalid values are ignored or misread in silence | Negligible | Low | **Yes, approved** in ADR 0009 |

## 7. Destination of every v1.3.0 file

| File in the tag | Destination |
|---|---|
| `cmd/openalive/main.go` | `app`; autostart to `platform/autostart`; mutex and message to `platform/single_instance`; status mapping to `core/presentation` |
| `cmd/openalive/resource_windows_amd64.syso` | Not carried over; resources are compiled from their sources |
| `internal/config/config.go` | `core/config`; file access to `platform/config_file` |
| `internal/config/config_test.go` | `core` tests |
| `internal/engine/engine.go` | `core/engine`; thread and waiting to `platform/timer_thread` |
| `internal/i18n/i18n.go` | `core/i18n` |
| `internal/i18n/i18n_test.go` | `core` tests |
| `internal/i18n/strings.json` | Source of the generated table in `core/i18n` |
| `internal/icons/icons.go` | Status colors to `core/presentation`; drawing to `platform/tray` |
| `internal/icons/icon_app.png` | Replaced by `assets/icon.ico` in the resources, if it looks the same |
| `internal/icons/paypal_donate.png` | Not carried over (ADR 0017 and 0020) |
| `internal/schedule/schedule.go` | `core/schedule`; text to `core/presentation` |
| `internal/schedule/schedule_test.go` | `core` tests |
| `internal/tray/tray_windows.go` | `platform/tray`; content to `core/presentation` |
| `internal/ui/window_windows.go` | `platform/ui`; unsaved-change guard, log and summary to `core/presentation` |
| `internal/ui/tabs_windows.go` | `platform/ui`; validation and comparison to `core/presentation` |
| `internal/winput/winput_windows.go` | `platform/winput` |
| `internal/winput/winput_other.go` | Not needed; replaced by the input interface in tests |
| `assets/app.manifest` | Application manifest, same DPI mode |
| `assets/icon.ico` | Application resource |
| `assets/versioninfo.json` | Version resource |
| `assets/paypal_donate.png` | Not carried over; unused duplicate |
| `installer/setup.iss` | Same installer, same `AppId` |
| `build_release.sh` | Release script for the C++ build; the Go one stays |
| `go.mod`, `go.sum` | Stay with the Go implementation |
| `README.md`, `LICENSE`, `.gitignore` | Shared |

## 8. Pending decisions

PD-01 to PD-05 are approved and part of this design
([ADR 0002](adr/0002-act-only-when-user-is-idle.md),
[ADR 0003](adr/0003-pause-while-session-is-locked.md),
[ADR 0004](adr/0004-restore-exact-cursor-position.md),
[ADR 0005](adr/0005-keep-lock-key-state.md),
[ADR 0006](adr/0006-report-input-failures.md)), and so are PD-07 and PD-12
([ADR 0008](adr/0008-overnight-work-hours.md),
[ADR 0009](adr/0009-validate-settings-on-load.md)), and PD-06, PD-10, PD-11, PD-15 and
PD-22 ([ADR 0011](adr/0011-show-running-instance.md),
[ADR 0012](adr/0012-safe-settings-file.md),
[ADR 0013](adr/0013-report-save-errors.md),
[ADR 0014](adr/0014-update-autostart-path.md),
[ADR 0015](adr/0015-tray-keyboard.md)). The design reproduces all
the others in
[GO_AUDIT.md](GO_AUDIT.md#6-pending-decisions). These are the ones the new
structure makes easy to change, but **none of them is included**:

| Decision | What would change |
|---|---|
| PD-18 | Installer details |
