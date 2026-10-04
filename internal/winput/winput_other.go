//go:build !windows

// Non-Windows stub so the core packages build and test on any platform. The app
// itself is Windows-only; on other platforms the engine degrades to "simulado".
package winput

import "time"

// VKCodes is empty off Windows; no keys resolve.
var VKCodes = map[string]uint16{}

// Available reports false: no native input backend outside Windows.
func Available() bool { return false }

// MoveMouse is a no-op off Windows.
func MoveMouse(dx, dy int) error { return nil }

// TapKey is a no-op off Windows.
func TapKey(vk uint16) error { return nil }

// CursorPos is unknown off Windows.
func CursorPos() (x, y int, ok bool) { return 0, 0, false }

// SetCursorPos is a no-op off Windows.
func SetCursorPos(x, y int) error { return nil }

// IdleFor reports "idle forever" so the engine reaches its "simulado" path.
func IdleFor() time.Duration { return 1 << 62 }

// SessionLocked reports false off Windows.
func SessionLocked() bool { return false }
