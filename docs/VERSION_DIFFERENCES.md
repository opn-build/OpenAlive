# Differences between v1.3.0 and v1.4.0

> **These are not migration requirements.** The baseline is v1.3.0. v1.4.0 is
> incomplete and was never released. Nothing here goes into the C++ build unless
> the project owner approves it explicitly, item by item.

Compared: tag `v1.3.0` (`82b4ad6`) and the development branch
`feat/tailscale-walk` (`7149fd4`). "Related" points to the matching entry in
[GO_AUDIT.md](GO_AUDIT.md#6-pending-decisions).

**Approved so far**, as defined in each ADR and not as v1.4.0 does it: PD-01,
[ADR 0002](adr/0002-act-only-when-user-is-idle.md); PD-02,
[ADR 0003](adr/0003-pause-while-session-is-locked.md); PD-03,
[ADR 0004](adr/0004-restore-exact-cursor-position.md); PD-04,
[ADR 0005](adr/0005-keep-lock-key-state.md); PD-05,
[ADR 0006](adr/0006-report-input-failures.md); the new-version notice,
[ADR 0025](adr/0025-new-version-notice.md); the languages of the installer and the check of a
running copy, [ADR 0026](adr/0026-installer.md). The pause log line, the shorter key
list and the new default key of v1.4.0 are not included.

## Behavior

| Area | v1.3.0 | v1.4.0 | Related |
|---|---|---|---|
| User activity | Acts regardless | Acts only when the user is idle | PD-01 |
| Locked session | Acts regardless | Pauses and logs it once | PD-02 |
| Cursor return | Relative move | Absolute position | PD-03 |
| Keys | 10, default `shift` | F15 (default), Scroll Lock and Shift; other saved keys become F15 | PD-04 |
| Scroll Lock | One tap | Two taps, so its state is unchanged | PD-04 |
| Injection failure | Ignored | Logged as an error | PD-05 |
| Second launch | Message in English | Focuses the running window | PD-06 |
| Unsaved changes | Yes / No | Save / Discard / Cancel | PD-14 |
| Autostart after moving the folder | Stale path | Updated at startup | PD-15 |
| DPI | System | Per monitor | PD-19 |
| Window resizing | Possible | Disabled | PD-20 |
| Tray from the keyboard | Not supported | Supported | PD-22 |
| New-version notice | None; no network use | Optional, off by default, asks GitHub once a day | none |

## Data

| Item | v1.3.0 | v1.4.0 |
|---|---|---|
| Settings keys | 15 | 17: adds `update_check` and `update_notified` |
| Default key | `shift` | `f15` |
| Strings per language | 79 | 85: adds 7, removes `app.already_running` |

A v1.4.0 settings file loads in v1.3.0: the two extra keys are ignored, and
dropped by the next save.

## Distribution and internals

| Item | v1.3.0 | v1.4.0 |
|---|---|---|
| Toolkit | `lxn/walk` | `tailscale/walk` |
| Installer languages | Spanish, English | 8, and the choice is written to `config.json` |
| Installer and running copy | Not detected | Asks to close it |
| Uninstall | Leaves `config.json` | Deletes it |
| Checksums | Not published | SHA-256 file per package |
| Executable | 6,743,552 bytes | 6,778,880 bytes |
| Memory work after the tag (`0491d91`) | Not included | Included |
| Tests for `engine`, `winput`, `ui` | None | Present |
