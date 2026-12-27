#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ "$WINEPREFIX" == "$PWD/tmp/wineprofile" ]]
userdir="$WINEPREFIX/drive_c/users/$USER/AppData"
app="$userdir/Local/Programs/Purrsor"
link="$userdir/Roaming/Microsoft/Windows/Start Menu/Programs/Purrsor.lnk"
echo "Installing into isolated test prefix"
wine dist/Purrsor-1.3.1.3-Windows-x64-Setup.exe /S > tmp/installer.log 2>&1
[[ -s "$app/Purrsor.exe" && -s "$app/Uninstall.exe" && -s "$link" ]]
cmp "$app/Purrsor.exe" build/Purrsor.exe
echo "PASS installed binary and Start menu shortcut"
wine "$app/Purrsor.exe" --self-test > tmp/installed-test.log 2>&1
echo "PASS all frames, panels in English and Chinese, and layered window"
wine "$app/Uninstall.exe" /S > tmp/uninstaller.log 2>&1
for i in {1..35}; do
    if [[ ! -e "$app/Purrsor.exe" && ! -e "$link" && ! -e "$app/Uninstall.exe" ]]; then
        echo "PASS uninstalled and removed shortcut"
        exit 0
    fi
    sleep 1
done
echo "Uninstall verification failed"; exit 1
