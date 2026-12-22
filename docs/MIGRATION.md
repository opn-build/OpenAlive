# Migration plan: Go v1.3.0 to C++23

- Decision: [ADR 0001](adr/0001-cpp23-future-direction.md)
- Design: [ARCHITECTURE_PROPOSAL.md](ARCHITECTURE_PROPOSAL.md) (*Proposed*)
- Rules for the code: [cpp-guidelines.md](cpp-guidelines.md)

**v1.3.0 is the only reference**, for features and for performance. Differences
with later work are in [VERSION_DIFFERENCES.md](VERSION_DIFFERENCES.md) and are
not requirements.

Phases 0 and 1 are finished: native controls with GDI were chosen
([ADR 0007](adr/0007-native-controls-and-gdi.md)). Phase 2 is finished on
`feat/cpp23`, and so are phases 3 and 4 except for some checks by hand. The comparison with
v1.3.0, the checks and the measurements are in [cpp/README.md](../cpp/README.md).
The prototypes are throwaway code.

## Goals

| Measure | v1.3.0 | Goal |
|---|---|---|
| Executable | 6.74 MB | 1.5 MB or less |
| Private memory in the tray | 19.14 MB | 9.5 MB or less |
| Private working set in the tray | 7.26 MB | 3.6 MB or less |
| CPU in the tray | 0.405 M cycles/s | Not higher |
| Time to visible window | 660 ms first, 165 ms next | Not slower |

Measured as described in [baseline.md](baseline.md), with v1.3.0 measured again
in the same session.

## Phases

| Phase | Work | Finished when |
|---|---|---|
| 0. Tools (done) | Install the C++ workload, Windows SDK and CMake; create `feat/cpp23` | An empty program builds with the flags in the guidelines |
| 1. Prototypes (done: **A** chosen) | Two throwaway versions of the Status tab with tray icon and timer thread: **A** native controls, custom styling, GDI and dark mode; **B** Direct2D/DirectWrite | Both measured and captured; the owner chooses |
| 2. Core (done) | `config`, `schedule`, `i18n`, `engine`, `presentation` | Ported and new tests pass |
| 3. Platform (done, except the checks by hand listed in [cpp/README.md](../cpp/README.md)) | `winput`, `autostart`, `single_instance`, `timer_thread`, `config_file`, `tray` | Contracts checked against v1.3.0 |
| 4. Window (done, with the same exception) | The four tabs, in 8 languages | All `W` entries in the matrix accepted |
| 5. Distribution (built; the checks of the last column are missing) | Installer and portable zip | Upgrade over v1.3.0 works, clean Windows 10 works |
| 6. Parity review | Whole matrix, measurements, long run | Owner decides whether to move production, in a new ADR |

### Prototype rules

- A is tried first. B is adopted only if its visual gain is worth the extra
  memory.
- Dark mode in classic Win32 controls relies partly on undocumented system
  behavior. The prototype must show what happens without it.
- High contrast mode and keyboard use must work in both.
- The prototype also tests the risky parts of the architecture: sleep and
  resume, clock changes, and activity while a menu is open.

### Stop rule

If the minimal prototype (window, tray and timer) misses the memory goal, work
stops and the result is reviewed with the owner.

## Acceptance

1. Every check compares the C++ build with the **v1.3.0 executable**, identified
   by its hash.
2. Tests of `config`, `schedule` and `i18n` are ported first, with the same cases.
3. Areas without tests in v1.3.0 are compared side by side: injected events and
   their timing, screenshots, registry and `config.json`.
4. Both versions use the same mutex, so they cannot run together. They run one
   after the other with the same `config.json`.
5. Recording real activity moves the mouse: use an idle machine or a virtual one.
6. A difference is a defect, unless an approved decision explains it. So far
   those are PD-01 to PD-07, PD-10 to PD-12, PD-14 to PD-17 and PD-19 to PD-22.

## Pending decisions

