#!/bin/sh
# Builds the Linux program into build/pac-man, a folder that can be moved anywhere. Needs Blood, clang,
# and the libraries' development files: sudo apt install clang lld libx11-dev libxrender-dev libpulse-dev
set -eu
cd "$(dirname "$0")/.."
out=build/pac-man
mkdir -p "$out"
blood run tools.pack.main -- assets web/assets.bin
blood build desktop.main --release -o "$out/pac-man"
cp web/assets.bin web/icon.png "$out/"
cp -r web/data web/sounds "$out/"
cp scripts/install.sh "$out/install.sh"
echo "Done. Start it with: $out/pac-man"
