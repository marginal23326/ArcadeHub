#!/usr/bin/env bash
# Builds and starts the PC version on Windows. Run it in the "MSYS2 UCRT64"
# shell (https://www.msys2.org), from anywhere inside the repo.
set -e
cd "$(dirname "$0")/.."
pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,SDL2}
cmake -S app/src/main/cpp -B build/desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop
./build/desktop/ArcadeHub.exe
