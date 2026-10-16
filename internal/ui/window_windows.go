//go:build windows

// Package ui builds the main window (4 tabs) with walk, a Go port of ui/*.py.
// Minimizing routes to the tray with no taskbar button; closing goes to the tray
// or quits depending on the minimize_on_close setting.
package ui

import (
	"context"
	"fmt"
	"os/exec"
	"time"

	"github.com/tailscale/walk"
	. "github.com/tailscale/walk/declarative"
	"github.com/tailscale/win"

	"openalive/internal/config"
	"openalive/internal/i18n"
	"openalive/internal/icons"
	"openalive/internal/schedule"
)

const paypalURL = "https://paypal.me/fcapuz"

// idiApplication is the resource ID goversioninfo assigns to the app icon.
const idiApplication = 32512

type langOption struct{ label, code string }

var langOptions = []langOption{
	{"Español", "es"}, {"English", "en"}, {"Português (Brasil)", "pt-BR"}, {"Français", "fr"},
	{"日本語", "ja"}, {"中文 (简体)", "zh-CN"}, {"한국어", "ko"}, {"Kreyòl ayisyen", "ht"},
}

// Deps wires the window to the app without an import cycle.
type Deps struct {
	Cfg           *config.Store
	Sched         *schedule.Scheduler
	OnToggle      func() bool      // toggle manual; returns new active state
	OnQuit        func()           // real exit path
	OnTrayHint    func()           // show the tray hint balloon once
	TrayActive    func() bool      // whether the tray can restore the window
	SetAutostart  func(bool) error // registry HKCU Run
	OnLangChange  func()           // app refreshes tray labels/tooltip
	OnUpdateCheck func()           // update check was just turned on: check now
}

// Window is the application's main window.
type Window struct {
	mw        *walk.MainWindow
	deps      Deps
	allowExit bool

	retranslators []func()

	// tab-change unsaved-changes guard
	tabWidget    *walk.TabWidget
	prevTabIndex int
	switching    bool

	// status tab — colored badge + terminal log
	statusBadge     *walk.CustomWidget
	badgeState      string // "active" | "schedule-paused" | "inactive"
	schedStatus     string // last scheduler status key (for badge text)
	badgeFont       *walk.Font
	nextEventLbl    *walk.Label
	scheduleSummLbl *walk.Label

	// cached GDI resources — created once in New, disposed in Exit
	windowIcon         *walk.Icon
	badgeBrushActive   *walk.SolidColorBrush
	badgeBrushPaused   *walk.SolidColorBrush
	badgeBrushInactive *walk.SolidColorBrush
	logBgBrush         *walk.SolidColorBrush
	logHlBrush         *walk.SolidColorBrush

	// terminal log widget (3 lines: prev / current / next)
	logWidget     *walk.CustomWidget
	logPrev       string
	logCurrent    string
	logNext       string
	logNextLine   string     // "→ " + logNext, pre-built in UpdateStatus
	logFont       *walk.Font // Consolas 9
	logHeaderFont *walk.Font // Segoe UI 8

	// schedule tab
	schedEnable *walk.CheckBox
	workStart   *walk.LineEdit
	workEnd     *walk.LineEdit
	lunchEnable *walk.CheckBox
	lunchStart  *walk.LineEdit
	lunchEnd    *walk.LineEdit
	schedMsg    *walk.Label

	// settings tab
	pixels      *walk.NumberEdit
	interval    *walk.NumberEdit
	keyEnable   *walk.CheckBox
	keyCombo    *walk.ComboBox
	langCombo   *walk.ComboBox
	minimize    *walk.CheckBox
	autostart   *walk.CheckBox
	startActive *walk.CheckBox
	updateCheck *walk.CheckBox
	setMsg      *walk.Label

	// schedule tab — groups tracked for enable/disable
	workHoursGroup     *walk.GroupBox
	lunchSectionGroup  *walk.GroupBox
	lunchTimeComposite *walk.Composite

	// support tab
	paypalBitmap *walk.Bitmap
	paypalView   *walk.ImageView
}

