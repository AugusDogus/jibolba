#!/usr/bin/env python3
"""card_dump.py CARD.raw [--records] [--actors] [--threads]: what a memory card image holds, read without any code of the port or of the game: the card's own
tables with their checksums, the three saves of the game, and the heads of their records. Exit code 1 if something does not add up."""
import datetime, struct, sys, zlib
BLOCK = 0x2000
bad = []
def fault(text): bad.append(text); print('BAD  ' + text)
def sums(b):
    s = sum(struct.unpack('>%dH' % (len(b) // 2), b)); i = sum(0xFFFF ^ v for v in struct.unpack('>%dH' % (len(b) // 2), b))
    s &= 0xFFFF; i &= 0xFFFF
    return (0 if s == 0xFFFF else s, 0 if i == 0xFFFF else i)
def mix(a, b, c):
    M = 0xFFFFFFFF
    a = (a - b - c & M) ^ c >> 13; b = (b - c - a & M) ^ (a << 8 & M); c = (c - a - b & M) ^ b >> 13
    a = (a - b - c & M) ^ c >> 12; b = (b - c - a & M) ^ (a << 16 & M); c = (c - a - b & M) ^ b >> 5
    a = (a - b - c & M) ^ c >> 3; b = (b - c - a & M) ^ (a << 10 & M); c = (c - a - b & M) ^ b >> 15
    return a, b, c
def hash32(d, seed=0):
    M = 0xFFFFFFFF; a = b = 0x9E3779B9; c = seed; n = len(d) // 12 * 12
    for x, y, z in struct.iter_unpack('<3I', d[:n]): a, b, c = mix(a + x & M, b + y & M, c + z & M)
    r = d[n:]; c = c + len(d) & M; r = r + bytes(12 - len(r))
    x, y = struct.unpack('<2I', r[:8]); z, = struct.unpack('<I', b'\0' + r[8:11])
    return mix(a + x & M, b + y & M, c + z & M)[2]
class Card:
    def __init__(self, path):
        self.raw = b = open(path, 'rb').read(); self.files = {}
        self.megabits, self.encoding = struct.unpack('>HH', b[0x22:0x26])
        if len(b) != self.megabits << 17: fault('the file has %d bytes, its head says %d megabits' % (len(b), self.megabits))
        if sums(b[:0x1FC]) != struct.unpack('>HH', b[0x1FC:0x200]): fault('checksum of the head')
        def pick(name, n, area, stored, code):
            good = []
            for i in (n, n + 1):
                x = b[i * BLOCK:(i + 1) * BLOCK]
                if sums(area(x)) == stored(x): good.append((code(x), i, x))
                else: fault('checksum of the %s in block %d' % (name, i))
            return max(good, key=lambda g: g[0])[2] if good else None
        d = pick('directory', 1, lambda x: x[:0x1FFC], lambda x: struct.unpack('>HH', x[0x1FFC:]), lambda x: struct.unpack('>h', x[0x1FFA:0x1FFC])[0])
        t = pick('block table', 3, lambda x: x[4:], lambda x: struct.unpack('>HH', x[:4]), lambda x: struct.unpack('>h', x[4:6])[0])
        if not d or not t: return
        fat = struct.unpack('>4096H', t); self.free = fat[3]; used = set()
        for i in range(127):
            e = d[i * 64:(i + 1) * 64]
            if e[:4] == b'\xff' * 4: continue
            code, maker, _, banner, name, time, icon, fmt, speed, perm, copies, start, length, _, comment = struct.unpack('>4s2sBB32sIIHHBBHHHI', e)
            name = name.split(b'\0')[0].decode('latin1'); chain = []; n = start
            while n != 0xFFFF:
                if n < 5 or n >= self.megabits * 16 or n in used: fault('%s: block %#x is outside of the card or used twice' % (name, n)); break
                used.add(n); chain.append(n); n = fat[n]
            if len(chain) != length: fault('%s: %d blocks in the table, %d in the directory' % (name, len(chain), length))
            self.files[name] = dict(data=b''.join(b[n * BLOCK:(n + 1) * BLOCK] for n in chain), time=time, game=(code + maker).decode('latin1'), perm=perm, banner=banner, icon=icon, fmt=fmt, speed=speed, comment=comment, blocks=length)
        empty = sum(1 for n in range(5, self.megabits * 16) if fat[n] == 0)
        if empty != self.free or empty + len(used) != self.megabits * 16 - 5: fault('%d blocks are free, %d used, the table says %d free' % (empty, len(used), self.free))
RECORD = 'magic level size packedSize s0 s1 s2 s3 s4 worldOffset pickupsOffset actorsOffset numPickups numActors instancesOffset clockOffset levelKey nextScriptId'.split()
class Save:
    def __init__(self, name, data):
        w = struct.unpack('>5I', data[:20]); x = 0; self.records = []
        if w[3] != 0xABBEABBE: fault(name + ': no head'); return
        for v in struct.unpack('>%dI' % w[4], data[0x20:0x20 + 4 * w[4]]): x ^= v
        if x != w[2]: fault(name + ': checksum of the head block')
        self.title, self.comment = (data[a:a + 32].split(b'\0')[0].decode('latin1') for a in (0x20, 0x40))
        first, last = data[BLOCK:BLOCK + 16], data[-0x20:-0x10]
        if first != last: fault(name + ': the stamps differ, the save was not written to its end')
        self.time, magic, self.version = struct.unpack('>QII', first)
        if magic != 0xABADFADE: fault(name + ': no stamp')
        f = self.file = data[BLOCK + 0x20:-0x20]       # the game reads the first 0x11810 bytes; the checksum covers 0x1E0 more, which the last block holds as well
        if hash32(f[0x10:0x150]) != struct.unpack('>I', f[:4])[0]: fault(name + ': checksum of the records')
        if hash32(f[0x1F0:0x1F0 + 0x11800]) != struct.unpack('>I', f[4:8])[0]:
            fault(name + ': checksum of the data')
        for i in range(2):
            r = dict(zip(RECORD, struct.unpack('>18i', f[0x10 + 0xA0 * i:0x10 + 0xA0 * i + 72]))); h = f[0x10 + 0xA0 * i:0x10 + 0xA0 * (i + 1)]
            r['used'], _, r['packedOffset'], r['phase'], r['collected'] = struct.unpack('>5i', h[0x54:0x68]); r['volumes'] = struct.unpack('>3f', h[0x68:0x74]); r['date'] = struct.unpack('>8i', h[0x74:0x94]); r['stereo'], r['rumble'] = struct.unpack('>2i', h[0x98:0xA0])
            r['data'] = b''
            if r['used']:
                p = f[0x1F0 + r['packedOffset']:]; size, packed, sum1, sum2 = struct.unpack('>4I', p[4:20])
                if p[:4] != b'CMP1': fault('%s: record %d has no packed block' % (name, i))
                elif hash32(p[20:20 + packed]) != sum2: fault('%s: checksum of the packed record %d' % (name, i))
                else:
                    r['data'] = zlib.decompress(p[20:20 + packed])
                    if len(r['data']) != size or hash32(r['data']) != sum1: fault('%s: checksum of record %d' % (name, i))
            self.records.append(r)
    def actors(self):
        r = self.records[0]; at = r['actorsOffset']
        for i in range(r['numActors']):
            v = struct.unpack('>4iI4i3fi2HB39s', r['data'][at:at + 0x60]); n = v[2]
            yield dict(at=at, key=v[0] & 0xFFFFFFFF, flags=v[1], type=v[3], kind=v[4], scripts=v[5:9], pos=v[9:12], settings=v[13], used=v[14], phases=v[15], name=v[16].split(b'\0')[0].decode('latin1'), data=r['data'][at + 0x60:at + 0x60 + n])
            at += 0x60 + n
def main():
    card = Card(sys.argv[1]); print('%s: %d megabits, %s free of %d blocks' % (sys.argv[1], card.megabits, getattr(card, 'free', '?'), card.megabits * 16 - 5))
    for name, f in sorted(card.files.items()):
        when = datetime.datetime(2000, 1, 1) + datetime.timedelta(seconds=f['time'])
        print('%s %s: %d blocks, %s' % (f['game'], name, f['blocks'], when))
        if not f['game'].startswith('G2F'): continue
        s = Save(name, f['data'])
        if not s.records: continue
        print('    "%s" / "%s", version %x' % (s.title, s.comment, s.version))
        for r in s.records[:2]:
            if '--records' in sys.argv: print('   ', {k: v for k, v in r.items() if k != 'data'})
        if '--actors' in sys.argv:
            for a in s.actors(): print('    actor %08x kind %d type %d %s settings %d data %d' % (a['key'], a['kind'], a['type'], a['name'], a['used'], len(a['data'])))
    return 1 if bad else 0
if __name__ == '__main__': sys.exit(main())
