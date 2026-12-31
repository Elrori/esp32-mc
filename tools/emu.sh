#!/usr/bin/env bash
# Log guest-time, whole-frame DMA throughput. No physical panel attached.
set -euo pipefail
image=${1:?usage: bash tools/emu.sh merged.bin}
if ! command -v esp-emu >/dev/null; then
  dir=$(mktemp -d)
  trap 'rm -rf "$dir"' EXIT
  (
    cd "$dir"
    base=https://github.com/espressif/esp-emulator/releases/download/v1.6.0
    file=esp-emu-1.6.0-x86_64-unknown-linux-gnu.tar.gz
    for asset in "$file" SHA256SUMS; do
      curl -fLsS --retry 3 "$base/$asset" -o "$asset"
    done
    grep -F "$file" SHA256SUMS | sha256sum -c -
    tar xzf "$file"
  )
  export PATH="$(dirname "$(find "$dir" -type f -name esp-emu -print -quit)"):$PATH"
fi
esp-emu --version
# Stop after three full statistics windows, with a wall-clock fallback.
python3 - "$image" "${2:-}" <<'PY'
import subprocess,sys,re,signal,os
mode=sys.argv[2]
args=['esp-emu','--chip','esp32s3','--psram-size','8M','--firmware',sys.argv[1]]
if mode: args+=['--sd','card.img'+os.environ.get('SD_ROUTE',',cs=15')]
else: args+=['--inject-on','title ready','--inject','MCBENCH']
p=subprocess.Popen(args,
                   stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors='replace')
signal.signal(signal.SIGALRM, lambda *_: p.kill())
signal.alarm(360 if mode=="reload" else 90 if mode else 150)
samples=[]
replayed=False
routes=[]
shifted=False
play_fps=None
try:
    for line in p.stdout:
        print(line.rstrip(),flush=True)
        if re.search(r'panic.ed|Guru Meditation|abort\(\) was called|assert failed',line):
            sys.exit('guest panic')
        if mode:
            play=re.search(r'scene=4 pattern=0 n=\d+ dma_fps=([\d.]+) p95_us=(\d+)',line)
            if play:
                play_fps=float(play[1])
                print('Survival turn DMA FPS (guest):',play_fps,'P95 us:',play[2],flush=True)
            if 'cache: base_y=-16 ' in line: shifted=True
            if 'terrain: op=' in line and 'ok=1 disk=1 failed=0' not in line:
                sys.exit('world I/O failed')
            if mode=='reload':
                if 'world replay changes=1 y=7 sand=1' in line: replayed=True
                route=re.search(r'bench: scene=(1[0-4]) pattern=0 n=\d+ dma_fps=([\d.]+) p95_us=(\d+)',line)
                if route:
                    routes.append(int(route[1]))
                    if float(route[2])<=24 or int(route[3])>=41667:
                        print('::warning::Route outside frame budget',route[1],flush=True)
                if 'route: edits=8 peak_us=' in line:
                    if not replayed or routes!=list(range(10,15)): sys.exit('incomplete scene sweep')
                    samples=[1]*3
                    break
            if mode=='save' and shifted and 'stream: op=1 ' in line:
                samples=[1]*3
                break
            continue
        m=re.search(r'pattern=0 n=(\d+) dma_fps=([\d.]+).*quads=(\d+) shaded=(\d+)',line)
        if m and all(float(v)>0 for v in m.groups()):
            samples.append(float(m[2]))
            if len(samples)==3: break
finally:
    p.kill()
    p.wait()
if len(samples)!=3: sys.exit('incomplete emulator benchmark')
if mode=='save' and not play_fps: sys.exit('missing survival turn benchmark')
if mode: sys.exit(0)
if min(samples)<=24: print('::warning::Valley window at or below 24 FPS')
print('Guest DMA FPS (not hardware):',samples)
PY
