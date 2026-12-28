#!/bin/sh
# Packs homebrew-shelf.elf into homebrew-shelf.cia. Needs makerom and bannertool in PATH.
set -e
cd "$(dirname "$0")/.."
bannertool makebanner -i meta/banner.png -a meta/banner.wav -o banner.bnr
bannertool makesmdh -s "Homebrew Shelf" -l "Browse and install 3DS homebrew" -p "Khang" -i meta/icon.png -o icon.icn
makerom -f cia -o homebrew-shelf.cia -elf homebrew-shelf.elf -rsf meta/app.rsf \
    -icon icon.icn -banner banner.bnr -target t -exefslogo \
    -major "${MAJOR:-1}" -minor "${MINOR:-0}" -micro "${MICRO:-0}"
