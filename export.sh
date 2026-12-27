#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p tmp assets build
export TMPDIR=./tmp/
mac="${1:-../猫咪光标本地编译/purrsor}"
kit="$mac/.build/arm64/release"
swiftc -O -target arm64-apple-macosx14.0 -module-cache-path "$PWD/tmp/clang" -I "$kit" "$kit/CatKit.o" src/export.swift -o build/export
cp "$mac/LICENSE" LICENSE
for sound in meow purr-soft; do
  afconvert -f WAVE -d LEI16@22050 -c 1 "$mac/Sources/CatKit/Sounds/$sound.m4a" "assets/$sound.wav"
done
build/export
