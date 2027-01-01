"""The things to wear, modelled out of little cubes. See locker_kit_26_71.py."""
import math
from locker_kit_26_71 import *

MODELS = []
K, W_ = rgb('1b1a1f'), rgb('f7f3ea')
CORAL, CORAL_D = rgb('f2674a'), rgb('b8402b')


def model(name, tip, kind, bone=BODY, twice=False):
    m = Model(name, tip, kind, bone, twice)
    MODELS.append(m)
    return m


def two_part_wing(m, art, hinge, fold, root, tilt, amp, speed, glow=False, px=1.0, thick=1, tip_amp=1.35):
    """A wing in two halves with a joint between them. hinge: the (column, row) of the picture that sits at the back; fold: the column of the second joint."""
    hx, hy = hinge
    inner = m.part(at=root, rot=tilt, px=px, move=FLAP, amp=amp, speed=speed, glow=glow, origin=(-hx * px, -hy * px, -0.5 * px * thick))
    art.onto(inner, cols=(0, fold), d=thick)
    outer = m.part(at=((fold - hx) * px, 0, 0), rot=(0, tilt[1] * 0.35, 0), px=px, parent=inner, move=FLAP, amp=tuple(a * tip_amp for a in amp), speed=speed, phase=-0.12, glow=glow,
                   origin=(0, -hy * px, -0.5 * px * thick))
    art.onto(outer, cols=(fold, art.w), d=thick)
    # the parts keep their own corner: columns start anew at the fold
    outer.vox = {(x - fold, y, z): c for (x, y, z), c in outer.vox.items()}
    return inner, outer


# ---- wings -------------------------------------------------------------------------------------------------------------------

