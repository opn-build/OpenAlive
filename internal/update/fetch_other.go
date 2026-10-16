//go:build !windows

package update

import "errors"

// Fetch is unavailable off Windows; the app itself is Windows-only.
func Fetch(userAgent string) ([]byte, error) {
	return nil, errors.New("update: not supported on this platform")
}
