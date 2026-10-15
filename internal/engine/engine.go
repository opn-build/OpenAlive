// Package engine runs the activity loop, a Go port of core/activity_engine.py.
//
// It runs on its own goroutine and stops instantly via context cancellation
// (the Python version's threading.Event), instead of waiting out a poll
// interval. UI callbacks are invoked from the goroutine; the caller is
// responsible for marshalling them onto the GUI thread.
//
// It only acts while the user is idle and the session is unlocked, so it never
// interferes with real work, and it restores the cursor with an absolute
// SetCursorPos because relative moves are distorted by pointer acceleration.
package engine

import (
	"context"
	"math/rand"
	"strconv"
	"sync"
	"time"

	"openalive/internal/config"
	"openalive/internal/i18n"
	"openalive/internal/schedule"
	"openalive/internal/winput"
)

const (
	pollInterval = 2 * time.Second       // status poll cadence
	moveDwell    = 80 * time.Millisecond // pause between out/back move
	startupDelay = 5 * time.Second       // delay before the first action, so it isn't jarringly instant
	minInterval  = 5 * time.Second       // floor for the configured action interval

	// inputSlack absorbs the dwell and timer jitter when deciding whether the
	// system's last input was our own action or the user's.
	inputSlack = time.Second
)

// input is the OS input backend: winput in production, a fake in tests.
type input interface {
	Available() bool
	MoveMouse(dx, dy int) error
	CursorPos() (x, y int, ok bool)
	SetCursorPos(x, y int) error
	TapKey(vk uint16) error
	VK(key string) (uint16, bool)
	IdleFor() time.Duration
	SessionLocked() bool
}

// winputBackend adapts the winput package to the input interface.
type winputBackend struct{}

func (winputBackend) Available() bool             { return winput.Available() }
func (winputBackend) MoveMouse(dx, dy int) error  { return winput.MoveMouse(dx, dy) }
func (winputBackend) CursorPos() (int, int, bool) { return winput.CursorPos() }
func (winputBackend) SetCursorPos(x, y int) error { return winput.SetCursorPos(x, y) }
func (winputBackend) TapKey(vk uint16) error      { return winput.TapKey(vk) }
func (winputBackend) IdleFor() time.Duration      { return winput.IdleFor() }
func (winputBackend) SessionLocked() bool         { return winput.SessionLocked() }
func (winputBackend) VK(key string) (uint16, bool) {
	vk, ok := winput.VKCodes[key]
	return vk, ok
}

// Engine drives mouse/keyboard activity according to the scheduler.
type Engine struct {
	cfg   *config.Store
	sched *schedule.Scheduler

	onAction       func(kind, msg string)
	onStatusChange func(status string)

	in    input
	sleep func(time.Duration)

	mu     sync.Mutex
	cancel context.CancelFunc
	wg     sync.WaitGroup

	// Loop state, owned by the loop goroutine (or the test calling check).
	lastStatus   string
	nextActionAt time.Time
	lastActionAt time.Time
	lockNotified bool
}

// New builds an Engine. Callbacks may be nil.
func New(cfg *config.Store, sched *schedule.Scheduler, onAction func(kind, msg string), onStatusChange func(status string)) *Engine {
	return newWithInput(cfg, sched, onAction, onStatusChange, winputBackend{})
}

func newWithInput(cfg *config.Store, sched *schedule.Scheduler, onAction func(kind, msg string), onStatusChange func(status string), in input) *Engine {
	return &Engine{cfg: cfg, sched: sched, onAction: onAction, onStatusChange: onStatusChange, in: in, sleep: time.Sleep}
}

// Start launches the loop. Calling Start while running is a no-op.
func (e *Engine) Start() {
	e.mu.Lock()
	defer e.mu.Unlock()
	if e.cancel != nil {
		return
	}
	ctx, cancel := context.WithCancel(context.Background())
	e.cancel = cancel
	e.wg.Add(1)
	go e.loop(ctx)
}

