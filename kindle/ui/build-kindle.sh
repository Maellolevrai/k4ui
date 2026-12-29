#!/usr/bin/env bash
# Construit le binaire ARM Linux statique k4ui pour la Kindle 4.
# Prérequis (dans .tools/, non versionnés) : toolchain arm-none-linux-gnueabihf,
# FreeType ARM statique (.tools/freetype/arm/lib/libfreetype.a) et
# mbedTLS 2.28.8 ARM statique (.tools/mbedtls/mbedtls-mbedtls-2.28.8/libmbedtls.a).
# Usage : bash kindle/ui/build-kindle.sh  ->  kindle/ui/build-kindle/k4ui
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BIN="$ROOT/.tools/armlinux/bin"
CC="$BIN/arm-none-linux-gnueabihf-gcc.exe"
[ -x "$CC" ] || CC="$BIN/arm-none-linux-gnueabihf-gcc"
STRIP="$BIN/arm-none-linux-gnueabihf-strip.exe"
[ -x "$STRIP" ] || STRIP="$BIN/arm-none-linux-gnueabihf-strip"
FT="$ROOT/.tools/freetype/arm"
MB="$ROOT/.tools/mbedtls/mbedtls-mbedtls-2.28.8"
ZL="$ROOT/.tools/zlib"
SRC="$ROOT/kindle/ui/src"
OUT="$ROOT/kindle/ui/build-kindle"
mkdir -p "$OUT"
"$CC" -O2 -Wall -Wextra -std=gnu11 -static \
  -I"$SRC" -I"$FT/include/freetype2" -I"$MB/include" -I"$ZL" \
  "$SRC/gfx.c" "$SRC/lang.c" "$SRC/epub.c" "$SRC/app.c" "$SRC/main_kindle.c" \
  "$FT/lib/libfreetype.a" "$MB/libmbedtls.a" "$ZL/arm/libz.a" \
  -lm -lpthread -o "$OUT/k4ui"
"$STRIP" "$OUT/k4ui"
# Copie dans le paquet USB (kindle/usb/k4ui -> /mnt/us/k4ui sur la Kindle).
mkdir -p "$ROOT/kindle/usb/k4ui/bin"
cp -f "$OUT/k4ui" "$ROOT/kindle/usb/k4ui/bin/k4ui"
chmod 755 "$OUT/k4ui" "$ROOT/kindle/usb/k4ui/bin/k4ui" 2>/dev/null || true
ls -l "$OUT/k4ui" "$ROOT/kindle/usb/k4ui/bin/k4ui"
