//go:build windows

// Package winput simulates mouse/keyboard activity via the Win32 SendInput API,
// a Go port of core/win_input.py. No third-party dependencies — it calls
// user32!SendInput directly, the same API pyautogui used internally.
package winput

import (
	"errors"
	"time"
	"unsafe"

	"golang.org/x/sys/windows"
)

const (
	inputMouse    = 0
	inputKeyboard = 1

	mouseeventfMove = 0x0001
	keyeventfKeyUp  = 0x0002

	keyeventfExtendedKey = 0x0001
	vkRControl           = 0xA3
)

// VKCodes maps the keystroke options exposed in Settings (config.KeyOptions)
// to virtual-key codes.
var VKCodes = map[string]uint16{
	"shift": 0x10, "rshift": 0xA1, "ctrl": 0x11, "rctrl": vkRControl,
	"f13": 0x7C, "f14": 0x7D, "f15": 0x7E, "f16": 0x7F,
}

// INPUT structs laid out to match the Win32 ABI on amd64. Both variants are the
// same size (40 bytes) as the C INPUT union, so SendInput's cb is sizeof of the
// struct passed.
type mouseInput struct {
	typ         uint32
	_           uint32 // pad: union is 8-byte aligned on x64
	dx          int32
	dy          int32
	mouseData   uint32
	dwFlags     uint32
	time        uint32
	dwExtraInfo uintptr
}

type keybdInput struct {
	typ         uint32
	_           uint32
	wVk         uint16
	wScan       uint16
	dwFlags     uint32
	time        uint32
	dwExtraInfo uintptr
	_           [8]byte // pad to the union (mouseInput) size
}

var (
	user32               = windows.NewLazySystemDLL("user32.dll")
	procSendInput        = user32.NewProc("SendInput")
	procGetCursorPos     = user32.NewProc("GetCursorPos")
	procSetCursorPos     = user32.NewProc("SetCursorPos")
	procGetLastInputInfo = user32.NewProc("GetLastInputInfo")

	kernel32         = windows.NewLazySystemDLL("kernel32.dll")
	procGetTickCount = kernel32.NewProc("GetTickCount")

	wtsapi32                        = windows.NewLazySystemDLL("wtsapi32.dll")
	procWTSQuerySessionInformationW = wtsapi32.NewProc("WTSQuerySessionInformationW")
)

// errInputBlocked is returned when SendInput injected nothing, e.g. because
// the input was blocked by UIPI (an elevated window has focus).
var errInputBlocked = errors.New("SendInput: input blocked")

// sendInput injects n INPUT structs starting at first and reports an error
// unless all of them were inserted.
func sendInput(n int, first unsafe.Pointer, size uintptr) error {
	r, _, err := procSendInput.Call(uintptr(n), uintptr(first), size)
	if int(r) == n {
		return nil
	}
	if errno, ok := err.(windows.Errno); ok && errno != 0 {
		return errno
	}
	return errInputBlocked
}

// Available reports whether the native backend can be used (always true on
// Windows).
func Available() bool { return true }

// MoveMouse moves the cursor by (dx, dy) pixels, relative. Being real input,
// it resets the system idle timer (unlike SetCursorPos).
func MoveMouse(dx, dy int) error {
	in := mouseInput{
		typ:     inputMouse,
		dx:      int32(dx),
		dy:      int32(dy),
		dwFlags: mouseeventfMove,
	}
	return sendInput(1, unsafe.Pointer(&in), unsafe.Sizeof(in))
}

// TapKey presses and releases the given virtual-key code in a single
// SendInput call, so no other input can be interleaved between the two.
func TapKey(vk uint16) error {
	ins := keyTapInputs(vk)
	return sendInput(len(ins), unsafe.Pointer(&ins[0]), unsafe.Sizeof(ins[0]))
}

// keyTapInputs builds the key-down/key-up pair for vk. Right Ctrl is an
// extended key; without KEYEVENTF_EXTENDEDKEY applications see the left Ctrl.
func keyTapInputs(vk uint16) [2]keybdInput {
	var flags uint32
	if vk == vkRControl {
		flags = keyeventfExtendedKey
	}
	return [2]keybdInput{
		{typ: inputKeyboard, wVk: vk, dwFlags: flags},
		{typ: inputKeyboard, wVk: vk, dwFlags: flags | keyeventfKeyUp},
	}
}

type point struct{ x, y int32 }

// CursorPos returns the cursor position in screen coordinates.
func CursorPos() (x, y int, ok bool) {
	var p point
	if r, _, _ := procGetCursorPos.Call(uintptr(unsafe.Pointer(&p))); r == 0 {
		return 0, 0, false
	}
	return int(p.x), int(p.y), true
}

// SetCursorPos moves the cursor to an absolute screen position. It is not
// affected by pointer acceleration, so it restores a position exactly.
func SetCursorPos(x, y int) error {
	if r, _, err := procSetCursorPos.Call(uintptr(int32(x)), uintptr(int32(y))); r == 0 {
		return err
	}
	return nil
}

type lastInputInfo struct {
	cbSize uint32
	dwTime uint32
}

// IdleFor returns how long ago the last input event (from any source) was.
func IdleFor() time.Duration {
	lii := lastInputInfo{cbSize: uint32(unsafe.Sizeof(lastInputInfo{}))}
	if r, _, _ := procGetLastInputInfo.Call(uintptr(unsafe.Pointer(&lii))); r == 0 {
		return 0 // unknown: assume the user is active rather than interfere
	}
	now, _, _ := procGetTickCount.Call()
	// uint32 subtraction stays correct across the ~49.7-day tick wraparound.
	return time.Duration(uint32(now)-lii.dwTime) * time.Millisecond
}

const (
	wtsCurrentServer  = 0
	wtsCurrentSession = 0xFFFFFFFF
	wtsSessionInfoEx  = 25 // WTS_INFO_CLASS WTSSessionInfoEx
	wtsSessionLock    = 0  // WTS_SESSIONSTATE_LOCK (Windows 8+; inverted on 7)
)

// wtsInfoExLevel1 mirrors the leading fields of WTSINFOEXW with Level == 1.
// The union is 8-byte aligned (it holds LARGE_INTEGERs), so Data starts at 8.
type wtsInfoExLevel1 struct {
	level        uint32
	_            uint32
	sessionID    uint32
	sessionState int32
	sessionFlags int32
}

// SessionLocked reports whether the current session is locked (Win+L, lock
// screen). Errors report false so a failed query never stops the app.
func SessionLocked() bool {
	var buf *wtsInfoExLevel1
	var n uint32
	r, _, _ := procWTSQuerySessionInformationW.Call(
		wtsCurrentServer, wtsCurrentSession, wtsSessionInfoEx,
		uintptr(unsafe.Pointer(&buf)), uintptr(unsafe.Pointer(&n)))
	if r == 0 || buf == nil {
		return false
	}
	defer windows.WTSFreeMemory(uintptr(unsafe.Pointer(buf)))
	if n < uint32(unsafe.Sizeof(*buf)) || buf.level != 1 {
		return false
	}
	return buf.sessionFlags == wtsSessionLock
}
