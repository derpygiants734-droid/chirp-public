#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p .deps
cd .deps
curl -fsSLO https://raw.githubusercontent.com/mackron/miniaudio/0.11.23/miniaudio.h
curl -fsSLO https://raw.githubusercontent.com/nothings/stb/master/stb_vorbis.c
curl -fSLO https://download.libsodium.org/libsodium/releases/libsodium-1.0.21.tar.gz
sha256sum -c <<'EOF'
7e4f3f13c8fe66df2080ac3dd12a89193e3c2463cb7f067c798abd7331cd8ee6  miniaudio.h
97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764  stb_vorbis.c
9e4285c7a419e82dedb0be63a72eea357d6943bc3e28e6735bf600dd4883feaf  libsodium-1.0.21.tar.gz
EOF
tar xf libsodium-1.0.21.tar.gz
export CFLAGS='-Os -ffunction-sections -fdata-sections'
cd libsodium-1.0.21
./configure --host=x86_64-w64-mingw32 --disable-shared --enable-static --enable-minimal
make -j4
