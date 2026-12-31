#!/usr/bin/env bash
# Export actual C renderer frames. No smoothing or interpolated frames.
set -eu
mkdir -p out
gcc -std=c11 -O2 -Wall -Wextra -Werror -DPREVIEW -Imain \
    main/world.c main/player.c main/render.c main/survival.c main/output.c tests/strike.c -lm -o out/strike
out/strike
ffmpeg -loglevel error -y -filter_complex_threads 1 \
    -framerate 25 -i out/strike120-%03d.ppm -framerate 25 -i out/strike160-%03d.ppm \
    -filter_complex '[0:v]pad=244:240:0:0:0x142032[left];[left][1:v]hstack,split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none' \
    -loop 0 out/strike.gif
