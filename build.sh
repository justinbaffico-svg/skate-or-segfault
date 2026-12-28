#!/bin/bash
# Builds both sites from one engine. dist/index.html is the full version, dist-mobile/index.html the phone version.
# Each is one self-contained file (game, wasm, fonts, styles). Usage: ./build.sh [debug]
set -e; cd "$(dirname "$0")"; ROOT="$PWD"
if [ ! -x .toolchain/emsdk/upstream/emscripten/em++ ]; then echo "Installing Emscripten into .toolchain (one time, ~1.5 GB)"; mkdir -p .toolchain; [ -d .toolchain/emsdk ] || git clone --depth 1 https://github.com/emscripten-core/emsdk.git .toolchain/emsdk; (cd .toolchain/emsdk && ./emsdk install latest && ./emsdk activate latest); fi
export EM_CONFIG="$ROOT/.toolchain/emsdk/.emscripten"; OPT="-O3 -flto"; [ "$1" = debug ] && OPT="-O1 -g2 -sASSERTIONS=2 -sGL_ASSERTIONS=1"
mkdir -p dist dist-mobile build
compile() {   # compile <output> [extra flags]
  local out="$1"; shift
  .toolchain/emsdk/upstream/emscripten/em++ src/main.cpp "$@" -std=c++20 $OPT -msimd128 -fno-exceptions -fno-rtti -ffast-math -fno-finite-math-only -Wall -Wno-unused -Wno-missing-braces \
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sINITIAL_MEMORY=50331648 -sALLOW_MEMORY_GROWTH=0 -sSTACK_SIZE=1048576 -sENVIRONMENT=web -sSINGLE_FILE=1 -sSINGLE_FILE_BINARY_ENCODE=0 -sMODULARIZE=1 -sEXPORT_NAME=createGame -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,UTF8ToString --no-entry -o "$out"
}
compile build/game.js; compile build/game-mobile.js -DMOBILE       # MOBILE only changes the camera, so turns match across both
python3 web/pack.py; ls -lh dist/index.html dist-mobile/index.html | awk '{print $NF, $5}'
