#!/usr/bin/env bash
# Construit le simulateur PC de l'interface Kindle 4 (Windows, MinGW + FreeType de .tools).
# Usage : bash kindle/ui/build-sim.sh   puis   ./kindle/ui/build/k4ui-sim.exe
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export PATH="$ROOT/.tools/mingw/mingw64/bin:$PATH"
FT="$ROOT/.tools/freetype/install"
PNG="$ROOT/.tools/png/install"
SRC="$ROOT/kindle/ui/src"
OUT="$ROOT/kindle/ui/build"
mkdir -p "$OUT"
gcc -O2 -Wall -Wextra -I"$FT/include/freetype2" -I"$PNG/include" -I"$SRC" \
  "$SRC/gfx.c" "$SRC/lang.c" "$SRC/epub.c" "$SRC/app.c" "$SRC/main_sim.c" \
  "$FT/lib/libfreetype.a" "$PNG/lib/libpng.a" "$PNG/lib/libz.a" \
  -lgdi32 -luser32 -lwinhttp -lwindowscodecs -lole32 -o "$OUT/k4ui-sim.exe"
echo "built: kindle/ui/build/k4ui-sim.exe"
