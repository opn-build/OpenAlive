# ADR 0007: native controls painted with GDI

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md), whose decision 6 left the graphics
  choice to measured prototypes. It closes phase 1 of the
  [migration plan](../MIGRATION.md).

## Context

Two throwaway prototypes of the Status tab were built with the same window, tray
icon and timer thread: **A**, native controls painted with GDI, and **B**, one
window drawn with Direct2D and DirectWrite. They were measured next to v1.3.0 in
the same session, on Windows 11 at 96 DPI with the activity off. A and B are
medians of three runs; v1.3.0 is one run.

| | Goal | v1.3.0 | A | B |
|---|---|---|---|---|
| Executable (MB) | 1.5 | 6.74 | 0.50 | 0.50 |
| Tray: private memory (MB) | 9.5 | 19.21 | 2.49 | 12.73 |
| Tray: private working set (MB) | 3.6 | 7.34 | 1.79 | 8.57 |
| First launch (ms) | 660 | 616 | 188 | 173 |
| Second launch (ms) | 165 | 158 | 65 | 60 |
| Tray CPU (million cycles/s) | 0.405 | 0.362 | 0.052 | 0.114 |

B misses both memory goals, also with software rendering. Both look nearly the
same; B smooths text differently and draws color emoji.

## Decision

**The C++ interface uses native Win32 controls, painted with GDI where they need a
custom look.** Direct2D and DirectWrite are not used.

1. Light, dark and high contrast themes are supported.
2. Keyboard use and accessibility come from the native controls. Custom painting
   must not remove them.
3. Undocumented calls are allowed only for the dark tray menu, and only if the
   application works without them. Without them that menu is light.
4. Prototype code is not the base of the product. It may be consulted, but
   product code is written again, with tests.

## Alternatives considered

| Alternative | Why not |
|---|---|
| B, Direct2D and DirectWrite | About five times the private memory of A in the tray, over the goal, without a significant visual gain. Keyboard, focus and screen reader support would have to be written |
| Both, chosen at run time | Two interfaces to maintain, for nearly the same look |

## Consequences

- The finished application will use more than prototype A, which has one working
  tab, one language and no settings file. Size and memory are measured at the end
  of every phase.
- Emoji are drawn in one color.
- Still to be checked: real suspend, lock, clock change and high contrast; real
  simulated input; screen readers; other DPI values; Windows 10.
- The Go implementation is not modified.

## Affected components

`platform/ui` and `platform/tray` in the
[architecture proposal](../ARCHITECTURE_PROPOSAL.md).
