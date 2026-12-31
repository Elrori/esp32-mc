#!/usr/bin/env bash
set -eu
mkdir -p out
gcc -std=c11 -O2 -DPREVIEW -Imain main/{world,player,frontier,survival,render}.c tests/flow.c -lm -o out/preview-flow
fixture=$(mktemp -d out/basin.XXXXXXXX)
trap 'rm -rf "$fixture"' EXIT
root=$PWD
mkdir "$fixture/out"
(cd "$fixture" && "$root/out/preview-flow")
ffmpeg -loglevel error -y -filter_complex_threads 1 -framerate 4 -i "$fixture/out/flow-%02d.ppm" \
    -filter_complex 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' -loop 0 out/flow.gif
