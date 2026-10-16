// Package update implements the opt-in new-version notice: it asks GitHub for
// the latest published release and reports whether it is newer than the
// running build. It never downloads or runs anything; the user is only pointed
// at the release page.
package update

import (
	"encoding/json"
	"errors"
	"strconv"
	"strings"
)

// LatestURL is the GitHub API endpoint for the latest published release.
const LatestURL = "https://api.github.com/repos/opn-build/OpenAlive/releases/latest"

// releasePrefix is the only kind of URL the notice may open.
const releasePrefix = "https://github.com/opn-build/OpenAlive/releases/"

// maxBody caps how much of the API response is read.
const maxBody = 256 << 10

// Newer reports whether tag (e.g. "v1.4.1" or "v1.2.0.1") is a later version
// than current. An unparsable tag, including pre-release suffixes, is never
// newer.
func Newer(current, tag string) bool {
	cur, ok1 := parseVersion(current)
	tv, ok2 := parseVersion(tag)
	if !ok1 || !ok2 {
		return false
	}
	for i := 0; i < len(cur) || i < len(tv); i++ {
		var a, b int
		if i < len(cur) {
			a = cur[i]
		}
		if i < len(tv) {
			b = tv[i]
		}
		if a != b {
			return b > a
		}
	}
	return false
}

func parseVersion(s string) ([]int, bool) {
	s = strings.TrimPrefix(s, "v")
	if s == "" {
		return nil, false
	}
	parts := strings.Split(s, ".")
	out := make([]int, len(parts))
	for i, p := range parts {
		n, err := strconv.Atoi(p)
		if err != nil || n < 0 {
			return nil, false
		}
		out[i] = n
	}
	return out, true
}

// ParseLatest extracts the tag and release page URL from a GitHub "latest
// release" response. Drafts, pre-releases and URLs outside this repository's
// releases are rejected.
func ParseLatest(body []byte) (tag, url string, err error) {
	var r struct {
		TagName    string `json:"tag_name"`
		HTMLURL    string `json:"html_url"`
		Draft      bool   `json:"draft"`
		Prerelease bool   `json:"prerelease"`
	}
	if err := json.Unmarshal(body, &r); err != nil {
		return "", "", err
	}
	switch {
	case r.Draft || r.Prerelease:
		return "", "", errors.New("update: not a final release")
	case r.TagName == "":
		return "", "", errors.New("update: missing tag_name")
	case !strings.HasPrefix(r.HTMLURL, releasePrefix):
		return "", "", errors.New("update: unexpected release URL")
	}
	return r.TagName, r.HTMLURL, nil
}

// Check fetches the latest release and reports it when it is newer than
// current. Any failure (offline, rate limit, unexpected response) reports
// nothing: the notice is best-effort and retried on the next cycle.
func Check(current string, fetch func() ([]byte, error)) (tag, url string, ok bool) {
	body, err := fetch()
	if err != nil {
		return "", "", false
	}
	tag, url, err = ParseLatest(body)
	if err != nil || !Newer(current, tag) {
		return "", "", false
	}
	return tag, url, true
}
