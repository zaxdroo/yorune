"""More things to wear: what came in the second round. See locker_kit_26_71.py for how it works."""
import math
from locker_kit_26_71 import *
import locker_models_26_71 as first
from locker_models_26_71 import model, aura, two_part_wing, chain, K, W_, CORAL, CORAL_D, RISE, ORBIT, FALL, BURST, ABOVE, STAR, HEART

GOLD, GOLD_D, STEEL, STEEL_D = rgb('ffd23e'), rgb('d9a420'), rgb('c3ccd8'), rgb('7d8796')


def speckle(a, b, n=6):
    return lambda i, j, k: b if (i * 3 + j * 5 + k * 7) % n == 0 else a


def ball(p, x, y, z, r, c, flat=1.0):
    n = int(r + 1)
    for i in range(-n, n + 1):
        for j in range(-n, n + 1):
            for k in range(-n, n + 1):
                if math.sqrt((i + .5) ** 2 + ((j + .5) / flat) ** 2 + (k + .5) ** 2) <= r:
                    p.put(x + i, y + j, z + k, c(i, j, k) if callable(c) else c)
    return p


# ---- wings ---------------------------------------------------------------------------------------------------------------------

def wings():
    # the night sky: the shape of a moth, stars that shine
    a = Art(22, 27)
    a.fill([(0.5, 15), (6, 24), (15, 26.5), (21.5, 23), (20, 15), (13, 12.5), (16.5, 6), (12, 1), (5, 4), (1, 10)], lambda x, y: mix(rgb('2a1e63'), rgb('b04fd0'), (math.sin(x * .45 + y * .22) + 1) / 2 * (0.35 + y / 40)))
    a.rim(rgb('14102e'))
    for x, y in ((5, 19), (10, 22), (15, 20), (18, 23), (8, 15), (12, 16), (7, 8), (11, 5), (4, 11), (16, 24), (13, 9)):
        a.dot(x, y, rgb('fff6c8'))
        if (x + y) % 3 == 0:
            for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                a.dot(x + i, y + j, rgb('d9b8ff'))
    two_part_wing(model('Galaxy wings', 'A piece of the night sky, stars included', 'wings', twice=True), a, (0, 15), 10, (0.9, 18.5, -2.9), (-4, 24, 2), (2, 15, 3), 0.45, glow=True)

    # leaves on a branch
    a = Art(22, 26)
    greens = [rgb('2f7d3b'), rgb('4fa84a'), rgb('86cc5a'), rgb('3b9147')]
    for i in range(9):
        t = i / 8
        x, y = 1 + 18 * t, 14 + 8.5 * math.sin(t * 2.1)
        a.feather(x, y, -78 + 46 * t, 11.5 - 3 * t, 5.0, greens[i % 4], greens[(i + 2) % 4], rgb('245f30'))
        if i:
            a.feather(x, y, 62 - 30 * t, 5.5, 3.6, greens[(i + 1) % 4], rgb('a9e070'), rgb('2f7d3b'))
    for i in range(25):
        t = i / 24
        a.line(1 + 18 * t, 14 + 8.5 * math.sin(t * 2.1), 1.2 + 18 * t, 14 + 8.5 * math.sin(t * 2.1), 1.3, rgb('7a5230'))
    two_part_wing(model('Leaf wings', 'Grown, not made', 'wings', twice=True), a, (0, 13), 9, (1.0, 18, -2.9), (-4, 24, 3), (2, 13, 3), 0.4)

    # every feather another colour
    a = Art(23, 27)
    rain = [rgb(c) for c in ('ff5468', 'ff9a3c', 'ffd84a', '5cc86a', '4bb4f0', '6a6cf0', 'c26bf0')]
    for row, (ln, wd) in enumerate(((20, 3.9), (11.5, 3.6))):
        for i in range(10 - row):
            t = 1 - i / 9.5
            x, y = 1 + 18 * t, 15.5 + 7.5 * math.sin(t * 2.0)
            c = rain[(i + row * 2) % 7]
            a.feather(x, y, -52 - 38 * (1 - t), ln - abs(t - 0.7) * 13 * (1 - row * .5), wd, mix(c, W_, .25), c, mix(c, K, .25))
    for i in range(20):
        t = i / 19
        a.line(1 + 18 * t, 15.5 + 7.5 * math.sin(t * 2), 1.2 + 18 * t, 15.5 + 7.5 * math.sin(t * 2), 2.2, W_)
    two_part_wing(model('Rainbow wings', 'Seven colours and a white arm', 'wings', twice=True), a, (0, 15), 9, (1.0, 19, -2.9), (-5, 24, 3), (2, 14, 3), 0.5)

    # folded paper
    a = Art(22, 24)
    a.fill([(0.5, 9), (12, 23.5), (11, 11)], rgb('ffffff')).fill([(12, 23.5), (21.5, 19), (11, 11)], rgb('dfe6f0')).fill([(0.5, 9), (11, 11), (8, 2)], rgb('cbd5e3')).fill([(11, 11), (21.5, 19), (15, 7.5)], rgb('f2f5fa')).fill([(11, 11), (15, 7.5), (8, 2)], rgb('b9c6d8'))
    a.line(0.5, 9, 12, 23, 0.8, rgb('a9b7cb')).line(11, 11, 12, 23, 0.8, rgb('a9b7cb')).line(11, 11, 21, 19, 0.8, rgb('a9b7cb'))
    two_part_wing(model('Paper wings', 'Folded from one sheet', 'wings', twice=True), a, (0, 9), 11, (0.8, 17.5, -2.8), (-4, 22, 2), (2, 17, 4), 0.7)


# ---- on the head ------------------------------------------------------------------------------------------------------------------

