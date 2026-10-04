#!/usr/bin/env bash
# build_release.sh — Run from the project root:
#   bash build_release.sh
#
# Prerequisites (all in WSL):
#   goversioninfo  — go install github.com/josephspurrier/goversioninfo/cmd/goversioninfo@latest
#   zip
#   gh CLI         — authenticated as opn-build
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GO=/home/fcapuz/go-sdk/go/bin/go
GVI=/home/fcapuz/go/bin/goversioninfo

# 1. Read version from main.go
VERSION=$(grep -oP 'const Version = "\K[^"]+' "$ROOT/cmd/openalive/main.go")
echo ""
echo "==> Building OpenAlive v$VERSION"
echo ""

# 2. goversioninfo — regenerate .syso with updated version metadata
echo "[1/4] goversioninfo..."
"$GVI" \
    -manifest "$ROOT/assets/app.manifest" \
    -icon "$ROOT/assets/icon.ico" \
    -o "$ROOT/cmd/openalive/resource_windows_amd64.syso" \
    "$ROOT/assets/versioninfo.json"
echo "    resource_windows_amd64.syso OK"

# 3. go build (cross-compile for Windows from WSL)
echo "[2/4] go build..."
CGO_ENABLED=0 GOOS=windows GOARCH=amd64 "$GO" build \
    -ldflags="-H=windowsgui -s -w" -trimpath \
    -o "$ROOT/build/OpenAlive.exe" \
    "$ROOT/cmd/openalive/"
echo "    build/OpenAlive.exe OK"

# 4. Portable zip (just the standalone exe — config.json is created next to it on first run)
echo "[3/4] Portable zip..."
RELEASE_DIR="$ROOT/Releases/$VERSION"
mkdir -p "$RELEASE_DIR"
PORTABLE_ZIP="$RELEASE_DIR/OpenAlive_Portable_v${VERSION}.zip"
rm -f "$PORTABLE_ZIP"
(cd "$ROOT/build" && zip -j "$PORTABLE_ZIP" OpenAlive.exe)
echo "    Releases/$VERSION/OpenAlive_Portable_v${VERSION}.zip OK"

# 5. SHA-256 checksum, published next to the zip so downloads can be verified
echo "[4/4] SHA-256..."
(cd "$RELEASE_DIR" && sha256sum "OpenAlive_Portable_v${VERSION}.zip" > "OpenAlive_Portable_v${VERSION}.zip.sha256")
echo "    $(cat "$RELEASE_DIR/OpenAlive_Portable_v${VERSION}.zip.sha256")"

# 6. GitHub release (optional)
echo ""
read -rp "Create GitHub release v$VERSION on opn-build/OpenAlive? (y/N) " answer
if [[ "$answer" =~ ^[Yy]$ ]]; then
    gh release create "v$VERSION" \
        "$RELEASE_DIR/OpenAlive_Portable_v$VERSION.zip" \
        "$RELEASE_DIR/OpenAlive_Portable_v$VERSION.zip.sha256" \
        --repo opn-build/OpenAlive \
        --title "OpenAlive v$VERSION" \
        --notes "See README.md Changelog for details."
    echo "    GitHub release v$VERSION created."
else
    echo "    Skipped GitHub release."
fi

echo ""
echo "==> Done! Portable zip at Releases/$VERSION/OpenAlive_Portable_v${VERSION}.zip"
