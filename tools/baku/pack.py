"""Pack Baku's exported triangle meshes, or embed a finished pack in Jibolba.

Only the art tools use Baku. A normal build uses just Python's standard library.
Each vertex is 16 bytes, ready for WebGPU (unorm16x4, snorm8x4, unorm8x4).
The fourth normal byte holds the optional luminous paint weight. Carved
wood uses position.w for two 8-bit grain coordinates and color.a for strength.
The shader restores local bounds from the instance transform.
"""
import argparse
import json
import math
from pathlib import Path
import re
import struct
import zlib

BOUNDS = struct.Struct("<6f")
VERTEX = struct.Struct("<4H4b4B")
RECORD = struct.Struct("<32sII")
MAGIC = b"JBM1"
# Keep the first alchemy studies in the studio. The five breakable rocks
# and their matching pieces are exported separately by geodes.js.
STUDIES = {"amethyst", "geode_blue", "geode_purple", "vein_red", "vein_green", "vein_yellow",
           "shard_blue", "shard_purple", "shard_red", "shard_green", "shard_yellow"}


def identifier(name):
    if not re.fullmatch(r"[a-z][a-z_0-9]{0,30}", name):
        raise ValueError(f"invalid mesh name {name!r}")
    return name.encode("ascii")


def pack_one(path):
    data = json.loads(path.read_bytes())
    vertices, faces = data["vertices"], data["faces"]
    if not 3 <= len(vertices) <= 65535 or not 1 <= len(faces) <= 65535:
        raise ValueError(f"{path} must have 3..65535 vertices and 1..65535 triangles")
    if any(len(v) not in (9, 10) or not all(map(math.isfinite, v))
           or not all(0 <= c <= 255 for c in v[6:9]) or (len(v) == 10 and not 0 <= v[9] <= 1)
           for v in vertices):
        raise ValueError(f"{path} needs finite position, normal and RGB triples and optional light in [0,1]")
    if any(len(f) != 3 or any(type(i) is not int or not 0 <= i < len(vertices) for i in f) for f in faces):
        raise ValueError(f"{path} has a bad triangle index")
    grain = data.get("grain")
    if "grain" in data and (not isinstance(grain, list) or len(grain) != len(vertices) or
                            any(not isinstance(row, list) or len(row) != 3 or
                                not all(type(x) in (float, int) and 0 <= x <= 1 for x in row) for row in grain)):
        raise ValueError(f"{path} needs a grain UV and strength in [0,1] for each vertex")
    lo = [min(p) for p in list(zip(*vertices))[:3]]
    size = [max(p) - x for p, x in zip(zip(*vertices), lo)]
    if min(size) <= 0 or max(size) > 1000:
        raise ValueError(f"{path} has invalid bounds {lo}, {size}")
    out = bytearray(RECORD.pack(identifier(path.stem), len(vertices), len(faces)))
    out += BOUNDS.pack(*lo, *size)
    for i, v in enumerate(vertices):
        xyz = [round(65535 * (x - base) / span) for x, base, span in zip(v, lo, size)]
        normal = [round(127 * max(-1, min(1, x))) for x in v[3:6]]
        light = round(127 * v[9]) if len(v) == 10 else 0
        uv, strength = 0, 255
        if grain is not None:
            u, vcoord, strength = (round(x * 255) for x in grain[i])
            uv = u | (vcoord << 8)
        out += VERTEX.pack(*xyz, uv, *normal, light, *map(round, v[6:9]), strength)
    for f in faces:
        out += struct.pack("<3H", *f)
    return out


def pack(folder, output):
    files = sorted((p for p in folder.glob("*/*.json") if not p.name.endswith(".cells.json") and p.stem not in STUDIES),
                   key=lambda p: p.stem)
    if not files or len({p.stem for p in files}) != len(files):
        raise ValueError(f"{folder} needs unique, named Baku exports in one folder per artist")
    raw = b"".join(pack_one(path) for path in files)
    output.write_bytes(MAGIC + zlib.compress(raw, 9))
    print(f"Packed {len(files)} models in {output} ({output.stat().st_size:,} bytes)")


def embed(archive, output):
    raw = archive.read_bytes()
    if raw[:4] != MAGIC:
        raise ValueError(f"unrecognized scenery pack {archive}")
    raw = memoryview(zlib.decompress(raw[4:]))
    verts, indices, records = bytearray(), bytearray(), []
    while raw:
        label, n, t = RECORD.unpack_from(raw)
        name = identifier(label.rstrip(b"\0").decode("ascii")).decode("ascii")
        box = BOUNDS.unpack_from(raw, RECORD.size)
        size = RECORD.size + BOUNDS.size + VERTEX.size * n + 6 * t
        if size > len(raw) or not 3 <= n <= 65535 or not 1 <= t <= 65535 or min(box[3:]) <= 0:
            raise ValueError(f"bad size in packed mesh {name}")
        if any(i >= n for i, in struct.iter_unpack("<H", raw[size - 6 * t:size])):
            raise ValueError(f"bad index in packed mesh {name}")
        floats = ", ".join(f"{x:.8e}f" for x in box)
        records.append(f'    {{ "{name}", {len(verts) // VERTEX.size}, {len(indices) // 2}, {3 * t}, {{ {floats} }} }},')
        verts += raw[RECORD.size + BOUNDS.size:size - 6 * t]
        indices += raw[size - 6 * t:size]
        raw = raw[size:]
    if not records:
        raise ValueError(f"no meshes in {archive}")
    with output.open("w", encoding="ascii") as out:
        print("// Generated from the original Baku models by tools/baku/pack.py", file=out)
        print("constexpr Mesh kMeshes[] = {", *records, "};", sep="\n", file=out)
        for name, buf in [("kVertices", verts), ("kIndices", indices)]:
            buf += bytes(-len(buf) % 4)
            print(f"constexpr uint32_t {name}[] = {{", file=out)
            for off in range(0, len(buf), 48):
                print("".join(f"0x{w:08x}," for w, in struct.iter_unpack("<I", buf[off:off + 48])), file=out)
            print("};", file=out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=["pack", "embed"])
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    (pack if args.operation == "pack" else embed)(args.source, args.output)
