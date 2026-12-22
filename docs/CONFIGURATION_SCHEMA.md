# Configuration and localization schema: v1.3.0

Reference for `config.json` and the string table in the tag `v1.3.0`. The C++
build must read files written by v1.3.0 and write files that v1.3.0 can read.

## 1. `config.json`

Location: the folder of the executable (`internal/config/config.go:67`). The
file is created by the first save, not at startup.

| Key | Type | Default | Limits in the UI | Notes |
|---|---|---|---|---|
| `work_start` | string | `"08:00"` | `HH:MM` | Before `work_end`. `"09:00"` in the C++ build ([ADR 0028](adr/0028-default-work-hours.md)) |
| `work_end` | string | `"18:00"` | `HH:MM` | Inclusive |
| `lunch_start` | string | `"13:00"` | `HH:MM` | Within work hours |
| `lunch_end` | string | `"14:00"` | `HH:MM` | Inclusive |
| `lunch_enabled` | boolean | `true` | | Only matters if the schedule is enabled |
| `mouse_move_pixels` | integer | `25` | 1–500 | The engine raises values below 1 to 1 |
| `mouse_interval_seconds` | integer | `30` | 5–3600 | The engine raises values below 5 to 5 |
| `keystroke_enabled` | boolean | `false` | | |
| `keystroke_key` | string | `"shift"` | 10 values | `shift`, `ctrl`, `alt`, `f13`, `f14`, `f15`, `f16`, `scrolllock`, `numlock`, `capslock` |
| `minimize_on_close` | boolean | `true` | | |
| `start_active` | boolean | `false` | | Initial manual switch |
| `start_with_windows` | boolean | `false` | | Copy of the registry setting; the registry decides |
| `schedule_enabled` | boolean | `false` | | |
| `language` | string | `""` | 8 codes | Empty or unknown means English |
| `tray_hint_shown` | boolean | `false` | not shown | Set after the first tray balloon |

The C++ build adds four keys, always last. v1.3.0 ignores them and drops them when
saving.

| Key | Type | Default | Notes |
|---|---|---|---|
| `theme` | string | `"system"` | Or `"light"` or `"dark"` ([ADR 0021](adr/0021-choose-the-theme.md)) |
| `update_check` | boolean | `false` | The notice of new versions ([ADR 0025](adr/0025-new-version-notice.md)) |
| `update_notified` | string | `""` | Last version told about |
| `update_checked` | integer | `0` | Last answer of GitHub, in seconds since 1970 |

The installer leaves its choices in `setup.json`, in the same folder:
`{"language":"es","update_check":true}`. The app applies them at the next start and
deletes the file ([ADR 0026](adr/0026-installer.md)).

### Loading

Confirmed with throwaway tests against the tag:

| File content | Result |
|---|---|
| Missing file | All defaults |
| Missing key, or `null` | Default for that key |
| Unknown key | Ignored, and dropped by the next save |
| Wrong type (`"x"` or `2.5` for an integer) | Default for that key; the others are still read |
| Syntax error (trailing comma), or a UTF-8 BOM | Whole file ignored, all defaults |
| Root is not an object | All defaults |
| Key in different case (`LANGUAGE`) | Accepted |
| Out-of-range number, unknown key name | Kept as is |

None of these cases shows a message.

The C++ build then replaces values that the window would not accept by their
defaults ([ADR 0009](adr/0009-validate-settings-on-load.md)), and accepts work hours
across midnight ([ADR 0008](adr/0008-overnight-work-hours.md)). It skips a BOM and keeps a
copy of a damaged file as `config.json.damaged` before the next save
([ADR 0012](adr/0012-safe-settings-file.md)). None of this is in v1.3.0.

### Saving

All 15 keys, in the order of the table (then the four of the C++ build), as UTF-8 without BOM, with two-space
indentation, line feeds and no final newline. The file is overwritten in place; the
C++ build replaces it with a complete new one.

### Time strings

| Input | Result |
|---|---|
| `08:30`, `8:30`, ` 08:30`, `08: 30`, `+8:30`, `008:30` | 08:30 |
| `8:5` | 08:05 |
| `08:30abc` | 08:30 |
| `24:00`, `08:60`, `0830`, `08.30`, `08 :30`, `8`, empty | Invalid |

The window limits these fields to 5 characters. Text is saved as typed.

## 2. Localization

- Languages, in display order: `es`, `en`, `pt-BR`, `fr`, `ja`, `zh-CN`, `ko`, `ht`.
- 79 keys, the same in every language, with the same placeholders.
- Lookup order: current language, English, then the key itself
  (`internal/i18n/i18n.go:54`).
- `{name}` placeholders are replaced by plain text substitution.
- Names shown in the language list are fixed and not translated.

Four keys are not used by the code in the tag: `status.state`,
`status.activity`, `settings.err_numeric` and `support.donate_btn`.

The C++ build uses the second and the last of those
([ADR 0017](adr/0017-translate-the-window.md)) and adds eleven keys:
`engine.input_failed` ([ADR 0006](adr/0006-report-input-failures.md)),
`settings.err_save` and `settings.err_autostart`
([ADR 0013](adr/0013-report-save-errors.md)), and `key.shift`, `key.scroll_lock`,
`key.num_lock` and `key.caps_lock` (ADR 0017), and `settings.theme_label`,
`settings.theme_system`, `settings.theme_light` and `settings.theme_dark` (ADR 0021).
It also replaces the text of `support.donate_btn`
([ADR 0020](adr/0020-support-on-ko-fi.md)). The new keys are not
part of v1.3.0 and are not in this table.

