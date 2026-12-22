# ADR 0022: a compact window

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0007](0007-native-controls-and-gdi.md),
  [ADR 0017](0017-translate-the-window.md),
  [ADR 0018](0018-fixed-window-per-monitor-dpi.md),
  [ADR 0020](0020-support-on-ko-fi.md) and
  [ADR 0021](0021-choose-the-theme.md). It is an approved exception to parity with
  v1.3.0.

## Context

A first redesign of the Status tab, with a tinted card, a moving pulse line and a
blinking cursor, made the window about 500 by 550 and hid the main reading: the status
is a button that switches the app on and off, and its color must be the first thing
seen. The owner approved a compact design for the four tabs.

## Decision

1. **Size.** The client area is 440 by 340 at 96 DPI, the same for every tab. It is a
   minimum: if a translation does not fit in its row, the window gets wider, for every
   tab alike. Point 2 of ADR 0018 still applies to that width; the height is fixed.
2. **Status.** The status is a solid button that switches the app: green with
   `ACTIVE`, red with `INACTIVE`, and a dark amber with `OUTSIDE HOURS` or `LUNCH`,
   as the orange of v1.3.0. Below it, the next event with the time left, the bar of
   the work hours and an activity console of four lines, with the prompt always last.
3. **No animation.** There is no timer for drawing: no pulse, no glow, no blinking.
   The window repaints only when the status, the minute, the log, the theme or the
   scaling change.
4. **Tabs.** Text tabs for Status, Schedule and Settings, and a heart icon for
   Support, whose name for screen readers is the translated word. The mark under the
   active tab has the color of the status.
5. **Forms.** Settings joins Mouse and Keyboard in one group, and Language, Theme and
   Behavior in another, so everything fits without scrolling. The check boxes and the
   buttons stay native and are painted in their custom draw, so they follow the dark
   theme and keep their role and state for screen readers. The window paints the
   frames of the fields, and the text of a disabled field, which Windows would write
   in its own gray. Labels are shown without their final colon.
6. **Support.** A drawn paragraph with an "open source" link that the keyboard
   reaches, and the Ko-fi button of ADR 0020.
7. **Fonts.** Segoe UI and Consolas on Windows 10 and 11.
8. **Colors.** Fixed colors for each status, for the light and the dark theme. High
   contrast keeps the colors of the system (ADR 0007), and the three theme choices of
   ADR 0021 stay.

## Alternatives considered

| Alternative | Why not |
|---|---|
| The first redesign | Too large, and its animation cost CPU while the window was open |
| A fixed 440 by 340 for every language | Longer translations would be cut |
| Only green and red | Outside hours and lunch would look active or switched off, unlike v1.3.0 |
| Only light and dark in the theme list | ADR 0021 keeps following Windows as the default |

## Consequences

- Measured with the test shell switched off, on Windows 11 at 96 DPI, against the
  build before the change (medians of three runs):

  | | Before | After |
  |---|---|---|
  | Tray: private memory (MB) | 2.53 | 2.54 |
  | Tray: CPU (million cycles/s) | 0 | 0 |
  | Window open and still: CPU (million cycles/s) | 0.021 | 0.028 |
  | Test shell (KB) | 288 | 333 |

  The GDI and USER objects stay the same after showing and hiding the window 100
  times, and after changing tab, language, scaling and theme.
- Four strings are added, and `tab.support` and `support.title` get new texts in the
  8 languages, through `core/strings_added.json` (ADR 0020).
- The Go implementation is not modified.

## Affected components

`core/presentation`, `core/strings_added.json`, `platform/ui/theme`,
`platform/ui/canvas`, `platform/ui/main_window`, and `uxtheme`, a library of Windows,
for the dark lists.
