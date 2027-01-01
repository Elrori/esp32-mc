#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p out
gcc -std=c11 -O2 -DPREVIEW -Imain main/{world,player,frontier,survival,render}.c tests/hydrology.c -lm -o out/preview-hydrology
fixture=$(mktemp -d out/water.XXXXXXXX)
trap 'rm -rf "$fixture"' EXIT
root=$PWD
(cd "$fixture" && "$root/out/preview-hydrology")
ffmpeg -loglevel error -y -filter_complex_threads 1 -framerate 4 -i "$fixture/frame-%03d.ppm" -filter_complex 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' -loop 0 out/hydrology.gif
