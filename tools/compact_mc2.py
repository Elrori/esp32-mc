#!/usr/bin/env python3
"""Check an esp32-mc build journal. Optionally export a compact copy."""
import argparse
import os
from pathlib import Path
import re
import struct
import zlib

RECORD = struct.Struct("<IIiiII")
LIMIT = 16384
BOUND = 1 << 30


def decode(data, seed):
    if len(data) % RECORD.size or len(data) > LIMIT * RECORD.size:
        raise ValueError("partial record or excessive journal size")
    latest = {}
    expanded = 0
    for i, (s, seq, x, z, packed, crc) in enumerate(RECORD.iter_unpack(data)):
        pos = i * RECORD.size
        mixed = packed >> 27 == 0x1D
        gravel = s if mixed else 0
        checksum = zlib.crc32(data[pos:pos+20]) ^ (seed if mixed else 0)
        if (not s if mixed else s != seed) or seq != i or checksum != crc:
            raise ValueError(f"seed, sequence or CRC error at record {i}")
        count = gap = 0
        if packed >> 21 == 0x4D2:
            block = packed >> 17 & 15
        elif packed >> 24 == 0xA5 and (packed >> 17 & 127) in (16, 17, 20, 21, 22, 23, 24, *range(32, 43), 47):
            block = packed >> 17 & 127
        elif packed >> 27 in (0x1C, 0x1D) and (packed >> 17 & 31):
            count, gap = packed >> 17 & 31, packed >> 22 & 31
        else:
            raise ValueError(f"unsupported material or tag at record {i}")
        y = (packed >> 8 & 511) - 64
        if x % 16 or z % 16 or not (-BOUND <= x < BOUND and -BOUND <= z < BOUND
                                   and -64 < y <= 319):
            raise ValueError(f"coordinate error at record {i}")
        expanded += 1 + count + gap
        if gravel >> count or expanded > LIMIT or count + gap >= 32 or y-gap <= -64 or y+count > 319:
            raise ValueError(f"invalid column or capacity at record {i}")
        # Expand a sand transaction to canonical single-cell overrides.
        # Explicit AIR must survive even when it covers seed or MC1 blocks.
        for level in range(y-gap, y+count+1):
            key = (x + (packed & 15), level, z + (packed >> 4 & 15))
            cell = packed
            if count:
                offset = level - (y - gap)
                block = (20 if gravel >> offset & 1 else 4) if offset < count else 0
                tag = (0xA5 << 24) if block == 20 else (0x4D2 << 21)
                cell = tag | (block << 17) | ((level+64) << 8) | (packed & 255)
            latest[key] = (block, x, z, cell)
    return latest


def compact(source, out_dir=None):
    if not re.fullmatch(r"[0-9a-f]{8}\.mc2", source.name, re.I):
        raise ValueError("expected an 8-digit hexadecimal seed and .MC2")
    seed = int(source.stem, 16)
    with source.open("rb") as handle:
        data = handle.read(LIMIT * RECORD.size + 1)
    state = decode(data, seed)
    result = bytearray()
    for i, (_, x, z, packed) in enumerate(state.values()):
        payload = struct.pack("<IIiiI", seed, i, x, z, packed)
        result.extend(payload)
        result.extend(struct.pack("<I", zlib.crc32(payload)))
    if decode(result, seed) != state:
        raise ValueError("export verification failed")
    if out_dir is not None:
        target = out_dir / source.name
        # Never truncate the original, an older backup, or an existing link.
        with target.open("xb") as f:
            f.write(result)
            f.flush()
            os.fsync(f.fileno())
        if target.read_bytes() != result:
            raise ValueError("disk verification failed")
    return len(data) // RECORD.size, len(state)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("journal", type=Path)
    parser.add_argument("--out-dir", type=Path, help="existing directory for a new copy")
    args = parser.parse_args()
    try:
        before, after = compact(args.journal, args.out_dir)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    print("Exported" if args.out_dir else "Dry run", f"{before} -> {after} records,",
          f"{LIMIT-after} free slots after compaction")
