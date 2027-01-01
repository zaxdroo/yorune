"""
What the Locker is made with: little blocks for modelling, and the way a body and its things are put together.
The same sums are done by the client (locker_26_71.h) and by the launcher (src/locker.rs).

Places are in pixels of a skin: x to its own left, y up from the ground, z to its front.
"""
import math

BODY, HEAD, RARM, LARM, RLEG, LLEG, PET, AURA = range(8)
JOINT = {BODY: (0, 24, 0), HEAD: (0, 24, 0), RARM: (-5, 22, 0), LARM: (5, 22, 0), RLEG: (-1.9, 12, 0), LLEG: (1.9, 12, 0)}
STILL, SWAY, FLAP, SPIN, BOB, DRAG = range(6)       # how a part moves


def rgb(s, a=255):
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), a)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(4))


class Part:
    """Little cubes of `px` pixels, turning about `at`. rot: degrees about x, y, z, in this order."""
    def __init__(self, at=(0, 0, 0), rot=(0, 0, 0), px=1.0, parent=None, move=STILL, amp=(0, 0, 0), speed=1.0, phase=0.0, glow=False, origin=(0, 0, 0)):
        self.at, self.rot, self.px, self.parent, self.move, self.amp, self.speed, self.phase, self.glow, self.origin = at, rot, px, parent, move, amp, speed, phase, glow, origin
        self.vox = {}

    def put(self, x, y, z, c):
        if c is not None:
            self.vox[(x, y, z)] = c
        return self

    def box(self, x, y, z, w, h, d, c):
        """c: a colour, or what gives one for (x, y, z) inside the box"""
        for i in range(w):
            for j in range(h):
                for k in range(d):
                    v = c(i, j, k) if callable(c) else c
                    if v is not None:
                        self.vox[(x + i, y + j, z + k)] = v
        return self

    def cut(self, x, y, z, w, h, d):
        for i in range(w):
            for j in range(h):
                for k in range(d):
                    self.vox.pop((x + i, y + j, z + k), None)
        return self

    def art(self, rows, pal, x=0, y=0, z=0, d=1, flip=False):
        """A picture, top row first, standing up: to the right in the picture is its left (+x)."""
        for j, row in enumerate(reversed(rows)):
            for i, ch in enumerate(reversed(row) if flip else row):
                if ch in pal:
                    for k in range(d):
                        self.vox[(x + i, y + j, z + k)] = pal[ch]
        return self

    def quads(self):
        """The outside, as few flat rectangles of one colour as possible: (side, depth, a0, b0, a1, b1, colour). Sides: 0 -x, 1 +x, 2 -y, 3 +y, 4 -z, 5 +z."""
        if not self.vox:
            return [], (0, 0, 0)
        low = [min(p[k] for p in self.vox) for k in range(3)]
        out = []
        for side in range(6):
            ax = side // 2
            a, b = [k for k in range(3) if k != ax]
            step = 1 if side & 1 else -1
            layers = {}
            for p, c in self.vox.items():
                q = list(p)
                q[ax] += step
                n = self.vox.get(tuple(q))
                if n is not None and (n[3] == 255 or c[3] < 255):
                    continue
                layers.setdefault(p[ax] - low[ax] + (1 if side & 1 else 0), {})[(p[a] - low[a], p[b] - low[b])] = c
            for depth, cells in layers.items():
                while cells:
                    (i, j) = min(cells, key=lambda q: (q[1], q[0]))
                    c = cells[(i, j)]
                    w = 1
                    while cells.get((i + w, j)) == c:
                        w += 1
                    h = 1
                    while all(cells.get((i + n, j + h)) == c for n in range(w)):
                        h += 1
                    for m in range(h):
                        for n in range(w):
                            del cells[(i + n, j + m)]
                    out.append((side, depth, i, j, i + w, j + h, c))
        return out, low


OTHER = {RARM: LARM, LARM: RARM, RLEG: LLEG, LLEG: RLEG}      # where the second one of a pair hangs


class Model:
    def __init__(self, name, tip, kind, bone=BODY, twice=False):
        self.name, self.tip, self.kind, self.bone, self.twice, self.parts = name, tip, kind, bone, twice, []

    def part(self, **how):
        p = Part(**how)
        self.parts.append(p)
        return p


# ---- drawing flat pictures with sums, for wings ------------------------------------------------------------------------------