// Stop cancels the loop and waits for it to exit. Returns almost immediately.
func (e *Engine) Stop() {
	e.mu.Lock()
	cancel := e.cancel
	e.cancel = nil
	e.mu.Unlock()
	if cancel != nil {
		cancel()
		e.wg.Wait()
	}
}

func (e *Engine) loop(ctx context.Context) {
	defer e.wg.Done()

	ticker := time.NewTicker(pollInterval)
	defer ticker.Stop()

	e.nextActionAt = time.Now().Add(startupDelay) // don't act until startupDelay has passed

	e.check(time.Now()) // detect status on startup without waiting a full tick; won't act until startupDelay elapses
	for {
		select {
		case <-ctx.Done():
			return
		case now := <-ticker.C:
			e.check(now)
		}
	}
}

// check runs one poll: it reports status changes and, when an action is due,
// acts, unless the session is locked or the user was active within the interval.
func (e *Engine) check(now time.Time) {
	status := e.sched.Status()
	if status != e.lastStatus {
		e.lastStatus = status
		if e.onStatusChange != nil {
			e.onStatusChange(status)
		}
	}
	if status != schedule.StatusActive || now.Before(e.nextActionAt) {
		return
	}

	if e.in.SessionLocked() {
		// Input can't reach a locked desktop; retry on the next poll.
		if !e.lockNotified {
			e.lockNotified = true
			e.emit("paused", i18n.T("engine.paused_locked"))
		}
		return
	}
	e.lockNotified = false

	interval := time.Duration(e.cfg.Snapshot().MouseIntervalSeconds) * time.Second
	if interval < minInterval {
		interval = minInterval
	}
	if idle := e.in.IdleFor(); e.userActive(now, idle, interval) {
		e.nextActionAt = now.Add(interval - idle)
		return
	}

	e.performAction()
	e.lastActionAt = now
	e.nextActionAt = now.Add(interval)
}

// userActive reports whether real user input happened within the interval.
// The system idle time also restarts on our own simulated input, so input no
// newer than our last action (within inputSlack) doesn't count.
func (e *Engine) userActive(now time.Time, idle, interval time.Duration) bool {
	if idle >= interval {
		return false
	}
	if e.lastActionAt.IsZero() {
		return true
	}
	return idle+inputSlack < now.Sub(e.lastActionAt)
}

func (e *Engine) performAction() {
	if !e.in.Available() {
		e.emit("simulado", i18n.T("engine.sim_unavailable"))
		return
	}

	c := e.cfg.Snapshot()
	pixels := c.MouseMovePixels
	if pixels < 1 {
		pixels = 1
	}
	dx := pixels
	if rand.Intn(2) == 0 {
		dx = -pixels
	}
	dy := pixels
	if rand.Intn(2) == 0 {
		dy = -pixels
	}

	if err := e.wiggle(dx, dy); err != nil {
		e.emit("error", i18n.T("engine.input_failed", "err", err.Error()))
		return
	}

	keyInfo := ""
	if c.KeystrokeEnabled {
		if vk, ok := e.in.VK(c.KeystrokeKey); ok {
			if err := e.in.TapKey(vk); err != nil {
				e.emit("error", i18n.T("engine.input_failed", "err", err.Error()))
				return
			}
			keyInfo = " " + i18n.T("engine.key_action", "key", config.KeyLabel(c.KeystrokeKey))
		}
	}

	e.emit("action", i18n.T("engine.mouse_action", "px", strconv.Itoa(pixels), "extra", keyInfo))
}

// wiggle moves the cursor out by (dx, dy) with real input, which resets the
// system idle timer, then puts it back at its exact original position.
func (e *Engine) wiggle(dx, dy int) error {
	x, y, havePos := e.in.CursorPos()
	if err := e.in.MoveMouse(dx, dy); err != nil {
		return err
	}
	e.sleep(moveDwell)
	if havePos {
		return e.in.SetCursorPos(x, y)
	}
	return e.in.MoveMouse(-dx, -dy)
}

func (e *Engine) emit(kind, msg string) {
	if e.onAction != nil {
		e.onAction(kind, msg)
	}
}
