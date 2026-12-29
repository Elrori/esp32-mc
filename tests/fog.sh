#!/usr/bin/env bash
# Keep the production lighting and geometry. Only disable fog bank selection.
set -eu
mkdir -p out
dir=$(mktemp -d out/fog.XXXXXXXX)
trap 'rm -rf "$dir"' EXIT
gcc -std=c11 -O2 -Imain main/world.c main/render.c tests/fog.c -lm -o "$dir/test"
"$dir/test"
