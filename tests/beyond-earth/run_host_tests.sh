#!/bin/sh
# Runs the simulation, screen and pixel-art tests on a PC (gcc). No device needed.
set -e
cd "$(dirname "$0")"
OUT=${TMPDIR:-/tmp}/beyond-earth-tests
mkdir -p "$OUT"
CC="gcc -O1 -g -Wall -Wno-format-truncation -fsanitize=address,undefined -I../../main -lm"
$CC ../../main/be_sim.c ../../main/be_era.c ../../main/be_rival.c ../../main/be_age.c test_sim.c -o "$OUT/test_sim"
$CC ../../main/be_sim.c ../../main/be_era.c ../../main/be_rival.c ../../main/be_age.c ../../main/be_view.c ../../main/be_art.c test_view.c -o "$OUT/test_view"
$CC ../../main/be_sim.c ../../main/be_era.c ../../main/be_rival.c ../../main/be_age.c ../../main/be_view.c ../../main/be_art.c test_art.c -o "$OUT/test_art"
"$OUT/test_sim"
"$OUT/test_view"
"$OUT/test_art"
$CC ../../main/be_sim.c ../../main/be_era.c ../../main/be_rival.c ../../main/be_age.c test_save.c -o "$OUT/test_save"
"$OUT/test_save" worlds-v4.bin worlds-v6.bin
