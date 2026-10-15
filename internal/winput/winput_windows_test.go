//go:build windows

package winput

import (
	"testing"

	"openalive/internal/config"
)

// Every key offered in Settings must resolve to a virtual-key code, or the
// engine would silently skip the keystroke.
func TestVKCodesCoverKeyOptions(t *testing.T) {
	for _, k := range config.KeyOptions {
		if _, ok := VKCodes[k]; !ok {
			t.Errorf("no VK code for key option %q", k)
		}
	}
	if len(VKCodes) != len(config.KeyOptions) {
		t.Errorf("VKCodes has %d entries, KeyOptions %d", len(VKCodes), len(config.KeyOptions))
	}
}

// A single tap leaves Shift and F15 pressed then released.
func TestKeyTapInputsSingleTap(t *testing.T) {
	for _, k := range []string{"shift", "f15"} {
		ins := keyTapInputs(VKCodes[k])
		if len(ins) != 2 {
			t.Fatalf("%s: %d inputs, want 2", k, len(ins))
		}
		if ins[0].dwFlags != 0 || ins[1].dwFlags != keyeventfKeyUp {
			t.Errorf("%s: flags = %#x/%#x, want 0/%#x", k, ins[0].dwFlags, ins[1].dwFlags, keyeventfKeyUp)
		}
		if ins[0].wVk != VKCodes[k] || ins[1].wVk != VKCodes[k] {
			t.Errorf("%s: vk = %#x/%#x, want %#x", k, ins[0].wVk, ins[1].wVk, VKCodes[k])
		}
	}
}

// Scroll Lock toggles keyboard state on every tap, so it is tapped twice to
// leave the state (and its LED) exactly as it was.
func TestKeyTapInputsDoubleTapScrollLock(t *testing.T) {
	vk := VKCodes["scrolllock"]
	if vk != 0x91 {
		t.Fatalf("scrolllock vk = %#x, want 0x91", vk)
	}
	ins := keyTapInputs(vk)
	want := []uint32{0, keyeventfKeyUp, 0, keyeventfKeyUp}
	if len(ins) != len(want) {
		t.Fatalf("%d inputs, want %d", len(ins), len(want))
	}
	for i, f := range want {
		if ins[i].wVk != vk || ins[i].dwFlags != f {
			t.Errorf("input %d = vk %#x flags %#x, want vk %#x flags %#x", i, ins[i].wVk, ins[i].dwFlags, vk, f)
		}
	}
}
