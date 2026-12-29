from pathlib import Path
import sys
import struct
import zlib
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compact_mc2 import compact, LIMIT

root = Path(sys.argv[1])
src = root / "000002d3.MC2"  # written by tests/next.c
original = src.read_bytes()
out = root / "export"
out.mkdir()
assert compact(src) == (4, 3)
assert compact(src, out) == (4, 3)
assert compact(out / src.name) == (3, 3)
for path in (out, root):
    try:
        compact(src, path)
        raise AssertionError("overwrote an existing file")
    except FileExistsError:
        pass
assert src.read_bytes() == original
bad = out / "00000001.MC2"
for blob in (original, original[:-1], original + b"x"):
    bad.write_bytes(blob)
    try:
        compact(bad)
        raise AssertionError("accepted broken input")
    except ValueError:
        pass

def record(i, mat):
    v = (0x4d2 << 21) | (mat << 17) | (64 << 8)
    payload = struct.pack("<IIiiI", 1, i, -16, 0, v)
    return payload + struct.pack("<I", zlib.crc32(payload))

data = b"".join(record(i, 3 if i % 2 == 0 else 0) for i in range(LIMIT))
bad.write_bytes(data)
assert compact(bad, root) == (LIMIT, 1)
assert (root / bad.name).read_bytes() == record(0, 0)
bad.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
try:
    compact(bad)
    raise AssertionError("accepted bad checksum")
except ValueError:
    pass
print("MC2 export: mixed records, AIR, overwrite protection, corruption and capacity OK")
