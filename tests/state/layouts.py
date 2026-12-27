#!/usr/bin/env python3
"""layouts.py OBJECTS PROGRAM TAK2 OUT: one table of the game's variables, classes and members, with their places on the console and in PROGRAM.

OBJECTS has the units compiled by ProDG with -gdwarf-2, PROGRAM is a program of the native build with full debug information, TAK2 the folder
of the decompilation (splits.txt and symbols.txt give the addresses on the console). Both compilers describe the same source, so the two
sides are joined by names, beginning at the variables of each unit. Lines of OUT, fields between tabs (reader: state_table.cpp):

  T ID int|float|char C H          a number of C bytes on the console and H bytes here
  T ID pointer TYPE                4 bytes there, 8 here
  T ID wide                        a word there, 8 bytes here: a number or a pointer (ArgValue)
  T ID cell                        a word that may stand for a pointer (port/script_cell.h)
  T ID member                      a pointer to a member function, 8 and 16 bytes
  T ID code                        a pointer to a function
  T ID array COUNT TYPE
  T ID struct|union C H VC VH V NAME   sizes; places of the vtable pointer or -1; V=1: a plain value such as a vector
  M C H TYPE NAME                  a member of the T line above; a base class has the name <Class>
  F C CSIZE CSHIFT H HSHIFT BITS NAME   a bit field: word there, up to 8 bytes here
  V C H TYPE UNIT NAME             a variable
  X C H TYPE                       a vtable (its symbol) and the class
  C C H NAME                       a function; more than one line if the name has more than one body
  K H TYPE                         the member list of a structure of the disc files (port/file_layout.h)
  B H                              the place of gArena, which tells where the program was loaded
What has no partner is listed in OUT.unmatched.
"""
import collections, glob, os, pickle, re, struct, subprocess, sys, threading

CLASS = (0x13, 0x17, 2)     # structure, union, class
ATTR = {3: 'name', 0xb: 'size', 0x49: 'type', 0x38: 'loc', 2: 'location', 0x2f: 'upper', 0x37: 'count', 0x3e: 'enc', 0xd: 'bits', 0xc: 'bitoff',
        0x6b: 'databit', 0x3c: 'decl', 0x2007: 'link', 0x6e: 'link', 0x47: 'spec', 0x3f: 'external', 0x4c: 'virtual', 0x72: 'str_base', 0x73: 'addr_base'}


