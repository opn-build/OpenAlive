package update

import (
	"errors"
	"testing"
)

func TestNewer(t *testing.T) {
	cases := []struct {
		current, tag string
		want         bool
	}{
		{"1.4.0", "v1.4.1", true},
		{"1.4.0", "v1.10.0", true},
		{"1.4.0", "v1.4.0.1", true},
		{"1.4.0", "v2.0", true},
		{"1.4.0", "v1.4.0", false},
		{"1.4.0", "1.4.0.0", false},
		{"1.4.0", "v1.3.9", false},
		{"1.4.0", "v1.2.0.1", false},
		{"1.4.0", "", false},
		{"1.4.0", "latest", false},
		{"1.4.0", "v1.5.0-beta", false},
		{"1.4.0", "v1..5", false},
	}
	for _, c := range cases {
		if got := Newer(c.current, c.tag); got != c.want {
			t.Errorf("Newer(%q, %q) = %v, want %v", c.current, c.tag, got, c.want)
		}
	}
}

func TestParseLatest(t *testing.T) {
	tag, url, err := ParseLatest([]byte(`{"tag_name":"v1.5.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0","draft":false,"prerelease":false}`))
	if err != nil || tag != "v1.5.0" || url != "https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0" {
		t.Fatalf("got %q %q %v", tag, url, err)
	}
}

func TestParseLatestRejects(t *testing.T) {
	for name, body := range map[string]string{
		"not json":   `<html>`,
		"draft":      `{"tag_name":"v1.5.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0","draft":true}`,
		"prerelease": `{"tag_name":"v1.5.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0","prerelease":true}`,
		"other repo": `{"tag_name":"v1.5.0","html_url":"https://github.com/evil/OpenAlive/releases/tag/v1.5.0"}`,
		"prefix":     `{"tag_name":"v1.5.0","html_url":"https://github.com/opn-build/OpenAlive/releases.evil.com/x"}`,
		"http":       `{"tag_name":"v1.5.0","html_url":"http://github.com/opn-build/OpenAlive/releases/tag/v1.5.0"}`,
		"no tag":     `{"html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0"}`,
		"no url":     `{"tag_name":"v1.5.0"}`,
	} {
		if _, _, err := ParseLatest([]byte(body)); err == nil {
			t.Errorf("%s: want error", name)
		}
	}
}

func TestCheck(t *testing.T) {
	release := `{"tag_name":"v1.5.0","html_url":"https://github.com/opn-build/OpenAlive/releases/tag/v1.5.0"}`
	fetch := func(body string, err error) func() ([]byte, error) {
		return func() ([]byte, error) { return []byte(body), err }
	}

	if tag, url, ok := Check("1.4.0", fetch(release, nil)); !ok || tag != "v1.5.0" || url == "" {
		t.Errorf("newer release: got %q %q %v", tag, url, ok)
	}
	if _, _, ok := Check("1.5.0", fetch(release, nil)); ok {
		t.Error("same version reported as newer")
	}
	if _, _, ok := Check("1.4.0", fetch("", errors.New("offline"))); ok {
		t.Error("fetch error reported as newer")
	}
	if _, _, ok := Check("1.4.0", fetch(`{"tag_name":"v9.0.0","html_url":"https://evil.example/"}`, nil)); ok {
		t.Error("foreign URL reported as newer")
	}
}
