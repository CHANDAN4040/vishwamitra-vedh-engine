#!/bin/sh
# Build vishwamitra_vedh.wasm (WASI reactor) with zig (pip install ziglang)
# and make the Lite data pack (23.5 MB; High Precision is 134 MB, too large
# for a browser download).
set -e
cd "$(dirname "$0")"
ROOT=../..
python3 "$ROOT/tools/generate_bindings.py"
python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -O2 -fvisibility=hidden \
  -I"$ROOT/include" -I"$ROOT/src" \
  "$ROOT/src/ephemeris.c" "$ROOT/src/events.c" "$ROOT/src/stars.c" "$ROOT/src/objects.c" \
  "$ROOT/src/sky.c" "$ROOT/src/calendar.c" "$ROOT/src/houses.c" "$ROOT/src/orbits.c" \
  "$ROOT/src/astro.c" "$ROOT/src/data.c" "$ROOT/src/calc.c" "$ROOT/src/timecoord.c" \
  "$ROOT/src/minor.c" "$ROOT/src/longterm.c" "$ROOT/src/panchang.c" "$ROOT/src/varga.c" "$ROOT/src/dasha.c" "$ROOT/src/shadbala.c" "$ROOT/src/suryasiddhanta.c" "$ROOT/src/satellite.c" "$ROOT/src/festival.c" "$ROOT/src/sha256.c" "$ROOT/src/mutual.c" "$ROOT/src/meteors.c" "$ROOT/src/eop.c" "$ROOT/src/earth.c" "$ROOT/src/uncertainty.c" "$ROOT/src/batch.c" "$ROOT/src/fallback.c" "$ROOT/src/analytic_moon.c" "$ROOT/src/analytic_planets.c" "$ROOT/src/chakra.c" "$ROOT/src/jaimini.c" "$ROOT/src/yogas.c" "$ROOT/src/tajik.c" "$ROOT/src/yoga.c" "$ROOT/src/muhurta_search.c" "$ROOT/src/kp.c" "$ROOT/src/vimshopaka.c" "$ROOT/src/gochar.c" "$ROOT/src/naming.c" "$ROOT/src/json.c" "$ROOT/src/lagnas.c" "$ROOT/src/avastha.c" "$ROOT/src/kalachakra.c" "$ROOT/src/tajik2.c" "$ROOT/src/spk.c" "$ROOT/src/lal_kitab.c" \
  -Wl,--export-dynamic -Wl,--export=malloc -Wl,--export=free -o vishwamitra_vedh.wasm
python3 "$ROOT/tools/make_data_pack.py" "$ROOT/data" vishwamitra-vedh-de440.vvd --lite
