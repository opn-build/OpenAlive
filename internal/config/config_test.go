package config

import (
	"os"
	"path/filepath"
	"testing"
)

func TestLoadMissingFileUsesDefaults(t *testing.T) {
	s := Load(filepath.Join(t.TempDir(), "nope.json"))
	got := s.Snapshot()
	if got != Defaults() {
		t.Fatalf("missing file should yield defaults, got %+v", got)
	}
}

func TestLoadMergesPartialOverDefaults(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "config.json")
	// Only two keys present; everything else must keep its default.
	if err := os.WriteFile(path, []byte(`{"mouse_move_pixels": 99, "language": "es"}`), 0o644); err != nil {
		t.Fatal(err)
	}
	got := Load(path).Snapshot()

	if got.MouseMovePixels != 99 {
		t.Errorf("MouseMovePixels = %d, want 99", got.MouseMovePixels)
	}
	if got.Language != "es" {
		t.Errorf("Language = %q, want es", got.Language)
	}
	// Untouched keys keep defaults.
	if got.WorkStart != "08:00" {
		t.Errorf("WorkStart = %q, want default 08:00", got.WorkStart)
	}
	if got.MouseIntervalSeconds != 30 {
		t.Errorf("MouseIntervalSeconds = %d, want default 30", got.MouseIntervalSeconds)
	}
}

func TestLoadMalformedFileFallsBackToDefaults(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "config.json")
	if err := os.WriteFile(path, []byte(`{not valid json`), 0o644); err != nil {
		t.Fatal(err)
	}
	if got := Load(path).Snapshot(); got != Defaults() {
		t.Fatalf("malformed file should yield defaults, got %+v", got)
	}
}

func TestSaveLoadRoundTrip(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "config.json")
	s := Load(path)
	s.Apply(func(c *Config) {
		c.MouseMovePixels = 42
		c.ScheduleEnabled = true
		c.KeystrokeKey = "f13"
	})
	if err := s.Save(); err != nil {
		t.Fatal(err)
	}

	got := Load(path).Snapshot()
	if got.MouseMovePixels != 42 || !got.ScheduleEnabled || got.KeystrokeKey != "f13" {
		t.Fatalf("round-trip mismatch: %+v", got)
	}
}

// Toggle keys (Caps/Num/Scroll Lock) flip keyboard state on every tap and Alt
// focuses the active app's menu bar, so they are no longer offered; configs
// saved with them (or any unknown key) migrate to f15.
func TestLoadMigratesUnsupportedKeyToF15(t *testing.T) {
	for _, key := range []string{"capslock", "numlock", "scrolllock", "alt", "bogus"} {
		path := filepath.Join(t.TempDir(), "config.json")
		if err := os.WriteFile(path, []byte(`{"keystroke_key": "`+key+`"}`), 0o644); err != nil {
			t.Fatal(err)
		}
		if got := Load(path).Snapshot().KeystrokeKey; got != "f15" {
			t.Errorf("key %q loaded as %q, want f15", key, got)
		}
	}
}

func TestLoadKeepsSupportedKey(t *testing.T) {
	for _, key := range KeyOptions {
		path := filepath.Join(t.TempDir(), "config.json")
		if err := os.WriteFile(path, []byte(`{"keystroke_key": "`+key+`"}`), 0o644); err != nil {
			t.Fatal(err)
		}
		if got := Load(path).Snapshot().KeystrokeKey; got != key {
			t.Errorf("key %q loaded as %q", key, got)
		}
	}
}

func TestKeyOptionsExcludeToggleAndAlt(t *testing.T) {
	for _, k := range KeyOptions {
		switch k {
		case "capslock", "numlock", "scrolllock", "alt":
			t.Errorf("KeyOptions must not offer %q", k)
		}
	}
	if Defaults().KeystrokeKey != "f15" {
		t.Errorf("default key = %q, want f15", Defaults().KeystrokeKey)
	}
}

func TestKeyOptionsOfferRightModifiers(t *testing.T) {
	want := []string{"shift", "rshift", "ctrl", "rctrl", "f13", "f14", "f15", "f16"}
	if len(KeyOptions) != len(want) {
		t.Fatalf("KeyOptions = %v, want %v", KeyOptions, want)
	}
	for i, k := range want {
		if KeyOptions[i] != k {
			t.Fatalf("KeyOptions = %v, want %v", KeyOptions, want)
		}
	}
}
