# ADR 0027: a card for the notice of new versions

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0022](0022-compact-window.md), [ADR 0023](0023-interface-2-0-0.md) and
  [ADR 0025](0025-new-version-notice.md). It changes how the option of point 1 of
  ADR 0025 looks, not what it does.

## Context

The check box of ADR 0025 was small, alone at the bottom of the Support tab and easy to
miss. Its text carried an explanation between parentheses. The owner approved a design
that gives it a card.

## Decision

1. The option is a card at the bottom of the Support tab: a bell, the text in semibold
   and a switch. The whole card is the control. The rest of the tab is centered above it.
2. It stays a native `BS_AUTOCHECKBOX`, painted in its custom draw. `BM_GETCHECK`, the
   space bar and the role for screen readers come from Windows.
3. The control is 4 pixels larger than the card on each side, for the focus ring, as the
   other check boxes.
4. The text has no parentheses. That the app asks GitHub once a day goes in a tooltip,
   which is always there. The keys are `support.updates` and `support.updates.tooltip`,
   in the 8 languages; `settings.update_check` is gone.
5. The installer keeps the text with the explanation, as it has no tooltip for it.
6. The switch changes without an animation.
7. With high contrast the card and the switch are square, in the colors of the system.
   On and off differ in the fill and in the place of the knob.

## Alternatives considered

| Alternative | Why not |
|---|---|
| `BS_OWNERDRAW`, alone or with `BS_AUTOCHECKBOX` | Both are values of `BS_TYPEMASK`, not flags: the button would keep no state, and screen readers would not find a check box |
| The focus ring painted by the window | The window would have to follow the focus of the control |

## Consequences

- The 4 pixels around the card also answer to a click.
- The tooltip is only for the pointer: from the keyboard, the explanation is in the
  documentation and in the installer.

## Affected components

`core/strings_added.json`, `platform/ui/canvas`, `platform/ui/theme`,
`platform/ui/main_window`, `installer/setup.iss`.
