#!/bin/sh
# Builds the game into web/. Needs Blood, and clang and lld for it to link with.
set -eu
cd "$(dirname "$0")/.."
blood run tools.pack.main -- assets web/assets.bin
blood build wasm --cdylib --target wasm32-unknown-unknown --release -o web/pacman.wasm
echo "Done. Start it with: python3 -m http.server --directory web"
