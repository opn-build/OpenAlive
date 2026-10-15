package engine

import (
	"errors"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"openalive/internal/config"
	"openalive/internal/i18n"
	"openalive/internal/schedule"
)

// fakeInput records what the engine asks of the OS input backend.
type fakeInput struct {
	idle    time.Duration
	locked  bool
	moveErr error

	cursorX, cursorY int
	cursorOK         bool

	moves    [][2]int
	setPos   [][2]int
	keys     []uint16
	moveCall int
}

func (f *fakeInput) Available() bool              { return true }
func (f *fakeInput) IdleFor() time.Duration       { return f.idle }
func (f *fakeInput) SessionLocked() bool          { return f.locked }
func (f *fakeInput) CursorPos() (int, int, bool)  { return f.cursorX, f.cursorY, f.cursorOK }
func (f *fakeInput) VK(key string) (uint16, bool) { return 0x7E, key == "f15" }
func (f *fakeInput) SetCursorPos(x, y int) error {
	f.setPos = append(f.setPos, [2]int{x, y})
	return nil
}
func (f *fakeInput) TapKey(vk uint16) error { f.keys = append(f.keys, vk); return nil }
func (f *fakeInput) MoveMouse(dx, dy int) error {
	f.moveCall++
	if f.moveErr != nil {
		return f.moveErr
	}
	f.moves = append(f.moves, [2]int{dx, dy})
	return nil
}

type emitted struct{ kind, msg string }

// newTestEngine builds an engine whose scheduler reports "active" (manual on,
// no schedule) with the given interval, wired to a fake input backend.
func newTestEngine(t *testing.T, in *fakeInput, mutate func(*config.Config)) (*Engine, *[]emitted) {
	t.Helper()
	i18n.SetLang("en")
	cfg := config.Load(filepath.Join(t.TempDir(), "config.json"))
	cfg.Apply(func(c *config.Config) {
		c.StartActive = true
		c.MouseIntervalSeconds = 30
		c.MouseMovePixels = 25
		if mutate != nil {
			mutate(c)
		}
	})
	var got []emitted
	e := newWithInput(cfg, schedule.New(cfg), func(kind, msg string) {
		got = append(got, emitted{kind, msg})
	}, nil, in)
	e.sleep = func(time.Duration) {}
	return e, &got
}

var t0 = time.Date(2026, 10, 3, 10, 0, 0, 0, time.Local)

func TestSkipsWhileUserIsActive(t *testing.T) {
	in := &fakeInput{idle: 3 * time.Second, cursorOK: true}
	e, got := newTestEngine(t, in, nil)

	e.check(t0)

	if in.moveCall != 0 || len(*got) != 0 {
		t.Fatalf("user active: want no action, got moves=%d emitted=%v", in.moveCall, *got)
	}
	// Reschedules for when the interval of inactivity would be reached.
	if want := t0.Add(27 * time.Second); !e.nextActionAt.Equal(want) {
		t.Errorf("nextActionAt = %v, want %v", e.nextActionAt, want)
	}
}

func TestActsWhenUserIsIdle(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorOK: true}
	e, got := newTestEngine(t, in, nil)

	e.check(t0)

	if in.moveCall != 1 {
		t.Fatalf("want 1 move, got %d", in.moveCall)
	}
	if len(*got) != 1 || (*got)[0].kind != "action" {
		t.Fatalf("want one action event, got %v", *got)
	}
	if want := t0.Add(30 * time.Second); !e.nextActionAt.Equal(want) {
		t.Errorf("nextActionAt = %v, want %v", e.nextActionAt, want)
	}
}

// After our own action the system idle time restarts from that action, so
// idle is a bit below the interval at the next check; that must not be
// mistaken for user activity.
func TestOwnActionIsNotUserActivity(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorOK: true}
	e, _ := newTestEngine(t, in, nil)
	e.check(t0)

	next := t0.Add(30 * time.Second)
	in.idle = 30*time.Second - 100*time.Millisecond // last input == our action (+dwell)
	e.check(next)

	if in.moveCall != 2 {
		t.Fatalf("own action treated as user activity: moves=%d", in.moveCall)
	}
}

func TestRestoresExactCursorPosition(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorX: 640, cursorY: 360, cursorOK: true}
	e, _ := newTestEngine(t, in, nil)

	e.check(t0)

	if len(in.moves) != 1 {
		t.Fatalf("want a single relative move out, got %v", in.moves)
	}
	if len(in.setPos) != 1 || in.setPos[0] != [2]int{640, 360} {
		t.Fatalf("cursor not restored to (640,360): %v", in.setPos)
	}
}

func TestFallsBackToRelativeMoveWithoutCursorPos(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorOK: false}
	e, _ := newTestEngine(t, in, nil)

	e.check(t0)

	if len(in.setPos) != 0 || len(in.moves) != 2 || in.moves[1] != [2]int{-in.moves[0][0], -in.moves[0][1]} {
		t.Fatalf("want out-and-back relative moves, got moves=%v setPos=%v", in.moves, in.setPos)
	}
}

func TestPausesWhileSessionLockedAndWarnsOnce(t *testing.T) {
	in := &fakeInput{idle: time.Minute, locked: true, cursorOK: true}
	e, got := newTestEngine(t, in, nil)

	e.check(t0)
	e.check(t0.Add(2 * time.Second))

	if in.moveCall != 0 {
		t.Fatalf("locked session: want no input, got %d moves", in.moveCall)
	}
	if len(*got) != 1 || (*got)[0].kind != "paused" {
		t.Fatalf("want exactly one paused event, got %v", *got)
	}

	// Unlocking resumes, and a later lock warns again.
	in.locked = false
	e.check(t0.Add(4 * time.Second))
	if in.moveCall != 1 {
		t.Fatalf("unlocked: want action, got %d moves", in.moveCall)
	}
	in.locked = true
	e.check(t0.Add(40 * time.Second))
	if n := len(*got); n != 3 || (*got)[2].kind != "paused" {
		t.Fatalf("want a new paused event after re-lock, got %v", *got)
	}
}

func TestReportsInputFailure(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorOK: true, moveErr: errors.New("access denied")}
	e, got := newTestEngine(t, in, nil)

	e.check(t0)

	if len(*got) != 1 || (*got)[0].kind != "error" {
		t.Fatalf("want one error event, got %v", *got)
	}
	if strings.Contains((*got)[0].msg, "Mouse ±") {
		t.Errorf("failure reported as success: %q", (*got)[0].msg)
	}
}

func TestTapsConfiguredKey(t *testing.T) {
	in := &fakeInput{idle: time.Minute, cursorOK: true}
	e, got := newTestEngine(t, in, func(c *config.Config) {
		c.KeystrokeEnabled = true
		c.KeystrokeKey = "f15"
	})

	e.check(t0)

	if len(in.keys) != 1 || in.keys[0] != 0x7E {
		t.Fatalf("want F15 tapped once, got %v", in.keys)
	}
	// The activity log names the key as shown in Settings, not by its id.
	if len(*got) != 1 || !strings.Contains((*got)[0].msg, "F15") {
		t.Errorf("want the action message to name F15, got %v", *got)
	}
}
