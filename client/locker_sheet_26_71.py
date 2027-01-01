"""Draws sheets of the Locker's things, to look at them while modelling. Needs numpy and Pillow."""
import math, os
import numpy as np
from PIL import Image, ImageDraw
from locker_kit_26_71 import *
import locker_more_26_71 as models
import locker_moves2_26_71 as moves

SUN = np.array([-0.45, 0.75, 0.6]) / np.linalg.norm([-0.45, 0.75, 0.6])
SKIN, HAIR, SHIRT, PANTS, SHOE = (224, 178, 148), (52, 42, 46), (88, 116, 148), (54, 56, 74), (40, 38, 42)
BOXES = [(HEAD, (-4, 24, -4), (4, 32, 4)), (BODY, (-4, 12, -2), (4, 24, 2)), (RARM, (-8, 12, -2), (-4, 24, 2)), (LARM, (4, 12, -2), (8, 24, 2)), (RLEG, (-4, 0, -2), (0, 12, 2)), (LLEG, (0, 0, -2), (4, 12, 2))]


def at_time(keys, length, t, loop=True):
    """The pose between two keys: a smooth line through them (Catmull-Rom), held at the ends."""
    n = len(keys)
    if n == 1:
        return keys[0][1]
    t = t % length if loop else min(t, keys[-1][0])
    i = max([k for k in range(n) if keys[k][0] <= t + 1e-6] or [0])
    def k(j):
        if loop:
            return keys[j % n][0] + length * (j // n), keys[j % n][1]
        return keys[max(0, min(n - 1, j))]
    (t0, a), (t1, b), (t2, c), (t3, d) = k(i - 1), k(i), k(i + 1), k(i + 2)
    if t2 <= t1:
        return b
    u = (t - t1) / (t2 - t1)
    out = []
    for p, q, r, s in zip(a, b, c, d):
        if loop and i + 1 >= n and abs(r - q) > 300:          # a full turn: the next round begins where this one ends
            turn = 360 * round((q - r) / 360)
            r, s = r + turn, s + turn
        if loop and i == 0 and abs(p - q) > 300:
            p -= 360 * round((p - q) / 360)
        m0, m1 = (r - p) * (t2 - t1) / max(1e-6, t2 - t0), (s - q) * (t2 - t1) / max(1e-6, t3 - t1)
        if (r - q) * (p - q) >= 0:
            m0 = 0                                             # a turning point: no swinging past it
        if (q - r) * (s - r) >= 0:
            m1 = 0
        u2, u3 = u * u, u * u * u
        out.append((2 * u3 - 3 * u2 + 1) * q + (u3 - 2 * u2 + u) * m0 + (3 * u2 - 2 * u3) * r + (u3 - u2) * m1)
    return out


class Shot:
    def __init__(self, w, h, yaw, scale, middle=(0, 16, 0), pitch=12):
        self.w, self.h, self.s = w, h, scale
        self.rgb = np.zeros((h, w, 3), np.float32) + (244, 239, 228)
        self.z = np.full((h, w), -1e9, np.float32)
        self.view = mul((rot((pitch, 0, 0)), [0, 0, 0]), (rot((0, yaw, 0)), [0, 0, 0]))
        self.mid = middle

    def quad(self, pts, c, glow=False):
        q = [put(self.view, [p[i] - self.mid[i] for i in range(3)]) for p in pts]
        n = np.cross(np.subtract(q[1], q[0]), np.subtract(q[3], q[0]))
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            return
        n /= ln
        if n[2] <= 1e-4:
            return
        lit = 1.0 if glow else min(1, 0.62 + 0.44 * max(0, float(n @ SUN)))
        p = [(self.w / 2 + v[0] * self.s, self.h / 2 - v[1] * self.s, v[2]) for v in q]
        x0, x1 = max(0, int(min(v[0] for v in p))), min(self.w - 1, int(max(v[0] for v in p)) + 1)
        y0, y1 = max(0, int(min(v[1] for v in p))), min(self.h - 1, int(max(v[1] for v in p)) + 1)
        if x0 > x1 or y0 > y1:
            return
        X, Y = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        e1, e2 = (p[1][0] - p[0][0], p[1][1] - p[0][1]), (p[3][0] - p[0][0], p[3][1] - p[0][1])
        det = e1[0] * e2[1] - e1[1] * e2[0]
        if abs(det) < 1e-9:
            return
        u = ((X - p[0][0]) * e2[1] - (Y - p[0][1]) * e2[0]) / det
        v = ((Y - p[0][1]) * e1[0] - (X - p[0][0]) * e1[1]) / det
        z = p[0][2] + u * (p[1][2] - p[0][2]) + v * (p[3][2] - p[0][2])
        ok = (u >= 0) & (u <= 1) & (v >= 0) & (v <= 1) & (z > self.z[y0:y1 + 1, x0:x1 + 1])
        a = c[3] / 255 if len(c) > 3 else 1
        part = self.rgb[y0:y1 + 1, x0:x1 + 1]
        part[ok] = part[ok] * (1 - a) + np.array(c[:3]) * lit * a
        if a > .8:
            self.z[y0:y1 + 1, x0:x1 + 1][ok] = z[ok]

    def box(self, m, a, b, color, glow=False):
        x, y = a, b
        for side, pts in enumerate([[(x[0], x[1], x[2]), (x[0], x[1], y[2]), (x[0], y[1], y[2]), (x[0], y[1], x[2])], [(y[0], x[1], y[2]), (y[0], x[1], x[2]), (y[0], y[1], x[2]), (y[0], y[1], y[2])],
                                    [(x[0], x[1], x[2]), (y[0], x[1], x[2]), (y[0], x[1], y[2]), (x[0], x[1], y[2])], [(x[0], y[1], y[2]), (y[0], y[1], y[2]), (y[0], y[1], x[2]), (x[0], y[1], x[2])],
                                    [(y[0], x[1], x[2]), (x[0], x[1], x[2]), (x[0], y[1], x[2]), (y[0], y[1], x[2])], [(x[0], x[1], y[2]), (y[0], x[1], y[2]), (y[0], y[1], y[2]), (x[0], y[1], y[2])]]):
            self.quad([put(m, p) for p in pts], color(side) if callable(color) else color, glow)

    def figure(self, pose):
        b = body(pose)
        for bone, lo, hi in BOXES:
            m = b[bone]
            if bone == HEAD:
                self.box(m, lo, hi, lambda s: SKIN if s == 5 else HAIR)
                self.box(m, (-4.3, 29.2, -4.3), (4.3, 32.4, 4.3), HAIR)
                for x in (-3, 1):
                    self.box(m, (x, 27, 4), (x + 2, 28, 4.15), (250, 250, 250))
                    self.box(m, (x + (1 if x < 0 else 0), 27, 4), (x + (2 if x < 0 else 1), 28, 4.3), (60, 90, 150))
            elif bone in (RARM, LARM):
                self.box(m, (lo[0], lo[1] + 7, lo[2]), hi, SHIRT if bone == RARM else (104, 134, 168))
                self.box(m, lo, (hi[0], lo[1] + 7, hi[2]), SKIN)
            elif bone in (RLEG, LLEG):
                self.box(m, (lo[0], lo[1] + 3, lo[2]), hi, PANTS if bone == RLEG else (66, 68, 88))
                self.box(m, lo, (hi[0], lo[1] + 3, hi[2]), SHOE)
            else:
                self.box(m, lo, hi, SHIRT)
        return b

    def model(self, m, bones, t, flight=0.0, speed=0.0, clear=False):
        done = []
        still = (rot((0, 0, 0)), [0, 0, 0])
        bases = {1: bones.get(m.bone, still), -1: bones.get(OTHER.get(m.bone, m.bone), still)}
        joint = (0, 24, 0) if m.bone == HEAD else (0, 0, 0)
        jobs = []
        for twice in ((1, -1) if m.twice else (1,)):
            places = {}
            for p in m.parts:
                w = moved(p, t, flight, speed)
                if p.parent:
                    w = mul(places[id(p.parent)], w)
                places[id(p)] = w
                for s, d, a0, b0, a1, b1, c in p.quads()[0]:
                    jobs.append((p, w, twice, s, d, a0, b0, a1, b1, c))
        jobs.sort(key=lambda j: j[-1][3] < 255)
        for p, w, twice, s, d, a0, b0, a1, b1, c in jobs:
            low = p.quads_low
            ax = s // 2
            a, b = [k for k in range(3) if k != ax]
            pts = []
            for i, j in ((a0, b0), (a1, b0), (a1, b1), (a0, b1)):
                q = [0, 0, 0]
                q[ax], q[a], q[b] = d, i, j
                q = put(w, [p.origin[k] + (low[k] + q[k]) * p.px for k in range(3)])
                q = [q[0] * twice + joint[0], q[1] + joint[1], q[2] + joint[2]]
                pts.append(put(bases[twice], q))
            # which way round: outwards is away from the side's own axis
            flip = (s & 1) ^ (ax == 1) ^ (twice < 0)
            self.quad(pts if flip else pts[::-1], c, p.glow)

    def image(self):
        return Image.fromarray(np.clip(self.rgb, 0, 255).astype(np.uint8))


def sheet(path, cells, across, w, h):
    rows = (len(cells) + across - 1) // across
    out = Image.new('RGB', (across * w, rows * h), (244, 239, 228))
    d = ImageDraw.Draw(out)
    for i, (name, img) in enumerate(cells):
        x, y = i % across * w, i // across * h
        out.paste(img, (x, y))
        d.text((x + 6, y + 4), name, (30, 28, 32))
    out.save(path)


def draw(folder, only=None):
    os.makedirs(folder, exist_ok=True)
    for m in models.MODELS:
        for p in m.parts:
            qs, p.quads_low = p.quads()
            p.quads = lambda qs=qs, low=p.quads_low: (qs, low)
    stand = [0.0] * 24
    stand[14], stand[17] = 5, -5
    if only in (None, 'wear'):
        cells = []
        for m in models.MODELS:
            if m.kind in ('aura', 'effect'):
                s = Shot(200, 220, 20, 14, (0, 0, 0))
                s.model(m, {}, 0.1)
                cells.append((m.name, s.image()))
                continue
            if m.kind == 'pet':
                s = Shot(200, 220, 30, 14, (0, 0, 0))
                s.model(m, {}, 0.3)
                cells.append((m.name, s.image()))
                continue
            for yaw in ((158, 20) if m.kind in ('wings', 'back', 'tail') else (28,)):
                s = Shot(200, 220, yaw, 5.0 if m.kind != 'head' else 8.5, (0, 17, 0) if m.kind != 'head' else (0, 31, 0))
                b = s.figure(stand)
                s.model(m, b, 0.3)
                cells.append((m.name, s.image()))
        sheet(os.path.join(folder, 'wear.png'), cells, 9, 200, 220)
    if only in (None, 'emotes'):
        cells = []
        for e in moves.EMOTES:
            loop = e['flags'] & 1
            for i in range(4):
                t = e['length'] * (i + (0 if loop else .6)) / 4
                s = Shot(150, 170, 22, 3.5, (0, 18, 0))
                s.figure(at_time(e['keys'], e['length'], t, loop))
                cells.append((e['name'] if i == 0 else '%.2f' % t, s.image()))
        half = len(cells) // 2
        sheet(os.path.join(folder, 'emotes1.png'), cells[:half], 12, 150, 170)
        sheet(os.path.join(folder, 'emotes2.png'), cells[half:], 12, 150, 170)
    if only in (None, 'walks'):
        cells = []
        for w in moves.WALKS:
            for c, (ks, n) in enumerate(w['clips']):
                for i in range(3 if c in (1, 2) else 1):
                    s = Shot(150, 170, 50, 3.5, (0, 18, 0))
                    s.figure(at_time(ks, n, n * i / 6))
                    cells.append((w['name'] + ' ' + 'idle walk run air'.split()[c], s.image()))
        sheet(os.path.join(folder, 'walks.png'), cells, 8, 150, 170)
