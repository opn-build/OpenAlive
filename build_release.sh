#!/usr/bin/env bash
# build_release.sh — Run from the project root:
#   bash build_release.sh
#
# Prerequisites (all in WSL):
#   goversioninfo  — go install github.com/josephspurrier/goversioninfo/cmd/goversioninfo@latest
#   zip
#   Inno Setup 6.5+ — installed on Windows at "C:\Program Files (x86)\Inno Setup 6"
#   gh CLI         — with the opn-build account logged in (need not be active)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GO=/home/fcapuz/go-sdk/go/bin/go
GVI=/home/fcapuz/go/bin/goversioninfo
ISCC="/mnt/c/Program Files (x86)/Inno Setup 6/ISCC.exe"

# 1. Read version from main.go
VERSION=$(grep -oP 'const Version = "\K[^"]+' "$ROOT/cmd/openalive/main.go")
echo ""
echo "==> Building OpenAlive v$VERSION"
echo ""

# 2. goversioninfo — regenerate .syso with updated version metadata
echo "[1/5] goversioninfo..."
"$GVI" \
    -manifest "$ROOT/assets/app.manifest" \
    -icon "$ROOT/assets/icon.ico" \
    -o "$ROOT/cmd/openalive/resource_windows_amd64.syso" \
    "$ROOT/assets/versioninfo.json"
echo "    resource_windows_amd64.syso OK"

# 3. go build (cross-compile for Windows from WSL)
#    -s -w drops symbols and DWARF; -gcflags=all=-l disables inlining, which
#    cuts ~550 KB from the exe at no noticeable cost for an app that acts
#    every few seconds.
echo "[2/5] go build..."
CGO_ENABLED=0 GOOS=windows GOARCH=amd64 "$GO" build \
    -ldflags="-H=windowsgui -s -w" -gcflags=all=-l -trimpath \
    -o "$ROOT/build/OpenAlive.exe" \
    "$ROOT/cmd/openalive/"
echo "    build/OpenAlive.exe OK"

# 4. Portable zip (just the standalone exe — config.json is created next to it on first run)
echo "[3/5] Portable zip..."
RELEASE_DIR="$ROOT/Releases/$VERSION"
mkdir -p "$RELEASE_DIR"
PORTABLE_ZIP="$RELEASE_DIR/OpenAlive_Portable_v${VERSION}.zip"
rm -f "$PORTABLE_ZIP"
(cd "$ROOT/build" && zip -9 -j "$PORTABLE_ZIP" OpenAlive.exe)
echo "    Releases/$VERSION/OpenAlive_Portable_v${VERSION}.zip OK"

# 5. Installer (ISCC.exe called from WSL via Windows paths); the language
#    picked in the wizard is written to config.json as the app language.
echo "[4/5] Inno Setup..."
SETUP="OpenAlive_Setup_v${VERSION}.exe"
rm -f "$RELEASE_DIR/$SETUP"
"$ISCC" /Q "/DAppVersion=$VERSION" "/O$(wslpath -w "$RELEASE_DIR")" "$(wslpath -w "$ROOT/installer/setup.iss")"
[ -f "$RELEASE_DIR/$SETUP" ] || { echo "ERROR: installer not found: $RELEASE_DIR/$SETUP"; exit 1; }
echo "    Releases/$VERSION/$SETUP OK"

# 6. SHA-256 checksums, published next to each download so it can be verified
echo "[5/5] SHA-256..."
for f in "OpenAlive_Portable_v${VERSION}.zip" "$SETUP"; do
    (cd "$RELEASE_DIR" && sha256sum "$f" > "$f.sha256")
    echo "    $(cat "$RELEASE_DIR/$f.sha256")"
done

# 7. GitHub release (optional)
echo ""
read -rp "Create GitHub release v$VERSION on opn-build/OpenAlive? (y/N) " answer
if [[ "$answer" =~ ^[Yy]$ ]]; then
    GH_TOKEN="$(gh auth token --user opn-build)" gh release create "v$VERSION" \
        "$RELEASE_DIR/$SETUP" \
        "$RELEASE_DIR/$SETUP.sha256" \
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
echo "==> Done! Releases/$VERSION/: $SETUP and OpenAlive_Portable_v${VERSION}.zip"
