#!/usr/bin/env python3
"""The pipelines of the game, compiled before they are needed: extern/pipelines.txt. docs/aurora.md, "The first start", says why.

pipelines.py make OUT AURORA            the build: writes the list as the database that Aurora reads at its start. AURORA: the folder with its sources
pipelines.py collect FOLDER...          writes pipelines.txt anew from the cache folders of programs that have run (extern/pipelines.sh makes them). The first folders
                                        count first: what they needed is compiled in the order in which they did; of the others what most of them have comes first. What the
                                        list had before stays at its end, as long as Aurora has the same version of its pipelines
pipelines.py missing FOLDER...          prints what these folders have and the list has not. Exit code 1 if there is something
pipelines.py add FOLDER...              writes that at the end of the list

A line of the list is one pipeline: its type (0 clears, 1 draws), the hash that Aurora gives it, and in which bytes of its settings it differs from the line "base" of its
type, as PLACE:BYTES, all in hexadecimal. The settings are the structures gx::PipelineConfig and clear::PipelineConfig of Aurora, with version and size in the line "base".
They say how something is drawn (which of the console's stages mix which colours, blending, depth, the parts of a corner), and have nothing of the disc's data."""
import collections
import os
import re
import shutil
import sqlite3
import sys
import tempfile

LIST = os.path.join(os.path.dirname(os.path.realpath(__file__)), "pipelines.txt")
VERSIONS = {0: ("lib/gfx/clear.hpp", "ClearPipelineConfigVersion"), 1: ("lib/gx/pipeline.hpp", "GXPipelineConfigVersion")}
SCHEMA = 1
TABLES = """CREATE TABLE aurora_schema(value INTEGER);
CREATE TABLE pipeline_cache (type INTEGER NOT NULL, hash INTEGER NOT NULL, config_version INTEGER NOT NULL, config_size INTEGER NOT NULL, config BLOB NOT NULL,
  first_frame_used INTEGER NOT NULL, PRIMARY KEY (type, hash));"""


