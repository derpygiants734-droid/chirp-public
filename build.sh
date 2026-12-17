#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p Builds
python3 assets.py
cd Application
{ echo libsodium; cat ../.deps/libsodium-1.0.21/LICENSE; echo miniaudio; tail -n 49 ../.deps/miniaudio.h; echo stb_vorbis; tail -n 44 ../.deps/stb_vorbis.c; } > LICENSES.txt
echo '1 ICON "board.ico"' > board.rc
x86_64-w64-mingw32-windres board.rc -O coff -o board.res
if [ ! -f audio.o ] || [ audio.c -nt audio.o ] || [ ../.deps/miniaudio.h -nt audio.o ] || [ ../.deps/stb_vorbis.c -nt audio.o ]; then
 x86_64-w64-mingw32-gcc-posix -Os -DNDEBUG -I../.deps -ffunction-sections -fdata-sections -c audio.c -o audio.o
fi
x86_64-w64-mingw32-g++-posix -std=c++17 -Os -s -static -municode -DUNICODE -mwindows main.cpp board.res audio.o -o ChirpCircle.exe -DSODIUM_STATIC -I../.deps/libsodium-1.0.21/src/libsodium/include ../.deps/libsodium-1.0.21/src/libsodium/.libs/libsodium.a -Wl,--gc-sections -lws2_32 -liphlpapi -lgdiplus -lwinmm -lbcrypt -lcomdlg32 -lgdi32 -lshell32 -lole32 -luuid -lwininet
cd ..
makensis -V2 Installer/setup.nsi
cd Builds
sha256sum *.exe > SHA256SUMS
