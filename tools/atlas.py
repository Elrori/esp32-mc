"""Convert a user-supplied 16-column terrain.png into optional flash data."""
import argparse
from pathlib import Path
from PIL import Image

# Zero-based slots. Unmapped, absent and completely transparent tiles keep defaults.
SLOTS = dict(GRASS=0, ROCK=1, EARTH=2, SIDE_GRASS=3, BRICK=7, SAND=18,
             LOG=20, LOG_END=21, PINE=22, WATER=14, SNOW=50)


def convert(src, slots):
    with Image.open(src) as image:
        w, h = image.size
        side = w // 16
        if image.format != "PNG" or w % 16 or not 1 <= side <= 256 or h % side or h > 256*side:
            raise ValueError("Expected a PNG with 16 columns of square tiles")
        image = image.convert("RGBA")
    lines = ["// Generated for local builds. Keep the source pack's license."]
    for name, index in slots.items():
        if index < 0 or index >= 16*(h//side):
            continue
        x, y = index % 16 * side, index // 16 * side
        tile = image.crop((x,y,x+side,y+side)).resize((16,16), Image.Resampling.NEAREST)
        # World texture V grows upward. The current rasterizer is opaque.
        tile = tile.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        pixels = tile.get_flattened_data() if hasattr(tile, "get_flattened_data") else tile.getdata()
        opaque = [px[:3] for px in pixels if px[3]]
        if not opaque:
            continue
        bg = tuple(sum(ch)//len(opaque) for ch in zip(*opaque))
        base = Image.new("RGB", (16,16), bg)
        base.paste(tile, mask=tile.getchannel("A"))
        indexed = base.quantize(8, dither=Image.Dither.NONE)
        colors = indexed.getpalette()
        values = list(indexed.tobytes())
        assert max(values) < 8
        lines.append("{"+name+",{"+",".join(map(str,values))+"},{"+
                     ",".join(map(str,colors[:24]))+"}},")
    if len(lines)==1:
        raise ValueError("No usable tiles")
    return "\n".join(lines)+"\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("png", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--slot", action="append", default=[], metavar="NAME=INDEX")
    args = parser.parse_args()
    slots = SLOTS.copy()
    for spec in args.slot:
        name, value = spec.split("=")
        if name not in set(SLOTS) | {"COPPER","GOLD"}:
            parser.error("Unknown tile "+name)
        slots[name] = int(value)
    data = convert(args.png, slots)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(data, encoding="ascii")
