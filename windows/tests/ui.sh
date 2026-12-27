#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
export TMPDIR="$PWD/tmp/" ZIG_GLOBAL_CACHE_DIR="$PWD/tmp/zig-global" ZIG_LOCAL_CACHE_DIR="$PWD/tmp/zig-local"
"${ZIG:-tools/zig/zig}" c++ -target x86_64-windows-gnu -std=c++17 -O2 -UNDEBUG -s -municode -Wl,--subsystem,windows -fno-exceptions -fno-rtti tests/ui.cpp build/pet.res -o build/ui.exe -lgdiplus -lshlwapi -lshell32 -lole32 -luuid -lcomctl32 -lwinmm -lgdi32 -luser32 -lshcore -lcomdlg32
wine build/ui.exe
