# OpenAlive

<p align="center">
  <a href="https://opn-build.github.io/">
    <picture>
      <source media="(prefers-color-scheme: light)" srcset="https://opn-build.github.io/og-image-light.png" />
      <img src="https://opn-build.github.io/og-image.png" alt="OpenAlive — Keep your PC alive" width="600" />
    </picture>
  </a>
</p>

> Keep your PC active. Automatically.

**[Website](https://opn-build.github.io/) · [Download](https://github.com/opn-build/OpenAlive/releases) · [License](LICENSE)**

OpenAlive prevents your workstation from going idle by simulating subtle mouse movements and optional keystrokes at configurable intervals — so your status stays green and your screen stays on while you work.

Installer or portable, no runtimes either way. A single ~6.8 MB `.exe` (~2.2 MB zipped), ~5–15 MB of RAM at idle.

---

## Why OpenAlive?

Working remotely or in a monitored environment, your PC going to sleep or showing "Away" on Teams/Slack breaks your workflow. OpenAlive keeps Windows 10 and Windows 11 awake without requiring admin rights, installing drivers, or using physical mouse jigglers. It runs silently in the system tray, respects your work schedule, and collects zero telemetry.

---

## Features

- **Mouse activity simulation** — moves the cursor by a configurable number of pixels and puts it back at the exact same position
- **Only when you're idle** — never moves the mouse while you're using the PC, and pauses while the session is locked
- **Keystroke simulation** — optionally taps F15 (the default, no visible effect), Scroll Lock (tapped twice, so its state never changes) or Shift alongside the mouse movement
- **Work schedule** — activates only during your configured work hours; pauses automatically outside them
- **Lunch break** — define a lunch window inside your work hours and OpenAlive pauses itself during it
- **Manual toggle** — enable or disable at any time regardless of the schedule
- **System tray** — runs silently in the background with a colored icon that reflects the current state (Active, Inactive, Outside hours, Lunch)
- **Start with Windows** — optional autostart at login, no admin rights required
- **Minimize to tray** — closing the window keeps OpenAlive running in the background
- **Start active on open** — skip the manual toggle on launch
- **8 languages** — English, Español, Português (BR), Français, 日本語, 中文 (简体), 한국어, Kreyòl ayisyen
- **Single instance guard** — launching a second copy focuses the existing window instead
- **New-version notice (opt-in)** — off by default; when enabled, checks GitHub once a day and shows a tray notification with a link to the release page (nothing is downloaded automatically)

---

## Screenshots

<p align="center">
  <img src="https://opn-build.github.io/images/01-status.png" width="320" alt="OpenAlive Status tab — activity toggle and live log" />
  <img src="https://opn-build.github.io/images/02-schedule.png" width="320" alt="OpenAlive Schedule tab — work hours and lunch break configuration" />
  <img src="https://opn-build.github.io/images/03-settings.png" width="320" alt="OpenAlive Settings tab — movement interval, keystroke and language options" />
</p>

---

## Download

| Package | Download | |
|---------|----------|-|
| **Installer** | [⬇ OpenAlive_Setup_v1.4.0.exe](https://github.com/opn-build/OpenAlive/releases/download/v1.4.0/OpenAlive_Setup_v1.4.0.exe) (3.7 MB) | [SHA-256](https://github.com/opn-build/OpenAlive/releases/download/v1.4.0/OpenAlive_Setup_v1.4.0.exe.sha256) |
| **Portable** | [⬇ OpenAlive_Portable_v1.4.0.zip](https://github.com/opn-build/OpenAlive/releases/download/v1.4.0/OpenAlive_Portable_v1.4.0.zip) (2.2 MB) | [SHA-256](https://github.com/opn-build/OpenAlive/releases/download/v1.4.0/OpenAlive_Portable_v1.4.0.zip.sha256) |

Or browse all versions on the [Releases](https://github.com/opn-build/OpenAlive/releases) page.

**Installer** — no admin rights; installs to `%LOCALAPPDATA%\OpenAlive` with a Start menu entry and an uninstaller. The language you pick in the setup wizard becomes the app's language (reinstalling only changes the language and keeps your other settings). Uninstalling also removes the autostart entry.

**Portable** — unzip anywhere you can write to (your user folder, a USB drive), run `OpenAlive.exe`, and it will appear in your system tray. It creates its `config.json` right next to itself. To remove it, turn off **Start with Windows** in Settings (if you enabled it), exit from the tray menu, and delete the folder.

---

## How it works

OpenAlive has four tabs:

| Tab | Purpose |
|-----|---------|
| **Status** | Current state, manual on/off toggle, live activity log |
| **Schedule** | Work hours (start/end) and optional lunch break window |
| **Settings** | Movement pixels, interval, keystroke, language, startup behavior |
| ☕ | Support the project |

The tray icon changes color to show the current state at a glance. Right-clicking it gives you a quick toggle and exit option.

---

## Build

<details>
<summary>Build from source (Linux / WSL)</summary>

The exe cross-compiles from Linux/WSL — no C toolchain required.

```bash
GOOS=windows GOARCH=amd64 go build -ldflags "-H windowsgui -s -w" \
  -gcflags=all=-l -trimpath -o build/OpenAlive.exe ./cmd/openalive
```

`bash build_release.sh` builds the exe, the portable zip and the installer (needs Inno Setup 6.5+ on Windows) into `Releases/<version>/`.

### Tests

```bash
go test ./...
go vet ./...
```

</details>

---

## Changelog

### v1.4.0
- Updates: optional new-version notice (off by default) — a tray notification and a "Download" menu entry that open the release page
- Distribution: installer and portable zip, each with a SHA-256 checksum; the installer asks for a language (8 available) and the app starts in it
- Size: exe down from 7.3 to 6.8 MB and portable zip from 2.6 to 2.2 MB (inlining disabled at build time, max zip compression)
- Input: the cursor is put back at its exact position (relative moves drifted with "Enhance pointer precision")
- Input: no actions while you're using the PC, and a pause (logged once) while the session is locked
- Input: failed input injection is logged as an error instead of a success
- Keys: the options are now F15 (default), Scroll Lock and Shift, shown by their official names; Scroll Lock is tapped twice so its state and LED never change; any other saved key migrates to F15
- Fix: the "Simulate key press" checkbox now enables the key list (clicks inside tabs never reached their widgets after the toolkit migration)
- UI: GUI toolkit migrated from the unmaintained `lxn/walk` to `tailscale/walk`
- UI: launching a second copy now brings the running window to the front
- UI: unsaved-changes prompt offers Save / Discard / Cancel
- UI: tray icon usable from the keyboard; flicker-free status and log; sharp on mixed-DPI multi-monitor setups
- Autostart entry follows the exe if you move the portable folder

### v1.3.0
- Fix: program icon embedded again in the compiled binary (`build_release.sh` was missing the `goversioninfo -icon` flag)
- Fix: `app.manifest` version was stale since v1.1.0
- UX: "next event" countdown now humanized (e.g. "8h 21m" / "30 min" instead of raw minutes)
- UX: default `Action Interval` raised to 30s; first action now waits 5s instead of firing instantly on launch
- UX: `Simulate key press` now defaults to disabled
- Cleanup: GDI fonts/icons now released alongside brushes on exit; `main.go` uses typed `x/sys/windows` calls instead of manual syscalls

### v1.2.1
- Performance: GDI brushes cached as Window fields — eliminates per-paint kernel alloc/dispose
- Performance: lock-free i18n via `atomic.Value` (no mutex on the 26-call hot path)
- Performance: `strconv.Itoa` replaces `fmt.Sprintf` for int→string in the activity loop
- Code: `i18n.T()` now takes variadic string pairs instead of `map[string]string`

### v1.2.0
- Window no longer has a maximize button
- Common Controls v6 manifest correctly embedded in binary (fixes startup crash on clean installs)

### v1.1.0
- Initial public release

---

## Privacy

OpenAlive runs entirely on your machine. It makes no network requests, sends no telemetry, and stores no personal data. The only exception is the **new-version notice**, which is off by default: if you turn it on, OpenAlive asks GitHub's public API for the latest release once a day — nothing else is sent, and nothing is downloaded. All configuration is saved locally in `config.json`, next to the executable — so a portable copy stays fully self-contained.

---

## License

[GNU General Public License v3.0](LICENSE)

---

## Donate ❤️

<p align="center">
  <a href="https://www.paypal.com/paypalme/fcapuz">
    <img src="assets/paypal_donate.png" alt="Donate via PayPal" />
  </a>
</p>
