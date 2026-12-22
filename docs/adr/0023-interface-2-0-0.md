# ADR 0023: the interface of version 2.0.0

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0007](0007-native-controls-and-gdi.md),
  [ADR 0015](0015-tray-keyboard.md),
  [ADR 0017](0017-translate-the-window.md),
  [ADR 0018](0018-fixed-window-per-monitor-dpi.md) and
  [ADR 0021](0021-choose-the-theme.md). It changes points 1, 2 and 3 of
  [ADR 0022](0022-compact-window.md). It is an approved exception to parity with
  v1.3.0.

## Context

The owner approved the design notes of version 2.0.0, which build on the compact
window of ADR 0022: the version in the title bar, an orange status for the hours
outside work, a console that moves, shorter labels and a new tray menu.

## Decision

1. **Version.** `core/version.h` holds the number, 2.0.0, for the code and for the
   resources. Debug builds add `-dev`.
2. **Title bar.** The window draws its own title bar, 32 pixels high: the icon,
   `OpenAlive` and a label with the version. The frame, the shadow and the buttons
   for minimizing and closing stay the ones of the system (DWM). With high contrast
   the system title bar stays, and its title says the version.
3. **Width.** The client area is 440 pixels wide in every language: it no longer
   grows. Settings labels are shorter, as `Movement (px)` and `Interval (s)`. A text
   that still does not fit ends with an ellipsis, and a tooltip shows it whole.
4. **Orange.** Outside the work hours, the status button is a soft orange gradient
   with dark brown text and a sun on the horizon: setting after the work hours,
   rising before them. Lunch uses the same orange with its own text and a flat line.
5. **Console.** The cursor of the console blinks, on and off, at the rate of the text
   caret of Windows (`GetCaretBlinkTime`), and a new entry is typed a letter at a
   time. If the caret does not blink, the cursor stays on. A single timer does it, only while the Status tab is visible, and
   none at all when Windows is set to show fewer animations. With the window hidden,
   entries appear whole.
6. **Texts.** Spanish, English and Portuguese (Brazil) take the texts of the design.
   The other five languages of ADR 0017 stay, with the shorter labels of point 3.
7. **Tray.** The menu is drawn: a header with the status, Show in bold, Activate or
   Deactivate as the result of the click, and Exit, each with an icon. Its dark mode
   uses `SetPreferredAppMode` and `FlushMenuThemes`, ordinals 135 and 136 of
   `uxtheme.dll`. They are not documented, so they are looked up at run time; without
   them the menu stays light. The tray icon is a dark square with a glyph for each
   status, drawn at the size Windows asks for. Its tooltip says the version and the
   status. The keyboard keeps working as in ADR 0015.
8. **File description.** The `FileDescription` of the version resource, which Task
   Manager shows, is just `OpenAlive`: the slogan of v1.3.0, "OpenAlive — keeps your
   session active", is removed there at the user's request. The manifest keeps it.
   It also showed wrong: in a narrow resource string `\x2014` is read as `\x20`
   and `14`.

## Alternatives considered

| Option | Why not |
|---|---|
| Native title bar with `OpenAlive 2.0.0` | The design shows the version as a label |
| Only Spanish, English and Portuguese | People who use the other five languages would lose them |
| Keep growing the window | The design fixes the width; shorter labels make it fit |
| White text on orange | 2.8:1, below the 4.5:1 that text needs |

## Consequences

- The console timer costs CPU while the window is visible on the Status tab; in the
  tray the cost stays zero. Measured on 2026-12-21, Windows 11, Release test shell,
  three runs of 10 s each:

  | Cursor | Visible, Status tab | In the tray |
  |---|---|---|
  | Soft pulse at 15 fps (first version) | 7.7–8.1 M cycles/s | 0 cycles, 2.57–2.61 MB |
  | Soft pulse at 10 fps | 5.2–5.6 M cycles/s | 0 cycles, 2.59 MB |
  | Pulse timer at 15 fps, nothing drawn | 2.0–2.3 M cycles/s | — |
  | Blink every 530 ms (adopted) | 0.9–2.2 M cycles/s | 0 cycles, 2.58–2.62 MB |

  The soft pulse first chosen passed the 5 M target even at 10 fps, as drawing the
  cursor on the screen is most of the cost. The blink draws it twice a second and
  stays under the target. The tray stays at the 2.54 MB reference within 0.08 MB,
  from the drawn icons.
- With "show animations" off in Windows there is no timer and no cost.
- Windows 10 was not available: the title bar and the tray menu are not verified there.
- New strings for the tray, and new texts for some keys in three languages, through
  `core/strings_added.json` (ADR 0020).
- The Go implementation is not modified.

## Affected components

`core/version.h`, `core/presentation`, `core/strings_added.json`, `app/app.rc`,
`platform/tray`, `platform/ui/theme`, `platform/ui/canvas`, `platform/ui/main_window`.
