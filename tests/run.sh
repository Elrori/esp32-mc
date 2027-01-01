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
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/frontier.c -lm -o out/test-frontier
# Keep save fixtures away from any real journal in the build directory.
fixture=$(mktemp -d out/save-test.XXXXXXXX)
trap 'rm -rf "$fixture"' EXIT
mkdir "$fixture/out"
root=$PWD
(cd "$fixture" && "$root/out/test-frontier")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/height.c -lm -o out/test-height
(cd "$fixture" && "$root/out/test-height")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/bag.c tests/survival.c -lm -o out/test-survival
(cd "$fixture" && "$root/out/test-survival")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/field.c -lm -o out/test-field
mkdir "$fixture/field"
(cd "$fixture" && "$root/out/test-field")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/p5.c -lm -o out/test-p5
(cd "$fixture" && "$root/out/test-p5")
python3 tests/pack.py "$fixture"
gcc "${flags[@]}" main/world.c main/render.c tests/pack.c -lm -o out/test-pack
(cd "$fixture" && "$root/out/test-pack")
gcc "${flags[@]}" main/world.c main/player.c main/render.c tests/feedback.c -lm -o out/test-feedback
out/test-feedback
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c tests/slab.c -lm -o out/test-slab
(cd "$fixture" && "$root/out/test-slab")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c main/bag.c tests/next.c -lm -o out/test-next
(cd "$fixture" && "$root/out/test-next")
python3 -B tests/compact.py "$fixture"
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/export.c -lm -o out/test-export
(cd "$fixture" && "$root/out/test-export")
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c main/bag.c tests/p8.c -lm -o out/test-p8
mkdir "$fixture/tail"
(cd "$fixture" && "$root/out/test-p8")
python3 -B tools/compact_mc2.py "$fixture/00000338.MC2" --out-dir "$fixture/export"
(cd "$fixture" && "$root/out/test-p8" export)
gcc "${flags[@]}" main/world.c main/player.c main/render.c main/survival.c main/output.c tests/strike.c -lm -o out/test-strike
out/test-strike
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c main/bag.c tests/title.c -lm -o out/test-title
out/test-title
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c tests/flow.c -lm -o out/test-flow
mkdir "$fixture/flow"
(cd "$fixture/flow" && "$root/out/test-flow")
python3 -B tools/compact_mc2.py "$fixture/flow/0000038e.MC2"
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c tests/gravity.c -lm -o out/test-gravity
mkdir "$fixture/gravity"
(cd "$fixture/gravity" && "$root/out/test-gravity")
python3 -B tools/compact_mc2.py "$fixture/gravity/0000038f.MC2" --out-dir "$fixture/export"
python3 -B - "$fixture/export/0000038f.MC2" <<'PY'
from pathlib import Path
import sys
from tools.compact_mc2 import decode
state = decode(Path(sys.argv[1]).read_bytes(), 911)
assert len(state) == 60
for x in range(-4, 5, 2):
    assert [state[x, y, 2][0] for y in range(9, 21)] == [20, 4, 20, 20, 4] + [0]*7
print("Compacted mixed columns retain layer order and explicit air")
PY
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/water.c -lm -o out/test-water
mkdir "$fixture/water"
(cd "$fixture/water" && "$root/out/test-water")
python3 -B tools/compact_mc2.py "$fixture/water/00000398.MC2" --out-dir "$fixture/export"
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/springs.c -lm -o out/test-springs
mkdir "$fixture/springs"
(cd "$fixture/springs" && "$root/out/test-springs")
python3 -B tools/compact_mc2.py "$fixture/flow/0000038e.MC2" --out-dir "$fixture/export"
python3 -B - "$fixture/export/0000038e.MC2" <<'PY'
from pathlib import Path
import sys
from tools.compact_mc2 import decode
state = decode(Path(sys.argv[1]).read_bytes(), 910)
assert state[0,47,1][0] == 17 and state[0,46,1][0] == 47 and state[1,47,1][0] == 40
print("Compacted MC2 distinguishes lava source, horizontal and falling flow")
PY
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c tests/cooling.c -lm -o out/test-cooling
mkdir "$fixture/cooling"
(cd "$fixture/cooling" && "$root/out/test-cooling")
python3 -B tools/compact_mc2.py "$fixture/cooling/000003ac.MC2" --out-dir "$fixture/export"
gcc "${flags[@]}" main/world.c main/player.c main/frontier.c main/survival.c main/render.c tests/hydrology.c -lm -o out/test-hydrology
mkdir "$fixture/hydrology"
(cd "$fixture/hydrology" && "$root/out/test-hydrology")
python3 -B tools/compact_mc2.py "$fixture/hydrology/000003b8.MC2" --out-dir "$fixture/export"
cmp "$fixture/hydrology/000003b8.MC2" "$fixture/export/000003b8.MC2"
