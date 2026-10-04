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
