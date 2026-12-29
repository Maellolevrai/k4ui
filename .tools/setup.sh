#!/usr/bin/env bash
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p .tools/downloads .tools/armlinux .tools/freetype .tools/mbedtls .tools/zlib
curl -fL --retry 3 -s -o .tools/downloads/armlinux.zip "https://developer.arm.com/-/media/Files/downloads/gnu/13.2.rel1/binrel/arm-gnu-toolchain-13.2.rel1-mingw-w64-i686-arm-none-linux-gnueabihf.zip" &
curl -sSL -o .tools/downloads/mbedtls.zip https://github.com/Mbed-TLS/mbedtls/archive/refs/tags/mbedtls-2.28.8.zip &
curl -sSL -o .tools/downloads/freetype.tar.gz https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.gz &
curl -sSL -o .tools/downloads/zlib131.tar.gz https://github.com/madler/zlib/archive/refs/tags/v1.3.1.tar.gz &
wait
unzip -q -o .tools/downloads/armlinux.zip -d .tools/armlinux
unzip -q -o .tools/downloads/mbedtls.zip -d .tools/mbedtls
tar xzf .tools/downloads/freetype.tar.gz -C .tools/freetype --strip-components=1
tar xzf .tools/downloads/zlib131.tar.gz -C .tools/zlib --strip-components=1
echo UNPACK_OK
mv .tools/armlinux/arm-gnu-toolchain-13.2.Rel1-mingw-w64-i686-arm-none-linux-gnueabihf/* .tools/armlinux/
export PATH="$ROOT/.tools/armlinux/bin:$PATH"
ZL=.tools/zlib; mkdir -p $ZL/arm-obj $ZL/arm
for f in adler32 crc32 deflate infback inffast inflate inftrees trees uncompr compress zutil; do arm-none-linux-gnueabihf-gcc -O2 -I$ZL -c $ZL/$f.c -o $ZL/arm-obj/$f.o; done
arm-none-linux-gnueabihf-ar rcs $ZL/arm/libz.a $ZL/arm-obj/*.o
SRC=.tools/freetype; OUT=$SRC/arm; mkdir -p $SRC/arm-obj $OUT/lib $OUT/include/freetype2
UNITS="src/base/ftsystem.c src/base/ftinit.c src/base/ftdebug.c src/base/ftbase.c src/sfnt/sfnt.c src/truetype/truetype.c src/smooth/smooth.c src/raster/raster.c src/autofit/autofit.c src/psaux/psaux.c src/psnames/psnames.c src/pshinter/pshinter.c src/cff/cff.c src/type1/type1.c src/gzip/ftgzip.c src/lzw/ftlzw.c src/bzip2/ftbzip2.c src/base/ftbitmap.c src/base/ftmm.c src/sdf/sdf.c src/svg/svg.c src/cid/type1cid.c src/pfr/pfr.c src/type42/type42.c src/winfonts/winfnt.c src/pcf/pcf.c src/bdf/bdf.c"
for unit in $UNITS; do arm-none-linux-gnueabihf-gcc -O2 -DFT2_BUILD_LIBRARY -I"$SRC/include" -c "$SRC/$unit" -o "$SRC/arm-obj/$(basename "$unit" .c).o"; done
arm-none-linux-gnueabihf-ar rcs "$OUT/lib/libfreetype.a" "$SRC"/arm-obj/*.o
cp "$SRC/include/ft2build.h" "$OUT/include/freetype2/"
cp -R "$SRC/include/freetype" "$OUT/include/freetype2/"
cp -R "$SRC/include/freetype" "$OUT/include/"
MB=.tools/mbedtls/mbedtls-mbedtls-2.28.8; mkdir -p $MB/arm-obj
for f in $MB/library/*.c; do b=$(basename "$f" .c); case "$b" in net_winsock|timing_alt|bignum_alt|aesni|aesce|padlock|bn_mul|ecp_alt|psa_crypto*) continue;; esac; arm-none-linux-gnueabihf-gcc -O2 -I$MB/include -I$MB/library -c "$f" -o "$MB/arm-obj/$b.o"; done
arm-none-linux-gnueabihf-ar rcs $MB/libmbedtls.a $MB/arm-obj/*.o
echo LIBS_OK
bash kindle/ui/build-kindle.sh > /tmp/kbuild.log 2>&1
echo "BUILD_RC=$?"
md5sum kindle/usb/k4ui/bin/k4ui
