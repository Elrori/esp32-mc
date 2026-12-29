#!/usr/bin/env bash
# Compare current RGB565 and reciprocal depth against an earlier renderer.
# Run from a Git checkout containing the selected revision.
set -eu
base=${1:-94302f74d9a978096ab1cdd8197b26983d99a2a3}
mkdir -p out
git show "$base:main/voxel.h" > out/voxel.h
git show "$base:main/render.c" > out/previous.c
gcc -std=c11 -O2 -Imain -Dtextures_init=reference_init -Drender=reference -Dtarget_face=old_target_face \
    -Dheld_block=old_held_block -Dfragments=old_fragments -Dwater_tick=old_water_tick -Dmarker=old_marker -Ddaylight=old_daylight -Dtextures_load=old_load \
    -c out/previous.c -o out/previous.o
gcc -std=c11 -O2 -Imain main/world.c main/render.c tests/compare-render.c \
    out/previous.o -lm -o out/compare
out/compare