// New builds and creates the main window (initially hidden).
func New(deps Deps) (*Window, error) {
	w := &Window{deps: deps}

	if img := icons.PaypalDonate(); img != nil {
		if bmp, err := walk.NewBitmapFromImage(img); err == nil {
			w.paypalBitmap = bmp
		}
	}

	if err := (MainWindow{
		AssignTo:        &w.mw,
		Title:           "OpenAlive " + version(),
		Size:            Size{Width: 440, Height: 320},
		Layout:          VBox{},
		DisableMaximize: true, // fixed-size window: no use for maximize or resizing
		DisableResizing: true,
		Children: []Widget{
			TabWidget{
				AssignTo:              &w.tabWidget,
				OnCurrentIndexChanged: w.onTabChanged,
				Pages: []TabPage{
					w.statusPage(),
					w.schedulePage(),
					w.settingsPage(),
					w.supportPage(),
				},
			},
		},
	}).Create(); err != nil {
		return nil, err
	}

	// tailscale/walk creates the MainWindow's (empty) ToolBar with WS_VISIBLE.
	// Layout reserves no space for it without actions, so it sits on top of
	// the content and clips the top of the TabWidget, hiding the tab titles.
	if tb := w.mw.ToolBar(); tb != nil && tb.Actions().Len() == 0 {
		tb.SetVisible(false)
	}
	assignTabPageCtrlIDs(w.tabWidget)

	// The title-bar icon comes straight from the exe's resources (goversioninfo
	// embeds icon.ico as IDI_APPLICATION), so no PNG is embedded or decoded.
	if ic, err := walk.NewIconFromResourceId(idiApplication); err == nil {
		w.windowIcon = ic
		_ = w.mw.SetIcon(ic)
	}

	// Create GDI brushes once; reused on every WM_PAINT instead of alloc+dispose.
	if b, err := walk.NewSolidColorBrush(walk.RGB(39, 174, 96)); err == nil {
		w.badgeBrushActive = b
	}
	if b, err := walk.NewSolidColorBrush(walk.RGB(230, 126, 34)); err == nil {
		w.badgeBrushPaused = b
	}
	if b, err := walk.NewSolidColorBrush(walk.RGB(192, 57, 43)); err == nil {
		w.badgeBrushInactive = b
	}
	if b, err := walk.NewSolidColorBrush(walk.RGB(10, 14, 10)); err == nil {
		w.logBgBrush = b
	}
	if b, err := walk.NewSolidColorBrush(walk.RGB(15, 45, 15)); err == nil {
		w.logHlBrush = b
	}

	w.badgeState = "inactive"
	w.schedStatus = schedule.StatusManualOff
	if f, err := walk.NewFont("Segoe UI", 13, walk.FontBold); err == nil {
		w.badgeFont = f
	}
	if f, err := walk.NewFont("Consolas", 10, 0); err == nil {
		w.logFont = f
	}
	if f, err := walk.NewFont("Segoe UI", 8, 0); err == nil {
		w.logHeaderFont = f
	}
	w.loadValues()
	w.wireEvents()
	w.refresh()
	w.startRefreshLoop()
	return w, nil
}

func version() string { return appVersion }

// appVersion is set by the main package at startup (main.Version).
var appVersion string

// SetVersion overrides the version shown in the title bar.
func SetVersion(v string) {
	if v != "" {
		appVersion = v
	}
}

// ── Window lifecycle ─────────────────────────────────────────────────────────

// Run shows nothing by itself; it enters walk's message loop. The window starts
// hidden (lives in the tray) unless Show is called first.
func (w *Window) Run() int {
	return walk.App().Run()
}

// Show restores and focuses the window (also un-minimizes if needed).
func (w *Window) Show() {
	h := w.mw.Handle()
	win.ShowWindow(h, win.SW_RESTORE)
	w.mw.Show()
	_ = w.mw.Activate()
	win.SetForegroundWindow(h)
	w.refresh() // the periodic refresh pauses while hidden; catch up on restore
}

// Hide removes the window (and its taskbar button).
func (w *Window) Hide() { w.mw.Hide() }

// Exit allows the next close to proceed and terminates the message loop.
func (w *Window) Exit() {
	for _, b := range []*walk.SolidColorBrush{
		w.badgeBrushActive, w.badgeBrushPaused, w.badgeBrushInactive,
		w.logBgBrush, w.logHlBrush,
	} {
		if b != nil {
			b.Dispose()
		}
	}
	for _, f := range []*walk.Font{w.badgeFont, w.logFont, w.logHeaderFont} {
		if f != nil {
			f.Dispose()
		}
	}
	if w.windowIcon != nil {
		w.windowIcon.Dispose()
	}
	w.allowExit = true
	walk.App().Exit(0) // cancels walk.App().Context(), stopping the refresh loop
}

