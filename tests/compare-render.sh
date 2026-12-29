#!/usr/bin/env bash
# Compare current RGB565 and reciprocal depth against an earlier renderer.
# Run from a Git checkout containing the selected revision.
set -eu
base=${1:-e9868a353d88b6dc7af212314669c91ffc7a4b42}
mkdir -p out
git show "$base:main/voxel.h" > out/voxel.h
git show "$base:main/render.c" > out/previous.c
gcc -std=c11 -O2 -Imain -Dtextures_init=reference_init -Drender=reference \
    -c out/previous.c -o out/previous.o
gcc -std=c11 -O2 -Imain main/world.c main/render.c tests/compare-render.c \
    out/previous.o -lm -o out/compare
out/compare
