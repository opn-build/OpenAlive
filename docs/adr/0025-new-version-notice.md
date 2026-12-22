# ADR 0025: notice of new versions

- **Status:** Accepted
- **Date:** 2026-12-21
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md) and
  [ADR 0015](0015-tray-keyboard.md). It is an approved exception to parity with v1.3.0,
  which makes no network requests, and the only one to that rule.

## Context

Nobody learns about a new version unless they visit GitHub. v1.4.0 had an option that
asks once a day, with two weak points: it asked again at every start, and it could do so
while the app was working.

A version without the notice cannot announce the next one, so it goes in 2.0.0.

## Decision

1. A check box in the Support tab, `update_check` in `config.json`. **It is off by
   default.** The installer offers it on ([ADR 0026](0026-installer.md)). It is saved at
   once, as the theme button.
2. **Never while the status is Active.** Neither the request nor the notice may disturb
   the main function: what is due waits until the status changes. A request that already
   started ends in its own thread, and its notice waits.
3. At most one successful request every 24 hours. `update_checked` keeps the time, so
   opening the app again does not repeat it. A failed request is repeated after 1 hour.
   The first look is a minute after the start.
4. The app only tells. A balloon, once for each version (`update_notified`), and an item
   in the tray menu open the page of the release. Nothing is downloaded or run.
5. One GET to `api.github.com`, with WinHTTP and the proxy of Windows. GitHub sees the IP
   address and `OpenAlive/<version>`; nothing else is sent. Only pages under
   `https://github.com/opn-build/OpenAlive/releases/` are opened.
6. With the option off there is no timer, thread or connection, and `winhttp.dll` is not
   loaded.

## Alternatives considered

| Alternative | Why not |
|---|---|
| On by default for everyone | The app would connect without being asked |
| A button to look by hand | Few people would press it |
| Download and install | It needs signatures and much more care |
| A thread that waits all day, as v1.4.0 | A timer of the hidden window is enough |

## Consequences

- Who never leaves the Active status while the app is open gets no notices.
- Three new keys, after `theme`. v1.3.0 ignores them and drops them when saving.
- Builds with a suffix, as `-dev`, never find a newer version.
- Measured on 2026-12-21, Windows 11, Release test shell in the tray, two runs each:

  | Notice | Private memory | CPU | `winhttp.dll` |
  |---|---|---|---|
  | Off | 2.59 MB | 0 | Not loaded |
  | On, seconds after a real request | 3.66 and 3.69 MB | 0.03 M cycles/s | Loaded |

  Off costs nothing. On, the library stays loaded until the app closes.

## Affected components

`core/update`, `core/config`, `platform/update_check`, `platform/tray`,
`platform/host_window`, `platform/ui/main_window`, `app/app`.
