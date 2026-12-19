#!/bin/sh
# Builds and tests from WSL with the CMake that ships with Visual Studio.
set -e
cd "$(dirname "$0")/.."
config="${1:-Release}"
bin="/mnt/c/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin"
[ -f build/CMakeCache.txt ] || "$bin/cmake.exe" -S . -B build -G "Visual Studio 18 2026" -A x64 -T version=14.51
"$bin/cmake.exe" --build build --config "$config" --parallel -- -v:minimal -nologo
"$bin/ctest.exe" --test-dir build -C "$config" --output-on-failure --parallel 3
