#!/bin/sh
# Runs the Go code of the tag v1.3.0 and records its results for the C++ tests.
# The repository is not changed: the tag is extracted to a temporary folder.
# Usage: make.sh [path to the go command]
set -e
go="${1:-go}"
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$(git -C "$here" rev-parse --show-toplevel)"
git archive -o "$work/tag.tar" v1.3.0 internal go.mod go.sum
cd "$work"
tar xf tag.tar
for package in config schedule engine; do
  cp "$here/go/$package.go.txt" "internal/$package/golden_test.go"
done
# The engine needs an input backend that records instead of moving the mouse.
cp "$here/go/winput.go.txt" internal/winput/winput_other.go
GOLDEN_DIR="$here" TZ=UTC "$go" test -count=1 -run '^TestGolden' ./internal/config ./internal/schedule ./internal/engine
