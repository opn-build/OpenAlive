//go:build windows

package update

import (
	"os"
	"testing"
)

// Hits the real GitHub API, so it only runs when asked for:
// OPENALIVE_NET_TEST=1.
func TestFetchLatestFromGitHub(t *testing.T) {
	if os.Getenv("OPENALIVE_NET_TEST") == "" {
		t.Skip("set OPENALIVE_NET_TEST=1 to query GitHub")
	}
	body, err := Fetch("OpenAlive-test")
	if err != nil {
		t.Fatal(err)
	}
	tag, url, err := ParseLatest(body)
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("latest: %s %s", tag, url)
	if !Newer("0.0.1", tag) {
		t.Errorf("tag %q not newer than 0.0.1", tag)
	}
}
