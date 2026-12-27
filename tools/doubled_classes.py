#!/usr/bin/env python3
"""tools/doubled_classes.py OBJECT...: names of classes that two places of the game define, from the debug information of the units.

Each unit was a world of its own on the console. In one program the linker joins the inline functions of classes with the same name, and one
of the two classes then runs the other's code. Exit code 1 if there is such a name: give one of the classes another.
"""
import collections, multiprocessing, os, re, subprocess, sys

CLASS = ('structure_type', 'class_type', 'union_type')
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OURS = re.compile(r'^(?:%s/|(?:\.\.?/)+)((?:src|include)/.*)' % re.escape(ROOT))      # a file of this repository, not of the system


def classes(path):
    """(name, place) of every class with a body at the outermost level."""
    text = subprocess.run(['llvm-dwarfdump', '--debug-info', path], capture_output=True, text=True, check=True).stdout
    found = set()
    for entry in re.split(r'\n(?=0x[0-9a-f]+: )', text):
        head = re.match(r'0x[0-9a-f]+:   DW_TAG_(\w+)', entry)      # two blanks more for each level
        if not head or head[1] not in CLASS or 'DW_AT_byte_size' not in entry:
            continue
        name, file, line = (re.search(r'DW_AT_%s\t\("?([^"\n]*)"?\)' % a, entry) for a in ('name', 'decl_file', 'decl_line'))
        ours = file and OURS.match(file[1])
        if name and ours:
            found.add((name[1], ours[1] + ':' + (line[1] if line else '?')))
    return found


def main():
    places = collections.defaultdict(set)
    with multiprocessing.get_context('fork').Pool(6) as pool:
        for found in pool.imap_unordered(classes, sys.argv[1:]):
            for name, place in found:
                places[name].add(place)
    if len(places) < 500:
        sys.exit(f'only {len(places)} classes found: the objects have no debug information')
    doubled = {n: p for n, p in places.items() if len(p) > 1}
    for name, where in sorted(doubled.items()):
        print(f'class {name} is defined at', ' and '.join(sorted(where)))
    print(f'{len(places)} classes, {len(doubled)} names doubled')
    sys.exit(bool(doubled))


if __name__ == '__main__':
    main()