| Key | English text | Placeholders |
|---|---|---|
| `tab.status` | Status |  |
| `tab.schedule` | Schedule |  |
| `tab.settings` | Settings |  |
| `tab.support` | ☕ |  |
| `status.btn.active` | ●  ACTIVE |  |
| `status.btn.manual_off` | ○  INACTIVE |  |
| `status.btn.outside_hours` | ⏸  OUTSIDE HOURS |  |
| `status.btn.lunch` | ⏸  LUNCH |  |
| `status.label.active` | Active |  |
| `status.label.manual_off` | Manual OFF |  |
| `status.label.outside_hours` | Outside hours |  |
| `status.label.lunch` | Lunch |  |
| `status.state` | Status: {label} | `label` |
| `status.next_event` | Next event: {event} | `event` |
| `status.activity` | Activity: |  |
| `status.toggle_log` | Manual toggle → {label} | `label` |
| `schedule.master_toggle` | Enable schedule control |  |
| `schedule.work_hours` | Work hours |  |
| `schedule.start` | Start: |  |
| `schedule.end` | End: |  |
| `schedule.lunch_section` | Lunch |  |
| `schedule.lunch_toggle` | Enable lunch break |  |
| `schedule.save_btn` | Save schedule |  |
| `schedule.saved` | Schedule saved |  |
| `schedule.invalid_time` | Invalid format for '{key}': use HH:MM | `key` |
| `schedule.err_order_work` | Work end must be after work start |  |
| `schedule.err_order_lunch` | Lunch end must be after lunch start |  |
| `schedule.err_lunch_in_work` | Lunch break must fall within work hours |  |
| `settings.mouse` | Mouse |  |
| `settings.pixels` | Movement pixels: |  |
| `settings.interval` | Action interval (sec): |  |
| `settings.keyboard` | Keyboard |  |
| `settings.key_toggle` | Simulate key press |  |
| `settings.key_label` | Key: |  |
| `settings.language` | Language |  |
| `settings.lang_label` | Language: |  |
| `settings.lang_applied` | Language applied |  |
| `settings.behavior` | Behavior |  |
| `settings.minimize` | Minimize to tray on close |  |
| `settings.autostart` | Start with Windows (no admin) |  |
| `settings.start_active` | Start active on launch |  |
| `settings.save_btn` | Save settings |  |
| `settings.saved` | Settings saved |  |
| `settings.err_numeric` | Invalid numeric values |  |
| `settings.err_pixels` | Pixels must be ≥ 1 |  |
| `settings.err_interval` | Minimum interval is 5 seconds |  |
| `settings.err_pixels_max` | Pixels must be ≤ 500 |  |
| `settings.err_interval_max` | Maximum interval is 3600 seconds |  |
| `settings.err_invalid_key` | Invalid key — select from the list |  |
| `support.title` | Support OpenAlive ❤️ |  |
| `support.body` | OpenAlive is free and &lt;a href="https://github.com/opn-build/OpenAlive/blob/main/LICENSE">open source&lt;/a>. ⏎ If useful, a voluntary ⏎ contribution is welcome. ⏎ Thank you for your support! |  |
| `support.donate_btn` | Donate via PayPal |  |
| `dialog.unsaved_title` | Unsaved changes |  |
| `dialog.unsaved_msg` | '{tab}' has unsaved changes. ⏎ Save before continuing? | `tab` |
| `tray.show` | Show |  |
| `tray.toggle` | Enable / Disable |  |
| `tray.exit` | Exit |  |
| `tray.active` | OpenAlive — Active |  |
| `tray.lunch` | OpenAlive — Lunch |  |
| `tray.manual_off` | OpenAlive — Inactive (manual) |  |
| `tray.outside_hours` | OpenAlive — Outside hours |  |
| `tray.default` | OpenAlive |  |
| `tray.hint` | Active and running in the background. |  |
| `sched.label_work` | Work |  |
| `sched.label_lunch` | Lunch |  |
| `sched.no_event` | No event (manual OFF) |  |
| `sched.work_starts` | Work starts in {h}h {m}m | `h`, `m` |
| `sched.work_starts_m` | Work starts in {m} min | `m` |
| `sched.lunch_ends` | Lunch ends in {h}h {m}m | `h`, `m` |
| `sched.lunch_ends_m` | Lunch ends in {m} min | `m` |
| `sched.no_schedule` | No active schedule |  |
| `sched.lunch_in` | Lunch in {h}h {m}m | `h`, `m` |
| `sched.lunch_in_m` | Lunch in {m} min | `m` |
| `sched.work_ends` | Work ends in {h}h {m}m | `h`, `m` |
| `sched.work_ends_m` | Work ends in {m} min | `m` |
| `app.already_running` | OpenAlive is already running. |  |
| `engine.sim_unavailable` | Simulated (input backend unavailable) |  |
| `engine.key_action` | + key [{key}] | `key` |
| `engine.mouse_action` | Mouse ±{px}px{extra} | `extra`, `px` |
