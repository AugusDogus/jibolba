"""console_layouts.py OBJECTS_DIR TYPES.PKL: the types and variables of the game as the console compiler lays them out, read from the debug information in the
objects of the 35 units, compiled by ProDG with -gdwarf-2. file_layouts.py makes the table of the converter from it."""
import glob, os, pickle, re, struct, sys
D = sys.argv[1].rstrip('/') + '/'
def sections(b):
    shoff, = struct.unpack('>I', b[32:36]); n, sx = struct.unpack('>HH', b[48:52])
    sh = [struct.unpack('>10I', b[shoff + 40 * i:shoff + 40 * i + 40]) for i in range(n)]
    st = sh[sx]; nm = lambda o: b[st[4] + o:b.index(b'\0', st[4] + o)].decode()
    return {nm(s[0]): b[s[4]:s[4] + s[5]] for s in sh}
def uleb(b, i):
    r = s = 0
    while True:
        c = b[i]; i += 1; r |= (c & 127) << s; s += 7
        if c < 128: return r, i
def sleb(b, i):
    r = s = 0
    while True:
        c = b[i]; i += 1; r |= (c & 127) << s; s += 7
        if c < 128: return (r - (1 << s) if c & 64 else r), i
AT = {3: 'name', 0xb: 'size', 0x49: 'type', 0x38: 'loc', 2: 'location', 0x2f: 'upper', 0x3e: 'enc', 0xd: 'bits', 0xc: 'bitoff', 0x3c: 'decl', 0x1c: 'const', 0x2007: 'link', 0x4c: 'virt', 0x37: 'count'}
def parse(path):
    s = sections(open(path, 'rb').read()); b = s['.debug_info']; ab = s['.debug_abbrev']; out = {}; pos = 0
    while pos < len(b):
        ln, ver, abo, asz = struct.unpack('>IHIB', b[pos:pos + 11]); end = pos + 4 + ln; cu = pos; i = pos + 11
        abt = {}; j = abo
        while True:
            c, j = uleb(ab, j)
            if not c: break
            tag, j = uleb(ab, j); ch = ab[j]; j += 1; at = []
            while True:
                a, j = uleb(ab, j); f, j = uleb(ab, j)
                if not a and not f: break
                at.append((a, f))
            abt[c] = (tag, ch, at)
        stack = [None]
        while i < end:
            me = i; c, i = uleb(b, i)
            if not c:
                stack.pop()
                if not stack: break
                continue
            tag, ch, at = abt[c]; d = {'tag': tag, 'kids': []}
            for a, f in at:
                if f == 8: e = b.index(b'\0', i); v = b[i:e].decode('latin1'); i = e + 1
                elif f == 1: v = b[i:i + 4]; i += 4
                elif f in (0xb, 0xc, 0x11): v = b[i]; i += 1
                elif f in (5, 0x12): v, = struct.unpack('>H', b[i:i + 2]); i += 2
                elif f in (6, 0x13): v, = struct.unpack('>I', b[i:i + 4]); i += 4; v += cu if f == 0x13 else 0
                elif f == 7: v = b[i:i + 8]; i += 8
                elif f == 0xd: v, i = sleb(b, i)
                elif f == 0xf: v, i = uleb(b, i)
                elif f == 0xa: n = b[i]; v = b[i + 1:i + 1 + n]; i += 1 + n
                elif f == 3: n, = struct.unpack('>H', b[i:i + 2]); v = b[i + 2:i + 2 + n]; i += 2 + n
                elif f == 4: n, = struct.unpack('>I', b[i:i + 4]); v = b[i + 4:i + 4 + n]; i += 4 + n
                else: raise SystemExit('form %x' % f)
                if a in AT: d[AT[a]] = v
            out[me] = d
            if stack[-1] is not None: out[stack[-1]]['kids'].append(me)
            if ch: stack.append(me)
        pos = end
    return out
def off(v):
    if isinstance(v, int): return v
    return uleb(v, 1)[0] if v and v[0] in (0x23, 0x10) else None
