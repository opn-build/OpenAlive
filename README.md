# OpenAlive

<p align="center">
  <a href="https://opn-build.github.io/">
    <picture>
      <source media="(prefers-color-scheme: light)" srcset="https://opn-build.github.io/og-image-light.png" />
      <img src="https://opn-build.github.io/og-image.png" alt="OpenAlive — Keep your PC alive" width="600" />
    </picture>
  </a>
</p>

> Keeps your PC active while you work.

**[Website](https://opn-build.github.io/) · [Download](https://github.com/opn-build/OpenAlive/releases) · [License](LICENSE)**

OpenAlive stops your PC from going idle. It makes small mouse movements at the interval you set, and can also press a key you choose. Your status stays green and your screen stays on while you work.

It's a single native program, with nothing else to install.

| Portable (.zip) | Installer | Program on disk | Memory in the tray |
|:---:|:---:|:---:|:---:|
| **205 KB** | **2.2 MB** | **387 KB** | **~3 MB** |

---

## Why OpenAlive?

If you work remotely, it's annoying when your PC goes to sleep or Teams/Slack shows you as "Away". OpenAlive keeps Windows 10 and Windows 11 awake. It doesn't need admin rights, drivers or a physical mouse jiggler. It sits in the system tray, follows your work schedule and has no telemetry.

Follow the rules of your workplace about locking your PC.

---

## Features

- **Keeps your PC awake** — moves the mouse the distance you set and puts it back; can also press a key
- **Stays out of your way** — waits while you're using the PC or the session is locked
- **Follows your schedule** — work hours, night shifts and lunch break
- **Lives in the tray** — the icon color shows the state, and you can turn it on or off at any time
- **Starts with Windows** — optional, no admin rights
- **Light and dark themes**
- **8 languages** — English, Español, Português (BR), Français, 日本語, 中文 (简体), 한국어, Kreyòl ayisyen


---

## Screenshots

<p align="center">
  <img src="cpp/captures/window.png" alt="The Status, Schedule and Settings tabs of OpenAlive, in the light and dark themes" />
</p>

---

## Download

**[⬇ Installer — OpenAlive_Setup_v2.1.0.exe](https://github.com/opn-build/OpenAlive/releases/download/v2.1.0/OpenAlive_Setup_v2.1.0.exe)** (2.2 MB)

**[⬇ Portable — OpenAlive_Portable_v2.1.0.zip](https://github.com/opn-build/OpenAlive/releases/download/v2.1.0/OpenAlive_Portable_v2.1.0.zip)** (205 KB)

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

More in [cpp/README.md](cpp/README.md).

---

## Changelog

### v2.1.0
- The pointer moves the exact distance you set, whatever its speed and acceleration in Windows. With a fast pointer it moves less than before
- If Windows rejects the change to start with Windows, the box goes back to how it was

### v2.0.0

**Rewritten from Go to native C++23.** Compared with v1.3.0:

| | v1.3.0 | v2.0.0 | Reduction |
|---|---:|---:|---:|
| Portable (.zip) | 2.4 MB | 200 KB | 92% |
| Installer | 3.7 MB | 2.2 MB | 42% |
| Program on disk | 6.7 MB | 378 KB | 95% |
| Memory in the tray | 19 MB | ~3 MB | 86% |
| CPU in the tray, idle (million cycles/s) | 0.17 | 0.02 | 88% |
| Threads in the tray | 12 | 7 | 42% |
| Handles in the tray | 274 | 211 | 23% |
| Time to open | ~170 ms | ~160 ms | Similar |

- New compact window with a light and a dark theme, sharp on every monitor
- It waits while you're using the PC, and while the session is locked
- The cursor goes back to the exact spot, and Scroll Lock, Num Lock and Caps Lock stay as you had them
- Work hours can cross midnight. The default is now 09:00 to 18:00, with lunch from 13:00 to 14:00
- It can tell you when there's a new version. It asks GitHub once a day at most, and never while it's Active
- If your settings can't be saved, or Windows rejects the simulated input, the app tells you
- The installer comes in 8 languages and asks you to close OpenAlive if it's running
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

No telemetry, no accounts, no personal data. Your settings stay in `config.json`, next to the program.

The only time it goes online is the optional notice of new versions: it asks GitHub once a day at most, and never downloads or installs anything.


---

## License

[GNU General Public License v3.0](LICENSE)

---

## Donate ❤️

<a href='https://ko-fi.com/J5D821HO3O' target='_blank'><img height='36' style='border:0px;height:36px;' src='https://storage.ko-fi.com/cdn/kofi6.png?v=6' border='0' alt='Buy Me a Coffee at ko-fi.com' /></a>
