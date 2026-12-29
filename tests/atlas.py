"""Exercise the optional converter with a synthetic atlas, no third-party files."""
import subprocess
import sys
from pathlib import Path
from PIL import Image

out = Path("out")
out.mkdir(exist_ok=True)
src = out / "synthetic.png"
target = out / "local_tiles.inc"
image = Image.new("RGBA", (256,32))
image.paste("red", (0,0,16,8))
image.paste("blue", (0,8,16,16))
image.paste("green", (64,16,80,32))
image.save(src)
cmd = [sys.executable, "tools/atlas.py", str(src), str(target), "--slot", "COPPER=20"]
subprocess.run(cmd, check=True)
data = target.read_text()
assert "{LOG," in data and "{COPPER," in data and "{WATER," not in data
indices, colors = data.splitlines()[1].split("},{")
ids = list(map(int,indices.split("{")[-1].split(",")))
rgb = list(map(int,colors.split("}")[0].split(",")))
assert len(ids) == 256 and max(ids)<8
assert rgb[ids[0]*3:ids[0]*3+3]==[0,0,255]
assert rgb[ids[-1]*3:ids[-1]*3+3]==[255,0,0]
image.crop((0,0,255,32)).save(src)
assert subprocess.run(cmd, stderr=subprocess.PIPE).returncode
assert target.read_text()==data
