#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
export TMPDIR="$PWD/tmp/" ZIG_GLOBAL_CACHE_DIR="$PWD/tmp/zig-global" ZIG_LOCAL_CACHE_DIR="$PWD/tmp/zig-local"
[[ "$WINEPREFIX" == "$PWD/tmp/wineprofile" ]]
"${ZIG:-tools/zig/zig}" c++ -target x86_64-windows-gnu -O2 -s -fno-exceptions -fno-rtti tests/lifecycle.cpp -o build/lifecycle.exe -lshell32 -luser32
PURRSOR_DISPOSABLE_TEST=yes wine build/lifecycle.exe
