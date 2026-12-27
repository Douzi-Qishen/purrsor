#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p tmp build dist
export TMPDIR="$PWD/tmp/" ZIG_GLOBAL_CACHE_DIR="$PWD/tmp/zig-global" ZIG_LOCAL_CACHE_DIR="$PWD/tmp/zig-local"
ZIG="${ZIG:-tools/zig/zig}"
python3 src/resources.py
"$ZIG" c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -municode -Wl,--subsystem,windows -fno-exceptions -fno-rtti -Wall -Wextra -Wno-missing-field-initializers src/purrsor.cpp build/pet.res -o build/Purrsor.exe -lgdiplus -lshlwapi -lshell32 -lole32 -luuid -lcomctl32 -lwinmm -lgdi32 -luser32 -lshcore -lcomdlg32
