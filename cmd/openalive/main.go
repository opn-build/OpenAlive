//go:build windows

// Command openalive is the Windows entry point: single-instance guard, then it
// wires config, scheduler, engine, tray and window together and runs walk's
// message loop. Go port of main.py + app.py.
package main

import (
	"context"
	"os"
	"runtime/debug"
	"time"

	"github.com/tailscale/walk"
	"github.com/tailscale/win"
	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"

	"openalive/internal/config"
	"openalive/internal/engine"
	"openalive/internal/i18n"
	"openalive/internal/schedule"
	"openalive/internal/tray"
	"openalive/internal/ui"
	"openalive/internal/update"
)

// Version is the app version shown in the title bar and installer.
const Version = "1.4.0"

const runKeyPath = `Software\Microsoft\Windows\CurrentVersion\Run`

// The opt-in new-version check runs a minute after launch (startup stays
// quiet) and then once a day while the app is open.
const (
	updateFirstDelay = time.Minute
	updateInterval   = 24 * time.Hour
)

func main() {
	// The app allocates almost nothing in steady state (one action every ≥5 s
	// while idling in the tray); a low GC target keeps the heap tight for a
	// negligible CPU cost.
	debug.SetGCPercent(20)

	if alreadyRunning() {
		signalRunningInstance()
		return
	}

	cfg := config.Load(config.Path())
	i18n.SetLang(cfg.Snapshot().Language)
	ui.SetVersion(Version)

	app := &App{cfg: cfg, sched: schedule.New(cfg), updateNow: make(chan struct{}, 1)}
	app.run()
}

// App owns the long-lived components and the callbacks that connect them.
type App struct {
	cfg    *config.Store
	sched  *schedule.Scheduler
	engine *engine.Engine
	tray   *tray.Tray
	win    *ui.Window

	updateNow chan struct{} // asks the update loop to check right away
}

func (a *App) run() {
	// walk must be initialised on the UI thread before any window is created.
	if _, err := walk.InitApp(); err != nil {
		messageBox("OpenAlive", err.Error())
		return
	}

	mainWin, err := ui.New(ui.Deps{
		Cfg:          a.cfg,
		Sched:        a.sched,
		OnToggle:     a.toggleActive,
		OnQuit:       a.quit,
		OnTrayHint:   a.notifyTrayHint,
		TrayActive:   func() bool { return a.tray.IsActive() },
		SetAutostart: a.setAutostart,
		OnLangChange: a.onLangChange,
		OnUpdateCheck: func() {
			select {
			case a.updateNow <- struct{}{}:
			default:
			}
		},
	})
	if err != nil {
		messageBox("OpenAlive", err.Error())
		return
	}
	a.win = mainWin
	walk.App().AddGlobalPreTranslateHandler(showRequestHandler{show: a.showWindow})

	a.tray, err = tray.New(a.showWindow, a.toggleFromTray, a.quit)
	if err != nil {
		messageBox("OpenAlive", err.Error())
		return
	}

	// Portable builds have no uninstaller and may be moved: keep the HKCU Run
	// entry pointing at the current exe while autostart is enabled.
	if a.cfg.Snapshot().StartWithWindows {
		_ = a.setAutostart(true)
	}

	a.startUpdateLoop()

	a.engine = engine.New(a.cfg, a.sched, a.onEngineAction, a.onEngineStatusChange)
	a.engine.Start()
	a.pushStatus()

	// Startup is the allocation peak (walk widget creation, embedded-asset
	// decoding); return that transient memory to the OS before settling in.
	go debug.FreeOSMemory()

	mainWin.Show() // first launch shows the window (mirrors the Python app)
	mainWin.Run()  // blocks on walk's message loop until Exit
}

// ── Callbacks ────────────────────────────────────────────────────────────────

func (a *App) showWindow()     { a.win.Show() }
func (a *App) toggleFromTray() { a.toggleActive() }

func (a *App) toggleActive() bool {
	active := a.sched.ToggleManual()
	a.pushStatus()
	return active
}

func (a *App) onEngineAction(_, msg string) {
	a.win.SafeUpdate(func() { a.win.AddLog(msg) })
}

func (a *App) onEngineStatusChange(_ string) { a.pushStatus() }

// pushStatus updates both the tray and the window for the current status. It may
// be called from the engine goroutine, so all GUI/tray work is marshalled onto
// the GUI thread (walk's NotifyIcon and widgets are not thread-safe).
func (a *App) pushStatus() {
	status := a.sched.Status()
	visual := "inactive"
	switch status {
	case schedule.StatusActive:
		visual = "active"
	case schedule.StatusLunch, schedule.StatusOutsideHours:
		visual = "paused"
	}
	tooltip := i18n.T("tray." + status)
	next := a.sched.NextEvent(status)

	update := func() {
		if a.tray != nil {
			a.tray.Update(visual, tooltip)
		}
		if a.win != nil {
			a.win.UpdateStatus(status, next)
		}
	}
	if a.win != nil {
		a.win.SafeUpdate(update)
	} else {
		update()
	}
}

