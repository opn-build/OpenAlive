#!/bin/sh
# Builds, tests and leaves the installer, the portable zip and their SHA-256 in
# Releases/<version>. It publishes nothing. OpenAlive.exe must be closed.
#   package.sh [--no-build]   with the executable that is already built
set -e
cd "$(dirname "$0")/.."
part() { sed -n "s/^#define OA_VERSION_$1 //p" core/version.h | tr -d '\r'; }
version="$(part MAJOR).$(part MINOR).$(part PATCH)"
[ "$1" = "--no-build" ] || sh tools/build.sh Release
exe="$PWD/build/app/Release/OpenAlive.exe"
out="$PWD/../Releases/$version"
mkdir -p "$out"
setup="OpenAlive_Setup_v$version.exe"
zip="OpenAlive_Portable_v$version.zip"
rm -f "$out/$setup" "$out/$zip" "$out/$setup.sha256" "$out/$zip.sha256"
"/mnt/c/Program Files (x86)/Inno Setup 6/ISCC.exe" /Q "/DAppVersion=$version" "/DAppExe=$(wslpath -w "$exe")" \
  "/O$(wslpath -w "$out")" "$(wslpath -w "$PWD/../installer/setup.iss")"
python3 -c 'import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z: z.write(sys.argv[2], "OpenAlive.exe")' "$out/$zip" "$exe"
cd "$out"
for file in "$setup" "$zip"; do sha256sum "$file" > "$file.sha256"; done
ls -l