# one table for the program: classes by name (all units agree or the difference is reported), types as nested tuples
classes = {}; vars_ = {}; conflicts = {}
def shape(c): return (c[0], c[1], tuple((a, b, re.sub(r"anon:\w+:\w+", 'anon', repr(t)), e, f) for a, b, t, e, f in c[2]))
def run():
    for p in sorted(glob.glob(D + '*.o')):
        if '-g' in os.path.basename(p): continue
        o = parse(p); memo = {}
        def ty(r, depth=0):
            if r is None: return ('void',)
            if r in memo: return memo[r]
            d = o[r]; t = d['tag']
            if t == 0x24: v = ('base', d['name'], d['size'], d['enc'])
            elif t == 4: v = ('enum', d.get('name', '?'), d.get('size', 4))
            elif t in (0xf, 0x10): v = ('ptr', d.get('type'), r)
            elif t in (0x16, 0x26, 0x35): v = ty(d.get('type'))
            elif t in (0x13, 0x17, 2): v = ('struct', d.get('name') or 'anon:%s:%x' % (os.path.basename(p)[:-2], r)); memo[r] = v; add(r, d, v[1]); return v
            elif t == 1:
                n = []
                for k in d['kids']:
                    if o[k]['tag'] == 0x21: n.append(o[k].get('upper', -1) + 1 if isinstance(o[k].get('upper', -1), int) else 0)
                v = ty(d['type'])
                for q in reversed(n): v = ('arr', q & 0xffffffff, v)
            elif t == 0x15: v = ('func',)
            elif t == 0x1f: v = ('memptr', d.get('size', 8))
            else: v = ('?', t)
            memo[r] = v; return v
        def res(t):   # pointers are resolved last, or the graph of the classes would recurse
            if t[0] == 'ptr' and len(t) == 3: return ('ptr', res(ty(t[1])) if o_depth[0] < 6 else ('void',))
            if t[0] == 'arr': return ('arr', t[1], res(t[2]))
            return t
        o_depth = [0]
        def add(r, d, name):
            if d.get('decl') or 'size' not in d: return
            m = []
            for k in d['kids']:
                q = o[k]
                if q['tag'] == 0xd and 'loc' in q: m.append((off(q['loc']), q.get('name', ''), ty(q['type']), q.get('bits'), q.get('bitoff')))
                elif q['tag'] == 0x1c: m.append((off(q['loc']) if 'loc' in q else 0, '<%s%s>' % ('virtual ' if q.get('virt') else '', o[q['type']].get('name', '?') if not q['type'] == r else '?'), ty(q['type']), None, None))
            pend.append((name, d['size'], d['tag'] == 0x17, m))
        pend = []
        for r, d in list(o.items()):
            if d['tag'] in (0x13, 0x17, 2): ty(r)
        for r, d in list(o.items()):
            if d['tag'] == 0x34 and 'name' in d and 'type' in d and not d.get('decl'):
                pass
        done = 0
        while done < len(pend):
            name, size, un, m = pend[done]; done += 1
            c = (size, un, tuple((a, b, res(t), e, f) for a, b, t, e, f in m))
            if name in classes and not name.startswith('anon') and shape(classes[name]) != shape(c): conflicts.setdefault(name, set()).add(os.path.basename(p))
            else: classes[name] = c
        for r, d in o.items():
            if d['tag'] == 0x34 and 'name' in d and 'type' in d and 'location' in d and d['location'][:1] == b'\x03': vars_.setdefault(d.get('link', d['name']), (res(ty(d['type'])), os.path.basename(p)[:-2]))
if __name__ == '__main__':
    run(); pickle.dump((classes, vars_), open(sys.argv[2], 'wb'))
    named = [c for c in classes if not c.startswith('anon')]
    print(len(classes), 'classes,', len(named), 'named,', sum(len(c[2]) for c in classes.values()), 'members;', len(vars_), 'variables; classes that differ between units:', len(conflicts), sorted(conflicts)[:12])
