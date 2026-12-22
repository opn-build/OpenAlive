#!/bin/sh
# Builds, tests and leaves the package of the Microsoft Store (ADR 0029) in
# Releases/<version>. It publishes nothing. The package is not signed: the Store does it.
#   package_store.sh [--no-build]   with the executable that is already built
# The identity in the manifest is the one of Partner Center, Product identity.
set -e
cd "$(dirname "$0")/.."
part() { sed -n "s/^#define OA_VERSION_$1 //p" core/version.h | tr -d '\r'; }
version="$(part MAJOR).$(part MINOR).$(part PATCH)"
[ "$1" = "--no-build" ] || sh tools/build.sh Release
kit="/mnt/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64"
layout="$PWD/build/store"
out="$PWD/../Releases/$version"
rm -rf "$layout"
mkdir -p "$layout" "$out"
cp build/app/Release/OpenAlive.exe "$layout/"
cp -r ../installer/msix/Assets "$layout/"
sed "s/@VERSION@/$version.0/" ../installer/msix/AppxManifest.xml > "$layout/AppxManifest.xml"
config="$(wslpath -w "$PWD/build")\\priconfig.xml"
root="$(wslpath -w "$layout")"
"$kit/makepri.exe" createconfig /cf "$config" /dq en-US /o > /dev/null
# One index for everything: the package has no resource packages next to it.
sed -i '/<packaging>/,/<\/packaging>/d' build/priconfig.xml
"$kit/makepri.exe" new /pr "$root" /cf "$config" /mn "$root\\AppxManifest.xml" /of "$root\\resources.pri" /o > /dev/null
package="OpenAlive_Store_v$version.msix"
"$kit/makeappx.exe" pack /o /h SHA256 /d "$root" /p "$(wslpath -w "$out")\\$package" > "$PWD/build/makeappx.log" || {
  cat "$PWD/build/makeappx.log"
  exit 1
}
ls -l "$out/$package"
