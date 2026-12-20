#!/bin/sh
# Build the engine's C checks for a foreign architecture and run them under
# qemu-user: native binding parity, TDB, precession, satellite frames and
# concurrency. Usage: cross-check.sh TRIPLE QEMU PACK
#   s390x-linux-gnu qemu-s390x     (64-bit big-endian)
#   arm-linux-gnueabihf qemu-arm   (32-bit little-endian)
set -eu
triple=$1 qemu=$2 pack=$3
out=cross-$triple
mkdir -p "$out"
sources=$(sed -n '/set(ENGINE_SOURCES/,/)/p' CMakeLists.txt | tr ' ' '\n' | grep '^src/.*\.c' | tr -d ')')
for f in $sources; do
  "$triple-gcc" -O2 -std=c99 -D_POSIX_C_SOURCE=200809L -Iinclude -Isrc -c "$f" -o "$out/$(basename "$f" .c).o"
done
for t in parity_native tdb precession sat_frames concurrency; do
  "$triple-gcc" -O2 -std=c99 -D_POSIX_C_SOURCE=200809L -static -Iinclude -Isrc \
    "tests/check_$t.c" "$out"/*.o -lm -lpthread -o "$out/$t"
done
"$qemu" "$out/parity_native" "$pack" tests/binding_parity.tsv
for t in tdb precession sat_frames concurrency; do
  VISHWAMITRA_VEDH_DATA=$pack "$qemu" "$out/$t"
done
