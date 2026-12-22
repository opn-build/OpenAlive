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

No installation of runtimes required. Single `.exe` — 2.2 MB installer, 0.4 MB portable program, about 3 MB of memory in the tray.

---

## Why OpenAlive?

Working remotely or in a monitored environment, your PC going to sleep or showing "Away" on Teams/Slack breaks your workflow. OpenAlive keeps Windows 10 and Windows 11 awake without requiring admin rights, installing drivers, or using physical mouse jigglers. It runs silently in the system tray, respects your work schedule, and collects zero telemetry.

---

## Features

- **Mouse activity simulation** — moves the cursor by a configurable number of pixels and returns it to the exact position
- **Out of your way** — acts only while you are not using the PC, and pauses while the session is locked
- **Keystroke simulation** — optionally sends a configurable key (e.g. Shift) alongside the mouse movement
- **Work schedule** — activates only during your configured work hours, overnight shifts included; pauses automatically outside them
- **Lunch break** — define a lunch window inside your work hours and OpenAlive pauses itself during it
- **Manual toggle** — enable or disable at any time regardless of the schedule
- **System tray** — runs silently in the background with an icon that reflects the current state (Active, Inactive, Off hours, Lunch)
- **Light and dark themes** — the one of Windows or the one you choose, sharp on every monitor
- **Start with Windows** — optional autostart at login, no admin rights required
- **Notice of new versions** — optional; it only tells you, and never while the status is Active
- **8 languages** — English, Español, Português (BR), Français, 日本語, 中文 (简体), 한국어, Kreyòl ayisyen
- **Single instance guard** — launching a second copy shows the existing window instead

---

## Screenshots

<p align="center">
  <img src="cpp/captures/window.png" alt="The Status, Schedule, Settings and Support tabs of OpenAlive, in the light and dark themes" />
</p>

---

## Download

**[⬇ Installer — OpenAlive_Setup_v2.0.0.exe](https://github.com/opn-build/OpenAlive/releases/download/v2.0.0/OpenAlive_Setup_v2.0.0.exe)** (2.2 MB)

**[⬇ Portable — OpenAlive_Portable_v2.0.0.zip](https://github.com/opn-build/OpenAlive/releases/download/v2.0.0/OpenAlive_Portable_v2.0.0.zip)** (0.2 MB)

Or browse all versions on the [Releases](https://github.com/opn-build/OpenAlive/releases) page, with the SHA-256 of each file. For Windows 10 and 11, 64-bit.

Run the installer, launch OpenAlive, and it will appear in your system tray. The installer updates an earlier version and keeps its settings. The portable build works the same way: unzip anywhere (including a USB drive), run `OpenAlive.exe`, and it will create its `config.json` right next to itself.

The files are not signed, so Windows SmartScreen may show a warning the first time.

---

## How it works

OpenAlive has four tabs:

| Tab | Purpose |
|-----|---------|
| **Status** | Current state, manual on/off toggle, live activity log |
| **Schedule** | Work hours (start/end) and optional lunch break window |
| **Settings** | Movement pixels, interval, keystroke, language, startup behavior |
| **♥** | Support the project, and the notice of new versions |

The tray icon changes color to show the current state at a glance. Right-clicking it gives you a quick toggle and exit option.

---

## Build

OpenAlive 2 is written in C++23 with the Windows API, without other libraries. It needs Visual Studio 2026 with the C++ workload.

```bash
cpp/tools/build.sh     # from WSL: builds and runs the tests
cpp/tools/package.sh   # also the installer (Inno Setup 6) and the portable zip
```

More in [cpp/README.md](cpp/README.md). The Go code of the 1.x versions stays in this repository as a reference.

---

## Changelog

### v2.0.0
- Rewritten in C++: a program of 0.4 MB instead of 6.5 MB, with less memory
- New compact interface with light and dark themes, sharp on every monitor
- Acts only while you are not using the PC, and pauses while the session is locked
- The cursor returns to its exact position; Scroll Lock, Num Lock and Caps Lock keep their state
- Work hours can cross midnight; the default is now 09:00 to 18:00, with lunch from 13:00 to 14:00
- Optional notice of new versions, at most once a day and never while the status is Active
- Settings are saved safely, and errors when saving or simulating input are shown
- Installer in 8 languages, which asks to close a running copy; SHA-256 for each file
- The tray icon works from the keyboard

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

OpenAlive runs entirely on your machine. It sends no telemetry and stores no personal data. The only network request is the optional notice of new versions: when it is on, it asks GitHub for the latest release at most once a day, never while the status is Active, and GitHub sees your IP address and the version of the app. The portable version comes with it off; the installer lets you choose. It never downloads or installs anything. All configuration is saved locally in `config.json`, next to the executable — so a portable copy stays fully self-contained.

---

## License

[GNU General Public License v3.0](LICENSE)

---

## Donate ❤️

[Support OpenAlive on Ko-fi](https://ko-fi.com/openalive)
