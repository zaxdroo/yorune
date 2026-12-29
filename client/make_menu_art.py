#!/usr/bin/env python3
"""Turns the Yorune drawings into flat-coloured triangles the in-game menu can draw.

Reads  launcher/assets/{girl_hood,girl_wave,wordmark}.png
Writes clickgui_art_26_71.h (plain integer tables, no pointers, so no relocations)
"""
import os, sys
import cv2, numpy as np

W = os.path.dirname(os.path.abspath(__file__)); A = os.path.join(W, "..", "launcher", "assets")
INK, RED, PAPER, BLUSH = 0, 1, 2, 3
RGB = np.array([[21, 18, 15], [255, 98, 68], [241, 236, 224]], float)

def area(p): x, y = p[:, 0].astype(float), p[:, 1].astype(float); return 0.5 * np.sum(x * np.roll(y, -1) - np.roll(x, -1) * y)
def cross(a, b, c): return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])

def seg_hit(p, q, a, b):
    """True if open segment pq properly crosses any segment a[i]b[i]."""
    d1 = (q[0]-p[0])*(a[:,1]-p[1])-(q[1]-p[1])*(a[:,0]-p[0]); d2 = (q[0]-p[0])*(b[:,1]-p[1])-(q[1]-p[1])*(b[:,0]-p[0])
    d3 = (b[:,0]-a[:,0])*(p[1]-a[:,1])-(b[:,1]-a[:,1])*(p[0]-a[:,0]); d4 = (b[:,0]-a[:,0])*(q[1]-a[:,1])-(b[:,1]-a[:,1])*(q[0]-a[:,0])
    return bool(np.any((d1*d2 < 0) & (d3*d4 < 0)))

def triangulate(P, outer, holes):
    """Ear clipping over index loops into P. outer is positive area, holes negative."""
    loop = list(outer); left = sorted(holes, key=lambda h: -max(P[i][0] for i in h))
    for h in left:
        rest = [loop] + [k for k in left if k is not h]
        a = np.concatenate([P[r] for r in rest + [h]]).astype(float); b = np.concatenate([P[np.roll(r, -1)] for r in rest + [h]]).astype(float)
        best = None
        for hi, i in enumerate(h):
            d = np.sum((P[loop].astype(float) - P[i]) ** 2, axis=1)
            for li in np.argsort(d)[:60]:
                if best and d[li] >= best[0]: break
                n = len(loop); u, v, w = P[loop[li-1]], P[loop[li]], P[loop[(li+1) % n]]; t = P[i]
                inside = (cross(u, v, t) > 0 and cross(v, w, t) > 0) if cross(u, v, w) > 0 else (cross(u, v, t) > 0 or cross(v, w, t) > 0)
                if inside and not seg_hit(P[i].astype(float), v.astype(float), a, b): best = (d[li], hi, int(li)); break
        assert best, "no bridge"
        _, hi, li = best; loop = loop[:li+1] + h[hi:] + h[:hi+1] + loop[li:]
    out = []; guard = 0; i = 0
    while len(loop) > 3:
        n = len(loop); a, b, c = loop[i-1], loop[i % n], loop[(i+1) % n]; cr = cross(P[a], P[b], P[c]); ok = False
        if cr > 0:
            Q = P[loop].astype(float); pa, pb, pc = P[a], P[b], P[c]
            def side(u, v): return (v[0]-u[0])*(Q[:,1]-u[1])-(v[1]-u[1])*(Q[:,0]-u[0])
            same = (Q == pa).all(1) | (Q == pb).all(1) | (Q == pc).all(1)
            ok = not np.any((side(pa, pb) >= 0) & (side(pb, pc) >= 0) & (side(pc, pa) >= 0) & ~same)
        elif cr == 0: ok = True
        if ok or guard > 2 * n:
            if cr > 0: out.append((a, c, b))      # game shows cross < 0
            loop.pop(i % n); guard = 0; i = (i - 1) % len(loop) if guard else i % len(loop)
        else: i = (i + 1) % n; guard += 1
    if cross(*[P[k] for k in loop]) > 0: out.append((loop[0], loop[2], loop[1]))
    return out

