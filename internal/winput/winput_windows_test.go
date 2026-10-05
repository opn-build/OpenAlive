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

// Right Ctrl is an extended key: without KEYEVENTF_EXTENDEDKEY, SendInput
// delivers it to applications as the left Ctrl.
func TestKeyTapInputsMarkRightCtrlExtended(t *testing.T) {
	ins := keyTapInputs(VKCodes["rctrl"])
	if ins[0].dwFlags != keyeventfExtendedKey {
		t.Errorf("down flags = %#x, want %#x", ins[0].dwFlags, keyeventfExtendedKey)
	}
	if ins[1].dwFlags != keyeventfExtendedKey|keyeventfKeyUp {
		t.Errorf("up flags = %#x, want %#x", ins[1].dwFlags, keyeventfExtendedKey|keyeventfKeyUp)
	}
}

func TestKeyTapInputsLeaveOtherKeysPlain(t *testing.T) {
	for _, k := range []string{"shift", "rshift", "ctrl", "f15"} {
		ins := keyTapInputs(VKCodes[k])
		if ins[0].dwFlags != 0 || ins[1].dwFlags != keyeventfKeyUp {
			t.Errorf("%s: flags = %#x/%#x, want 0/%#x", k, ins[0].dwFlags, ins[1].dwFlags, keyeventfKeyUp)
		}
		if ins[0].wVk != VKCodes[k] || ins[1].wVk != VKCodes[k] {
			t.Errorf("%s: vk = %#x/%#x, want %#x", k, ins[0].wVk, ins[1].wVk, VKCodes[k])
		}
	}
}
