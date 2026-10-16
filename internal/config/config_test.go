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
		c.KeystrokeKey = "scrolllock"
	})
	if err := s.Save(); err != nil {
		t.Fatal(err)
	}

	got := Load(path).Snapshot()
	if got.MouseMovePixels != 42 || !got.ScheduleEnabled || got.KeystrokeKey != "scrolllock" {
		t.Fatalf("round-trip mismatch: %+v", got)
	}
}

// Only F15, Scroll Lock and Shift are offered; configs saved with any other
// key (older options, Caps/Num Lock, Alt or junk) migrate to f15.
func TestLoadMigratesUnsupportedKeyToF15(t *testing.T) {
	for _, key := range []string{"rshift", "ctrl", "rctrl", "f13", "f14", "f16", "capslock", "numlock", "alt", "bogus"} {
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

func TestKeyOptions(t *testing.T) {
	want := []string{"f15", "scrolllock", "shift"}
	if len(KeyOptions) != len(want) {
		t.Fatalf("KeyOptions = %v, want %v", KeyOptions, want)
	}
	for i, k := range want {
		if KeyOptions[i] != k {
			t.Fatalf("KeyOptions = %v, want %v", KeyOptions, want)
		}
	}
	if Defaults().KeystrokeKey != "f15" {
		t.Errorf("default key = %q, want f15", Defaults().KeystrokeKey)
	}
}

// The Settings combo shows KeyLabels and saves KeyOptions by the same index,
// so the two lists must line up.
func TestKeyLabels(t *testing.T) {
	want := []string{"F15", "Scroll Lock", "Shift"}
	if len(KeyLabels) != len(KeyOptions) {
		t.Fatalf("KeyLabels has %d entries, KeyOptions %d", len(KeyLabels), len(KeyOptions))
	}
	for i, l := range want {
		if KeyLabels[i] != l {
			t.Fatalf("KeyLabels = %v, want %v", KeyLabels, want)
		}
	}
	if got := KeyLabel("scrolllock"); got != "Scroll Lock" {
		t.Errorf("KeyLabel(scrolllock) = %q", got)
	}
	if got := KeyLabel("bogus"); got != "bogus" {
		t.Errorf("KeyLabel(bogus) = %q, want the id back", got)
	}
}

// The new-version notice is opt-in: no network access unless the user turns
// it on, and it survives a save/load round trip with the last notified tag.
func TestUpdateCheckIsOptIn(t *testing.T) {
	if d := Defaults(); d.UpdateCheck || d.UpdateNotified != "" {
		t.Fatalf("defaults must leave the update check off, got %v %q", d.UpdateCheck, d.UpdateNotified)
	}
	path := filepath.Join(t.TempDir(), "config.json")
	s := Load(path)
	s.Apply(func(c *Config) {
		c.UpdateCheck = true
		c.UpdateNotified = "v1.5.0"
	})
	if err := s.Save(); err != nil {
		t.Fatal(err)
	}
	if got := Load(path).Snapshot(); !got.UpdateCheck || got.UpdateNotified != "v1.5.0" {
		t.Fatalf("round-trip lost update fields: %v %q", got.UpdateCheck, got.UpdateNotified)
	}
}
