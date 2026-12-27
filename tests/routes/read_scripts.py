#!/usr/bin/env python3
"""read_scripts.py --names               prints HASH NAME for each native function and each word of the source and of the scripts given
read_scripts.py SCRIPT.txt [...]     prints the code of scripts that route_run ("list DIR") has written, as statements

The scripts of the game are compiled; this is for people who want to know what a level waits for. What comes out has texts of the disc and belongs into no
repository. A name that stands nowhere in the source is shown as its hash."""
import os
import re
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
M = 0xFFFFFFFF


def mix(a, b, c):
    a = (a - b - c & M) ^ c >> 13
    b = (b - c - a & M) ^ a << 8 & M
    c = (c - a - b & M) ^ b >> 13
    a = (a - b - c & M) ^ c >> 12
    b = (b - c - a & M) ^ a << 16 & M
    c = (c - a - b & M) ^ b >> 5
    a = (a - b - c & M) ^ c >> 3
    b = (b - c - a & M) ^ a << 10 & M
    c = (c - a - b & M) ^ b >> 15
    return a, b, c


def name_hash(name):
    """Hash__Buffer32 (src/game/math/hash.cpp)."""
    k = name.encode("latin-1")
    a = b = 0x9E3779B9
    c = 0
    n = len(k)
    while len(k) >= 12:
        x = struct.unpack("<3I", k[:12])
        a, b, c = mix(a + x[0] & M, b + x[1] & M, c + x[2] & M)
        k = k[12:]
    k = k.ljust(11, b"\0")
    c = c + n + int.from_bytes(k[8:11], "little") * 256 & M
    a = a + int.from_bytes(k[0:4], "little") & M
    b = b + int.from_bytes(k[4:8], "little") & M
    return mix(a, b, c)[2]


def names():
    found = {}
    for folder, _, files in os.walk(os.path.join(ROOT, "src", "game")):
        for f in files:
            text = open(os.path.join(folder, f), encoding="utf-8", errors="replace").read()
            for word in re.findall(r'"([A-Za-z_]\w{2,60})"', text) + re.findall(r"\b([A-Z]\w*__\w+)", text) + re.findall(r"NATIVE\w*\((\w+)", text):
                found[name_hash(word)] = word
    return found


# opcode: (name, what it does) in the order of kOpcodeHandlers
BINARY = {75: "+"}
OPS = {}


def table():
    text = open(os.path.join(ROOT, "src/game/script/script_thread.cpp"), encoding="utf-8").read()
    body = text[text.index("kOpcodeHandlers[140] = {") + 24:]
    return [w.strip().split("__")[1] for w in body[:body.index("}")].split(",") if w.strip()]


OPERAND = {"OpPushInt", "OpPushFloat", "OpPushString", "OpPushVariable", "OpPopVariable", "OpCallNative", "SaveVariableToStack", "RestoreVariableFromStack"}
INFIX = {"OpAdd": "+", "OpSubtract": "-", "OpMultiply": "*", "OpDivide": "/", "OpModulo": "%", "OpBitAnd": "&", "OpBitOr": "|", "OpBitXor": "^",
         "OpLogicalAnd": "&&", "OpLogicalOr": "||", "OpCompareStack": "<=>"}
ORDER = {"NotEqual": "!=", "Equal": "==", "Less": "<", "Greater": ">", "LessEqual": "<=", "GreaterEqual": ">="}