// notifyTrayHint runs whenever the window hides to the tray. That is the start
// of the long idle stretch (and when users check the Task Manager), so shrink
// the working set here; off the GUI thread to avoid a paint hitch.
func (a *App) notifyTrayHint() {
	go debug.FreeOSMemory()

	if a.cfg.Snapshot().TrayHintShown {
		return
	}
	if a.sched.Status() != schedule.StatusActive {
		return
	}
	if a.tray != nil {
		a.tray.Notify("OpenAlive", i18n.T("tray.hint"))
	}
	a.cfg.Apply(func(c *config.Config) { c.TrayHintShown = true })
	_ = a.cfg.Save()
}

func (a *App) onLangChange() {
	if a.tray != nil {
		a.tray.Retranslate()
	}
	a.pushStatus()
}

func (a *App) quit() {
	if a.engine != nil {
		a.engine.Stop()
	}
	if a.tray != nil {
		a.tray.Dispose()
	}
	if a.win != nil {
		a.win.Exit()
	}
}

// ── New-version notice (opt-in) ──────────────────────────────────────────────

// startUpdateLoop checks GitHub for a newer release when the user has turned
// the notice on. Nothing is sent while the setting is off, and nothing is
// ever downloaded: a newer release only shows a balloon (once per version)
// and a tray action that opens its page.
func (a *App) startUpdateLoop() {
	walk.App().Go(func(ctx context.Context) {
		timer := time.NewTimer(updateFirstDelay)
		defer timer.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case <-timer.C:
				timer.Reset(updateInterval)
			case <-a.updateNow:
			}
			if !a.cfg.Snapshot().UpdateCheck {
				continue
			}

			// The request can take a few seconds; never hold up app exit on it.
			type result struct {
				tag, url string
				ok       bool
			}
			done := make(chan result, 1)
			go func() {
				tag, url, ok := update.Check(Version, func() ([]byte, error) {
					return update.Fetch("OpenAlive/" + Version)
				})
				done <- result{tag, url, ok}
			}()
			select {
			case <-ctx.Done():
				return
			case r := <-done:
				if r.ok {
					a.win.SafeUpdate(func() { a.showUpdate(r.tag, r.url) })
				}
			}
		}
	})
}

// showUpdate runs on the GUI thread.
func (a *App) showUpdate(tag, url string) {
	if a.tray == nil {
		return
	}
	a.tray.SetUpdate(tag, func() { ui.OpenURL(url) })
	if a.cfg.Snapshot().UpdateNotified == tag {
		return
	}
	a.tray.NotifyUpdate(tag)
	a.cfg.Apply(func(c *config.Config) { c.UpdateNotified = tag })
	_ = a.cfg.Save()
}

// ── Autostart (HKCU Run) ─────────────────────────────────────────────────────

func (a *App) setAutostart(enabled bool) error {
	key, err := registry.OpenKey(registry.CURRENT_USER, runKeyPath, registry.SET_VALUE)
	if err != nil {
		return err
	}
	defer key.Close()

	if enabled {
		exe, err := os.Executable()
		if err != nil {
			return err
		}
		return key.SetStringValue("OpenAlive", `"`+exe+`"`)
	}
	err = key.DeleteValue("OpenAlive")
	if err == registry.ErrNotExist {
		return nil
	}
	return err
}

// ── Single instance ──────────────────────────────────────────────────────────

// showWindowMsg is broadcast by a second launch to ask the running instance to
// bring its window to the front.
var showWindowMsg = func() uint32 {
	name, _ := windows.UTF16PtrFromString("OpenAlive.ShowWindow.v1")
	return win.RegisterWindowMessage(name)
}()

var procAllowSetForegroundWindow = windows.NewLazySystemDLL("user32.dll").NewProc("AllowSetForegroundWindow")

// signalRunningInstance asks the running instance to show itself. The new
// process was started by the user, so it holds foreground rights and passes
// them on (ASFW_ANY) so the running instance may activate its window.
func signalRunningInstance() {
	const asfwAny = ^uintptr(0)
	_, _, _ = procAllowSetForegroundWindow.Call(asfwAny)
	win.PostMessage(win.HWND_BROADCAST, showWindowMsg, 0, 0)
}

// showRequestHandler reacts to showWindowMsg in walk's main message loop. The
// broadcast reaches every top-level window, hidden ones included, so the
// window may be asked more than once; Show is idempotent.
type showRequestHandler struct{ show func() }

func (h showRequestHandler) OnPreTranslate(msg *win.MSG) bool {
	if msg.Message != showWindowMsg {
		return false
	}
	h.show()
	return true
}

func alreadyRunning() bool {
	name, _ := windows.UTF16PtrFromString("OpenAliveSingleInstance_v1")
	_, err := windows.CreateMutex(nil, false, name)
	return err == windows.ERROR_ALREADY_EXISTS
}

func messageBox(title, text string) {
	t, _ := windows.UTF16PtrFromString(text)
	c, _ := windows.UTF16PtrFromString(title)
	const mbIconInformation = 0x40
	_, _ = windows.MessageBox(0, t, c, mbIconInformation)
}
