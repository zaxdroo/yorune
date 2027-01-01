"""
Packs the Locker's models, emotes and ways to move into one piece of data that the client and the launcher both read.
    py -B locker_26_71.py            writes locker_data_26_71.h and ../launcher/assets/locker.bin
    py -B locker_26_71.py <folder>   also draws sheets of everything into the folder

The data, all numbers little-endian:
    "LOCK", version u16, models u16, emotes u16, walks u16, then u32 places of the three lists (from the start)
    a model (42 bytes): name 22, tip u16 (place in the texts), kind u8, bone u8, twice u8 (the other one of a pair hangs on the other arm or leg), parts u8, first part u16, colours u8, first colour u16 ..., fly: how, count, life u16 /100, radius, rise, flat
    a part (40 bytes):  parent i8, moves u8, glow u8, px u8 /16, at i16x3 /16, rot i16x3 /10, amp i16x3 /10, origin i16x3 /16, speed u16 /100, phase i16 /100, quads u16, first quad u32
    a quad (5 bytes):   side | colour << 3, depth, a, b, (w - 1) | (h - 1) << 4      side 6: a thin sheet, seen from both sides along z
    a clip (12 bytes):  keys u16, first key u16, length u16 /100, flags u8, effect u8, lead u8 /100, best moment u8 in percent, tip u16
    an emote: name 22, then a clip; a walk: name 22, tip u16, then four clips (standing, walking, running, in the air)
    a key (50 bytes):   time u16 /100, 24 x i16 /10
"""
import os
import struct
import sys
from locker_kit_26_71 import *
import locker_more_26_71 as models
import locker_moves2_26_71 as moves

HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = ['wings', 'head', 'back', 'tail', 'aura', 'pet', 'face', 'hands', 'feet', 'effect']
MOST = {'wings': 16, 'pet': 24}


def fewer(parts, most):
    """At most so many colours: the two that are closest become one, the rarer one goes."""
    n = {}
    for p in parts:
        for c in p.vox.values():
            n[c] = n.get(c, 0) + 1
    to = {}
    while len(n) > most:
        cs = list(n)
        best = min(((sum((a[k] - b[k]) ** 2 for k in range(4)) * min(n[a], n[b]) ** 0.5, i, j) for i, a in enumerate(cs) for j, b in enumerate(cs[:i])))
        a, b = cs[best[1]], cs[best[2]]
        if n[a] > n[b]:
            a, b = b, a
        n[b] += n.pop(a)
        to[a] = b
    def end(c):
        while c in to:
            c = to[c]
        return c
    for p in parts:
        p.vox = {k: end(c) for k, c in p.vox.items()}
    return sorted(n)


def pack():
    texts, colours, parts, quads, mods = bytearray(b'\0'), [], [], bytearray(), []
    def text(s):
        at = len(texts)
        texts.extend(s.encode() + b'\0')
        return at
    for m in models.MODELS:
        pal = fewer(m.parts, MOST.get(m.kind, 20))
        m.palette = pal
        first = len(parts)
        assert len(m.parts) <= 8, m.name
        for p in m.parts:
            qs, low = p.quads()
            p.low, p.flat = low, []
            back = {(d, i, j, w, h, c) for s, d, i, j, w, h, c in qs if s == 4}
            n, start = 0, len(quads)
            for s, d, i, j, i1, j1, c in qs:
                if s == 4 and (5, d + 1, i, j, i1, j1, c) in set(qs):
                    continue
                if s == 5 and (d - 1, i, j, i1, j1, c) in back:
                    s, d = 6, d - 1
                for x in range(i, i1, 16):
                    for y in range(j, j1, 16):
                        w, h = min(16, i1 - x), min(16, j1 - y)
                        quads.extend([s | pal.index(c) << 3, d, x, y, (w - 1) | (h - 1) << 4])
                        p.flat.append((s, d, x, y, x + w, y + h, c))
                        n += 1
            o = [p.origin[k] + low[k] * p.px for k in range(3)]
            parts.append(struct.pack('<bBBB3h3h3h3hHhHI', m.parts.index(p.parent) if p.parent else -1, p.move, p.glow, round(p.px * 16), *[round(v * 16) for v in p.at], *[round(v * 10) for v in p.rot],
                                     *[round(v * 10) for v in p.amp], *[round(v * 16) for v in o], round(p.speed * 100), round(p.phase * 100), n, start // 5))
        fly = getattr(m, 'fly', None) or {}
        mods.append(struct.pack('<22sHBBBBHBBHBBHBBBB', m.name.encode(), text(m.tip), KINDS.index(m.kind), m.bone, m.twice, len(m.parts), first, len(pal), 0, len(colours),
                                fly.get('how', 0), fly.get('count', 0), round(fly.get('life', 0) * 100), fly.get('radius', 0), fly.get('rise', 0), fly.get('flat', 0), 0))
        colours += pal
    names = [m.name for m in models.MODELS]
    keys = bytearray()
    def clip(ks, length, flags=1, fx='', lead=0.18, tip='', best=45):
        first = len(keys) // 50
        for t, p in ks:
            keys.extend(struct.pack('<H24h', round(t * 100), *[max(-32000, min(32000, round(v * 10))) for v in p]))
        return struct.pack('<HHHBBBBH', len(ks), first, round(length * 100), flags, names.index(fx) + 1 if fx else 0, round(lead * 100), best, text(tip) if tip else 0)
    ems = [struct.pack('<22s', e['name'].encode()) + clip(e['keys'], e['length'], e['flags'], e['fx'], e['lead'], e['tip'], e['best']) for e in moves.EMOTES]
    wks = [struct.pack('<22sH', w['name'].encode(), text(w['tip'])) + b''.join(clip(k, n) for k, n in w['clips']) for w in moves.WALKS]
    lists = [b''.join(mods), b''.join(parts), bytes(quads), b''.join(bytes(c) for c in colours), b''.join(ems), b''.join(wks), bytes(keys), bytes(texts)]
    head = 12 + 4 * len(lists)
    at, places = head, []
    for x in lists:
        at = (at + 3) & ~3
        places.append(at)
        at += len(x)
    out = bytearray(b'LOCK' + struct.pack('<4H', 1, len(mods), len(ems), len(wks)) + struct.pack('<8I', *places))
    for p, x in zip(places, lists):
        out.extend(bytes(p - len(out)))
        out.extend(x)
    sizes = dict(zip('models parts quads colours emotes walks keys texts'.split(), map(len, lists)))
    return bytes(out), sizes


if __name__ == '__main__':
    data, sizes = pack()
    with open(os.path.join(HERE, '..', 'launcher', 'assets', 'locker.bin'), 'wb') as f:
        f.write(data)
    with open(os.path.join(HERE, 'locker_data_26_71.h'), 'w', newline='\n') as f:
        f.write('/* Made by locker_26_71.py, which also says what the numbers mean. */\nstatic const uint8_t g_locker_data[] __attribute__((aligned(8))) = {\n')
        for i in range(0, len(data), 32):
            f.write(','.join(map(str, data[i:i + 32])) + ',\n')
        f.write('};\n')
    print(len(models.MODELS), 'models,', len(moves.EMOTES), 'emotes,', len(moves.WALKS), 'ways to move,', len(data), 'bytes', sizes)
    if len(sys.argv) > 1:
        import locker_sheet_26_71
        locker_sheet_26_71.draw(sys.argv[1])
