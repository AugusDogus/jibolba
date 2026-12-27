#!/usr/bin/env python3
"""compare_saves.py CARD FILE CARD FILE [--console [--filled CARD FILE]] [--all]: the records of two saves, number by number. An actor is taken apart by the marks and sizes in its record,
without code of the port. Prints what differs, sorted by the part of the record and its place; --all: every place. Exit code 1 if anything does.
--console: the first save is one of the console's program and the second one of the port at the same moment; what `Allowed` names may differ.
--filled: a third save, of the same run of the port with another value in new memory (tape_run --heap-fill): where that differs, nobody has written."""
import collections, struct, sys
import card_dump
MARK = b'\x12\x34\x56\x78'
def word(b, at): return struct.unpack('>I', b[at:at + 4])[0]
def parts(actor):
    """(name of the part, its place, its bytes) of an actor: from the class of the actor to CActor, then its script threads."""
    d = actor['data']; at = actor['settings']; out = [('settings', 0, d[:at])]
    if len(d) <= at: return out
    if actor['kind'] == 1:
        return out + [('avatar', at, d[at:at + 0x330]), ('inventory', at + 0x330, d[at + 0x330:at + 0x4F0]), ('not written', at + 0x4F0, d[at + 0x4F0:])]
    marks = [i for i in range(at, len(d) - 0x1E0 + 1, 4) if d[i:i + 4] == MARK]
    if not marks: return out + [('?', at, d[at:])]
    simple = max(marks); actor_at = simple + 0xE0; first = at
    known = {4: 'floater', 3: 'mover', 2: 'fighter'}            # CFighter, CMover, CFloater and CSimple begin with a mark
    for n, m in enumerate(marks):
        if m > first and n == 0: out.append(('type %d' % actor['type'], first, d[first:m]))
        end = marks[n + 1] if n + 1 < len(marks) else m + 0xE0
        out.append((['simple', 'floater', 'mover', 'fighter'][len(marks) - 1 - n] if len(marks) - 1 - n < 4 else '?', m, d[m:end]))
    out.append(('actor', actor_at, d[actor_at:actor_at + 0x100])); at = actor_at + 0x100
    mask = word(d, actor_at + 0xE4)
    for t in range(4):
        if not mask >> t & 1: continue
        state, strings = word(d, at + 12), word(d, at + 16); size = 0x34 + state + strings
        out += [('thread head', at, d[at:at + 0x34]), ('thread state', at + 0x34, d[at + 0x34:at + 0x34 + state]), ('thread texts', at + 0x34 + state, d[at + 0x34 + state:at + size])]
        at += (size + 15) // 16 * 16
    return out + [('behind it', at, d[at:])]
def close(p, q):
    a, b = (struct.unpack('>f', struct.pack('>I', v))[0] for v in (p, q))
    return a == a and b == b and abs(a) < 1e6 and abs(b) < 1e6 and abs(a - b) <= max(1e-3 * abs(a), 1e-4) and not (abs(a) < 1e-30 and p)
class Allowed:
    """Differences between the console's save and that of the port with a reason."""
    counts = collections.Counter()
    def __call__(self, part, at, p, q, enemy=None):       # enemy: the record of a CEnemy
        why = None
        # What tests/state/known_differences.txt says of these members; the port sets them, so --filled does not find them.
        if part == 'mover' and at == 4 and q == 0xC7C35000: why = 'CMover::groundY before the mover looks for the ground'
        if part == 'mover' and at in (0x74 + 0x88, 0x74 + 0x94) and not q: why = 'MoverNavigator::unk_88 and detourPositive, old memory on the console'
        if part == 'fighter' and at == 4 and not q: why = 'CFighter::firePower, old memory on the console'
        if part == 'simple' and at == 0xDC and not (p ^ q) & ~0x06000000: why = 'CSimple::scaled and flat, old memory on the console'
        if part == 'simple' and at == 0xDC and not (p ^ q) & ~0x06010000 and (p ^ q) & 0x00010000: why = 'CSimple::touched, whether it touched something in this very frame'
        if enemy and part.startswith('type') and (at == 0 or 0xF0 <= at < 0x168): why = 'state, aim and movement of enemies, which begin with old memory on the console'
        if enemy and part.startswith('type') and at == 0xB8 and p < 0x10000 and not q: why = 'the last two bytes of CEnemy::patrolPath, behind the 50 that are ever set'
        if enemy and part.startswith('type') and at == 0x1C0 and not q and not any(enemy[0x1C4:0x1D0]): why = 'CEnemy::height without a box (CEnemy__SetBoxFromVector does not use it), old memory on the console'
        if enemy and part == 'thread state' and p < 0x100 and q < 0x100: why = 'numbers in the scripts of such enemies'
        if part == 'thread state' and 0 < p >> 16 < 0x200 and 0 < q >> 16 < 0x200 and abs((p & 0xFFFF) - (q & 0xFFFF)) < 16: why = 'handles, a number in a pool and a serial number: such enemies have taken more or fewer of them'
        if 0x7E000000 <= p < 0x81800000 and (q in (0, 1) or 0x80000000 < q < 0x80400000): why = 'addresses of the console'     # port/save_order.h, thread_state.cpp, enemy_save.cpp
        if part == 'thread head' and at == 0x14: why = 'opcodes behind the place where a script goes on, read by nobody'
        if part == 'avatar' and 0x30C <= at < 0x324: why = 'words of a goal that is not set, old memory on the console'
        if not why and close(p, q): why = 'last digits, from the order of sums and products (reference/README.md, Rounding)'
        if why: self.counts[why] += 1
        return why