def wings():
    # angel: three rows of feathers along an arm that goes up and out
    a = Art(22, 27)
    arm = [(0.5, 15.5), (7, 21.5), (14, 23.5), (20, 20.5)]
    def along(t):
        t *= 3
        i = min(2, int(t))
        (x0, y0), (x1, y1) = arm[i], arm[i + 1]
        return x0 + (x1 - x0) * (t - i), y0 + (y1 - y0) * (t - i)
    for i in range(11):                                       # the long ones, from the tip to the back
        t = 1 - i / 10.5
        x, y = along(t)
        a.feather(x, y, -58 - 34 * (1 - t) + (8 if i == 0 else 0), 19.5 - abs(t - 0.72) * 15, 3.5, rgb('e9eef7'), rgb('ffffff'), rgb('a9b7d2'))
    for i in range(9):
        t = 0.97 - i / 9.2
        x, y = along(t)
        a.feather(x, y, -62 - 28 * (1 - t), 11 - abs(t - 0.6) * 5, 3.2, rgb('f6f8fd'), rgb('ffffff'), rgb('bcc8df'))
    for i in range(9):
        t = 0.98 - i / 9
        x, y = along(t)
        a.feather(x, y, -66 - 20 * (1 - t), 5.2, 3.0, rgb('ffffff'), rgb('ffffff'), rgb('cdd6e8'))
    a.line(0.5, 15.5, 7, 21.7, 2.4, rgb('ffffff')).line(7, 21.7, 14, 23.8, 2.2, rgb('ffffff')).line(14, 23.8, 20, 21, 1.6, rgb('f3f6fc'))
    two_part_wing(model('Angel wings', 'White feathers, three rows of them', 'wings', twice=True), a, (0, 15), 9, (1.0, 19, -2.9), (-6, 24, 4), (2, 13, 3), 0.42)

    def skin_wing(name, tip, bone, bone_hi, dark, light, claw, speed=0.5, torn=False, glow=False, holes=()):
        """Fingers from a wrist, with skin between them"""
        a = Art(25, 27)
        wrist, ends = (10.0, 22.5), [(24, 20.5), (22.5, 10), (15.5, 3), (7.5, 2.5), (1.0, 6)]
        shoulder = (0.5, 14.5)
        edge = [shoulder, wrist]
        for i, e in enumerate(ends):
            edge.append(e)
            if i + 1 < len(ends):
                n = ends[i + 1]
                mx, my = (e[0] + n[0]) / 2, (e[1] + n[1]) / 2
                edge.append((mx + (wrist[0] - mx) * 0.30, my + (wrist[1] - my) * 0.30))
        def skin(x, y):
            d = math.hypot(x - wrist[0], y - wrist[1]) / 22
            v = (int(x * 7 + y * 13) % 5) * 0.035
            return mix(light, dark, d * 1.15 + v)
        a.fill(edge, skin)
        for x, y, r in holes:
            for p in [p for p in a.at if math.hypot(p[0] + .5 - x, p[1] + .5 - y) < r]:
                del a.at[p]
        a.rim(mix(dark, K, 0.35), lambda x, y: y < 20)
        for e in ends[:-1]:
            a.line(wrist[0], wrist[1], e[0] - 0.5, e[1] + 0.5, 1.3, lambda t: mix(bone_hi, bone, t))
        a.line(shoulder[0], shoulder[1], wrist[0], wrist[1], 2.5, lambda t: mix(bone, bone_hi, t))
        a.line(wrist[0], wrist[1], ends[0][0], ends[0][1], 2.0, lambda t: mix(bone_hi, bone, t))
        m = model(name, tip, 'wings', twice=True)
        inner, outer = two_part_wing(m, a, (0, 14), 11, (1.2, 18.5, -3.0), (-4, 26, 2), (2, 17, 4), speed, glow)
        m.part(at=(10, 9.5, 0), px=1, parent=inner, origin=(-1, 0, -1)).box(0, 0, 0, 2, 1, 2, claw).box(0, 1, 0, 1, 2, 1, mix(claw, W_, 0.3))
        m.part(at=(0, 0.2, 0), rot=(0, 0, 42), px=1, parent=inner, origin=(0, -1, -1)).box(0, 0, 0, 10, 2, 2, lambda i, j, k: bone_hi if j else bone)
        return m
    skin_wing('Dragon wings', 'Big red skin between dark bones', rgb('3a2130'), rgb('5f3646'), rgb('8c1d24'), rgb('e2503a'), rgb('e8dcc0'))
    skin_wing('Demon wings', 'Dark, torn, with a purple shine', rgb('17141d'), rgb('352c46'), rgb('241a38'), rgb('6d3fa6'), rgb('cfc7da'), 0.55, holes=((18, 9.5, 1.3), (13.5, 7.5, 1.0), (20, 15, 1.0), (6, 7.6, 0.9)))

    # butterfly: two round halves, the lower one smaller
    a = Art(20, 27)
    def petal(cx, cy, rx, ry, lean, outer_c, inner_c):
        ca, sa = math.cos(math.radians(lean)), math.sin(math.radians(lean))
        for x in range(a.w):
            for y in range(a.h):
                dx, dy = x + .5 - cx, y + .5 - cy
                u, v = (dx * ca + dy * sa) / rx, (-dx * sa + dy * ca) / ry
                d = math.hypot(u, v)
                if d <= 1:
                    a.dot(x, y, K if d > 0.84 else mix(inner_c, outer_c, d * 1.15))
    petal(8.2, 7.6, 8.4, 6.2, -38, rgb('e0603a'), rgb('ffd25e'))
    petal(10.2, 18.2, 10.6, 7.2, 34, rgb('2f63d8'), rgb('7fe0ff'))
    for x, y, r, c in ((15.5, 22, 1.5, W_), (12, 20.5, 1.1, W_), (17.4, 18.6, .9, W_), (10.5, 5.2, 1.3, W_), (13.2, 8.4, .9, W_), (11.6, 17.0, 1.7, rgb('1e3f9c'))):
        for i in range(a.w):
            for j in range(a.h):
                if math.hypot(i + .5 - x, j + .5 - y) <= r and (i, j) in a.at:
                    a.at[(i, j)] = c
    m = model('Butterfly wings', 'Blue above, sunset below', 'wings', twice=True)
    m.part(at=(0.6, 17, -2.8), rot=(0, 22, 0), move=FLAP, amp=(0, 30, 0), speed=0.8, origin=(0, -13, -0.5)).vox.update({(x, y, 0): c for (x, y), c in a.at.items()})

    # phoenix: feathers of fire
    a = Art(25, 28)
    for i in range(10):
        t = 1 - i / 9.5
        x, y = 1 + 17 * t, 16 + 7.5 * math.sin(t * 2.0)
        a.feather(x, y, 28 - 118 * (1 - t) ** 0.8, 9 + 11 * (1 - abs(t - .45)), 3.8, rgb('ffe27a'), rgb('e0341c'), rgb('ff8a1f'))
    for i in range(8):
        t = 0.95 - i / 8.4
        x, y = 1 + 15 * t, 15.5 + 7 * math.sin(t * 2.0)
        a.feather(x, y, 14 - 100 * (1 - t) ** 0.8, 8.5, 3.0, rgb('fff3b8'), rgb('ffb02e'), rgb('ff9d2a'))
    for i in range(18):
        t = i / 17
        a.line(1 + 16 * t, 15.5 + 7.5 * math.sin(t * 2), 1.2 + 16 * t, 15.5 + 7.5 * math.sin(t * 2), 2.2, rgb('fff9dc'))
    two_part_wing(model('Phoenix wings', 'Feathers of fire that light up the dark', 'wings', twice=True), a, (0, 15), 10, (1.0, 19, -2.9), (-4, 22, 2), (3, 18, 5), 0.6, glow=True)

    # crystal: shards that float beside each other
    m = model('Crystal wings', 'Shards of ice that hover at your back', 'wings', twice=True)
    for i, (ang, far, ln, wd) in enumerate(((62, 4, 15, 4), (38, 5, 18, 4), (12, 5, 16, 4), (-14, 4.5, 12, 3), (-42, 4, 9, 3))):
        p = m.part(at=(2.2, 18, -3.2), rot=(0, 20, ang), px=1, move=FLAP, amp=(0, 7, 2), speed=0.4, phase=-i * 0.09, glow=True, origin=(far, -wd / 2, -0.5))
        for x in range(ln):
            half = wd / 2 * min(1, (x + 1) / 3.0) * min(1, (ln - x) / (ln * 0.55))
            for y in range(wd):
                if abs(y + .5 - wd / 2) <= half:
                    up = (y + .5) / wd
                    p.put(x, y, 0, mix(rgb('4b9fe0', 225), rgb('e6fbff', 235), up * 0.9 + (0.25 if (x + y) % 6 == 0 else 0)))

    # machine: plates on struts
    m = model('Mecha wings', 'Steel plates with blue light between them', 'wings', twice=True)
    hub = m.part(at=(1.6, 18, -3.4), rot=(0, 18, 0), move=FLAP, amp=(0, 5, 2), speed=0.3, origin=(-1, -1.5, -1))
    hub.box(0, 0, 0, 3, 3, 2, lambda i, j, k: rgb('59616e') if j < 2 else rgb('8e98a8')).box(1, 1, -1, 1, 1, 1, rgb('61e8ff'))
    for i, (ang, ln) in enumerate(((58, 17), (30, 20), (4, 17), (-24, 12))):
        p = m.part(at=(0.8, 0, 0), rot=(0, 0, ang), parent=hub, move=FLAP, amp=(0, 4, 5), speed=0.3, phase=-0.1 * i, origin=(1, -1.5, -0.5))
        for x in range(ln):
            for y in range(3):
                if x < 4 and y != 1:
                    continue
                if x >= ln - 3 and y < x - (ln - 3):
                    continue
                c = rgb('3b414c') if x < 4 else rgb('c9d1dc') if y == 2 else rgb('8d97a7') if y == 1 else rgb('565e6b')
                if x in (4, ln // 2 + 2):
                    c = rgb('2a2e36')
                p.put(x, y, 0, c)
        for x in range(5, ln - 2):
            p.put(x, 1, -1, rgb('61e8ff') if x % 5 else rgb('c8f8ff'))

    # fairy: thin, four blades, one can see through them
    a = Art(18, 26)
    def blade(x, y, ang, ln, wd, c0, c1):
        ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        for i in range(a.w):
            for j in range(a.h):
                dx, dy = i + .5 - x, j + .5 - y
                u, v = (dx * ca + dy * sa) / ln, -dx * sa + dy * ca
                if 0 <= u <= 1:
                    r = wd * math.sin(math.pi * min(1, u ** 0.75)) ** 0.8
                    if abs(v) <= r:
                        a.dot(i, j, mix(c1, W_, .25)[:3] + (235,) if abs(v) > r - 0.95 else mix(c0, c1, u)[:3] + ((190,) if abs(v) < .5 else (130,)))
    blade(0, 11.5, -48, 14.5, 3.3, rgb('fff0fb'), rgb('ff9fd6'))
    blade(0, 12.5, 40, 20, 4.2, rgb('f3fbff'), rgb('9fdcff'))
    m = model('Fairy wings', 'Thin as glass, and always in a hurry', 'wings', twice=True)
    m.part(at=(0.5, 17.5, -2.8), rot=(0, 24, 0), move=FLAP, amp=(0, 20, 0), speed=2.6, glow=True, origin=(0, -12, -0.5)).vox.update({(x, y, 0): c for (x, y), c in a.at.items()})


# ---- on the head ---------------------------------------------------------------------------------------------------------------
# the head goes from -4, 24, -4 to 4, 32, 4; its second layer stands out half a pixel. Places are from the neck: 8 is the top.

def ring(p, r, y, c, h=1, thick=1.0, cx=0.0):
    n = int(r + 2)
    for x in range(-n, n + 1):
        for z in range(-n, n + 1):
            d = math.hypot(x + cx, z + cx)
            if r - thick < d <= r:
                for j in range(h):
                    p.put(x, y + j, z, c(math.degrees(math.atan2(z, x)), j) if callable(c) else c)


def hats():
    m = model('Halo', 'For those who did nothing wrong', 'head', HEAD)
    p = m.part(at=(0, 11.6, 0), rot=(-9, 0, 0), px=0.5, move=BOB, amp=(0, 0.45, 0), speed=0.4, glow=True, origin=(-0.25, -0.5, -0.25))
    ring(p, 8.4, 0, lambda a, j: rgb('fff6c2') if j else rgb('ffd84a'), 2, 2.1)

    m = model('Golden crown', 'With rubies and a sapphire', 'head', HEAD)
    p = m.part(at=(0, 8.0, 0), rot=(-5, 0, 3), px=0.5, origin=(-5, 0, -5))
    for x in range(20):
        for z in range(20):
            if x in (0, 1, 18, 19) or z in (0, 1, 18, 19):
                i = x if z in (0, 1, 18, 19) else z
                edge = min(x, z, 19 - x, 19 - z) == 0
                h = 4 + max(0, 5 - abs((i % 5) - 2) * 2 if edge or True else 0)
                for y in range(h):
                    c = rgb('ffd23e') if y > 2 else rgb('e39b1c')
                    if y == 2:
                        c = rgb('fff0a0')
                    p.put(x, y, z, c if edge else mix(c, K, 0.22))
    for a_, c in ((2, 'd8283c'), (7, '2f6ee0'), (12, 'd8283c'), (17, '2f6ee0')):
        for x, z in ((a_, 20), (a_, -1), (20, a_), (-1, a_)):
            p.box(x, 3, z, 1, 2, 1, lambda i, j, k: mix(rgb(c), W_, 0.35 if j else 0))

    m = model('Devil horns', 'A small pair of red ones', 'head', HEAD, twice=True)
    p = m.part(at=(2.6, 7.6, 2.0), rot=(8, 0, -16), px=0.5, origin=(-1, 0, -1))
    for y in range(11):
        w = 4 if y < 3 else 3 if y < 6 else 2 if y < 9 else 1
        x = [0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2][y]
        p.box(x, y, 0, w, 1, w, mix(rgb('7d0f1c'), rgb('ff5a4a'), y / 10))

    m = model('Top hat', 'Black silk with a coral band', 'head', HEAD)
    p = m.part(at=(0, 8.3, 0), rot=(-4, 0, 7), px=1, origin=(-6, 0, -6))
    p.box(0, 0, 0, 12, 1, 12, lambda i, j, k: None if (i in (0, 11) and k in (0, 11)) else rgb('2c2930') if i in (0, 11) or k in (0, 11) else rgb('232127'))
    p.box(2, 1, 2, 8, 8, 8, lambda i, j, k: CORAL if j in (0, 1) and j == 1 else CORAL_D if j == 0 else rgb('3a363f') if (i in (0, 7)) != (k in (0, 7)) and (i + k) % 7 == 0 else rgb('28262c') if j < 7 else rgb('36323b'))

    m = model("Nemu's cat ears", 'Black outside, coral inside', 'head', HEAD, twice=True)
    p = m.part(at=(2.9, 7.4, 0.4), rot=(-4, -8, -10), px=0.5, move=SWAY, amp=(0, 0, 4), speed=0.35, origin=(-3.5, 0, -1))
    shape = [(0, 8), (0, 8), (0, 8), (0, 7), (1, 7), (1, 7), (1, 6), (2, 6), (2, 5), (3, 5), (3, 4)]
    for y, (x0, x1) in enumerate(shape):
        p.box(x0, y, 0, x1 - x0, 1, 3 if y < 8 else 2, rgb('26242b') if (y % 4) else rgb('302d36'))
        if 1 <= y < 8 and x1 - x0 > 3:
            p.box(x0 + 2, y, 2, x1 - x0 - 3, 1, 1, rgb('f58a76') if y < 6 else CORAL)

    m = model('Propeller cap', 'Spins all by itself', 'head', HEAD)
    p = m.part(at=(0, 7.2, 0), px=1, origin=(-5, 0, -5))
    cols = [rgb('e8453c'), rgb('ffd23e'), rgb('3a86e8'), rgb('49b857')]
    for y, r in ((0, 5.4), (1, 5.4), (2, 4.8), (3, 3.2)):
        for x in range(10):
            for z in range(10):
                dx, dz = x + .5 - 5, z + .5 - 5
                if max(abs(dx), abs(dz)) <= 4.6 and math.hypot(dx, dz) <= r + 1.1:
                    p.put(x, y, z, cols[(dx > 0) * 1 + (dz > 0) * 2] if y else mix(cols[(dx > 0) * 1 + (dz > 0) * 2], K, .18))
    p.box(2, 0, 10, 6, 1, 3, rgb('e8453c'))
    p.box(4, 4, 4, 2, 2, 2, rgb('4a4f5a'))
    q = m.part(at=(0, 13.6, 0), px=1, move=SPIN, amp=(0, 360, 0), speed=1.4, origin=(-6, 0, -1))
    q.box(0, 0, 0, 5, 1, 2, lambda i, j, k: rgb('ffd23e') if i > 1 else rgb('ffe98f')).box(7, 0, 0, 5, 1, 2, lambda i, j, k: rgb('e8453c') if i < 3 else rgb('ff8b7c')).box(5, 0, 0, 2, 1, 2, rgb('30343c'))

    m = model('Headphones', 'You cannot hear them, they look good', 'head', HEAD)
    p = m.part(at=(0, 0, 0), px=0.5, origin=(-6, 5, -1.5))
    p.box(0, 0, 1, 24, 9, 4, lambda i, j, k: rgb('2c2a31') if (i < 2 or i > 21 or j > 6) else None)
    p.box(2, 7, 1, 20, 1, 4, CORAL)
    for x in (-1, 21):
        p.box(x, -5, -1, 4, 8, 8, lambda i, j, k: None if j in (0, 7) and k in (0, 7) else (CORAL if 2 <= j <= 5 and 2 <= k <= 5 else rgb('3a3740')) if (i == (0 if x < 0 else 3)) else rgb('201e24') if (i == (3 if x < 0 else 0)) else rgb('2c2a31'))

    m = model('Wizard hat', 'Bent at the top, full of stars', 'head', HEAD)
    p = m.part(at=(0, 8.0, 0), rot=(-6, 0, 0), px=1, origin=(-7, 0, -7))
    blue, hi = rgb('3b3a94'), rgb('5553c4')
    for x in range(14):
        for z in range(14):
            if math.hypot(x - 6.5, z - 6.5) <= 7.0:
                p.put(x, 0, z, blue if math.hypot(x - 6.5, z - 6.5) < 6 else hi)
    p.box(3, 1, 3, 8, 2, 8, lambda i, j, k: rgb('ffce3a') if j == 0 else blue)
    q = m.part(at=(0, 3, -0.2), rot=(-8, 0, 5), parent=p, px=1, origin=(-3, 0, -3)).box(0, 0, 0, 6, 4, 6, lambda i, j, k: rgb('ffe36b') if (i * 5 + j * 3 + k * 7) % 23 == 0 else blue if (i + j) % 5 else hi)
    r = m.part(at=(0, 3.6, -0.3), rot=(-16, 0, 12), parent=q, px=1, origin=(-2, 0, -2)).box(0, 0, 0, 4, 4, 4, lambda i, j, k: rgb('ffe36b') if (i * 5 + j * 3 + k * 7) % 17 == 0 else blue if j else hi)
    m.part(at=(0, 3.4, -0.2), rot=(-38, 0, 18), parent=r, px=1, move=SWAY, amp=(6, 0, 6), speed=0.35, origin=(-1, 0, -1)).box(0, 0, 0, 2, 4, 2, lambda i, j, k: hi if j < 3 else rgb('ffe36b'))

    m = model('Santa hat', 'With a bobble that swings', 'head', HEAD)
    red, rd = rgb('d6303a'), rgb('a81f2b')
    p = m.part(at=(0, 7.0, 0), px=1, origin=(-5, 0, -5))
    p.box(0, 0, 0, 10, 2, 10, lambda i, j, k: rgb('ffffff') if (i + k + j) % 3 else rgb('e6ebf2'))
    p.box(1, 2, 1, 8, 2, 8, lambda i, j, k: red if (i + k) % 4 else rd)
    q = m.part(at=(0.4, 3.8, 0), rot=(0, 0, -14), parent=p, px=1, origin=(-3, 0, -3)).box(0, 0, 0, 6, 3, 6, lambda i, j, k: red if (i + k) % 4 else rd)
    r = m.part(at=(0.6, 2.6, 0), rot=(0, 0, -48), parent=q, px=1, move=SWAY, amp=(4, 0, 5), speed=0.5, origin=(-2, 0, -2)).box(0, 0, 0, 4, 4, 4, lambda i, j, k: red if (i + k) % 3 else rd)
    m.part(at=(0, 3.8, 0), rot=(0, 0, -50), parent=r, px=1, move=SWAY, amp=(8, 0, 10), speed=0.5, phase=-0.15, origin=(-1.5, 0, -1.5)).box(0, 0, 0, 3, 3, 3, lambda i, j, k: rgb('ffffff') if (i + j + k) % 2 else rgb('e3e8f0'))


# ---- on the back ---------------------------------------------------------------------------------------------------------------

def backs():
    m = model('Crossed katanas', 'Two blades, black and coral grips', 'back', twice=True)
    p = m.part(at=(0, 17.5, -2.9), rot=(0, 0, 42), px=0.5, origin=(-1, -11, -0.6))
    p.box(0, 0, 0, 3, 28, 2, lambda i, j, k: rgb('1f1d24') if j % 9 else CORAL).box(0, 27, 0, 3, 1, 2, rgb('ffd23e'))
    p.box(-1, 28, -1, 5, 1, 4, rgb('d9a420'))
    p.box(0, 29, 0, 3, 9, 2, lambda i, j, k: CORAL if (i + j) % 3 else rgb('2a2830')).box(0, 38, 0, 3, 1, 2, rgb('ffd23e'))

    m = model('Backpack', 'Room for 27 stacks, or so they say', 'back')
    br, brd, brl = rgb('9a6a3c'), rgb('6f4a28'), rgb('b98450')
    p = m.part(at=(0, 13, -2.4), px=1, origin=(-4, 0, -5))
    p.box(0, 0, 1, 8, 9, 4, lambda i, j, k: brd if i in (0, 7) and j in (0, 8) else br if (i + j * 3) % 7 else brl)
    p.box(0, 6, 0, 8, 4, 5, lambda i, j, k: None if j == 3 and i in (0, 7) else brl if j > 1 else br)
    p.box(2, 1, -1, 4, 4, 2, lambda i, j, k: brl if j == 3 else br).box(3, 4, -1, 2, 2, 1, rgb('ffd23e'))
    p.box(-1, 1, 2, 1, 4, 2, brd).box(8, 1, 2, 1, 4, 2, brd)
    m.part(at=(0, 23.4, -4.4), rot=(0, 0, 90), px=1, origin=(-1.5, -5, -1.5)).box(0, 0, 0, 3, 10, 3, lambda i, j, k: None if (i in (0, 2) and k in (0, 2)) else (rgb('3f7f5c') if j % 5 else rgb('d8cfae')) if 0 < j < 9 else rgb('66a982'))

    m = model('Jetpack', 'The flames grow when you leave the ground', 'back')
    p = m.part(at=(0, 13, -2.4), px=1, origin=(-5, 0, -4))
    for x in (0, 6):
        p.box(x, 0, 0, 4, 10, 4, lambda i, j, k: None if i in (0, 3) and k in (0, 3) else rgb('ccd3dd') if 2 < j < 9 and i == 1 else CORAL if j in (7, 8) else rgb('98a2b1') if j > 1 else rgb('4a505c'))
        p.box(x + 1, 10, 1, 2, 1, 2, CORAL)
    p.box(4, 3, 1, 2, 5, 3, lambda i, j, k: rgb('3c424d') if j % 2 else rgb('61e8ff'))
    for x, ph in ((-3, 0.0), (3, 0.3)):
        f = m.part(at=(x, 13, -4.4), px=0.5, move=FLAP, amp=(7, 0, 7), speed=3.1, phase=ph, glow=True, origin=(-1.5, -6, -1.5))
        for j in range(12):
            r = 1.6 if j > 7 else 1.2 if j > 3 else 0.6
            for i in range(3):
                for k in range(3):
                    if max(abs(i - 1), abs(k - 1)) <= r and not (r < 1.5 and abs(i - 1) + abs(k - 1) > (1 if r > 1 else 0)):
                        f.put(i, j, k, rgb('fff6c8') if j > 8 else rgb('ffd23e') if j > 5 else rgb('ff8a1f') if j > 2 else rgb('e0341c', 220))

    m = model('Paw cape', 'Coral, with a cat paw, blows in the wind', 'back')
    def cloth(i, j):
        c = CORAL if (i * 3 + j * 5) % 11 else mix(CORAL, K, .08)
        if i in (0, 11):
            c = CORAL_D
        for x, y, r in ((6, 7.0, 2.2), (2.5, 9.5, 0.8), (4.5, 11.5, 0.8), (7.5, 11.5, 0.8), (9.5, 9.5, 0.8)):
            if math.hypot(i + .5 - x, j + .5 - y) <= r:
                c = W_
        return c if j else K
    upper = None
    for n in range(3):
        y0, y1 = 18 - 6 * (n + 1), 18 - 6 * n
        q = m.part(at=(0, 23.6, -2.6) if n == 0 else (0, -6, 0), rot=(6, 0, 0) if n == 0 else (1, 0, 0), px=1, parent=upper, move=DRAG, amp=(34 if n == 0 else 9, 0, 0), speed=0.5, phase=-0.12 * n, origin=(-6, -6, -1))
        for i in range(12):
            for j in range(y0, y1):
                q.put(i, j - y0, 0, cloth(i, j))
        upper = q
    m.part(at=(0, 23.4, -2.2), px=1, origin=(-4, 0, -0.6)).box(0, 0, 0, 8, 1, 1, CORAL_D)

    m = model('Electric guitar', 'For the air guitar you will need it', 'back')
    p = m.part(at=(0.5, 16.5, -3.1), rot=(0, 0, 38), px=0.5, origin=(-5, -10, -0.8))
    body_ = ["..rrr....rr..", ".rrrrr..rrrr.", "rrrrrrrrrrrr.", "rrrrwwwwrrrr.", ".rrrwkkwrrr..", ".rrrwwwwrrr..", ".rrrwkkwrrrr.", "rrrrwwwwrrrrr", "rrrrrssrrrrrr", "rrrrrrrrrrrgr", ".rrrrrrrrrrr.", "..rrrrrrrrr.."]
    p.art(body_, {'r': CORAL, 'w': W_, 'k': K, 's': rgb('b8c0cc'), 'g': rgb('ffd23e')}, 0, 0, 0, 3)
    p.box(5, 11, 1, 2, 24, 2, lambda i, j, k: rgb('e8d8b0') if j % 4 == 0 and k == 0 else rgb('6b4427')).box(4, 35, 1, 4, 6, 2, lambda i, j, k: rgb('26242b'))
    for j in (36, 38, 40):
        p.put(3, j, 1, rgb('cfd6e0')).put(8, j, 1, rgb('cfd6e0'))

    m = model('Turtle shell', 'Slow, but safe', 'back')
    p = m.part(at=(0, 17.5, -2.2), px=1, origin=(-5, -6, -4))
    g1, g2, g3 = rgb('3f8f4f'), rgb('2c6a3c'), rgb('66bd6c')
    for k, (rx, ry) in enumerate(((3.4, 4.4), (4.4, 5.4), (5.0, 6.0), (5.2, 6.2))):
        for i in range(10):
            for j in range(12):
                if ((i - 4.5) / rx) ** 2 + ((j - 5.5) / ry) ** 2 <= 1.02:
                    line = (j in (3, 8)) or (i in (2, 7) and 3 < j < 8) or (i == 4 and (j < 3 or j > 8))
                    p.put(i, j, k, rgb('e6d9a6') if k == 3 else g2 if line else g3 if (i + j) % 4 == 0 else g1)


# ---- tails ---------------------------------------------------------------------------------------------------------------------

def chain(m, n, at, first, bend, seg, px, amp, speed, paint, width, drag=0.0):
    """A tail of n pieces, each hanging on the one before. They grow along +y of the piece."""
    last = None
    for i in range(n):
        w = width(i)
        p = m.part(at=at if i == 0 else (0, seg * px - 0.2, 0), rot=first if i == 0 else bend(i), px=px, parent=last, move=SWAY, amp=amp, speed=speed, phase=-0.11 * i, origin=(-w * px / 2, 0, -w * px / 2))
        p.box(0, 0, 0, w, seg, w, lambda a, b, c: None if w > 2 and a in (0, w - 1) and c in (0, w - 1) and w > 3 else paint(i, a, b, c, w))
        last = p
    return last


def tails():
    m = model("Nemu's cat tail", 'Black with a pale tip', 'tail')
    chain(m, 6, (0, 12.6, -2.0), (-128, 0, 0), lambda i: (26, 0, 0), 6, 0.5, (0, 0, 11), 0.34,
          lambda i, a, b, c, w: rgb('efe9dd') if i == 5 and b > 1 else rgb('2a282f') if (a + b + c) % 5 else rgb('35323b'), lambda i: 3)
    m = model('Fox tail', 'Big, soft, with a white end', 'tail')
    def fox(i, a, b, c, w):
        o = mix(rgb('e8802c'), rgb('f7a24a'), ((a * 3 + b * 7 + c * 5) % 6) / 5)
        return rgb('ffffff') if i == 4 or (i == 3 and b > 2 + (a + c) % 2) else o
    chain(m, 5, (0, 12.5, -1.8), (-118, 0, 0), lambda i: (14, 0, 0), 4, 1.0, (0, 0, 8), 0.3, fox, lambda i: (2, 4, 5, 4, 2)[i])
    m = model('Dragon tail', 'Green scales with spikes', 'tail')
    def scales(i, a, b, c, w):
        return rgb('d9c77a') if c == w - 1 and w > 1 else rgb('2e7a44') if (a + b) % 2 else rgb('3f9a57')
    last = None
    for i in range(5):
        w = (4, 4, 3, 2, 2)[i]
        p = m.part(at=(0, 13, -1.6) if i == 0 else (0, 3.7, 0), rot=(-140, 0, 0) if i == 0 else (13, 0, 0), px=1, parent=last, move=SWAY, amp=(0, 0, 7), speed=0.28, phase=-0.1 * i, origin=(-w / 2, 0, -w / 2))
        p.box(0, 0, 0, w, 4, w, lambda a, b, c: scales(i, a, b, w - 1 - c, w))
        if i < 4:
            p.box(w // 2 - (0 if w % 2 else 1), 1, w, 1 if w % 2 else 2, 2, 1, rgb('e9dfc0'))
        last = p
    m.part(at=(0, 3.6, 0), px=1, parent=last, origin=(-1.5, 0, -0.5)).art([".k.", "kkk", "kkk", ".k."], {'k': rgb('e9dfc0')})
    m = model('Devil tail', 'Thin, red, with a point', 'tail')
    last = chain(m, 6, (0, 12.6, -2.0), (-136, 0, 0), lambda i: (25, 0, 0), 6, 0.5, (0, 0, 12), 0.45, lambda i, a, b, c, w: rgb('b3202c') if (a + b) % 4 else rgb('d33a3c'), lambda i: 2)
    m.part(at=(0, 2.8, 0), px=0.5, parent=last, origin=(-1.75, 0, -0.5)).art(["...r...", "..rrr..", ".rrrrr.", "rrrrrrr", "rr.r.rr", "r..r..r"], {'r': rgb('e04a44')}, d=2)


# ---- pets ----------------------------------------------------------------------------------------------------------------------
# they float beside the shoulder; 0, 0, 0 is their middle and they look to +z

def pets():
    m = model('Little Nemu', 'A tiny black cat that follows you', 'pet', PET)
    fur, fur2 = rgb('2a282f'), rgb('3a3742')
    b = m.part(at=(0, 0, 0), px=0.5, move=BOB, amp=(0, 0.7, 0), speed=0.45, origin=(-2, -3, -3))
    b.box(0, 2, 0, 8, 6, 11, lambda i, j, k: None if (i in (0, 7)) and j in (0, 5) else fur if (i + j + k) % 6 else fur2)
    for x in (0, 5):
        for z in (0, 8):
            b.box(x, 0, z, 3, 2, 3, W_ if z else fur)
    b.box(2, 1, 9, 4, 3, 2, W_)
    h = m.part(at=(0, 1.4, 2.6), px=0.5, parent=b, move=SWAY, amp=(3, 9, 0), speed=0.22, origin=(-3, 0, -1))
    h.box(0, 0, 0, 12, 9, 8, lambda i, j, k: None if i in (0, 11) and j in (0, 8) else fur if (i * 3 + j + k) % 7 else fur2)
    h.box(4, 1, 8, 4, 2, 1, W_).put(5, 2, 8, rgb('f58a76')).put(6, 2, 8, rgb('f58a76'))
    for x in (2, 8):
        h.box(x, 4, 7, 2, 2, 1, rgb('ffd23e')).put(x + (1 if x == 2 else 0), 4, 7, K)
    for x, s in ((0, 1), (8, -1)):
        for j, (a, c) in enumerate(((0, 4), (0, 3), (1, 3), (1, 2))):
            a, c = (a, c) if s > 0 else (4 - c, 4 - a)
            h.box(x + a, 9 + j, 2, c - a, 1, 2, fur)
        h.box(x + 1, 9, 3, 2, 2, 1, rgb('f58a76'))
    b.box(0, 7, 9, 8, 1, 2, CORAL)
    t = m.part(at=(0, 0.6, -2.8), rot=(-50, 0, 0), px=0.5, parent=b, move=SWAY, amp=(0, 0, 16), speed=0.5, origin=(-.5, 0, -.5)).box(0, 0, 0, 2, 7, 2, fur)
    m.part(at=(0, 3.3, 0), rot=(40, 0, 0), px=0.5, parent=t, move=SWAY, amp=(0, 0, 18), speed=0.5, phase=-.15, origin=(-.5, 0, -.5)).box(0, 0, 0, 2, 5, 2, lambda i, j, k: W_ if j > 2 else fur)

    m = model('Mini dragon', 'Ender purple, flaps very hard', 'pet', PET)
    d1, d2, d3 = rgb('2b2533'), rgb('433a52'), rgb('d86bff')
    b = m.part(px=0.5, move=BOB, amp=(0, 0.8, 0), speed=0.7, origin=(-2, -2, -4)).box(0, 0, 0, 8, 7, 14, lambda i, j, k: None if i in (0, 7) and j in (0, 6) else d1 if (i + j + k) % 5 else d2)
    b.box(3, 7, 1, 2, 1, 2, d3).box(3, 7, 5, 2, 1, 2, d3).box(3, 7, 9, 2, 1, 2, d3)
    h = m.part(at=(0, 1, 3.2), px=0.5, parent=b, move=SWAY, amp=(4, 8, 0), speed=0.3, origin=(-2.5, -0.5, 0)).box(0, 0, 0, 10, 8, 8, lambda i, j, k: d1 if (i + j * 2 + k) % 6 else d2).box(2, 0, 8, 6, 4, 4, d2)
    for x in (1, 7):
        h.box(x, 4, 8, 2, 2, 1, d3)
    h.box(1, 8, 1, 2, 3, 2, rgb('cfc7da')).box(7, 8, 1, 2, 3, 2, rgb('cfc7da')).put(3, 3, 12, K).put(6, 3, 12, K)
    for s in (1, -1):
        w = m.part(at=(1.6 * s, 1.0, 0.5), rot=(0, 0, 8 * s), px=0.5, parent=b, move=SWAY, amp=(0, 0, 38 * s), speed=1.7, origin=(0 if s > 0 else -7, 0, -3))
        for i in range(14):
            for k in range(10):
                if k >= i * 0.35 and not (k > 9 - (i % 4 == 2) and False):
                    w.put(i if s > 0 else 13 - i, 0, k, d2 if k > 8 or i % 5 == 0 else rgb('7a4a9a'))
    t = m.part(at=(0, 0.2, -3.6), rot=(0, 0, 0), px=0.5, parent=b, move=SWAY, amp=(0, 14, 0), speed=0.5, origin=(-1, -1, -4)).box(0, 0, 0, 4, 4, 9, lambda i, j, k: d1 if (i + k) % 4 else d2)
    m.part(at=(0, 0, -3.8), px=0.5, parent=t, move=SWAY, amp=(0, 20, 0), speed=0.5, phase=-.15, origin=(-.5, -.5, -3)).box(0, 0, 0, 2, 2, 7, lambda i, j, k: d3 if k < 2 else d1)

    m = model('Ghost', 'Says boo, means well', 'pet', PET)
    g = rgb('f4f8ff', 215)
    b = m.part(px=0.5, move=BOB, amp=(0, 1.2, 0), speed=0.35, glow=True, origin=(-3, -4, -3))
    b.box(0, 3, 0, 12, 13, 12, lambda i, j, k: None if (i in (0, 11)) + (k in (0, 11)) + (j == 12) > 1 else g if (i + j + k) % 9 else rgb('dfe9fb', 215))
    for i in range(12):
        for k in range(12):
            if (i in (0, 11) or k in (0, 11)) and not (i in (0, 11) and k in (0, 11)) and ((i + k) // 2) % 2:
                b.box(i, 1, k, 1, 2, 1, g)
    for x in (3, 7):
        b.box(x, 9, 12, 2, 3, 1, rgb('2b2f45'))
    b.box(5, 6, 12, 2, 2, 1, rgb('2b2f45')).box(2, 7, 12, 1, 1, 1, rgb('ffb3c0')).box(9, 7, 12, 1, 1, 1, rgb('ffb3c0'))
    for s in (1, -1):
        m.part(at=(3.0 * s, -0.5, 0.8), rot=(0, 0, 24 * s), px=0.5, parent=b, move=SWAY, amp=(18, 0, 10 * s), speed=0.5, glow=True, origin=(-.75, -2.5, -.75)).box(0, 0, 0, 3, 5, 3, g)

    m = model('Bee', 'Buzzes around your ear', 'pet', PET)
    b = m.part(px=0.5, move=BOB, amp=(0.5, 0.9, 0), speed=1.1, origin=(-2.5, -2.5, -3.5)).box(0, 0, 0, 10, 9, 14, lambda i, j, k: None if i in (0, 9) and j in (0, 8) else rgb('3b2a1e') if k in (2, 3, 6, 7) else rgb('ffc933') if (i + j + k) % 7 else rgb('ffdf6e'))
    for x in (1, 7):
        b.box(x, 3, 13, 2, 3, 1, rgb('20242c')).put(x, 5, 13, W_)
    b.box(2, 8, 13, 1, 3, 1, K).box(7, 8, 13, 1, 3, 1, K).box(4, 3, -2, 2, 2, 2, rgb('3b2a1e'))
    for s in (1, -1):
        w = m.part(at=(0.8 * s, 2, 0), rot=(0, -12 * s, 20 * s), px=0.5, parent=b, move=SWAY, amp=(0, 0, 30 * s), speed=7.0, glow=True, origin=(0 if s > 0 else -5, 0, -2))
        for i in range(10):
            for k in range(7):
                if not ((i in (0, 9)) and k in (0, 6)):
                    w.put(i, 0, k, rgb('e8f6ff', 170))

    m = model('Slime', 'Hops next to you, never gets tired', 'pet', PET)
    s1, s2 = rgb('7fd66a', 190), rgb('5cb84c', 190)
    b = m.part(px=0.5, move=BOB, amp=(0, 2.0, 0), speed=0.9, origin=(-3, -3, -3)).box(0, 0, 0, 12, 11, 12, lambda i, j, k: s1 if (i * 3 + j + k * 5) % 9 else s2)
    b.cut(3, 3, 3, 6, 6, 6)
    b.box(3, 3, 3, 6, 6, 6, rgb('3f9238'))
    for x in (2, 7):
        b.box(x, 6, 12, 3, 3, 1, rgb('1f3a1c'))
    b.box(5, 3, 12, 2, 1, 1, rgb('1f3a1c'))


# ---- little pictures that fly around you -----------------------------------------------------------------------------------------

RISE, ORBIT, FALL, BURST, ABOVE = range(5)
AURAS = []


def aura(name, tip, rows, pal, how, count, life, px=0.5, glow=True, shown=True, **more):
    m = Model(name, tip, 'aura' if shown else 'effect', AURA)
    for r in (rows if isinstance(rows[0], list) else [rows]):
        w, h = len(r[0]), len(r)
        m.part(px=px, glow=glow, origin=(-w * px / 2, -h * px / 2, -px / 2)).art(r, pal)
    m.fly = dict(how=how, count=count, life=life, **more)
    MODELS.append(m)


HEART = [".rr.rr.", "rwrrrrr", "rrrrrrr", "rrrrrrr", ".rrrrr.", "..rrr..", "...r..."]
NOTE = ["..kkkk", "..kkkk", "..k..k", "..k..k", "kkk.kk", "kkkkkk", ".k..k."]
NOTE2 = ["..kk", "..k.", "..k.", "..k.", "kkk.", "kkk.", ".k.."]
STAR = ["...y...", "...y...", "..yyy..", "yyywyyy", "..yyy..", "...y...", "...y..."]
FLAME = ["..r....", "..rr...", ".rro.r.", ".rooorr", "roooyor", "royyyor", ".rywyr.", "..rrr.."]
FLAKE = ["w..w..w", ".w.w.w.", "..www..", "wwwwwww", "..www..", ".w.w.w.", "w..w..w"]


def auras():
    red = {'r': rgb('ff5468'), 'w': rgb('ffd6dc')}
    aura('Hearts', 'Rise from you, one after the other', HEART, red, RISE, 7, 2.6, 0.5, radius=10, rise=26)
    aura('Sparkles', 'Little stars all around', STAR, {'y': rgb('ffd84a'), 'w': W_}, ORBIT, 12, 3.0, 0.4, radius=13, rise=0)
    aura('On fire', 'Flames around your feet, they do not hurt', FLAME, {'r': rgb('e0341c'), 'o': rgb('ff8a1f'), 'y': rgb('ffd84a'), 'w': rgb('fff6c8')}, RISE, 16, 0.9, 0.55, radius=8, rise=17)
    aura('Snowfall', 'It only snows on you', FLAKE, {'w': rgb('f2fbff')}, FALL, 14, 2.4, 0.35, radius=13, rise=44)
    aura('Music', 'Notes, without the noise', [NOTE, NOTE2], {'k': CORAL}, RISE, 7, 2.4, 0.5, radius=12, rise=24)
    runes = [["p.pp", "ppp.", "p.p.", "ppp."], ["pppp", "p...", "pp.p", "..pp"], [".pp.", "p..p", "pppp", "p..p"]]
    aura('Magic ring', 'Runes that turn around you', runes, {'p': rgb('c77bff')}, ORBIT, 12, 5.0, 0.6, radius=14, rise=0, flat=1)
    # with an emote
    aura('L', '', ["rrr....", "rrr....", "rrr....", "rrr....", "rrr....", "rrrrrrr", "rrrrrrr", "rrrrrrr"], {'r': rgb('ff3d4f')}, ABOVE, 3, 1.5, 0.5, shown=False, radius=7, rise=12)
    aura('Zzz', '', ["bbbbbb", "....bb", "...bb.", "..bb..", ".bb...", "bbbbbb"], {'b': rgb('9fc4ff')}, ABOVE, 3, 2.4, 0.5, shown=False, radius=5, rise=14)
    aura('Confetti', '', [["rr", "rr"], ["yy", "yy"], ["bb", "bb"], ["gg", "gg"]], {'r': rgb('ff5468'), 'y': rgb('ffd84a'), 'b': rgb('4b9fe0'), 'g': rgb('5cc86a')}, FALL, 24, 1.9, 0.6, shown=False, radius=15, rise=42)
    aura('Tears', '', [".b.", "bwb", "bbb", ".b."], {'b': rgb('5db4ff'), 'w': W_}, BURST, 6, 0.8, 0.4, shown=False, radius=9, rise=10)
    aura('Ha', '', ["y.y......", "y.y..yyy.", "yyy.y..y.", "y.y.y..y.", "y.y..yyyy"], {'y': rgb('ffd84a')}, ABOVE, 3, 1.1, 0.5, shown=False, radius=8, rise=11)
    aura('Aura of calm', '', STAR, {'y': rgb('8df0d0'), 'w': W_}, RISE, 10, 2.4, 0.35, shown=False, radius=13, rise=24)


wings(); hats(); backs(); tails(); pets(); auras()
