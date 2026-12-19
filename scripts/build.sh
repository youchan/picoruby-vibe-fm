#!/bin/sh
# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# Builds PicoRuby (the mruby/c VM) + app/ as one VIBE FM firmware for wasm32-freestanding:
#
#   sh scripts/build.sh [main.rb]   ->  build/picoruby-vibe-fm.wasm (+ .json, .zip); main.rb defaults to app/main.rb
#
# Needs Zig 0.13.0 (`zig` on PATH, ZIG=..., or pip's ziglang via scripts/zig) and Ruby (mruby/c's
# autogen headers, and a host mrbc built from vendor/picoruby on first use).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
ID=picoruby-vibe-fm
SDK=vendor/vibe-fm-sdk
PRB=vendor/picoruby
MRUBYC=$PRB/mrbgems/picoruby-mrubyc/lib/mrubyc
if [ -z "$ZIG" ]; then
  if command -v zig >/dev/null 2>&1; then ZIG=zig; else ZIG="$ROOT/scripts/zig"; fi
fi

# host mrbc (Prism) from vendor/picoruby: build/host/bin/mrbc there
MRBC="${MRBC:-$PRB/build/host/bin/mrbc}"
if [ ! -x "$MRBC" ]; then
  echo "-- building host mrbc (vendor/picoruby, build_config/mrbc.rb)"
  (cd "$PRB" && MRUBY_CONFIG=build_config/mrbc.rb rake -j8 >/dev/null)
fi

# mruby/c's generated tables (gitignored in mruby/c, so the submodule stays clean)
if [ ! -f "$MRUBYC/src/_autogen_builtin_symbol.h" ]; then
  echo "-- generating mruby/c autogen headers"
  make -s -C "$MRUBYC/src" autogen >/dev/null
fi

O=build/obj; rm -rf "$O"; mkdir -p "$O"
MAIN_RB="${1:-app/main.rb}"
echo "-- compiling $MAIN_RB"
"$MRBC" -Bmain_rb -o "$O/main_rb.c" "$MAIN_RB"

# mrbgems: their C (src/*.c, ports/common/*.c, ports/vibe/*.c), include/ and mrblib/*.rb (one C array each:
# pvf_mrblib_<name>). picoruby-psg also takes PicoRuby's engine (unchanged) and only its board-free mrblib.
GEMS="vibe synth vocoder psg mixer"
GEM_SRC=""; GEM_INC=""; PSG_UP=$PRB/mrbgems/picoruby-psg
for g in $GEMS; do
  d=mrbgems/picoruby-$g
  GEM_INC="$GEM_INC -I$d/include"
  for f in "$d"/src/*.c "$d"/ports/common/*.c "$d"/ports/vibe/*.c; do [ -f "$f" ] && GEM_SRC="$GEM_SRC $f"; done
  RB=$(ls "$d"/mrblib/*.rb 2>/dev/null || true)
  if [ "$g" = psg ]; then
    GEM_INC="$GEM_INC -I$PSG_UP/include"
    GEM_SRC="$GEM_SRC $PSG_UP/ports/common/psg.c"
    RB="$d/mrblib/driver.rb $d/mrblib/driver_board.rb $d/mrblib/prs.rb $d/mrblib/sound.rb $d/mrblib/source.rb"   # (Synth needs midibase)
  fi
  if [ -n "$RB" ]; then
    "$MRBC" -Bpvf_mrblib_$g -o "$O/mrblib_$g.c" $RB
    GEM_SRC="$GEM_SRC $O/mrblib_$g.c"
  fi
done

CFLAGS="-target wasm32-freestanding -O2 -fno-builtin-memset -matomics -mbulk-memory -Wall -Wno-unused-function"
DEFS="-DPICORB_VM_MRUBYC -DMAX_SYMBOLS_COUNT=2000 -DMRBC_ALLOC_FLI_BIT_WIDTH=15 -include mrbgems/picoruby-psg/include/psg_vibe_config.h -DMRBC_USE_MATH=0 -DMRBC_REQUIRE_32BIT_ALIGNMENT=1"
INC="-Iport/vibe -Iport/vibe/freestanding -I$MRUBYC/src -I$SDK/sdk/include -I$SDK/sdk/src $GEM_INC"

echo "-- compiling mruby/c, port/vibe, the SDK"
for f in $(ls "$MRUBYC"/src/*.c | grep -v '/rrt0\.c$') port/vibe/*.c $GEM_SRC "$O/main_rb.c" $SDK/sdk/src/vibe_sdk.c $SDK/sdk/src/vibe_font.c; do
  case "$f" in "$PSG_UP"/*) obj="$O/psg_engine.o" ;; *) obj="$O/$(basename "$f" .c).o" ;; esac
  "$ZIG" cc $CFLAGS $DEFS $INC -c -o "$obj" "$f"
done

echo "-- linking"
mkdir -p build
"$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "build/$ID.wasm" "$O"/*.o
echo "built build/$ID.wasm ($(( $(wc -c < "build/$ID.wasm") / 1024 )) KB)"

cp app/firmware.json "build/$ID.json"
rm -f "build/$ID.png"; [ -f app/icon.png ] && cp app/icon.png "build/$ID.png"
rm -f "build/$ID.zip"
if command -v zip >/dev/null 2>&1; then
  (cd build && zip -q "$ID.zip" "$ID.wasm" "$ID.json" $( [ -f "$ID.png" ] && echo "$ID.png" ))
  echo "packed build/$ID.zip"
fi
