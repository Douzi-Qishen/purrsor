#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export TMPDIR="$PWD/tmp/"
export NSISDIR="${NSISDIR:-$PWD/tools/makensis/3.13/share/nsis}"
"${MAKENSIS:-tools/makensis/3.13/bin/makensis}" -V2 -INPUTCHARSET UTF8 src/install.nsi