// SafeUpdate marshals fn onto the GUI thread (mirror of Tk after(0, fn)).
func (w *Window) SafeUpdate(fn func()) { w.mw.Synchronize(fn) }

// ── Event wiring ─────────────────────────────────────────────────────────────

func (w *Window) wireEvents() {
	// Minimize -> tray (no taskbar button). A withdrawn window is hidden, so this
	// only fires on a real minimize. Guarded by tray availability so the window
	// never becomes unrecoverable if the tray failed to start.
	w.mw.SizeChanged().Attach(func() {
		if win.IsIconic(w.mw.Handle()) && w.deps.TrayActive != nil && w.deps.TrayActive() {
			w.mw.Hide()
			w.deps.OnTrayHint()
		}
	})

	// Close -> tray or quit, per minimize_on_close.
	w.mw.Closing().Attach(func(canceled *bool, reason walk.CloseReason) {
		if w.allowExit {
			return
		}
		if w.deps.Cfg.Snapshot().MinimizeOnClose {
			*canceled = true
			w.mw.Hide()
			w.deps.OnTrayHint()
		} else {
			w.deps.OnQuit()
		}
	})

	w.statusBadge.SetCursor(walk.CursorHand())
	if w.paypalView != nil {
		w.paypalView.SetCursor(walk.CursorHand())
	}

	w.statusBadge.MouseUp().Attach(func(x, y int, button walk.MouseButton) {
		if button != walk.LeftButton {
			return
		}
		_ = w.deps.OnToggle()
		w.refresh() // updates w.schedStatus to actual scheduler state
		w.AddLog(i18n.T("status.toggle_log", "label", i18n.T("status.label."+w.schedStatus)))
	})
}

// Tab indices (declaration order in New).
const (
	tabStatus = iota
	tabSchedule
	tabSettings
	tabSupport
)

// onTabChanged prompts to save/discard unsaved edits before leaving a dirty tab,
// a port of MainWindow._on_tab_change in ui/main_window.py.
func (w *Window) onTabChanged() {
	if w.switching {
		return
	}
	newIdx := w.tabWidget.CurrentIndex()
	prev := w.prevTabIndex
	if newIdx == prev {
		return
	}
	if !w.dirtyAt(prev) {
		w.prevTabIndex = newIdx
		w.clearTabMsgs()
		return
	}

	// Revert to the dirty tab so the dialog shows in its context.
	w.setIndexGuarded(prev)

	switch w.askUnsaved(prev) {
	case unsavedSave:
		if !w.saveAt(prev) {
			return // validation failed -> stay on the dirty tab
		}
	case unsavedDiscard:
		w.loadValues()
	default:
		return // canceled -> stay on the dirty tab, edits kept
	}

	w.prevTabIndex = newIdx
	w.setIndexGuarded(newIdx)
	w.clearTabMsgs()
}

type unsavedChoice int

const (
	unsavedCancel unsavedChoice = iota
	unsavedSave
	unsavedDiscard
)

// askUnsaved asks what to do with the dirty tab's edits using a TaskDialog with
// explicit Save / Discard buttons (plus Cancel / Esc to stay on the tab).
func (w *Window) askUnsaved(tab int) unsavedChoice {
	choice := unsavedCancel
	opts := walk.TaskDialogOpts{
		Owner:         w.mw,
		Title:         "OpenAlive",
		IconSystem:    walk.TaskDialogSystemIconWarning,
		Instruction:   i18n.T("dialog.unsaved_title"),
		Content:       i18n.T("dialog.unsaved_msg", "tab", tabTitle(tab)),
		CommonButtons: win.TDCBF_CANCEL_BUTTON,
		CustomButtons: []walk.TaskDialogCustomButton{
			{MainText: i18n.T("dialog.save"), Default: true},
			{MainText: i18n.T("dialog.discard")},
		},
		DefaultButton: walk.TaskDialogDefaultButtonCustom,
	}
	// Returning false from a Clicked handler closes the dialog.
	opts.CustomButtons[0].Clicked().Attach(func() bool { choice = unsavedSave; return false })
	opts.CustomButtons[1].Clicked().Attach(func() bool { choice = unsavedDiscard; return false })

	if res, err := walk.NewTaskDialog().Show(opts); err != nil || res.Canceled {
		return unsavedCancel
	}
	return choice
}