class Art:
    def __init__(self, w, h):
        self.w, self.h, self.at = w, h, {}

    def dot(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h and c is not None:
            self.at[(x, y)] = c

    def feather(self, x, y, angle, length, width, base, tip, edge):
        """From (x, y) in a direction (0: to +x, 90: up), getting narrower; lighter in the middle, `edge` along its lower side."""
        ca, sa = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        for px in range(self.w):
            for py in range(self.h):
                dx, dy = px + 0.5 - x, py + 0.5 - y
                u, v = dx * ca + dy * sa, -dx * sa + dy * ca
                if -0.3 <= u <= length:
                    t = u / length
                    r = width * 0.5 * math.sqrt(max(0.0, 1.0 - max(0.0, (t - 0.55) / 0.45) ** 2)) * min(1.0, 0.55 + t * 1.5)
                    if abs(v) <= r:
                        c = mix(base, tip, t)
                        if v < -r + 0.95:
                            c = mix(c, edge, 0.75)
                        self.dot(px, py, c)
        return self

    def line(self, x0, y0, x1, y1, width, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 4) + 1
        for i in range(n + 1):
            x, y = x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n
            r = width / 2
            for px in range(int(x - r), int(x + r) + 1):
                for py in range(int(y - r), int(y + r) + 1):
                    if (px + 0.5 - x) ** 2 + (py + 0.5 - y) ** 2 <= r * r + 0.15:
                        self.dot(px, py, c(i / n) if callable(c) else c)
        return self

    def fill(self, pts, c):
        for px in range(self.w):
            for py in range(self.h):
                x, y, inside = px + 0.5, py + 0.5, False
                for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
                    if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
                        inside = not inside
                if inside:
                    self.dot(px, py, c(x, y) if callable(c) else c)
        return self

    def rim(self, c, only=None):
        """Colours the outermost pixels."""
        for (x, y) in [p for p in self.at if any((p[0] + i, p[1] + j) not in self.at for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))]:
            if only is None or only(x, y):
                self.at[(x, y)] = c
        return self

    def onto(self, part, x=0, y=0, z=0, d=1, cols=None):
        for (i, j), c in self.at.items():
            if cols is None or cols[0] <= i < cols[1]:
                for k in range(d):
                    part.vox[(x + i, y + j, z + k)] = c
        return part


# ---- putting it together ------------------------------------------------------------------------------------------------------

def rot(r):
    """R = Rz Ry Rx, degrees, in the places described above."""
    (sx, cx), (sy, cy), (sz, cz) = [(math.sin(math.radians(a)), math.cos(math.radians(a))) for a in r]
    return [[cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx], [sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx], [-sy, cy * sx, cy * cx]]


def mul(a, b):
    """(turn, move) after (turn, move)"""
    (r, t), (s, u) = a, b
    return ([[sum(r[i][k] * s[k][j] for k in range(3)) for j in range(3)] for i in range(3)], [sum(r[i][k] * u[k] for k in range(3)) + t[i] for i in range(3)])


def put(m, p):
    return [sum(m[0][i][k] * p[k] for k in range(3)) + m[1][i] for i in range(3)]


def about(joint, r, shift=(0, 0, 0)):
    """Turns about a joint; what comes out takes places on the body as it stands straight."""
    m = (rot(r), [0, 0, 0])
    back = put(m, [-v for v in joint])
    return (m[0], [back[i] + joint[i] + shift[i] for i in range(3)])


def body(pose):
    """pose: the 24 numbers of a key: where the whole is moved, then turns of the whole, waist, head, arms and legs, as the game counts them
    (about y and z the other way round than here). Gives each bone's place."""
    t = lambda i: (pose[i], -pose[i + 1], -pose[i + 2])
    root = about((0, 0, 0), t(3), pose[0:3])
    waist = mul(root, about((0, 12, 0), t(6)))
    return {BODY: waist, HEAD: mul(waist, about(JOINT[HEAD], t(9))), RARM: mul(waist, about(JOINT[RARM], t(12))), LARM: mul(waist, about(JOINT[LARM], t(15))),
            RLEG: mul(root, about(JOINT[RLEG], t(18))), LLEG: mul(root, about(JOINT[LLEG], t(21)))}


def moved(part, t, flight=0.0, speed=0.0):
    """Where a part is at this time, from its joint."""
    s = math.sin(2 * math.pi * (t * part.speed * (1 + flight * 1.6) + part.phase))
    at, r = list(part.at), list(part.rot)
    if part.move == SWAY:
        r = [r[i] + part.amp[i] * s for i in range(3)]
    elif part.move == FLAP:
        k = 1 + flight * 1.4
        r = [r[i] + part.amp[i] * s * k for i in range(3)]
    elif part.move == SPIN:
        r = [r[i] + part.amp[i] * t * part.speed for i in range(3)]
    elif part.move == BOB:
        at = [at[i] + part.amp[i] * s for i in range(3)]
    elif part.move == DRAG:
        r = [r[i] + part.amp[i] * (0.15 * s + speed) for i in range(3)]
    return (rot(r), at)