def classify(path):
    im = cv2.imread(path, cv2.IMREAD_UNCHANGED); rgb = im[:, :, 2::-1].astype(float); al = im[:, :, 3]
    # by colour strength, not distance: the printed dots can be dark red on light orange
    soft = cv2.GaussianBlur(rgb.astype(np.float32), (0, 0), 0.8); strength = soft[:, :, 0] - soft[:, :, 2]
    lab = np.where((strength > 58) & (soft[:, :, 0] > 118), RED, np.where(rgb.sum(-1) < 400, INK, PAPER)); lab[al < 128] = INK
    # the printed dots on the hoodie are tiny ink islands: flatten them into the red
    n, cc, st, _ = cv2.connectedComponentsWithStats(((lab == INK) & (al >= 128)).astype(np.uint8), connectivity=4)
    near = cv2.dilate((lab == RED).astype(np.uint8), np.ones((3, 3)))
    for k in range(1, n):
        if st[k, 4] < 90:
            m = cc == k
            if near[m].mean() > 0.5: lab[m] = RED
    # small red specks are the soft edge of thin ink lines (nose, eyelids), not colour
    n, cc, st, _ = cv2.connectedComponentsWithStats((lab == RED).astype(np.uint8), connectivity=8)
    for k in range(1, n):
        x, y = st[k, 0] + st[k, 2] / 2, st[k, 1] + st[k, 3] / 2
        if 395 < x < 638 and 415 < y < 515 and 20 < st[k, 4] < 220:
            lab[cc == k] = BLUSH     # cheek blush ticks keep their own coral colour
        elif y > 640 and st[k, 4] >= 40:
            pass                     # keep small sweater rib coral slivers intact
        elif st[k, 4] < 320:
            lab[cc == k] = INK
    near = cv2.dilate((lab == RED).astype(np.uint8), np.ones((3, 3)))
    n, cc, st, _ = cv2.connectedComponentsWithStats((lab == PAPER).astype(np.uint8), connectivity=4)
    for k in range(1, n):
        x, y = st[k, 0] + st[k, 2] / 2, st[k, 1] + st[k, 3] / 2
        m = (cc == k).astype(np.uint8)
        if not (320 < x < 680 and 240 < y < 530) and cv2.distanceTransform(m, cv2.DIST_L2, 3).max() < 2.6: lab[m > 0] = INK    # hair-thin strands only flicker at this size
        elif 330 < x < 670 and 280 < y < 445: pass      # light in her eyes
        elif st[k, 4] < 40: lab[cc == k] = RED if near[cc == k].mean() > 0.5 else INK
    return lab, al

def pose(path):
    """A whole-body drawing: flat ink, red and paper. No rules about where her face is, unlike classify()."""
    im = cv2.imread(path, cv2.IMREAD_UNCHANGED); rgb = im[:, :, 2::-1].astype(np.float32); inside = im[:, :, 3] >= 128
    soft = cv2.GaussianBlur(rgb, (0, 0), 0.7); strength = soft[:, :, 0] - soft[:, :, 2]
    lab = np.where((strength > 58) & (soft[:, :, 0] > 118), RED, np.where(rgb.sum(-1) < 400, INK, PAPER)); lab[~inside] = INK
    for what, most, other in ((INK, 40, RED), (RED, 60, INK), (PAPER, 9, INK)):       # printed dots, soft edges, specks
        n, cc, st, _ = cv2.connectedComponentsWithStats(((lab == what) & inside).astype(np.uint8), connectivity=4 if what != RED else 8)
        for k in range(1, n):
            if st[k, 4] >= most: continue
            m = cc == k; ring = (cv2.dilate(m.astype(np.uint8), np.ones((3, 3))) > 0) & ~m
            if what == INK and (lab[ring] == RED).mean() > 0.7: lab[m] = RED
            elif what == RED: lab[m] = BLUSH if (lab[ring] == PAPER).mean() > 0.7 and st[k, 4] > 6 else INK if (lab[ring] == INK).mean() > 0.4 else PAPER
            elif what == PAPER: lab[m] = other
    return lab, inside

def shapes(mask, eps, sigma, min_area, min_hole=None):
    pad = 8; m = cv2.copyMakeBorder(mask.astype(np.uint8) * 255, pad, pad, pad, pad, cv2.BORDER_CONSTANT)
    m = (cv2.GaussianBlur(cv2.resize(m, None, fx=2, fy=2, interpolation=cv2.INTER_LINEAR), (0, 0), sigma * 2) > 127).astype(np.uint8)
    cs, hi = cv2.findContours(m, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE); res = []
    def ring(c): return np.round((cv2.approxPolyDP(c, eps * 2, True)[:, 0] / 2.0 - pad) * 1).astype(int)
    for i, c in enumerate(cs):
        if hi[0][i][3] != -1 or cv2.contourArea(c) / 4 < min_area: continue
        r = ring(c); hs = []; j = hi[0][i][2]
        if len(r) < 3: continue
        while j != -1:
            h = ring(cs[j])
            if cv2.contourArea(cs[j]) / 4 >= (min_hole or min_area) and len(h) >= 3 and abs(area(h)) > 4: hs.append(h)
            j = hi[0][j][0]
        res.append((r, hs))
    return res