func (w *Window) setIndexGuarded(i int) {
	w.switching = true
	_ = w.tabWidget.SetCurrentIndex(i)
	w.switching = false
}

func (w *Window) dirtyAt(idx int) bool {
	switch idx {
	case tabSchedule:
		return w.scheduleDirty()
	case tabSettings:
		return w.settingsDirty()
	}
	return false
}

func (w *Window) saveAt(idx int) bool {
	switch idx {
	case tabSchedule:
		return w.saveSchedule()
	case tabSettings:
		return w.saveSettings()
	}
	return true
}

func tabTitle(idx int) string {
	switch idx {
	case tabSchedule:
		return i18n.T("tab.schedule")
	case tabSettings:
		return i18n.T("tab.settings")
	}
	return ""
}

// ── Periodic refresh ─────────────────────────────────────────────────────────

// startRefreshLoop runs under walk.App().Go so walk waits for it on exit; it
// stops when the app context is canceled by walk.App().Exit.
func (w *Window) startRefreshLoop() {
	walk.App().Go(func(ctx context.Context) {
		t := time.NewTicker(10 * time.Second)
		defer t.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case <-t.C:
				// Skip the refresh (and its paint/alloc work) while hidden in
				// the tray; Show() refreshes immediately on restore.
				w.SafeUpdate(func() {
					if w.mw.Visible() {
						w.refresh()
					}
				})
			}
		}
	})
}

func (w *Window) refresh() {
	status := w.deps.Sched.Status()
	w.UpdateStatus(status, w.deps.Sched.NextEvent(status))
}

// UpdateStatus refreshes the status tab. Must run on the GUI thread.
func (w *Window) UpdateStatus(status, nextEvent string) {
	w.refreshBadge(status)
	w.logNext = nextEvent
	w.logNextLine = "→ " + nextEvent
	_ = w.nextEventLbl.SetText(i18n.T("status.next_event", "event", nextEvent))
	w.updateScheduleSummary()
	if w.logWidget != nil {
		w.logWidget.Invalidate()
	}
}

func (w *Window) refreshBadge(status string) {
	w.schedStatus = status
	switch status {
	case schedule.StatusActive:
		w.badgeState = "active"
	case schedule.StatusLunch, schedule.StatusOutsideHours:
		w.badgeState = "schedule-paused"
	default:
		w.badgeState = "inactive"
	}
	if w.statusBadge != nil {
		w.statusBadge.Invalidate()
	}
}

func (w *Window) paintBadge(canvas *walk.Canvas, _ walk.Rectangle) error {
	bounds := w.statusBadge.ClientBounds()
	var brush *walk.SolidColorBrush
	switch w.badgeState {
	case "active":
		brush = w.badgeBrushActive
	case "schedule-paused":
		brush = w.badgeBrushPaused
	default:
		brush = w.badgeBrushInactive
	}
	if brush == nil {
		return nil
	}
	if err := canvas.FillRectangle(brush, bounds); err != nil {
		return err
	}
	if w.badgeFont == nil || w.schedStatus == "" {
		return nil
	}
	text := i18n.T("status.btn." + w.schedStatus)
	return canvas.DrawText(text, w.badgeFont, walk.RGB(255, 255, 255), bounds, walk.TextCenter|walk.TextVCenter|walk.TextSingleLine)
}