The list is in [GO_AUDIT.md](GO_AUDIT.md#6-pending-decisions). The default is to
reproduce v1.3.0.

- **PD-01 is approved**: the C++ build does not act while the user is using the PC
  ([ADR 0002](adr/0002-act-only-when-user-is-idle.md)).
- **PD-02 is approved**: it pauses while the session is locked
  ([ADR 0003](adr/0003-pause-while-session-is-locked.md)).
- **PD-03 is approved**: the cursor returns to its exact position
  ([ADR 0004](adr/0004-restore-exact-cursor-position.md)).
- **PD-04 is approved** for Caps, Num and Scroll Lock, which keep their state
  ([ADR 0005](adr/0005-keep-lock-key-state.md)). Alt stays as in v1.3.0.
- **PD-05 is approved**: a failed simulation is logged as an error
  ([ADR 0006](adr/0006-report-input-failures.md)).
- **PD-07 is approved**: work hours may cross midnight
  ([ADR 0008](adr/0008-overnight-work-hours.md)).
- **PD-12 is approved**: invalid settings take their default on load
  ([ADR 0009](adr/0009-validate-settings-on-load.md)).
- **PD-08, PD-09 and PD-13 are kept** as in v1.3.0
  ([ADR 0010](adr/0010-keep-timing-and-time-format.md)).
- **PD-06 is approved**: opening the app again shows the running window
  ([ADR 0011](adr/0011-show-running-instance.md)).
- **PD-10 is approved**: settings are saved without risking the file
  ([ADR 0012](adr/0012-safe-settings-file.md)).
- **PD-11 is approved**: errors when saving are shown
  ([ADR 0013](adr/0013-report-save-errors.md)).
- **PD-15 is approved**: autostart follows the program if it moves
  ([ADR 0014](adr/0014-update-autostart-path.md)).
- **PD-22 is approved**: the tray icon works with the keyboard
  ([ADR 0015](adr/0015-tray-keyboard.md)).
- **PD-14 and PD-16 are approved**: unsaved changes can be kept, also when quitting
  ([ADR 0016](adr/0016-unsaved-changes.md)).
- **PD-17 is approved** for the window: all its text is translated
  ([ADR 0017](adr/0017-translate-the-window.md)). The installer part is open.
- **PD-19 and PD-20 are approved**: fixed window, sharp on every monitor
  ([ADR 0018](adr/0018-fixed-window-per-monitor-dpi.md)).
- **PD-21 is approved**: "Language applied" only if it changed
  ([ADR 0019](adr/0019-report-real-language-changes.md)).
- **Approved, not defects of v1.3.0:** the Support tab opens Ko-fi instead of PayPal
  ([ADR 0020](adr/0020-support-on-ko-fi.md)), and the theme can be chosen
  ([ADR 0021](adr/0021-choose-the-theme.md)). The window is compact, with the same
  size for its four tabs ([ADR 0022](adr/0022-compact-window.md)). Interface 2.0.0:
  version in a title bar of its own, orange off-hours, animated console and a drawn
  tray menu ([ADR 0023](adr/0023-interface-2-0-0.md)).
- **PD-18 and the installer part of PD-17 are approved**: 8 languages, a check for a
  running copy and links to this repository ([ADR 0026](adr/0026-installer.md)).
- **Approved from v1.4.0:** the notice of new versions, optional and never while active
  ([ADR 0025](adr/0025-new-version-notice.md)). It has a card of its own in the Support
  tab ([ADR 0027](adr/0027-update-notice-card.md)).
- **Approved default:** work starts at 09:00, not 08:00
  ([ADR 0028](adr/0028-default-work-hours.md)).
- **There will be no new versions in Go** ([ADR 0024](adr/0024-cpp-is-the-product.md)).
  v1.3.0 stays the reference. Version 2.0.0 is published.

## Safety

- The Go code, `main`, existing branches and releases stay as they are.
- v1.3.0 stays published until 2.0.0 is approved.
- Nothing is pushed or released without approval.
