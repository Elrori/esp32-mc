"""Convert a user-supplied 16-column terrain.png into an SD pack or optional flash data."""
import argparse
import io
import struct
import zipfile
import zlib
from pathlib import Path
from PIL import Image

# Zero-based slots. Unmapped, absent and completely transparent tiles keep defaults.
SLOTS = dict(GRASS=0, ROCK=1, EARTH=2, SIDE_GRASS=3, BRICK=7, SAND=18,
             LOG=20, LOG_END=21, PINE=22, WATER=14, SNOW=50)


IDS = "AIR GRASS EARTH ROCK SAND LOG PINE GOLD WATER BRICK SNOW COPPER FURNACE SIDE_GRASS LOG_END".split()


def read_atlas(src):
    if src.suffix.lower() != ".zip":
        return src
    with zipfile.ZipFile(src) as archive:
        matches = [i for i in archive.infolist() if i.filename.split("/")[-1].lower()=="terrain.png"]
        if len(matches)!=1 or matches[0].file_size > 16*1024*1024:
            raise ValueError("Expected one terrain.png up to 16 MiB in the ZIP")
        return io.BytesIO(archive.read(matches[0]))


def convert(src, slots, binary=False):
    src = read_atlas(src)
    with Image.open(src) as image:
        w, h = image.size
        side = w // 16
        if image.format != "PNG" or w % 16 or not 1 <= side <= 256 or w*h>16777216 or h % side or h > 256*side:
            raise ValueError("Expected a PNG with 16 columns of square tiles")
        image = image.convert("RGBA")
    records = bytearray()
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
        colors = (indexed.getpalette()+[0]*24)[:24]
        values = list(indexed.tobytes())
        assert max(values) < 8
        records.extend(bytes([IDS.index(name), *values, *colors]))
        lines.append("{"+name+",{"+",".join(map(str,values))+"},{"+
                     ",".join(map(str,colors[:24]))+"}},")
    if len(lines)==1:
        raise ValueError("No usable tiles")
    if binary:
        header = struct.pack("<4sHH", b"EMTX", 1, len(lines)-1)
        blob = header + records
        return blob + struct.pack("<I", zlib.crc32(blob))
    return "\n".join(lines)+"\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("png", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=Path("TERRAIN.MCP"))
    parser.add_argument("--slot", action="append", default=[], metavar="NAME=INDEX")
    args = parser.parse_args()
    slots = SLOTS.copy()
    for spec in args.slot:
        name, value = spec.split("=")
        if name not in set(SLOTS) | {"COPPER","GOLD","FURNACE"}:
            parser.error("Unknown tile "+name)
        slots[name] = int(value)
    ext = args.output.suffix.lower()
    if ext not in (".inc", ".mcp") or args.output.resolve()==args.png.resolve():
        parser.error("Choose a separate .mcp (SD) or .inc (flash) output")
    try:
        data = convert(args.png, slots, ext==".mcp")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        tmp = args.output.with_suffix(args.output.suffix+".tmp")
        tmp.write_bytes(data if isinstance(data,bytes) else data.encode("ascii"))
        tmp.replace(args.output)
        print(f"{args.output} ({len(data)} bytes)")
    except (ValueError, OSError, zipfile.BadZipFile, RuntimeError) as err:
        parser.error(str(err))