def build(name, layers, size, f, where=""):
    xy, tri, ring, shp = [], [], [], []
    for col, polys in layers:
        for outer, holes in polys:
            base, t0, r0 = len(xy), len(tri), len(ring); loops = []
            for k, r in enumerate([outer] + holes):
                r = r if (area(r) > 0) == (k == 0) else r[::-1]
                s = len(xy); xy += [tuple(p) for p in r]; ring.append((s, len(r))); loops.append(list(range(s, len(xy))))
            P = np.array(xy); t = triangulate(P, loops[0], loops[1:]); tri += t
            want = abs(area(P[loops[0]])) - sum(abs(area(P[l])) for l in loops[1:])
            got = sum(-0.5 * cross(P[a], P[b], P[c]) for a, b, c in t)
            if abs(want - got) > max(6, 0.004 * want): print(f"  {name}: shape area {want:.0f} but triangles cover {got:.0f}")
            shp.append((col, t0, len(t), r0, len(loops)))
    xy = [(max(0, min(x, size[0])), max(0, min(y, size[1]))) for x, y in xy]
    def table(suffix, typ, rows):
        flat = [str(int(v)) for r in rows for v in r]
        f.write(f"static const {typ} art_{name}_{suffix}[{len(flat)}]{where} = {{\n")
        for i in range(0, len(flat), 24): f.write(",".join(flat[i:i+24]) + ",\n")
        f.write("};\n")
    f.write(f"#define ART_{name.upper()}_W {size[0]}.0f\n#define ART_{name.upper()}_H {size[1]}.0f\n#define ART_{name.upper()}_SHAPES {len(shp)}\n")
    table("xy", "uint16_t", xy); table("tri", "uint16_t", tri); table("ring", "uint16_t", ring); table("shape", "uint16_t", shp)
    print(f"{name}: {len(shp)} shapes, {len(xy)} points, {len(tri)} triangles, {(len(xy)*4+len(tri)*6+len(ring)*4+len(shp)*10)/1024:.1f} KB")

with open(os.path.join(W, "clickgui_art_26_71.h"), "w", newline="\n") as f:
    f.write("/* Generated by make_menu_art.py from the Yorune drawings. Do not edit by hand. */\n#include <stdint.h>\n")
    f.write("/* shape rows: colour (0 ink, 1 accent, 2 paper, 3 blush), first triangle, triangles, first ring, rings */\n")
    for n in ("hood", "wave"):
        lab, al = classify(os.path.join(A, f"girl_{n}.png")); inside = al >= 128
        build(n, [(INK, shapes(inside, 0.9, 2.0, 200, min_hole=80)), (RED, shapes((lab == RED) & inside, 0.8, 1.1, 30)),
                  (PAPER, shapes((lab == PAPER) & inside, 0.8, 0.7, 11)),
                  (BLUSH, shapes((lab == BLUSH) & inside, 0.7, 0.7, 24))], (lab.shape[1], lab.shape[0]), f)
        if n == "hood":     # paint-by-numbers copy for the launcher's preview: accent, paper, blush weights + coverage
            big = np.dstack([lab == BLUSH, lab == PAPER, lab == RED, inside]).astype(np.uint8) * 255
            cv2.imwrite(os.path.join(A, "hood_weights.png"), cv2.resize(big, (300, 300), interpolation=cv2.INTER_AREA))
        if n == "hood":     # small, simple version of her head for the watermark
            top = lab[:595, 50:775]; ins = inside[:595, 50:775]
            build("peek", [(INK, shapes(ins, 1.9, 2.0, 400, min_hole=80)), (RED, shapes((top == RED) & ins, 1.9, 1.8, 260)),
                           (PAPER, shapes((top == PAPER) & ins, 1.8, 1.3, 170, 60)), (BLUSH, shapes((top == BLUSH) & ins, 1.6, 1.0, 40))],
                  (top.shape[1], top.shape[0]), f)
    # lying on top of the Tab UI: awake, and asleep when it has not been used for a while
    for n in ("lounge", "nap"):
        lab, inside = pose(os.path.join(A, "poses", f"{n}.png"))
        build(n, [(INK, shapes(inside, 2.0, 2.0, 300, min_hole=120)), (RED, shapes((lab == RED) & inside, 2.0, 1.7, 150, 60)),
                  (PAPER, shapes((lab == PAPER) & inside, 1.7, 1.1, 62, 40)), (BLUSH, shapes((lab == BLUSH) & inside, 1.2, 0.8, 12))],
              (lab.shape[1], lab.shape[0]), f, ' __attribute__((section(".far")))')
    al = cv2.imread(os.path.join(A, "wordmark.png"), cv2.IMREAD_UNCHANGED)[:, :, 3]
    build("logo", [(INK, shapes(al > 128, 1.6, 2.0, 200))], (al.shape[1], al.shape[0]), f)
    # the cat-eared O by itself, as the icon on pop-ups
    n, cc, st, _ = cv2.connectedComponentsWithStats((al > 128).astype(np.uint8), connectivity=4)
    k = cc[330, 395]; x, y, w, h = st[k, :4]
    build("cat", [(INK, shapes(cc[y:y+h, x:x+w] == k, 1.8, 2.0, 200))], (int(w), int(h)), f)