class Elf:
    """Sections, symbols and relocations of a 32-bit big-endian or 64-bit little-endian file."""
    def __init__(self, path):
        b = self.b = open(path, 'rb').read()
        self.wide = b[4] == 2; self.e = '<' if b[5] == 1 else '>'
        if self.wide: shoff, = struct.unpack_from(self.e + 'Q', b, 40); n, sx = struct.unpack_from(self.e + 'HH', b, 60); f, z = 'IIQQQQIIQQ', 64
        else: shoff, = struct.unpack_from(self.e + 'I', b, 32); n, sx = struct.unpack_from(self.e + 'HH', b, 48); f, z = '10I', 40
        heads = [struct.unpack_from(self.e + f, b, shoff + z * i) for i in range(n)]
        self.names = [self.text(heads[sx][4] + h[0]) for h in heads]; self.heads = heads
        self.sec = {}
        for name, h in zip(self.names, heads):
            if h[1] != 8: self.sec.setdefault(name, b[h[4]:h[4] + h[5]])
    def text(self, at): return self.b[at:self.b.index(b'\0', at)].decode('latin1')
    def symbols(self):
        """(name, value, section number, type)"""
        for h in self.heads:
            if h[1] != 2: continue
            strings = self.heads[h[6]][4]
            for i in range(h[5] // h[9]):
                at = h[4] + i * h[9]
                if self.wide: n, info, _, sh, value, _ = struct.unpack_from(self.e + 'IBBHQQ', self.b, at)
                else: n, value, _, info, _, sh = struct.unpack_from(self.e + 'IIIBBH', self.b, at)
                yield self.text(strings + n), value, sh, info & 15


def leb(b, i, signed=False):
    r = s = 0
    while True:
        c = b[i]; i += 1; r |= (c & 127) << s; s += 7
        if c < 128: return (r - (1 << s) if signed and c & 64 else r), i


class Die:
    __slots__ = ('tag', 'at', 'kids', 'up', 'unit', 'memo')


def read(elf):
    """All entries by offset, and the compile units, of DWARF 2 to 5."""
    s = elf.sec; b = s['.debug_info']; ab = s['.debug_abbrev']; e = elf.e; out = {}; units = []; pos = 0; tables = {}
    strs = s.get('.debug_str', b''); line = s.get('.debug_line_str', b''); so = s.get('.debug_str_offsets', b''); ad = s.get('.debug_addr', b'')
    def cstr(d, at): return d[at:d.index(b'\0', at)].decode('latin1')
    while pos < len(b):
        ln, ver = struct.unpack_from(e + 'IH', b, pos); end = pos + 4 + ln; cu = pos
        if ver >= 5: ut, asz, abo = struct.unpack_from(e + 'BBI', b, pos + 6); i = pos + 12; assert ut == 1
        else: abo, asz = struct.unpack_from(e + 'IB', b, pos + 6); i = pos + 11
        if abo not in tables:
            t = tables[abo] = {}; j = abo
            while j < len(ab):
                c, j = leb(ab, j)
                if not c: break
                tag, j = leb(ab, j); ch = ab[j]; j += 1; at = []
                while True:
                    a, j = leb(ab, j); f, j = leb(ab, j); k = None
                    if f == 0x21: k, j = leb(ab, j, True)
                    if not a and not f: break
                    at.append((ATTR.get(a), f, k))
                t[c] = (tag, ch, at)
        abt = tables[abo]; up = None; unit = None; late = []; pos = end
        while i < end:
            me = i; c, i = leb(b, i)
            if not c:
                up = up.up if up else None
                if up is None: break
                continue
            tag, ch, at = abt[c]; d = Die(); d.tag = tag; d.at = A = {}; d.kids = []; d.up = up; d.memo = None
            if unit is None: unit = d; units.append(d)
            d.unit = unit
            for a, f, k in at:
                if f == 0x13: v = struct.unpack_from(e + 'I', b, i)[0] + cu; i += 4
                elif f in (0xb, 0x11, 0xc): v = b[i]; i += 1
                elif f == 0x19: v = True
                elif f == 0x21: v = k
                elif f in (0x25, 0x29): v = ('strx' if f == 0x25 else 'addrx', b[i]); i += 1
                elif f in (0x26, 0x2a): v = ('strx' if f == 0x26 else 'addrx', struct.unpack_from(e + 'H', b, i)[0]); i += 2
                elif f in (0x27, 0x2b): v = ('strx' if f == 0x27 else 'addrx', int.from_bytes(b[i:i + 3], 'little')); i += 3
                elif f in (0x1a, 0x1b): v, i = leb(b, i); v = ('strx' if f == 0x1a else 'addrx', v)
                elif f == 8: q = b.index(b'\0', i); v = b[i:q].decode('latin1'); i = q + 1
                elif f in (0xe, 0x1f): v = cstr(strs if f == 0xe else line, struct.unpack_from(e + 'I', b, i)[0]); i += 4
                elif f in (5, 0x12): v, = struct.unpack_from(e + 'H', b, i); i += 2
                elif f in (6, 0x17): v, = struct.unpack_from(e + 'I', b, i); i += 4
                elif f in (7, 0x14): v, = struct.unpack_from(e + 'Q', b, i); i += 8
                elif f == 0x10: v, = struct.unpack_from(e + 'I', b, i); i += 4
                elif f == 1: v = b[i:i + asz]; i += asz
                elif f == 0xd: v, i = leb(b, i, True)
                elif f in (0xf, 0x15, 0x22, 0x23): v, i = leb(b, i)
                elif f in (0xa, 0x18, 3, 4, 9):
                    if f == 0xa: n = b[i]; i += 1
                    elif f == 3: n, = struct.unpack_from(e + 'H', b, i); i += 2
                    elif f == 4: n, = struct.unpack_from(e + 'I', b, i); i += 4
                    else: n, i = leb(b, i)
                    v = (i, b[i:i + n]); i += n
                elif f == 0x1e: v = b[i:i + 16]; i += 16
                else: raise SystemExit('form %#x of the debug information is not known' % f)
                if a:
                    if type(v) is tuple and v[0] == 'strx': late.append((A, a, v[1]))
                    else: A[a] = v
            out[me] = d
            if up is not None: up.kids.append(d)
            if ch: up = d
            elif up is None: break
        base = unit.at.get('str_base', 8)
        for A, a, k in late: A[a] = cstr(strs, struct.unpack_from(e + 'I', so, base + 4 * k)[0])
    return out, units


class Type:
    """kind: base enum pointer array class function memptr void"""
    __slots__ = ('kind', 'size', 'enc', 'name', 'to', 'n', 'union', 'members', 'vptr', 'unit')
    def __init__(self, kind, size=0, **k):
        self.kind = kind; self.size = size; self.enc = self.name = self.to = self.n = self.union = self.members = self.unit = None; self.vptr = -1
        for a, v in k.items(): setattr(self, a, v)


class Side:
    """The types and variables of one compiler."""
    def __init__(self, console):
        self.console = console; self.ptr = 4 if console else 8; self.classes = {}; self.units = {}; self.vtables = {}; self.differ = set(); self.known = {}
    def qualified(self, d):
        n = [d.at.get('name') or '']; u = d.up
        while u is not None and u.tag in CLASS + (0x39,): n.append(u.at.get('name') or ''); u = u.up
        return '::'.join(reversed(n))
    def type_of(self, dies, ref):
        if ref is None: return VOID
        d = dies[ref]
        if d.memo: return d.memo
        t = d.tag; a = d.at
        if t in (0x16, 0x26, 0x35, 0x37): r = self.type_of(dies, a.get('type'))
        elif t == 0x24: r = Type('base', a['size'], enc=a['enc'], name=a['name'])
        elif t == 4: r = Type('enum', a.get('size', 4), name=a.get('name'))
        elif t in (0xf, 0x10, 0x42): r = d.memo = Type('pointer', self.ptr); r.to = self.type_of(dies, a.get('type'))
        elif t == 1:
            r = self.type_of(dies, a['type'])
            for k in reversed([k for k in d.kids if k.tag == 0x21]):
                n = k.at['count'] if 'count' in k.at else k.at['upper'] + 1 if 'upper' in k.at else 0
                if type(n) is not int or n >= 1 << 31: n = 0
                r = Type('array', n * r.size, n=n, to=r)
        elif t in CLASS:
            r = d.memo = Type('class', a.get('size', 0), name=self.qualified(d), union=t == 0x17, unit=d.unit.at['name'])
            if 'size' in a and not a.get('decl'): self.members(dies, d, r); self.keep(r)
        elif t == 0x15: r = Type('function')
        elif t == 0x1f: r = Type('memptr', a.get('size', 2 * self.ptr))
        else: raise SystemExit('type with tag %#x is not known' % t)
        d.memo = r; return r
    def place(self, v):
        if type(v) is tuple: assert v[1][0] in (0x23, 0x10), v; return leb(v[1], 1)[0]
        return v or 0
    def members(self, dies, d, r):
        r.members = []; anon = 0; base = lambda n: '<%s>' % plain_name(last_name(n))
        for k in d.kids:
            a = k.at; n = a.get('name')
            if k.tag == 0xd and 'type' in a and ('loc' in a or 'databit' in a or (r.union and not a.get('external'))):
                t = self.type_of(dies, a['type']); at = self.place(a.get('loc'))
                if n and n.startswith('_vptr'): r.vptr = at; continue
                if not n: n = '(%d)' % anon; anon += 1
                if 'bits' in a:
                    if self.console: z = a.get('size', t.size); bit = (at, z, 8 * z - a['bitoff'] - a['bits'], a['bits'])
                    else: q = a['databit']; bit = (q // 8, 8, q % 8, a['bits'])
                    r.members.append((n, bit[0], t, bit))
                else: r.members.append((n, at, t, None))
            elif k.tag == 0x1c:
                t = self.type_of(dies, a['type']); assert not a.get('virtual'), r.name
                r.members.append((base(t.name or ''), self.place(a.get('loc')), t, None))
    def keep(self, r):
        old = self.classes.setdefault(r.name, r); last_name(r.name) and self.known.setdefault(plain_name(r.name), r)
        if old.size != r.size: self.differ.add(r.name)
    def full(self, t):
        """The class with its members, which a unit may only have declared."""
        return t if t.kind != 'class' or t.members is not None else self.known.get(plain_name(t.name), t) if last_name(t.name) else t
    def vtable_place(self, t):
        t = self.full(t)
        if t.kind != 'class' or t.members is None: return -1
        if t.vptr >= 0: return t.vptr
        for n, at, u, _ in t.members:
            if n[0] == '<':
                v = self.vtable_place(u)
                if v >= 0: return at + v
        return -1
VOID = Type('void')


def plain_name(n):
    """Names of templates are written in two ways, and the names of vtables in symbols.txt in a third."""
    for a, b in (('short unsigned int', 'unsigned short'), ('short int', 'short'), ('long unsigned int', 'unsigned long'), ('void *', 'voidPtr')): n = n.replace(a, b)
    return re.sub(r'[^A-Za-z0-9]+', '_', n).strip('_').lower()


def last_name(n):
    """The name without the outer classes."""
    depth = 0
    for i in range(len(n) - 1, 0, -1):
        depth += (n[i] == '>') - (n[i] == '<')
        if not depth and n[i - 1:i + 1] == '::': return n[i + 1:]
    return n


def all_types(side, dies):
    for r, d in dies.items():
        if d.tag in CLASS: side.type_of(dies, r)


def console_unit(path):
    elf = Elf(path); dies, units = read(elf)
    rel = {}; info = elf.names.index('.debug_info'); syms = list(elf.symbols())
    for h in elf.heads:
        if h[1] == 4 and h[7] == info:
            for i in range(h[5] // 12):
                at, inf, add = struct.unpack_from('>IIi', elf.b, h[4] + 12 * i); rel[at] = (syms[inf >> 8], add)
    return elf, dies, units, rel


def load_console(objects, tak2):
    """Reading the console's side takes most of the time, so what comes out is kept beside the objects."""
    keep = objects + '/console.pkl'; inputs = glob.glob(objects + '/*.o') + [__file__, tak2 + '/config/G2FE78/splits.txt', tak2 + '/config/G2FE78/symbols.txt']
    if os.path.exists(keep) and os.path.getmtime(keep) > max(map(os.path.getmtime, inputs)):
        return pickle.load(open(keep, 'rb'))
    side = read_console(objects, tak2)
    with open(keep + '.new', 'wb') as f: pickle.dump(side, f)
    os.replace(keep + '.new', keep); return side


def read_console(objects, tak2):
    side = Side(True); starts = {}; unit = None; address = {}
    for l in open(tak2 + '/config/G2FE78/splits.txt'):
        if l[:1] not in '\t \n' and l.rstrip().endswith(':'): unit = os.path.basename(l.strip()[:-1]).split('.')[0]
        m = re.match(r'\s+(\.\w+)\s+start:0x([0-9A-F]+)', l)
        if m: starts[unit, m[1]] = int(m[2], 16)
    for l in open(tak2 + '/config/G2FE78/symbols.txt'):
        m = re.match(r'(\S+) = (\.\w+):0x([0-9A-F]+); // type:(\w+)', l)
        if m: address[m[1]] = (int(m[3], 16), m[4])
    for path in sorted(glob.glob(objects + '/*.o')):
        u = os.path.basename(path)[:-2]; elf, dies, units, rel = console_unit(path); all_types(side, dies)
        side.units[u] = v = {}
        for d in dies.values():
            loc = d.at.get('location')
            if d.tag != 0x34 or 'type' not in d.at or type(loc) is not tuple or loc[1][:1] != b'\x03': continue
            sym, add = rel.get(loc[0] + 1, (None, 0))
            if not sym: continue
            name, value, sh, kind = sym
            if sh in (0, 0xfff2): at = address.get(name, (0,))[0]                     # defined by another unit, or common
            else: at = starts.get((u, elf.names[sh]), 0); at = at + value + add if at else 0
            add_variable(v, d, side.type_of(dies, d.at['type']), at)
    return side, address


def add_variable(v, d, t, at):
    f = d.up
    while f is not None and f.tag not in (0x2e, 0x11): f = f.up
    v.setdefault((d.at.get('name'), function_name(f)), []).append((t, at))


def function_name(d):
    if d is None or d.tag != 0x2e: return ''
    return d.at.get('name') or ''


def load_host(program):
    side = Side(False); elf = Elf(program); dies, units = read(elf); ad = elf.sec.get('.debug_addr', b''); all_types(side, dies)
    for d in dies.values():         # an entry that completes another one
        for k in ('spec', 'abstract'):
            if k in d.at and d.at[k] in dies:
                for a, v in dies[d.at[k]].at.items():
                    if a in ('name', 'type'): d.at.setdefault(a, v)
    for d in dies.values():
        loc = d.at.get('location')
        if d.tag != 0x34 or 'type' not in d.at or type(loc) is not tuple or not loc[1]: continue
        e = loc[1]
        if e[0] == 0xa1:
            i, n = leb(e, 1)
            if n != len(e): continue
            at, = struct.unpack_from('<Q', ad, d.unit.at.get('addr_base', 8) + 8 * i)
        elif e[0] == 3 and len(e) == 9: at, = struct.unpack_from('<Q', e, 1)
        else: continue
        add_variable(side.units.setdefault(os.path.basename(d.unit.at['name']).split('.')[0], {}), d, side.type_of(dies, d.at['type']), at)
    return side, elf


class Join:
    def __init__(self, console, host):
        self.c = console; self.h = host; self.ids = {}; self.lines = []; self.missing = collections.Counter(); self.value = {}
        self.short = collections.defaultdict(set)       # ProDG gives nested classes no outer name everywhere
        for n in console.classes: self.short[plain_name(last_name(n))].add(n)
    def note(self, text): self.missing[text] += 1; return 0
    def add(self, key, text):
        i = self.ids[key] = len(self.lines) + 1; self.lines.append([text]); return i
    def simple(self, text): return self.ids.get(text) or self.add(text, text)
    def join(self, c, h, where):
        c, h = self.c.full(c), self.h.full(h); k = c.kind, h.kind; number = ('base', 'enum')
        if h.kind == 'class' and h.name in ('ScriptBits', 'ScriptValue'): return self.simple('cell')
        if c.kind in number and h.kind in number:
            if c.size != h.size: return self.simple('wide') if (c.size, h.size) == (4, 8) else self.note('%s: numbers of %d and %d bytes' % (where, c.size, h.size))
            return self.simple('%s\t%d\t%d' % ('char' if c.name == 'char' else 'float' if c.enc == 4 and h.enc == 4 else 'int', c.size, h.size))
        if k == ('pointer', 'pointer'):
            key = 'pointer', id(self.c.full(c.to)) if c.to.kind == 'class' else self.shape(c.to), id(self.h.full(h.to)) if h.to.kind == 'class' else self.shape(h.to)
            if key in self.ids: return self.ids[key]
            i = self.add(key, ''); t = 0
            if 'function' in (c.to.kind, h.to.kind): self.lines[i - 1][0] = 'code'; return i
            if c.to.kind != 'void' and h.to.kind != 'void':
                a, b = self.c.full(c.to), self.h.full(h.to)
                if a.kind == 'class' and a.members is None or b.kind == 'class' and b.members is None: self.note('no members of %s are known (pointer at %s)' % (h.to.name, where))
                else: t = self.join(a, b, where + '*')
            self.lines[i - 1][0] = 'pointer\t%d' % t; return i
        if (c.size, h.size) == (4, 8) and 'array' not in k and 'class' not in k: return self.simple('wide')
        if k == ('memptr', 'memptr') or h.kind == 'memptr' and c.kind == 'class' and not c.name and c.size == 8: return self.simple('member')
        if k == ('array', 'array'):
            if c.n != h.n: self.note('%s: %d and %d elements' % (where, c.n, h.n))
            t = self.join(c.to, h.to, where + '[]')
            return t and self.simple('array\t%d\t%d' % (min(c.n, h.n), t))
        if k == ('class', 'class'): return self.classes(c, h, where)
        return self.note('%s: %s %s and %s %s' % (where, c.kind, c.name or '', h.kind, h.name or ''))
    def shape(self, t): return (t.kind, t.size, t.enc, t.n, self.shape(t.to) if t.to and t.to.kind != 'class' else id(t.to))
    def classes(self, c, h, where):
        if c.members is None or h.members is None: return self.note('%s: no members of %s are known' % (where, h.name))
        key = 'class', h.name if h.name and not h.name.endswith('::') else id(h)
        if key in self.ids: return self.ids[key]
        name = h.name if h.name and not h.name.endswith('::') else '(in %s)' % where
        if plain_name(last_name(c.name)) != plain_name(last_name(h.name)): self.note('%s: %s there is %s here' % (where, c.name, h.name))
        i = self.add(key, ''); line = self.lines[i - 1]; mine = {m[0]: m for m in h.members}; plain = not c.union and c.size <= 64
        for n, at, t, bit in c.members:
            m = mine.pop(n, None)
            if not m: self.note('%s has no member %s here (at %#x on the console)' % (name, n, at)); continue
            if bit and m[3]: line.append('F\t%d\t%d\t%d\t%d\t%d\t%d\t%s' % (at, bit[1], bit[2], m[1], m[3][2], min(bit[3], m[3][3]), n)); plain = False; continue
            j = self.join(t, m[2], name + '.' + n)
            if j: line.append('M\t%d\t%d\t%d\t%s' % (at, m[1], j, n))
            u = self.c.full(t)
            while u.kind == 'array': u = self.c.full(u.to)
            if u.kind not in ('base', 'class') or u.kind == 'class' and not self.value.get(self.ids.get(('class', u.name))): plain = False
        for n in mine: self.note('%s has no member %s on the console' % (name, n))
        vc, vh = self.c.vtable_place(c), self.h.vtable_place(h)
        plain = plain and vc < 0 and vh < 0; self.value[i] = plain
        line[0] = '%s\t%d\t%d\t%d\t%d\t%d\t%s' % ('union' if c.union else 'struct', c.size, h.size, vc, vh, plain, name); return i


def main():
    objects, program, tak2, out = sys.argv[1:]
    (console, address), (host, elf) = load_console(objects, tak2), load_host(program)
    j = Join(console, host); variables = []; seen = set()
    for unit, there in console.units.items():
        here = host.units.get(unit, {})
        for key, places in there.items():
            mine = here.get(key)
            if not mine or len(mine) != len(places): j.note('variable %s%s of %s: %d on the console, %d here' % (key[0], ' in ' + key[1] if key[1] else '', unit, len(places), len(mine or ()))); continue
            for (t, at), (u, to) in zip(places, mine):
                if not at: j.note('variable %s of %s: its address on the console is not known' % (key[0], unit)); continue
                if at in seen: continue
                i = j.join(t, u, key[0])
                if i: seen.add(at); variables.append('V\t%d\t%d\t%d\t%s\t%s' % (at, to, i, unit, key[0] + (' in ' + key[1] if key[1] else '')))
    # classes that only a vtable tells
    for n, h in list(host.classes.items()):
        names = j.short.get(plain_name(last_name(n)), ())
        if n and ('class', n) not in j.ids and not n.endswith('::') and (n in console.classes or len(names) == 1): j.join(console.classes[n if n in console.classes else next(iter(names))], h, n)
    syms = [s for s in elf.symbols() if s[2] and s[2] < 0xff00]
    plain = subprocess.run(['llvm-cxxfilt'], input='\n'.join(s[0] for s in syms), capture_output=True, text=True, check=True).stdout.split('\n')
    lines = []; code = collections.defaultdict(set); tables = {}
    low = {plain_name(k[1]): i for k, i in j.ids.items() if k[0] == 'class' and type(k[1]) is str}
    for (raw, value, _, kind), text in zip(syms, plain):
        if raw == 'gArena': lines.append('B\t%d' % value)
        if text.startswith('vtable for '): tables[plain_name(text[11:])] = value
        m = re.match(r'FileLayout<(.*)>::kMembers$', text)
        if m and ('class', m[1]) in j.ids: lines.append('K\t%d\t%d' % (value, j.ids['class', m[1]]))
        entry = re.match(r'NativeEntry<.*&(\w+)>::Call\(', text)       # port/script_native.h: stands in the table of the natives for the function
        if kind == 2: code[entry[1] if entry else re.sub(r'\(.*', '', text).replace('::', '__')].add(value)
    for n, (at, kind) in address.items():
        if n.endswith('__vtable'):
            q = plain_name(n[:-8]); i = low.get(q)
            if i: lines.append('X\t%d\t%d\t%d' % (at, tables.get(q, 0), i))
            else: j.note('vtable %s: no class of this name' % n)
        elif kind == 'function':
            for value in sorted(code.get(n, ())): lines.append('C\t%d\t%d\t%s' % (at, value, n))
    with open(out + '.new', 'w') as f:
        for i, l in enumerate(j.lines): f.write('T\t%d\t%s\n' % (i + 1, l[0])); f.writelines(m + '\n' for m in l[1:])
        for l in variables + lines: f.write(l + '\n')
    os.replace(out + '.new', out)
    with open(out + '.unmatched', 'w') as f: f.writelines('%s\n' % n for n in sorted(j.missing))
    for s, n in ((console, 'console'), (host, 'here')):
        if s.differ: print('classes of two sizes, %s: %s' % (n, ' '.join(sorted(s.differ))))
    print('%d types, %d variables, %d without a partner (%s.unmatched)' % (len(j.lines), len(variables), len(j.missing), out))


if __name__ == '__main__':
    sys.setrecursionlimit(1000000); threading.stack_size(1 << 29)       # the graph of the classes is deep
    failed = []; threading.excepthook = lambda a: (failed.append(1), sys.__excepthook__(a.exc_type, a.exc_value, a.exc_traceback))
    t = threading.Thread(target=main); t.start(); t.join(); sys.exit(bool(failed))