func (w *Window) paintLog(canvas *walk.Canvas, _ walk.Rectangle) error {
	if w.logWidget == nil {
		return nil
	}
	b := w.logWidget.ClientBounds()

	if w.logBgBrush != nil {
		_ = canvas.FillRectangle(w.logBgBrush, b)
	}

	if w.logHeaderFont == nil || w.logFont == nil {
		return nil
	}

	const lineH = 19
	const pad = 8

	_ = canvas.DrawText("activity", w.logHeaderFont, walk.RGB(77, 176, 77),
		walk.Rectangle{X: pad, Y: 5, Width: b.Width - pad*2, Height: 14},
		walk.TextSingleLine)

	// Prev (dim green)
	if w.logPrev != "" {
		_ = canvas.DrawText(w.logPrev, w.logFont, walk.RGB(40, 100, 40),
			walk.Rectangle{X: pad, Y: 22, Width: b.Width - pad*2, Height: lineH},
			walk.TextSingleLine|walk.TextVCenter)
	}

	// Current (highlight row — phosphor green)
	if w.logHlBrush != nil {
		_ = canvas.FillRectangle(w.logHlBrush, walk.Rectangle{X: 0, Y: 41, Width: b.Width, Height: lineH})
	}
	if cur := w.logCurrent; cur != "" {
		_ = canvas.DrawText(cur, w.logFont, walk.RGB(57, 255, 20),
			walk.Rectangle{X: pad, Y: 41, Width: b.Width - pad*2, Height: lineH},
			walk.TextSingleLine|walk.TextVCenter)
	}

	// Next event (medium green)
	if w.logNextLine != "" {
		_ = canvas.DrawText(w.logNextLine, w.logFont, walk.RGB(77, 176, 77),
			walk.Rectangle{X: pad, Y: 60, Width: b.Width - pad*2, Height: lineH},
			walk.TextSingleLine|walk.TextVCenter)
	}
	return nil
}

func (w *Window) showSchedMsg(text string, ok bool) {
	prefix, color := "✓ ", walk.RGB(30, 120, 30)
	if !ok {
		prefix, color = "✕ ", walk.RGB(160, 30, 30)
	}
	w.schedMsg.SetTextColor(color)
	_ = w.schedMsg.SetText(prefix + text)
}

func (w *Window) showSetMsg(text string, ok bool) {
	prefix, color := "✓ ", walk.RGB(30, 120, 30)
	if !ok {
		prefix, color = "✕ ", walk.RGB(160, 30, 30)
	}
	w.setMsg.SetTextColor(color)
	_ = w.setMsg.SetText(prefix + text)
}

func (w *Window) clearTabMsgs() {
	_ = w.schedMsg.SetText("")
	_ = w.setMsg.SetText("")
}

// AddLog shifts the terminal log and triggers a repaint. Must run on the GUI thread.
func (w *Window) AddLog(message string) {
	ts := time.Now().Format("15:04:05")
	w.logPrev = w.logCurrent
	w.logCurrent = fmt.Sprintf("[%s] %s", ts, message)
	if w.logWidget != nil {
		w.logWidget.Invalidate()
	}
}

func (w *Window) updateScheduleSummary() {
	c := w.deps.Cfg.Snapshot()
	if !c.ScheduleEnabled {
		_ = w.scheduleSummLbl.SetText("")
		return
	}
	summary := fmt.Sprintf("%s %s–%s", i18n.T("sched.label_work"), c.WorkStart, c.WorkEnd)
	if c.LunchEnabled {
		summary += fmt.Sprintf(" · %s %s–%s", i18n.T("sched.label_lunch"), c.LunchStart, c.LunchEnd)
	}
	_ = w.scheduleSummLbl.SetText(summary)
}

func (w *Window) syncKeyEnabled() {
	if w.keyCombo != nil {
		w.keyCombo.SetEnabled(w.keyEnable.Checked())
	}
}

func (w *Window) syncScheduleEnabled() {
	on := w.schedEnable.Checked()
	if w.workHoursGroup != nil {
		w.workHoursGroup.SetEnabled(on)
	}
	if w.lunchSectionGroup != nil {
		w.lunchSectionGroup.SetEnabled(on)
		if on {
			w.syncLunchEnabled()
		}
	}
}

func (w *Window) syncLunchEnabled() {
	if w.lunchTimeComposite != nil {
		w.lunchTimeComposite.SetEnabled(w.lunchEnable.Checked())
	}
}

// ── Helpers ──────────────────────────────────────────────────────────────────

func (w *Window) addRetranslator(fn func()) { w.retranslators = append(w.retranslators, fn) }

// Retranslate updates every text element after a language change.
func (w *Window) Retranslate() {
	for _, fn := range w.retranslators {
		fn()
	}
	_ = w.mw.SetTitle("OpenAlive " + appVersion)
	w.refresh()
	w.refreshBadge(w.schedStatus)
}

// OpenURL opens url in the default browser.
func OpenURL(url string) {
	_ = exec.Command("rundll32", "url.dll,FileProtocolHandler", url).Start()
}