def read_list():
    """[(type, hash, version, settings)] in the order of the list."""
    base, rows = {}, []
    for line in open(LIST):
        words = line.split()
        if not words or words[0] == "#":
            continue
        if words[0] == "base":
            base[int(words[1])] = int(words[2]), bytes.fromhex(words[3])
            continue
        kind = int(words[0])
        version, settings = base[kind][0], bytearray(base[kind][1])
        for word in words[2:]:
            place, new = word.split(":")
            settings[int(place, 16):int(place, 16) + len(new) // 2] = bytes.fromhex(new)
        rows.append((kind, int(words[1], 16), version, bytes(settings)))
    return rows


def write_list(rows):
    with open(LIST, "w") as f:
        f.write("# Made by extern/pipelines.sh; pipelines.py says what the lines mean.\n")
        for kind in VERSIONS:
            of_kind = [row for row in rows if row[0] == kind]
            if len({(row[2], len(row[3])) for row in of_kind}) != 1:
                sys.exit(f"pipelines.py: the folders have several versions of the pipelines of type {kind}, or none. Nothing was written. Delete old folders and run the game again.")
            base = bytes(collections.Counter(column).most_common(1)[0][0] for column in zip(*(row[3] for row in of_kind)))
            f.write(f"base {kind} {of_kind[0][2]} {base.hex()}\n")
            for _, number, _, settings in of_kind:
                differ = re.finditer(b"\1+", bytes(a != b for a, b in zip(base, settings)))
                f.write(" ".join([str(kind), f"{number:016x}"] + [f"{m.start():x}:{settings[m.start():m.end()].hex()}" for m in differ]) + "\n")


def read_folder(folder):
    """What a program has left there, in the order of its first use. It may still have the latest of it in the journal beside the database, so a copy is read."""
    with tempfile.TemporaryDirectory() as copy:
        for end in ("", "-wal"):
            if os.path.exists(f"{folder}/pipeline_cache.db{end}"):
                shutil.copy(f"{folder}/pipeline_cache.db{end}", f"{copy}/p.db{end}")
        if not os.path.exists(copy + "/p.db"):
            sys.exit(f"pipelines.py: {folder} has no pipeline_cache.db. Nothing was written.")
        db = sqlite3.connect(copy + "/p.db")
        rows = db.execute("SELECT type, hash, config_version, config FROM pipeline_cache ORDER BY first_frame_used, rowid").fetchall()
        db.close()
    return [(kind, number & (1 << 64) - 1, version, settings) for kind, number, version, settings in rows]


def make(out, aurora):
    rows = read_list()
    for kind, (file, name) in VERSIONS.items():
        version = re.search(name + r" = (\d+);", open(f"{aurora}/{file}").read())
        old = next(row[2] for row in rows if row[0] == kind)
        if not version or int(version[1]) != old:
            sys.exit(f"pipelines.py: {file} of this Aurora has {name} = {version[1] if version else 'nothing'}, extern/pipelines.txt was made for {old}, so Aurora would not use the list, "
                     "and the first start of the game would stop at each new pipeline. Build with -DJIBOLBA_PIPELINES=OFF, run extern/pipelines.sh to make the list anew, and build again.")
    schema = re.search(r"PipelineCacheSchema = (\d+);", open(f"{aurora}/lib/gfx/pipeline_cache.cpp").read())
    if not schema or int(schema[1]) != SCHEMA:
        sys.exit(f"pipelines.py: this Aurora keeps its pipelines in another kind of database ({schema[0] if schema else 'PipelineCacheSchema is gone'}). Change TABLES and SCHEMA in "
                 "extern/pipelines.py to what lib/gfx/pipeline_cache.cpp makes, or build with -DJIBOLBA_PIPELINES=OFF.")
    if os.path.exists(out):
        os.remove(out)
    db = sqlite3.connect(out)
    db.executescript(TABLES)
    db.execute("INSERT INTO aurora_schema VALUES (?)", (SCHEMA,))
    signed = lambda n: n - (1 << 64) if n >> 63 else n
    db.executemany("INSERT INTO pipeline_cache VALUES (?, ?, ?, ?, ?, ?)", [(k, signed(n), v, len(s), s, i) for i, (k, n, v, s) in enumerate(rows)])
    db.commit()
    db.close()


def collect(folders, first=5):
    found = [read_folder(folder) for folder in folders]
    used = collections.Counter(row for rows in found for row in rows)
    ordered = [row for rows in found[:first] for row in rows]
    ordered += sorted((row for rows in found[first:] for row in rows), key=lambda row: -used[row])
    sizes = {(row[0], row[2], len(row[3])) for row in ordered}
    old = [row for row in read_list() if (row[0], row[2], len(row[3])) in sizes] if os.path.exists(LIST) else []
    rows = list(dict.fromkeys(ordered + old))
    write_list(rows)
    print(f"{len(rows)} pipelines, {len(used)} of them from these {len(folders)} runs, {sum(1 for n in used.values() if n == 1)} from one run only")


def missing(folders):
    """The rows that the list has not, each once."""
    known = {row[:2] for row in read_list()}
    found = {}
    for folder in folders:
        rows = read_folder(folder)
        new = [row for row in rows if row[:2] not in known]
        found.update((row, None) for row in new)
        if new:
            print(f"{folder}: {len(new)} of {len(rows)} pipelines are not in the list: {' '.join(f'{row[1]:016x}' for row in new[:8])}")
    print(f"{len(folders)} runs, {len(found)} pipelines are missing" if found else f"{len(folders)} runs, all their pipelines are in the list")
    return list(found)


def main():
    command, *rest = sys.argv[1:] or [""]
    if command == "make" and len(rest) == 2:
        make(*rest)
    elif command == "collect" and rest:
        collect(rest)
    elif command == "missing" and rest:
        return 1 if missing(rest) else 0
    elif command == "add" and rest:
        new = missing(rest)
        if new:
            write_list(read_list() + new)
    else:
        sys.exit(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(main())
