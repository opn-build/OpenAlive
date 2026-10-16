//go:build windows

// Package tray wraps walk.NotifyIcon, a Go port of tray/tray_icon.py. The native
// NotifyIcon shares walk's message loop, so there is no separate tray thread and
// no main-thread ownership conflict.
package tray

import (
	"github.com/tailscale/walk"

	"openalive/internal/i18n"
	"openalive/internal/icons"
)

// Tray is the system tray icon with its context menu.
type Tray struct {
	ni    *walk.NotifyIcon
	state map[string]*walk.Icon

	showA, toggleA, exitA *walk.Action

	// New-version notice: the "Download vX" action stays hidden until a newer
	// release is found. updateBalloon tells a click on the update balloon
	// apart from one on the tray hint.
	updateA       *walk.Action
	updateVersion string
	onUpdate      func()
	updateBalloon bool
}

// New creates the tray icon. walk gives it its own hidden window, so it does not
// depend on the main window's lifetime. Callbacks fire on the GUI thread.
func New(onShow, onToggle, onExit func()) (*Tray, error) {
	ni, err := walk.NewNotifyIcon()
	if err != nil {
		return nil, err
	}

	t := &Tray{ni: ni, state: map[string]*walk.Icon{}}
	for _, st := range []string{"active", "inactive", "paused"} {
		if ic, err := walk.NewIconFromImage(icons.Circle(st)); err == nil {
			t.state[st] = ic
		}
	}
	_ = ni.SetIcon(t.state["active"])
	_ = ni.SetToolTip(i18n.T("tray.active"))

	t.showA = walk.NewAction()
	_ = t.showA.SetText(i18n.T("tray.show"))
	t.showA.Triggered().Attach(onShow)

	t.toggleA = walk.NewAction()
	_ = t.toggleA.SetText(i18n.T("tray.toggle"))
	t.toggleA.Triggered().Attach(onToggle)

	t.updateA = walk.NewAction()
	_ = t.updateA.SetVisible(false)
	t.updateA.Triggered().Attach(func() {
		if t.onUpdate != nil {
			t.onUpdate()
		}
	})

	t.exitA = walk.NewAction()
	_ = t.exitA.SetText(i18n.T("tray.exit"))
	t.exitA.Triggered().Attach(onExit)

	acts := ni.ContextMenu().Actions()
	_ = acts.Add(t.showA)
	_ = acts.Add(t.toggleA)
	_ = acts.Add(t.updateA)
	_ = acts.Add(walk.NewSeparatorAction())
	_ = acts.Add(t.exitA)

	// Left click restores the window (the menu's default action in Python).
	// walk publishes MouseUp(LeftButton) for NIN_SELECT and NIN_KEYSELECT, so
	// this also works from the keyboard (Win+B, arrows, Enter).
	ni.MouseUp().Attach(func(_, _ int, button walk.MouseButton) {
		if button == walk.LeftButton {
			onShow()
		}
	})

	ni.MessageClicked().Attach(func() {
		if t.updateBalloon && t.onUpdate != nil {
			t.onUpdate()
		}
	})

	_ = ni.SetVisible(true)
	return t, nil
}

// Update sets the icon color (state: "active" | "inactive" | "paused") and tooltip.
func (t *Tray) Update(state, tooltip string) {
	if ic, ok := t.state[state]; ok {
		_ = t.ni.SetIcon(ic)
	}
	if tooltip == "" {
		tooltip = i18n.T("tray.default")
	}
	_ = t.ni.SetToolTip(tooltip)
}

// Notify shows a balloon notification.
func (t *Tray) Notify(title, message string) {
	t.updateBalloon = false
	_ = t.ni.ShowInfo(title, message)
}

// SetUpdate shows the "Download <version>" menu action, which runs onOpen.
func (t *Tray) SetUpdate(version string, onOpen func()) {
	t.updateVersion = version
	t.onUpdate = onOpen
	_ = t.updateA.SetText(i18n.T("tray.update_download", "version", version))
	_ = t.updateA.SetVisible(true)
}

// NotifyUpdate shows the new-version balloon; clicking it runs the action
// registered with SetUpdate.
func (t *Tray) NotifyUpdate(version string) {
	t.updateBalloon = true
	_ = t.ni.ShowInfo("OpenAlive", i18n.T("tray.update_available", "version", version))
}

// Retranslate refreshes the menu labels after a language change.
func (t *Tray) Retranslate() {
	_ = t.showA.SetText(i18n.T("tray.show"))
	_ = t.toggleA.SetText(i18n.T("tray.toggle"))
	_ = t.exitA.SetText(i18n.T("tray.exit"))
	if t.updateVersion != "" {
		_ = t.updateA.SetText(i18n.T("tray.update_download", "version", t.updateVersion))
	}
}

// IsActive reports whether the tray icon exists and can restore the window.
func (t *Tray) IsActive() bool { return t != nil && t.ni != nil }

// Dispose removes the tray icon and releases the cached state icons.
func (t *Tray) Dispose() {
	if t.ni != nil {
		_ = t.ni.Dispose()
	}
	for _, ic := range t.state {
		ic.Dispose()
	}
}
