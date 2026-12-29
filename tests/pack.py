"""Generate isolated C loader fixtures, optionally using the PNG and ZIP converter."""
from pathlib import Path
import struct
import subprocess
import sys
import zipfile
import zlib

root=Path(sys.argv[1])
def pack(name, body):
    (root/name).write_bytes(body+struct.pack("<I",zlib.crc32(body)))

def header(count):
    return struct.pack("<4sHH",b"EMTX",1,count)

red = bytes([3])+bytes(256)+bytes([255,0,0])+bytes(21)
body = header(1)+red
pack("TERRAIN.MCP",body)
(root/"short").write_bytes(body)
(root/"long").write_bytes(body+bytes(4000))
(root/"crc").write_bytes(body+bytes(4))
pack("version",body[:4]+bytes([9])+body[5:])
pack("repeat",header(2)+red+red)
pack("index",header(1)+bytes([3,8])+red[2:])
pack("id",header(1)+bytes([255])+red[1:])
try:
    from PIL import Image
except ImportError:
    print("Pillow unavailable, using synthetic binary only")
else:
    src=root/"terrain.png"
    img=Image.new("RGBA",(256,32))
    img.paste("red",(16,0,32,16))
    img.save(src)
    with zipfile.ZipFile(root/"pack.zip","w") as archive:
        archive.write(src,"local/terrain.png")
    for source,target in [(src,"TERRAIN.MCP"),(root/"pack.zip","zip.mcp")]:
        subprocess.run([sys.executable,"tools/atlas.py",str(source),str(root/target)],check=True)
    assert (root/"zip.mcp").read_bytes()==(root/"TERRAIN.MCP").read_bytes()
