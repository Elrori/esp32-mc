#!/usr/bin/env bash
# Use a disposable project and virtual card. No key injection in release images.
set -euo pipefail
mkdir -p out
dir=$(mktemp -d out/creative.XXXXXXXX)
trap 'rm -rf "$dir"' EXIT
cp -r CMakeLists.txt main sdkconfig.defaults sdkconfig.landscape "$dir"
mkdir "$dir/tools"
cp tools/build.sh "$dir/tools/"
(
cd "$dir"
sed -i '/\/\/ Start pauses normal play/i\        if (number==5 \&\& home) keys=pressed=DOWN;\n        if (number==8 \&\& home) keys=pressed=A;' main/app.c
bash tools/build.sh landscape >build92.log 2>&1
mkdir -p out/card92
python3 - <<'PY'
from pathlib import Path
import struct,zlib
data=bytearray()
for x in range(-8,8):
    for y in range(32):
        payload=struct.pack('<IIiiI',731,len(data)//24,x//16*16,0,(0x4d2<<21)|(8<<17)|((y+64)<<8)|(x&15))
        data.extend(payload+struct.pack('<I',zlib.crc32(payload)))
Path("out/card92/000002DB.MC2").write_bytes(data)
PY
python3 "$IDF_PATH/components/fatfs/fatfsgen.py" --sector_size 512 --sectors_per_cluster 2 --partition_size 16777216 --output_file out/flood92.img out/card92
timeout 230 esp-emu --chip esp32s3 --psram-size 8M --firmware build-landscape/esp-mc-landscape.bin --sd out/flood92.img,cs=15 --exit-on 'stream: op=0' >out/load92.log 2>&1
grep -E 'terrain:|stream:|mount|failed' out/load92.log | tail
grep -q 'spawn mode=0' out/load92.log
grep -q 'op=0 ok=1 disk=1 failed=0 changes=512 ' out/load92.log
grep -q 'stream: op=0' out/load92.log
)