def hats():
    m = model('Pirate hat', 'Goes with the eyepatch', 'head', HEAD)
    p = m.part(at=(0, 7.4, 0), rot=(-4, 0, 0), px=1, origin=(-7, 0, -5))
    black, rim = rgb('27252c'), GOLD
    p.box(2, 0, 1, 10, 2, 9, speckle(black, rgb('35323b'), 7))
    for i in range(14):
        h = 3 + round(3.4 * math.sin(math.pi * (i + .5) / 14))
        for z in (0, 10):
            for j in range(h):
                p.put(i, j, z if z == 0 else z - 0, rim if j == h - 1 else black)
    p.box(0, 0, 0, 1, 3, 11, black).box(13, 0, 0, 1, 3, 11, black)
    p.art([".www.", "wkwkw", "wwwww", ".w.w."], {'w': W_, 'k': K}, 4, 1, 11)

    m = model('Viking helmet', 'Two horns, no mercy', 'head', HEAD)
    p = m.part(at=(0, 5.6, 0), px=1, origin=(-5, 0, -5))
    for y, r in ((0, 5.3), (1, 5.3), (2, 5.1), (3, 4.5), (4, 3.2)):
        for x in range(10):
            for z in range(10):
                d = max(abs(x - 4.5), abs(z - 4.5)) * .55 + math.hypot(x - 4.5, z - 4.5) * .5
                if d <= r and (y > 2 or d > r - 1.4):
                    p.put(x, y, z, GOLD_D if y == 0 else GOLD if x in (4, 5) else STEEL if (x + z) % 5 else STEEL_D)
    p.box(4, -3, 9, 2, 3, 1, GOLD)
    for s in (1, -1):
        h = m.part(at=(5.0 * s, 7.6, 0), rot=(0, 0, -52 * s), px=0.5, origin=(-2, 0, -2)).box(0, 0, 0, 4, 6, 4, speckle(rgb('e9dfc0'), rgb('d3c59c')))
        m.part(at=(0, 2.8, 0), rot=(0, 0, 42 * s), px=0.5, parent=h, origin=(-1.5, 0, -1.5)).box(0, 0, 0, 3, 6, 3, rgb('f3ebd2')).box(1, 6, 1, 1, 3, 1, W_)

    m = model("Chef's hat", 'Smells of fresh bread', 'head', HEAD)
    p = m.part(at=(0, 7.4, 0), rot=(-5, 0, 4), px=1, origin=(-5, 0, -5))
    p.box(0, 0, 0, 10, 4, 10, lambda i, j, k: None if (i in (0, 9) and k in (0, 9)) else rgb('e9edf3') if (i if k in (0, 9) else k) % 3 == 0 else W_)
    for x, z in ((2, 2), (7, 2), (2, 7), (7, 7), (5, 5)):
        ball(p, x, 6, z, 3.1, lambda i, j, k: rgb('ffffff') if j >= 0 else rgb('e3e8f0'))

    m = model('Flower crown', 'Daisies and roses, freshly picked', 'head', HEAD)
    p = m.part(at=(0, 6.6, 0), rot=(-7, 0, 0), px=0.5, origin=(-4.75, 0, -4.75))
    for x in range(19):
        for z in range(19):
            if min(x, z, 18 - x, 18 - z) == 0:
                p.put(x, 0, z, rgb('3f8f45') if (x + z) % 3 else rgb('66b85a')).put(x, 1, z, rgb('4f9f4b') if (x + z) % 4 else rgb('2f7a38'))
    cols = [rgb('ff6b81'), W_, rgb('ffd84a'), rgb('c77bff'), rgb('ff9a3c')]
    for n in range(20):
        side, at = n // 5, 1 + (n % 5) * 4
        x, z = [(at, 19), (19, at), (at, -1), (-1, at)][side]
        c = cols[n % 5]
        for i, j in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (x + (i if side in (0, 2) else 0), 1 + j, z + (i if side in (1, 3) else 0))
            p.put(*q, (GOLD if c != rgb('ffd84a') else CORAL) if i == j == 0 else c)

    m = model('Party hat', 'Every day is a birthday', 'head', HEAD)
    p = m.part(at=(0, 8.0, 0), rot=(-6, 0, 8), px=0.5, origin=(-2.75, 0, -2.75))
    for y in range(16):
        r = 5.6 * (1 - y / 17)
        for x in range(11):
            for z in range(11):
                d = math.hypot(x - 5, z - 5)
                if r - 1.6 < d <= r + .2:
                    a = math.degrees(math.atan2(z - 5, x - 5))
                    p.put(x, y, z, [rgb('ff5468'), rgb('ffd84a'), rgb('4bb4f0')][int((a + y * 18) // 60) % 3])
    ball(p, 5, 17, 5, 2.2, speckle(W_, rgb('ffd84a'), 3))

    m = model('Cowboy hat', 'For the long way west', 'head', HEAD)
    p = m.part(at=(0, 7.6, 0), rot=(-6, 0, 0), px=1, origin=(-7, 0, -7))
    br, hi = rgb('8a5a33'), rgb('a87142')
    for x in range(14):
        for z in range(14):
            if ((x - 6.5) / 7.2) ** 2 + ((z - 6.5) / 6.6) ** 2 <= 1.0:
                up = 2 if x in (0, 13) else 1 if x in (1, 12) else 0
                p.put(x, up, z, hi if (x + z) % 5 else br)
    p.box(3, 1, 3, 8, 4, 8, lambda i, j, k: rgb('3a2517') if j == 0 else None if j == 3 and i in (3, 4) else br if (i + k + j) % 6 else hi)
    p.put(6, 1, 11, GOLD).put(7, 1, 11, GOLD)

    m = model('Bunny ears', 'One of them never stays up', 'head', HEAD)
    fur = rgb('f6f1ea')
    for s in (1, -1):
        e = m.part(at=(2.1 * s, 7.8, 0), rot=(-4, 0, -9 * s), px=0.5, move=SWAY, amp=(3, 0, 3 * s), speed=0.4, origin=(-2, 0, -1)).box(0, 0, 0, 4, 9, 2, fur).box(1, 1, 2, 2, 8, 1, rgb('ffb3c0'))
        m.part(at=(0, 4.4, 0), rot=(0 if s > 0 else 72, 0, 0), px=0.5, parent=e, move=SWAY, amp=(8, 0, 0), speed=0.4, phase=-.1, origin=(-2, 0, -1)).box(0, 0, 0, 4, 8, 2, lambda i, j, k: None if j == 7 and i in (0, 3) else fur).box(1, 0, 2, 2, 6, 1, rgb('ffb3c0'))

    m = model('Antlers', 'Mind the door frames', 'head', HEAD, twice=True)
    p = m.part(at=(2.2, 7.6, 0), rot=(0, 0, -24), px=0.5, origin=(-1, 0, -1))
    wood = speckle(rgb('a47a4e'), rgb('8a6239'), 4)
    p.box(0, 0, 0, 2, 16, 2, wood).box(2, 5, 0, 5, 2, 2, wood).box(6, 7, 0, 2, 5, 2, wood).box(2, 10, 0, 4, 2, 2, wood).box(5, 12, 0, 2, 4, 2, wood).box(-3, 13, 0, 3, 2, 2, wood).box(-4, 15, 0, 2, 3, 2, wood)
    p.box(0, 16, 0, 2, 1, 2, rgb('d9c09a')).box(6, 12, 0, 2, 1, 2, rgb('d9c09a')).box(5, 16, 0, 2, 1, 2, rgb('d9c09a')).box(-4, 18, 0, 2, 1, 2, rgb('d9c09a'))

    m = model('Space helmet', 'Air for two hours', 'head', HEAD)
    p = m.part(at=(0, 0, 0), px=1, origin=(-6, -1, -6))
    glass = rgb('8fd0ff', 90)
    for x in range(12):
        for y in range(11):
            for z in range(12):
                edge = (x in (0, 11)) + (y in (0, 10)) + (z in (0, 11))
                if edge == 0 or edge == 3:
                    continue
                front = z == 11 and 1 < x < 10 and 2 < y < 9
                side = z > 5 and x in (0, 11) and 2 < y < 9
                p.put(x, y, z, glass if front or side else CORAL if y == 1 else rgb('e9edf3') if (x + y + z) % 7 else rgb('cfd6e0'))
    for x in (0, 11):
        for z in (0, 11):
            p.box(x, 1, z, 1, 1, 1, CORAL)
    p.box(-1, 3, 4, 1, 4, 3, rgb('59616e')).box(12, 3, 4, 1, 4, 3, rgb('59616e')).box(12, 7, 5, 1, 6, 1, STEEL).put(12, 13, 5, CORAL)


# ---- in the face ---------------------------------------------------------------------------------------------------------------------
# the face is at z = 4.5, the eyes 3 to 4 above the neck

def faces():
    def glasses(name, tip, rows, pal, arm, **how):
        m = model(name, tip, 'face', HEAD)
        p = m.part(at=(0, 0, 0), px=0.5, origin=(-len(rows[0]) * .25, how.get('y', 2.2), 4.6), glow=how.get('glow', False))
        p.art(rows, pal, d=1)
        n = len(rows[0])
        for x in (0, n - 1):
            p.box(x, how.get('arm_y', len(rows) - 2), -9, 1, 1, 9, arm)
        return m
    glasses('Sunglasses', 'Too cool for the Nether', ["kkkkkkkkkkkkkkkkkkk", "kdddwddk...kdddwddk", "kddwdddk...kddwdddk", ".kdddkk.....kkdddk."], {'k': K, 'd': rgb('34313c'), 'w': rgb('9aa4b5')}, K)
    glasses('Heart glasses', 'The world in pink', [".rr..rr.....rr..rr.", "rprrrrpr...rprrrrpr", "rppppppr...rppppppr", ".rpppprrrrrrrppppr.", "..rppr.......rppr..", "...rr.........rr..."], {'r': rgb('ff4d6d'), 'p': rgb('ff9db2')}, rgb('ff4d6d'), y=1.6, arm_y=3)
    glasses('3D glasses', 'One eye red, one eye blue', ["wwwwwwwwwwwwwwwwwww", "wrrrrrrrwwwbbbbbbbw", "wrrorrrrwwwbbbcbbbw", "wrrrrrrrw.wbbbbbbbw", "wwwwwwwww.wwwwwwwww"], {'w': W_, 'r': rgb('e8453c'), 'o': rgb('ff8b7c'), 'b': rgb('3a86e8'), 'c': rgb('8fc4ff')}, W_, arm_y=3)

    m = model('Eyepatch', 'Nobody asks what is below', 'face', HEAD)
    p = m.part(px=0.5, origin=(-4.5, 2.0, 4.6))
    p.art(["kkkkkk", "kkdkkk", "kkkkkk", ".kkkk."], {'k': K, 'd': rgb('4a4652')}, 10, 0)
    for i in range(18):
        p.put(i, 3 + (17 - i) // 6, 0, rgb('3b2a20')) if not 10 <= i < 16 else None
    p.box(-1, 6, -18, 1, 1, 18, rgb('3b2a20')).box(18, 3, -18, 1, 1, 18, rgb('3b2a20')).box(-1, 4, -19, 20, 1, 1, rgb('3b2a20'))

    m = model('Moustache', 'Waxed every morning', 'face', HEAD)
    m.part(px=0.5, origin=(-4.25, 0.9, 4.6)).art(["h......h.h......h"[:17], "hh..hhhhhhhhh..hh", ".hhhhhhh.hhhhhhh.", "..hhhh.....hhhh.."], {'h': rgb('4a2f1d')}, d=2)

    m = model('Fox mask', 'For festivals at night', 'face', HEAD)
    p = m.part(px=0.5, origin=(-4.5, 0.2, 4.6))
    rows = ["rr..............rr", "rpr............rpr", "rppr..........rppr", "rwwwwwwwwwwwwwwwwr", "wwwwwwwrrrrwwwwwww", "wwwwwwwwrrwwwwwwww", "wwkkkwwwwwwwwkkkww", "wwwkkkkwwwwkkkkwww", "wwwwwwwwwwwwwwwwww", "wrrrwwwwwwwwwwrrrw", ".wwrrrwwwwwwrrrww.", "..wwwwwwkkwwwwww..", "...wwwwrrrrwwww...", "....wwwwwwwwww....", "......wwwwww......"]
    p.art(rows, {'w': W_, 'r': rgb('d8343f'), 'p': rgb('ff9a8c'), 'k': K})
    p.box(7, 1, 1, 4, 4, 2, lambda i, j, k: K if k == 1 and j == 3 and i in (1, 2) else W_)
    p.box(-1, 5, -8, 1, 1, 9, rgb('d8343f')).box(18, 5, -8, 1, 1, 9, rgb('d8343f'))

    m = model('Oni mask', 'Red, angry, with tusks', 'face', HEAD)
    p = m.part(px=0.5, origin=(-4.5, 0.3, 4.6))
    rows = ["..rrrrrrrrrrrrrr..", ".rrrrrrrrrrrrrrrr.", "rrddrrrrrrrrrrddrr", "rrdddrrrrrrrrdddrr", "rryyddrrrrrrddyyrr", "rrkyyyrrrrrryyykrr", "rrryyrrrrrrrryyrrr", "rrrrrrrdrrdrrrrrrr", "rrrrrrrrrrrrrrrrrr", "rrrkkkkkkkkkkkkrrr", "rrwkwwkwwwwkwwkwrr", "rrwkkwkkkkkkwkkwrr", ".rrrkkkkkkkkkkrrr.", "..rrrrrrrrrrrrrr.."]
    p.art(rows, {'r': rgb('b3242d'), 'd': rgb('6d1219'), 'y': GOLD, 'k': K, 'w': W_}).box(7, 5, 1, 4, 3, 2, rgb('c8333a'))
    for s in (0, 1):
        p.box(3 + 11 * s, 14, -1, 1, 4, 1, rgb('e9dfc0')).box(2 + 13 * s, 13, -1, 1, 3, 1, rgb('cdbf94'))

    m = model("Plague doctor's mask", 'The cure is a long beak', 'face', HEAD)
    p = m.part(px=1, origin=(-4.5, 0, 4.1)).box(0, 0, 0, 9, 8, 1, speckle(rgb('3a322c'), rgb('4a4038')))
    for x in (1, 6):
        p.box(x, 3, 1, 2, 2, 1, rgb('b9402f'))
    b = m.part(at=(0, 2.0, 5.0), rot=(8, 0, 0), px=1, origin=(-1.5, -1.5, 0)).box(0, 0, 0, 3, 3, 3, rgb('5a4c40'))
    b2 = m.part(at=(0, 0, 2.8), rot=(14, 0, 0), px=1, parent=b, origin=(-1, -1, 0)).box(0, 0, 0, 2, 2, 3, rgb('6a5a4c'))
    m.part(at=(0, 0, 2.8), rot=(16, 0, 0), px=0.5, parent=b2, origin=(-.5, -.5, 0)).box(0, 0, 0, 2, 2, 5, rgb('2d2722'))

    m = model('Scarf', 'Knitted, with an end that flies', 'face', BODY)
    p = m.part(at=(0, 22.6, 0), px=1, origin=(-5, 0, -3)).box(0, 0, 0, 10, 2, 6, lambda i, j, k: None if 0 < i < 9 and 0 < k < 5 else CORAL if (i + k) % 4 else W_)
    last = None
    for n in range(2):
        last = m.part(at=(3.0, 23, -3.2) if n == 0 else (0, -5, 0), rot=(10, 0, 0), px=1, parent=last, move=DRAG, amp=(62 if n == 0 else 14, 0, 0), speed=0.6, phase=-.12 * n, origin=(-1.5, -5, -.5)).box(0, 0, 0, 3, 5, 1, lambda i, j, k, n=n: W_ if (j + n * 5) % 4 == 0 else CORAL)


# ---- on the back ------------------------------------------------------------------------------------------------------------------------

def backs():
    m = model('Balloons', 'Three of them, held by a string', 'back')
    for n, (x, h, c, hi) in enumerate(((-4, 13, 'ff5468', 'ffb3c0'), (0.5, 17, 'ffd84a', 'fff6c8'), (5, 12, '4bb4f0', 'c3e8ff'))):
        s = m.part(at=(0, 19, -2.6), rot=(-10, 0, -x * 3.2), px=0.5, move=SWAY, amp=(4, 0, 5), speed=0.3, phase=n * .2, origin=(-.25, 0, -.25)).box(0, 0, 0, 1, h * 2, 1, rgb('e9edf3'))
        b = m.part(at=(0, h, 0), px=0.5, parent=s, origin=(0, 0, 0))
        ball(b, 0, 6, 0, 5.4, lambda i, j, k, c=c, hi=hi: rgb(hi) if i in (-3, -4) and j > 0 and k > 1 else rgb(c), 1.15)
        b.box(-1, -1, -1, 2, 1, 2, rgb(c))

    m = model('Wind-up key', 'Never let it stop', 'back')
    m.part(at=(0, 18, -2.2), px=1, move=SPIN, amp=(0, 0, 360), speed=0.35, origin=(-4.5, -2, -5)).box(4, 1.0 and 1, 1, 1, 2, 4, GOLD_D).art([".ggg.ggg.", "gg.ggg.gg", "gg.ggg.gg", ".ggg.ggg."], {'g': GOLD}, 0, 0, 0)

    m = model('Surfboard', 'The ocean is only 4000 blocks away', 'back')
    a = Art(10, 34)
    for x in range(10):
        for y in range(34):
            r = 4.9 * min(1, math.sqrt(max(0, y + .5) / 7), math.sqrt(max(0, 33.5 - y) / 11))
            if abs(x - 4.5) <= r:
                a.dot(x, y, W_ if x in (4, 5) else rgb('ffd84a') if 18 < y < 22 else CORAL if 14 < y < 26 else rgb('4bc8d8'))
    a.rim(rgb('2b7f8c'))
    a.onto(m.part(at=(0, 17, -3.4), rot=(0, 0, 20), px=1, origin=(-5, -17, -.5)))

    m = model('Scythe', 'Somebody has to do it', 'back')
    p = m.part(at=(0, 17, -3.0), rot=(0, 0, 38), px=0.5, origin=(-1, -13, -.5)).box(0, 0, 0, 2, 50, 2, lambda i, j, k: rgb('3b2a3f') if j % 11 else GOLD)
    for i in range(24):
        top = 50 - int((i / 24) ** 1.7 * 15)
        for j in range(max(1, 6 - i // 4)):
            p.put(-1 - i, top - j, 0, rgb('e6ecf5') if j else rgb('9fb0c8')).put(-1 - i, top - j, 1, STEEL if j else STEEL_D)

    m = model('Teddy bear', 'Holds on tight', 'back')
    t, tl = rgb('a9703f'), rgb('d9ad7c')
    b = m.part(at=(0, 16.5, -2.3), px=0.75, origin=(-3, -4, -5.2)).box(0, 0, 0, 8, 9, 7, speckle(t, rgb('96612f'))).box(2, 1, -1, 4, 6, 1, tl)
    h = m.part(at=(0, 2.6, -2.4), px=0.75, parent=b, move=SWAY, amp=(3, 6, 4), speed=0.3, origin=(-3.75, 0, -3.2)).box(0, 0, 0, 10, 8, 8, lambda i, j, k: None if i in (0, 9) and j in (0, 7) else speckle(t, rgb('96612f'))(i, j, k)).box(3, 1, -1, 4, 3, 1, tl).box(4, 3, -2, 2, 1, 1, K).put(2, 4, -1, K).put(7, 4, -1, K)
    h.box(-1, 7, 3, 3, 3, 2, t).box(8, 7, 3, 3, 3, 2, t)
    for x in (-2.8, 2.8):
        m.part(at=(x, 2.0, -1.5), rot=(52, 0, x * 12), px=0.75, parent=b, origin=(-1.1, -4.5, -1.1)).box(0, 0, 0, 3, 6, 3, t)
        m.part(at=(x * .6, -3, -1.5), rot=(38, 0, x * 7), px=0.75, parent=b, origin=(-1.1, -3.4, -1.1)).box(0, 0, 0, 3, 5, 3, lambda i, j, k: tl if j == 0 else t)


def tails():
    m = model('Bunny tail', 'A white pompon', 'tail')
    ball(m.part(at=(0, 13, -3.0), px=0.5, move=SWAY, amp=(0, 10, 6), speed=0.9), 0, 0, 0, 3.7, speckle(W_, rgb('e6e1da'), 4))

    m = model('Peacock tail', 'Opens a little when you stand', 'tail')
    a = Art(11, 30)
    eye = [(4.6, rgb('2f8f6a')), (3.5, rgb('8fd05a')), (2.5, GOLD), (1.7, rgb('2457c8')), (0.8, rgb('122a63'))]
    for y in range(0, 24):
        a.dot(5, y, rgb('7a6a3a'))
        for x in (3, 4, 6, 7):
            if y > 5 and (y + x) % 2:
                a.dot(x, y, rgb('3fa070'))
    for r, c in eye:
        for x in range(11):
            for y in range(30):
                if ((x - 5) ** 2 + ((y - 24) * .85) ** 2) ** .5 <= r:
                    a.dot(x, y, c)
    for n, ang in enumerate((-66, -44, -22, 0, 22, 44, 66)):
        p = m.part(at=(0, 12.5, -2.6 - abs(n - 3) * .12), rot=(-38, 0, ang), px=0.75, move=SWAY, amp=(3, 0, 2), speed=0.25, phase=n * .07, origin=(-4.1, 0, 0))
        a.onto(p)

    m = model('Rainbow tail', 'Long, soft, seven colours', 'tail')
    rain = [rgb(c) for c in ('ff5468', 'ff9a3c', 'ffd84a', '5cc86a', '4bb4f0', '6a6cf0', 'c26bf0')]
    chain(m, 6, (0, 13, -1.8), (-150, 0, 0), lambda i: (8 if i < 4 else 20, 0, 0), 4, 1.0, (0, 0, 7), 0.33, lambda i, a, b, c, w: rain[(a * 2 + i) % 7], lambda i: (3, 4, 4, 4, 3, 2)[i])


# ---- hands: the left one, its twin hangs on the right arm. The arm goes from 4, 12, -2 to 8, 24, 2 -------------------------------------------

def hands():
    m = model('Boxing gloves', 'Ding, ding, round one', 'hands', LARM, twice=True)
    red, hi = rgb('d6303a'), rgb('f0616a')
    p = m.part(at=(6, 12, 0), px=1, origin=(-3, -2, -3)).box(0, 0, 0, 6, 5, 6, lambda i, j, k: None if (i in (0, 5)) + (j in (0, 4)) + (k in (0, 5)) > 1 else hi if (i + j + k) % 6 == 0 else red).box(0, 5, 0, 6, 2, 6, lambda i, j, k: None if (i in (0, 5) and k in (0, 5)) else W_ if j else rgb('a81f2b'))
    p.box(-1, 1, 2, 1, 3, 3, red)

    m = model('Tiger claws', 'Three blades on every hand', 'hands', LARM, twice=True)
    p = m.part(at=(6, 12.5, 0), px=0.5, origin=(-2.25, 0, -2.25)).box(0, 0, 0, 9, 3, 9, lambda i, j, k: None if 0 < i < 8 and 0 < k < 8 else rgb('4a3526') if j else rgb('5e4632'))
    for z in (1, 4, 7):
        for j in range(10):
            p.box(9 - j // 4, 1 - j, z, 1, 1, 1, W_ if j > 7 else STEEL)

    m = model('Burning fists', 'They do not hurt you', 'hands', LARM, twice=True)
    for n in range(2):
        p = m.part(at=(6, 11.5, 0), rot=(0, 45 * n, 0), px=0.75, move=FLAP, amp=(5, 0, 5), speed=1.7 + n * .5, phase=n * .3, glow=True, origin=(-3.4, -1, -.4))
        p.art(["..r...r..", ".rr..rr..", ".ror.ror.", "roorroorr", "royoroyor", "royyyyyor", "royywyyor", ".royyyor.", "..rrrrr.."], {'r': rgb('e0341c', 235), 'o': rgb('ff8a1f', 235), 'y': GOLD, 'w': W_})

    m = model('Energy blades', 'Blue light along the arm', 'hands', LARM, twice=True)
    p = m.part(at=(8.3, 15, 0), px=0.5, origin=(0, 0, -1.5)).box(0, 0, 0, 2, 9, 6, lambda i, j, k: rgb('3c424d') if (j + k) % 5 else rgb('59616e'))
    q = m.part(at=(8.8, 15, 0), px=0.5, glow=True, move=SWAY, amp=(0, 0, 1), speed=3.0, origin=(0, -6, -1))
    for j in range(12):
        w = 4 if j > 3 else 3 if j > 1 else 2
        q.box(0, j, (4 - w) // 2, 1, 1, w, rgb('c8f8ff') if j % 4 == 0 else rgb('61e8ff', 225))

    m = model('Paw mittens', 'With pink pads below', 'hands', LARM, twice=True)
    p = m.part(at=(6, 11.6, 0), px=1, origin=(-2.5, 0, -2.5)).box(0, 0, 0, 5, 4, 5, lambda i, j, k: None if j == 0 and i in (0, 4) and k in (0, 4) else rgb('2a282f') if (i + j + k) % 5 else rgb('35323b')).box(0, 4, 0, 5, 1, 5, W_)
    p.box(2, -1, 2, 2, 1, 2, rgb('f58a76'))
    for x, z in ((0, 3), (2, 4), (4, 3)):
        p.put(x, 1, 5, rgb('f58a76')) if z != 9 else None


# ---- feet: the left one. The leg goes from 0, 0, -2 to 4, 12, 2 ------------------------------------------------------------------------------

def shoe(p, sole, body, toe=None):
    p.box(0, 0, 0, 5, 1, 7, sole).box(0, 1, 0, 5, 3, 5, body).box(0, 1, 5, 5, 2, 2, toe or body)
    return p


def feet():
    m = model('Rocket boots', 'They light up in the air', 'feet', LLEG, twice=True)
    shoe(m.part(at=(2, 0, 0), px=1, origin=(-2.5, -.2, -2.5)), rgb('3c424d'), lambda i, j, k: STEEL if (i + j) % 4 else rgb('98a2b1'), CORAL).box(0, 4, 0, 5, 1, 5, CORAL)
    f = m.part(at=(2, 0, -0.4), px=0.5, glow=True, move=FLAP, amp=(7, 0, 7), speed=3.3, origin=(-1.5, -4, -1.5))
    for j in range(8):
        r = 2 if j > 5 else 1 if j > 1 else 0
        for i in range(-r, r + 1):
            for k in range(-r, r + 1):
                if abs(i) + abs(k) <= r + (r > 1):
                    f.put(2 + i, j, 2 + k, rgb('fff6c8') if j > 5 else GOLD if j > 3 else rgb('ff8a1f') if j > 1 else rgb('e0341c', 220))

    m = model('Bunny slippers', 'Warm, and they have faces', 'feet', LLEG, twice=True)
    fur = speckle(rgb('f7c6d0'), rgb('f2b3c0'))
    p = shoe(m.part(at=(2, 0, 0), px=1, origin=(-2.5, -.2, -2.5)), rgb('fff4f6'), fur)
    p.put(1, 2, 7, K).put(3, 2, 7, K).put(2, 1, 7, rgb('ff6b81'))
    for x in (1, 3):
        m.part(at=(2 + (x - 2), 2.8, 3.4), rot=(-24, 0, (2 - x) * 12), px=0.5, move=SWAY, amp=(12, 0, 0), speed=0.7, phase=x * .1, origin=(-.75, 0, -.5)).box(0, 0, 0, 3, 7, 2, lambda i, j, k: rgb('ff9db2') if i == 1 and k else rgb('f7c6d0'))

    m = model('Roller skates', 'Four wheels for every foot', 'feet', LLEG, twice=True)
    p = shoe(m.part(at=(2, 0, 0), px=1, origin=(-2.5, .4, -2.5)), rgb('59616e'), lambda i, j, k: W_ if (i, j) != (2, 2) else CORAL, CORAL).box(0, 4, 0, 5, 1, 5, CORAL)
    for x in (0.6, 3.4):
        for z in (-1.5, 3.2):
            m.part(at=(x, 0.3, z), px=0.5, move=SPIN, amp=(360, 0, 0), speed=1.5, origin=(-.5, -1, -1)).box(0, 0, 0, 2, 4, 4, lambda i, j, k: None if j in (0, 3) and k in (0, 3) else GOLD if (j, k) in ((1, 1), (2, 2)) else rgb('ff8b7c'))

    m = model('Winged sandals', 'Borrowed from a messenger', 'feet', LLEG, twice=True)
    m.part(at=(2, 0, 0), px=1, origin=(-2.5, -.2, -2.5)).box(0, 0, 0, 5, 1, 6, rgb('b98450')).box(0, 1, 0, 5, 4, 5, lambda i, j, k: GOLD if j == 3 or (i + j + k) % 4 == 0 else None)
    a = Art(11, 10)
    for i in range(4):
        a.feather(1, 2.5 + i * 1.6, 12 + i * 15, 9.5 - i * .8, 2.4, rgb('e9eef7'), W_, rgb('a9b7d2'))
    a.onto(m.part(at=(4.4, 3.2, -1), rot=(0, 62, 0), px=0.5, move=FLAP, amp=(0, 24, 8), speed=1.3, origin=(0, -1.5, -.25)))

    m = model('Sneakers', 'Black and coral, freshly tied', 'feet', LLEG, twice=True)
    p = shoe(m.part(at=(2, 0, 0), px=1, origin=(-2.5, -.2, -2.5)), W_, lambda i, j, k: CORAL if i in (0, 4) and j == 1 and k in (1, 2, 3) else rgb('2a282f'), W_)
    p.box(1, 3, 5, 3, 1, 1, CORAL).box(0, 4, 0, 5, 1, 5, lambda i, j, k: None if 0 < i < 4 and 0 < k < 4 else CORAL)


# ---- pets ------------------------------------------------------------------------------------------------------------------------------------

def pets():
    m = model('Penguin', 'Far from home', 'pet', PET)
    b = m.part(px=0.5, move=BOB, amp=(0, 0.7, 0), speed=0.5, origin=(-2.5, -3.5, -2)).box(0, 0, 0, 10, 14, 8, lambda i, j, k: None if (i in (0, 9) and k in (0, 7)) or (j == 13 and i in (0, 9)) else W_ if k == 7 and 1 < i < 8 and j < 10 else rgb('2b3242')).box(3, 10, 8, 4, 2, 2, rgb('ff9a3c'))
    for x in (2, 7):
        b.put(x, 11, 8, W_)
    b.box(1, -1, 3, 3, 1, 6, rgb('ff9a3c')).box(6, -1, 3, 3, 1, 6, rgb('ff9a3c')).box(0, 9, 0, 10, 1, 8, lambda i, j, k: CORAL if min(i, k, 9 - i, 7 - k) == 0 else None)
    for s in (1, -1):
        m.part(at=(2.5 * s, 1.0, 0), rot=(0, 0, 16 * s), px=0.5, parent=b, move=SWAY, amp=(0, 0, 16 * s), speed=0.9, origin=(-.25, -4, -1)).box(0, 0, 0, 1, 8, 4, rgb('2b3242'))

    m = model('UFO', 'Came for the cows', 'pet', PET)
    b = m.part(px=0.5, move=BOB, amp=(0, 1.0, 0), speed=0.4, origin=(-5, -1, -5))
    for y, r in ((0, 6), (1, 9.4), (2, 10), (3, 7.5), (4, 5)):
        for x in range(20):
            for z in range(20):
                d = math.hypot(x - 9.5, z - 9.5)
                if d <= r and (y in (0, 1, 3, 4) or d > r - 2):
                    p_ = math.degrees(math.atan2(z - 9.5, x - 9.5)) % 45
                    b.put(x, y, z, (rgb('61e8ff') if p_ < 15 else STEEL_D) if y == 2 else STEEL if y > 2 else rgb('98a2b1'))
    for y in range(5, 9):
        r = (4.6, 4.3, 3.4, 2.0)[y - 5]
        for x in range(20):
            for z in range(20):
                if math.hypot(x - 9.5, z - 9.5) <= r and (y > 7 or math.hypot(x - 9.5, z - 9.5) > r - 1.3):
                    b.put(x, y, z, rgb('9fe8c8', 120))
    b.box(8, 5, 8, 4, 2, 3, rgb('66bd6c')).put(8, 6, 11, K).put(11, 6, 11, K)
    m.part(at=(0, -1, 0), px=1, parent=b, glow=True, origin=(-2, -4, -2)).box(0, 0, 0, 4, 4, 4, lambda i, j, k: rgb('c8fff0', 70) if j < 3 or (0 < i < 3 and 0 < k < 3) else None)

    m = model('Goldfish', 'Brings its own water', 'pet', PET)
    b = m.part(px=0.5, move=BOB, amp=(0, 0.9, 0), speed=0.35, origin=(0, 0, 0))
    ball(b, 0, 0, 0, 7.3, rgb('8fd0ff', 42))
    for q in [q for q in b.vox if math.sqrt(sum((v + .5) ** 2 for v in q)) < 6.2]:
        del b.vox[q]
    f = m.part(at=(0, -.3, 0), px=0.5, parent=b, move=SWAY, amp=(0, 24, 4), speed=0.3, origin=(-1, -1.5, -2)).box(0, 0, 0, 4, 6, 7, lambda i, j, k: None if (j in (0, 5) and k in (0, 6)) else rgb('ff9a3c') if (i + j + k) % 4 else rgb('ffb866')).box(-1, 3, 5, 1, 1, 1, K).box(4, 3, 5, 1, 1, 1, K)
    m.part(at=(0, 0, -2), px=0.5, parent=f, move=SWAY, amp=(0, 30, 0), speed=1.2, origin=(-.25, -1.5, -2)).art(["r..r", "rrrr", ".rrr", ".rrr", "rrrr", "r..r"], {'r': CORAL})
    last = [p for p in m.parts][-1]
    last.vox = {(0, y, x): c for (x, y, z), c in last.vox.items()}

    m = model('Owl', 'Turns its head all the way', 'pet', PET)
    br, bl = rgb('7a5a3c'), rgb('c9a877')
    b = m.part(px=0.5, move=BOB, amp=(0, 0.6, 0), speed=0.4, origin=(-2.5, -4, -2)).box(0, 0, 0, 10, 9, 8, lambda i, j, k: None if i in (0, 9) and k in (0, 7) else bl if k == 7 and (i + j) % 2 and 1 < i < 8 else speckle(br, rgb('684a2f'))(i, j, k)).box(2, -1, 5, 2, 1, 3, GOLD).box(6, -1, 5, 2, 1, 3, GOLD)
    h = m.part(at=(0, .5, 0), px=0.5, parent=b, move=SWAY, amp=(0, 48, 0), speed=0.18, origin=(-3, 0, -2)).box(0, 0, 0, 12, 7, 8, lambda i, j, k: None if i in (0, 11) and j == 6 else speckle(br, rgb('684a2f'))(i, j, k)).box(1, 1, 8, 4, 4, 1, bl).box(7, 1, 8, 4, 4, 1, bl).box(2, 2, 9, 2, 2, 1, K).box(8, 2, 9, 2, 2, 1, K).box(5, 1, 8, 2, 2, 2, GOLD).box(0, 7, 3, 2, 2, 2, br).box(10, 7, 3, 2, 2, 2, br)
    for s in (1, -1):
        m.part(at=(2.6 * s, 0, 0), rot=(0, 0, 8 * s), px=0.5, parent=b, move=SWAY, amp=(0, 0, 9 * s), speed=0.7, origin=(-.25, -4, -1.5)).box(0, 0, 0, 1, 8, 6, rgb('684a2f'))

    m = model('Tiny robot', 'Beeps when it is happy', 'pet', PET)
    b = m.part(px=0.5, move=BOB, amp=(0, 0.8, 0), speed=0.5, origin=(-3, -2.5, -2.5)).box(0, 0, 0, 12, 10, 10, lambda i, j, k: None if (i in (0, 11)) + (j in (0, 9)) + (k in (0, 9)) > 2 else W_ if (i + j + k) % 9 else rgb('dfe5ee')).box(1, 2, 10, 10, 6, 1, rgb('20242c'))
    for x in (3, 7):
        b.box(x, 4, 11, 2, 3, 1, rgb('61e8ff'))
    b.box(5, 3, 11, 2, 1, 1, rgb('61e8ff')).box(-1, 3, 3, 1, 4, 4, CORAL).box(12, 3, 3, 1, 4, 4, CORAL)
    m.part(at=(0, 2.4, 0), px=0.5, parent=b, move=SWAY, amp=(6, 0, 12), speed=0.9, origin=(-.25, 0, -.25)).box(0, 0, 0, 1, 5, 1, STEEL_D).box(-1, 5, -1, 3, 3, 3, CORAL)
    p = m.part(at=(0, -3.0, 0), px=0.5, parent=b, glow=True, move=SWAY, amp=(6, 0, 6), speed=2.5, origin=(-1, -2, -1)).box(0, 0, 0, 4, 4, 4, lambda i, j, k: rgb('61e8ff', 200) if j > 1 else rgb('c8f8ff', 150) if 0 < i < 3 and 0 < k < 3 else None)


def auras():
    aura('Cherry petals', 'Spring, wherever you go', [".pp.", "pppl", "lppp", ".pp."], {'p': rgb('ffb7cf'), 'l': rgb('ffe3ec')}, FALL, 18, 3.0, 0.45, radius=15, rise=44)
    aura('Bubbles', 'They never burst', [".bbb.", "bw..b", "b...b", "b...b", ".bbb."], {'b': rgb('8fd0ff', 220), 'w': W_}, RISE, 12, 3.2, 0.5, radius=13, rise=34)
    aura('Coins', 'Not real ones, sadly', [".ggg.", "gyyyg", "gydyg", "gyyyg", ".ggg."], {'g': GOLD_D, 'y': GOLD, 'd': rgb('b97f10')}, ORBIT, 9, 3.6, 0.55, radius=14, rise=0)
    aura('Lightning', 'Short, bright, blue', [["...bw", "..bw.", ".bwww", "...wb", "..wb.", ".wb.."], ["wb...", ".wb..", "wwwb.", "bw...", ".bw..", "..bw."]], {'b': rgb('5db4ff'), 'w': W_}, RISE, 9, 0.5, 0.6, radius=12, rise=9)
    planet = lambda a, b, r: [[".aaa.", "aabaa", "abbaa", "aaaba", ".aaa."], {'a': rgb(a), 'b': rgb(b)}, r]
    aura('Planets', 'You are the sun', [[".aaa.", "aabaa", "abbaa", "aaaba", ".aaa."], ["..ccc..", ".ccdcc.", "eeeeeee", ".cdccc.", "..ccc.."], [".ggg.", "ghggg", "ggghg", "gghgg", ".ggg."], [".rr.", "rrsr", "rsrr", ".rr."]],
         {'a': rgb('3a86e8'), 'b': rgb('5cc86a'), 'c': rgb('e8b866'), 'd': rgb('c98f45'), 'e': rgb('f3e2b8'), 'g': rgb('a9b4c4'), 'h': rgb('7d8796'), 'r': rgb('e0603a'), 's': rgb('b8402b')}, ORBIT, 4, 6.0, 0.8, radius=16, rise=0)
    aura('Angry', '', ["..r.r..", "..r.r..", "rr...rr", ".......", "rr...rr", "..r.r..", "..r.r.."], {'r': rgb('ff3d4f')}, ABOVE, 3, 0.9, 0.5, shown=False, radius=8, rise=9)
    aura('Question', '', [".yyy.", "yy.yy", "...yy", "..yy.", ".....", "..yy."], {'y': rgb('ffd84a')}, ABOVE, 2, 1.4, 0.6, shown=False, radius=6, rise=10)


wings(); hats(); faces(); backs(); tails(); hands(); feet(); pets(); auras()
MODELS = first.MODELS
