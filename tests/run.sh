#!/usr/bin/env bash
set -eu
mkdir -p out
flags=(-std=c11 -Wall -Wextra -Werror -O2 -g -Imain -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
gcc "${flags[@]}" main/output.c tests/output.c -o out/test-output
out/test-output
gcc "${flags[@]}" main/world.c main/render.c tests/renderer.c -lm -o out/test-renderer
out/test-renderer
gcc "${flags[@]}" main/world.c main/player.c tests/player.c -lm -o out/test-player
out/test-player