def compare(a, b, show, allowed=None, filled=None):
    found = collections.defaultdict(list); words = 0
    ra, rb = a.records[0], b.records[0]
    A = {x['key']: x for x in a.actors()}; B = {x['key']: x for x in b.actors()}; F = {x['key']: x for x in filled.actors()} if filled else B
    for k in A.keys() - B.keys(): found['actor is gone', A[k]['type'], 0].append('%08x' % k)
    for k in B.keys() - A.keys(): found['actor is new', B[k]['type'], 0].append('%08x' % k)
    for k in A.keys() & B.keys():
        x, y = A[k], B[k]
        for f in ('flags', 'type', 'kind', 'phases', 'name', 'settings', 'used'):
            if x[f] != y[f] and not (allowed and f == 'phases' and x['kind'] == 1): found['head ' + f, x['type'], 0].append('%08x: %r %r' % (k, x[f], y[f]))
        px, py = parts(x), parts(y)
        if [p[0] for p in px] != [p[0] for p in py]: found['parts', x['type'], 0].append('%08x: %s, %s' % (k, [p[0] for p in px], [p[0] for p in py])); continue
        enemy = next((p[2] for p in px if p[0].startswith('type') and len(p[2]) == 0x210), None)
        for (name, start, u), (_, _, v) in zip(px, py):
            if len(u) != len(v): found[name + ' size', x['type'], 0].append('%08x: %d %d' % (k, len(u), len(v))); continue
            u += bytes(-len(u) % 4); v += bytes(-len(v) % 4); words += len(u) // 4
            for at in range(0, len(u), 4):
                p, q = word(u, at), word(v, at)
                if p != q and k in F and len(F[k]['data']) == len(y['data']) and word(F[k]['data'] + b'\0\0\0', start + at) != word(y['data'] + b'\0\0\0', start + at):
                    allowed.counts['members that nobody has written yet'] += 1; continue
                if p != q and not (allowed and allowed(name, at - (x['settings'] if name == 'avatar' else 0), p, q, enemy)): found[name, x['type'] if name.startswith('type') else -1, at].append('%08x: %08x %08x' % (k, p, q))
    for i, (name, start, size) in enumerate((('level script', 'worldOffset', 's0'), ('pickups', 'pickupsOffset', 's1'), ('instances', 'instancesOffset', 's3'), ('clock', 'clockOffset', 's4'))):
        u, v = ra['data'][ra[start]:ra[start] + ra[size]], rb['data'][rb[start]:rb[start] + rb[size]]
        if name == 'pickups':
            cut = lambda d, r: {d[j * 44 + 12:j * 44 + 16]: d[j * 44:j * 44 + 44] for j in range(r['numPickups'])}
            p, q = cut(u, ra), cut(v, rb); words += 11 * len(p)
            for key in p.keys() | q.keys():
                if p.get(key) != q.get(key) and not (allowed and key in p and key in q and all(word(p[key], i) == word(q[key], i) or allowed(name, i, word(p[key], i), word(q[key], i)) for i in range(0, 44, 4))): found[name, -1, 0].append('%s: %s %s' % (key.hex(), p.get(key, b'').hex(), q.get(key, b'').hex()))
            continue
        if len(u) != len(v): found[name + ' size', -1, 0].append('%d %d' % (len(u), len(v))); continue
        words += len(u) // 4
        for at in range(0, len(u), 4):
            if u[at:at + 4] != v[at:at + 4] and not (allowed and allowed('thread head' if name == 'level script' and at == 0x24 else name, 0x14 if at == 0x24 else at, word(u, at), word(v, at))): found[name, -1, at].append('%s %s' % (u[at:at + 4].hex(), v[at:at + 4].hex()))
    if a.records[1]['data'] != b.records[1]['data']: found['persistent data', -1, 0].append('%d %d bytes' % (len(a.records[1]['data']), len(b.records[1]['data'])))
    print('%d actors, %d words, %d differ' % (len(A), words, sum(len(v) for v in found.values())))
    for (name, kind, at), v in sorted(found.items()): print('  %-16s %s +%#x: %d times, %s' % (name, 'type %d' % kind if kind >= 0 else '', at, len(v), '; '.join(v if show else v[:2])))
    if allowed: print('  allowed: ' + '; '.join('%d %s' % (n, k) for k, n in allowed.counts.items()))
    return found
if __name__ == '__main__':
    load = lambda i: card_dump.Save(sys.argv[i + 1], card_dump.Card(sys.argv[i]).files[sys.argv[i + 1]]['data'])
    a, b = load(1), load(3); filled = load(sys.argv.index('--filled') + 1) if '--filled' in sys.argv else None
    sys.exit(1 if compare(a, b, '--all' in sys.argv, Allowed() if '--console' in sys.argv else None, filled) or card_dump.bad else 0)
