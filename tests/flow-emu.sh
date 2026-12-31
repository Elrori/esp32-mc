#!/usr/bin/env bash
# Standalone, disposable test project, never modify the firmware for release.
set -euo pipefail
mkdir -p out
dir=$(mktemp -d out/flow-probe.XXXXXXXX)
trap 'rm -rf "$dir"' EXIT
cp -r CMakeLists.txt main sdkconfig.defaults sdkconfig.landscape "$dir"
mkdir "$dir/tools"
cp tools/build.sh "$dir/tools/"
(
cd "$dir"
python3 - "${1:-pool}" <<'PY'
import sys
from pathlib import Path
p=Path("main/app.c")
s=p.read_text()
def insert(marker,code):
    global s
    assert s.count(marker)==1
    s=s.replace(marker,code+marker)
scene = {
    "pool": """
            v->block[27][32][8]=WATER;
            v->block[19][32][8]=LAVA;""",
    "sponge": """
            for(int z=21;z<=25;z++) for(int x=30;x<=34;x++) for(int y=8;y<=12;y++) v->block[z][x][y]=WATER;
            v->block[23][32][10]=SPONGE;
            v->block[32][32][9]=ROCK;"""
}[sys.argv[1]]
insert("        r.pending=flow_pending(f);", """
        if (r.kind==LOAD && r.ok) {
            World *v=r.dst;
            for (int z=17;z<=29;z++) for (int x=26;x<=38;x++) {
                for (int y=8;y<24;y++) v->block[z][x][y]=AIR;
                v->block[z][x][7]=ROCK;
                if (x==26 || x==38 || z==17 || z==29) v->block[z][x][8]=BRICK;
            }""" + scene + """
            ESP_ERROR_CHECK(mesh_window(v)?ESP_OK:ESP_FAIL);
            flow_scan(f,v,r.ox,r.oz);
        }
""")
insert("        // Start pauses normal play.", """
        if (number==5 && home) keys=pressed=A;
""")
# The sponge starts draining on load. Set up its platform before the
# initial mesh pass so scene construction cannot inflate the first batch.
platform = "" if sys.argv[1]=="sponge" else """                    w->block[32][32][9]=ROCK;
                    ESP_ERROR_CHECK(mesh_window(w)?ESP_OK:ESP_FAIL);"""
insert("                    peak=player.pos[1]+oy;", """
                    player.pos[1]=10;
""" + platform + "\n")
s=s.replace("player.pitch=-.12f;", "player.pitch=-.4f;")
p.write_text(s)
PY
bash tools/build.sh landscape >&2
timeout 260 esp-emu --chip esp32s3 --psram-size 8M --firmware build-landscape/esp-mc-landscape.bin --exit-on 'stack_min=' 2>&1
) | tee out/flow-probe.log
grep -q 'op=5 ok=1 disk=0 failed=0' out/flow-probe.log
grep -q 'scene=4 pattern=0' out/flow-probe.log
if [[ ${1:-pool} == sponge ]]; then
    grep -q 'op=5 ok=1 disk=0 failed=0 changes=124 ' out/flow-probe.log
fi
