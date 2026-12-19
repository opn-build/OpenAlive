# ADR 0015: the tray icon works with the keyboard

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-22.

## Context

In v1.3.0 the keyboard can select the icon (Win+B) and, from reading the code, open
its menu with the menu key or Shift+F10, but the menu opens at the mouse pointer.
Enter and the space bar do nothing.

## Decision

1. Enter or the space bar on the icon shows the window, as a left click does.
2. A menu opened with the keyboard appears at the icon. If the pointer is on the
   icon, or Windows does not say where the icon is, it opens at the pointer.
3. The mouse works as in v1.3.0.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Version 4 of the icon notifications | It gives the position of the menu, but changes the mouse events and the tooltip |

## Consequences

- The icon keeps using version 3 of the notifications, as in v1.3.0.
- The Go implementation is not modified.

## Affected components

`platform/tray`.
