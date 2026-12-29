#!/usr/bin/env bash
# Keep the production lighting and geometry. Only disable fog bank selection.
set -eu
mkdir -p out
dir=$(mktemp -d out/fog.XXXXXXXX)
trap 'rm -rf "$dir"' EXIT
grep -Fq 'if (!bank && z0>19.f)' main/render.c
sed '/if (!bank \&\& z0>19.f)/d' main/render.c >"$dir/render.c"
gcc -std=c11 -O2 -Imain -Dtextures_init=clear_init -Drender=clear_render \
    -Dtarget_face=clear_target -Dheld_block=clear_block -Dfragments=clear_fragments \
    -Dwater_tick=clear_water -Dmarker=clear_marker -Ddaylight=clear_light \
    -Dtextures_load=clear_load -c "$dir/render.c" -o "$dir/render.o"
gcc -std=c11 -O2 -Imain main/world.c main/render.c tests/fog.c "$dir/render.o" -lm -o "$dir/test"
"$dir/test"