def read(path, known, ops):
    labels, imports, variables, strings, code = 0, [], [], [], []
    lines = iter(open(path, encoding="latin-1").read().split("\n"))
    for line in lines:
        if line.startswith("labels "): labels = int(line[7:])
        elif line.startswith("import "): imports.append(int(line[7:], 16))
        elif line.startswith("var "): variables.append(line[4:].split(" ", 2))
        elif line.startswith("string "): strings.append(line[7:])
        elif line == "code": break
    for line in lines: code += [int(w, 16) for w in line.split()]
    signed = lambda w: w - (1 << 32) if w >> 31 else w
    number = lambda w: "%.6g" % struct.unpack(">f", struct.pack(">I", w))[0]
    var = lambda i: known.get(int(variables[i][0], 16), "v%d_%s" % (i, variables[i][0])) if i < len(variables) else "v%d" % i
    print("==== " + os.path.basename(path))
    for i, (h, kind, value) in enumerate(variables):
        print("var %s = %s" % (var(i), number(int(value, 16)) if kind == "2" else value if value[0] == '"' else signed(int(value, 16))))
    if not code: return
    entries = []
    while len(entries) < len(code) and (not entries or len(entries) * 4 < min(entries)):
        entries.append(code[len(entries)])
    # First the opcodes with their places, so that every target of a jump gets a line.
    at, listing = len(entries), []
    while at < len(code):
        start = at
        op = code[at]
        at += 1
        if op >= len(ops): break
        name = ops[op]
        if labels and name not in ("OpNop", "OpNop36", "OpNop137", "OpNop138", "OpNop139", "Op37Unused", "Op38Unused", "Op39Unused", "Op47Unused"): at += 1
        operand = None
        if name in OPERAND: operand = code[at]; at += 1
        elif name == "OpSwitch": count = code[at]; operand = code[at + 1:at + 1 + count]; at += 1 + count
        listing.append((start * 4, name, operand))
    targets = set(entries)
    for i, (_, name, operand) in enumerate(listing):
        if ("Jump" in name or "OpCall" in name) and name != "OpCallNative" and i and listing[i - 1][1] == "OpPushInt": targets.add(listing[i - 1][2])
        if name == "OpSwitch": targets.update(operand)
    stack = []
    pop = lambda: stack.pop() if stack else "_"
    out = lambda s: print("    " + s)

    def flush():
        for s in stack: out("push " + s)
        stack.clear()
    place = lambda s: "L%x" % int(s) if re.fullmatch(r"\d+", s) else s
    for start, name, operand in listing:
        if start in targets:
            flush()
            for i, e in enumerate(entries):
                if e == start: print("ENTRY %d:" % i)
            print("L%x:" % start)
        if name == "OpPushInt": stack.append(str(signed(operand)))
        elif name == "OpPushFloat": stack.append(number(operand) + "f")
        elif name == "OpPushString": stack.append('"%s"' % strings[operand])
        elif name == "OpPushVariable": stack.append(var(operand))
        elif name == "OpPopVariable": out("%s = %s" % (var(operand), pop()))
        elif name == "OpCallNative":
            f = known.get(imports[operand], "native_%08x" % imports[operand])
            flush()
            out("%s()" % f)
        elif name in INFIX: b = pop(); a = pop(); stack.append("(%s %s %s)" % (a, INFIX[name], b))
        elif name == "OpLogicalNot": stack.append("!" + pop())
        elif name in ("OpToInt", "OpToFloat"): stack.append("%s(%s)" % (name[4:].lower(), pop()))
        elif name in ("OpDrop", "OpPop"): out("drop " + pop())
        elif name == "OpJump": out("goto " + place(pop()))
        elif name == "OpCall": out("call " + place(pop()))
        elif name.startswith(("OpJumpIfStack", "OpCallIf")):
            to = place(pop()); test = pop(); relation = ORDER[re.sub("OpJumpIfStack|OpCallIf", "", name)]
            test = test[1:-1].replace("<=>", relation) if "<=>" in test else "%s %s 0" % (test, relation)
            flush()
            out("if %s %s %s" % (test, "goto" if "Jump" in name else "call", to))
        elif name.startswith("OpJumpIf"): to = place(pop()); flush(); out("if condition %s goto %s" % (name[8:], to))
        elif name == "OpWaitSeconds": out("wait %s s" % pop())
        elif name == "OpWait" or name == "OpWaitFrames": out("wait %s frames" % pop())
        elif name == "OpGotoEntry":
            e = pop(); out("goto entry %s" % (int(e) >> 8 if re.fullmatch(r"-?\d+", e) else e))
        elif name in ("OpCompare", "OpPopCondition", "OpSetActorFlags", "OpClearActorFlags", "OpTestActorFlags", "OpSetLabel", "OpRandomInt", "OpRandomChance"):
            out("%s %s" % (name[2:], pop()))
        elif name == "OpSwitch": out("switch " + " ".join("L%x" % t for t in operand))
        else: flush(); out(name[2:] if name.startswith("Op") else "%s %s" % (name, var(operand)))
    flush()


def main():
    known = names()
    if sys.argv[1:] == ["--names"]:
        for h, n in sorted(known.items(), key=lambda x: x[1]): print("%08x %s" % (h, n))
        return
    if len(sys.argv) < 2: sys.exit(__doc__)
    ops = table()
    if len(ops) != 140: sys.exit("read_scripts.py: script_thread.cpp has %d opcodes, there should be 140" % len(ops))
    for path in sys.argv[1:]:       # names of variables stand as strings in other scripts
        for word in re.findall(r"^string (\w+)$", open(path, encoding="latin-1").read(), re.M): known.setdefault(name_hash(word), word)
    for path in sys.argv[1:]: read(path, known, ops)


main()
