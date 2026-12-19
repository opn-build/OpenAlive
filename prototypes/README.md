# Interface prototypes

Throwaway code for phase 1 of the [migration plan](../docs/MIGRATION.md). It
compares two ways to draw the Status tab; the window, tray and timer thread are
shared.

- **A** (`native/`): native controls painted with GDI.
- **B** (`d2d/`): one window drawn with Direct2D and DirectWrite.

**They never move the mouse or press keys**: an action is only logged. They do not
read or write `config.json`, set autostart or use the v1.3.0 mutex.

## Results

Windows 11 build 26100, i5-8265U, 96 DPI, light theme, activity off. Medians of
three runs for A and B, one run for the others, all in the same session, with the
method in [baseline.md](../docs/baseline.md).

| | Goal | v1.3.0 | A | B | B, software rendering |
|---|---|---|---|---|---|
| Executable (MB) | 1.5 | 6.74 | 0.50 | 0.50 | 0.50 |
| Tray: private memory (MB) | 9.5 | 19.21 | **2.49** | 12.73 | 12.51 |
| Tray: private working set (MB) | 3.6 | 7.34 | **1.79** | 8.57 | 7.00 |
| Visible: private memory (MB) | | 19.16 | 2.46 | 12.66 | 12.45 |
| Visible: private working set (MB) | | 7.31 | 1.78 | 9.32 | 6.96 |
| First launch (ms) | 660 | 616 | 188 | 173 | 178 |
| Second launch (ms) | 165 | 158 | 65 | 60 | 51 |
| Tray CPU (million cycles/s) | 0.405 | 0.362 | 0.052 | 0.114 | 0.050 |

B misses both memory goals, even though it releases its render target in the tray.
The prototypes have one tab of four, one language and no settings file, so the
finished application will use more than this.

## Checks

`tools/behavior.ps1` passes its 14 checks on both: no wake-ups while off, keyboard
switch, actions while the tray menu is open, lock and unlock, schedule boundary,
clock change, resume notice, icon notice, hide and restore.

- Lock and clock changes use test hooks; resume, time and session notices are
  posted messages. A real suspend, lock and clock change still need a manual test.
- High contrast uses `--high-contrast`, not the real Windows setting.
- "Last input + interval" (ADR 0002) is covered only by `timing_test`.
- Simulated input is not covered: telling the app's own movement from the user's,
  Caps Lock and refused input.
- Not tried: screen readers, other DPI values, Windows 10.

## Differences

- Looks are nearly the same at 96 DPI. B smooths text differently and draws color
  emoji.
- A gets keyboard, focus and accessibility support from the native controls. B
  must write all of it; it has no screen reader support.
- The dark title bar uses a documented call. The dark tray menu needs undocumented
  ones; without them the menu is light and everything else is the same.

![Themes](captures/themes.png)
![States and menus](captures/states-and-menus.png)
![Keyboard](captures/keyboard.png)

## Build and run

`tools/build.sh` from WSL. `/std:c++23preview` works with MSVC 19.51.

| Argument | Effect |
|---|---|
| `--active` | Start switched on |
| `--interval N` | Seconds between actions, 5 to 3600 |
| `--work HH:MM-HH:MM` | Work hours |
| `--theme light` / `dark` | Instead of the system theme |
| `--high-contrast` | Force the high contrast drawing |
| `--no-undocumented` | Skip the undocumented menu calls |
| `--software` | B only: no graphics card |
| `--close-exits` | Closing the window quits |
| `--ignore-idle`, `--trace FILE`, `--test-hooks` | For the scripts in `tools/` |
