"""Drawings -> the launcher's poses: one picture each, a small one with closed eyes, and src/poses.rs, which says where.
Usage: py make_poses.py"""
from pathlib import Path
import cv2, numpy as np
from PIL import Image
ROOT = Path(__file__).resolve().parents[2]
RAW = ROOT / "website_src/art_raw"
APP = next(p for p in (ROOT / "yorune-launcher", ROOT / "launcher") if p.is_dir()); OUT = APP / "assets/poses"; OUT.mkdir(exist_ok=True)
# name: (drawing, height in the launcher)
POSES = dict(paint=("launcher/paint", 520), play=("launcher/play", 480), read=("launcher/read", 480), wrench=("launcher/wrench", 520), box=("box", 480),
             nap=("nap", 330), look=("look", 700), stand=("stand", 900), leap=("leap", 800), lounge=("lounge", 420))
def cut(path):
    c = np.array(Image.open(RAW / f"{path}.png").convert("RGB"), float)
    green = np.clip(c[..., 1] - np.maximum(c[..., 0], c[..., 2]), 0, None) / 255
    a = np.clip(1 - green * 1.06, 0, 1); a[a < .04] = 0
    rgb = np.clip((c - (1 - a)[..., None] * [0, 255, 0]) / np.maximum(a, .05)[..., None], 0, 255)
    rgb[..., 1] = np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2]))
    n, lab, st, _ = cv2.connectedComponentsWithStats((a > .3).astype(np.uint8), connectivity=8)
    a[np.isin(lab, [i for i in range(1, n) if st[i, 4] < 60])] = 0
    return rgb, a
rows, total = [], 0
for name, (path, height) in POSES.items():
    rgb, a = cut(path); ys, xs = np.where(a > .2)
    y0, y1, x0, x1 = max(ys.min() - 5, 0), ys.max() + 6, max(xs.min() - 5, 0), xs.max() + 6
    k = height / (y1 - y0); size = (round((x1 - x0) * k), height)
    def small(rgb, a):
        a = a[y0:y1, x0:x1]; m = cv2.resize(rgb[y0:y1, x0:x1] * a[..., None], size, interpolation=cv2.INTER_AREA); b = cv2.resize(a, size, interpolation=cv2.INTER_AREA)
        return np.dstack([np.clip(m / np.maximum(b, .004)[..., None], 0, 255), b * 255]).round().astype(np.uint8)
    def save(im, file):
        Image.fromarray(im).quantize(144, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(OUT / file, optimize=True); return (OUT / file).stat().st_size
    # the blush keeps its colour: thin coral marks with skin all round
    coral = ((rgb[..., 0] - rgb[..., 2] > 55) & (a > .9)).astype(np.uint8); skin = (rgb.min(2) > 195) & (a > .9)
    n, lab, st, _ = cv2.connectedComponentsWithStats(coral, connectivity=8); marks = []
    for i in range(1, n):
        x, y, w, h, area = st[i]
        if 12 < area < 420 and y < (y0 + y1) * .5:
            s = np.s_[max(y - 4, 0):y + h + 4, max(x - 4, 0):x + w + 4]; ring = (cv2.dilate((lab[s] == i).astype(np.uint8), np.ones((7, 7))) > 0) & (lab[s] != i)
            if skin[s][ring].mean() > .8: marks.append((x, y, x + w, y + h))
    m = np.array(marks) if marks else np.zeros((0, 4))
    blush = [int((m[:, 0].min() - x0) * k) - 2, int((m[:, 1].min() - y0) * k) - 2, int((m[:, 2].max() - x0) * k) + 3, int((m[:, 3].max() - y0) * k) + 3] if len(m) else [0, 0, 0, 0]
    total += save(small(rgb, a), f"{name}.png"); eyes = [0, 0, 0, 0]
    other = RAW / "launcher" / f"{name}_blink.png"
    if other.exists():
        rgb2, a2 = cut(f"launcher/{name}_blink")
        d = cv2.morphologyEx(((np.abs(rgb2 - rgb).max(2) > 70) & (a > .9)).astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3)))
        dy, dx = np.where(d > 0); px0, py0, px1, py1 = dx.min() - 14, dy.min() - 14, dx.max() + 14, dy.max() + 14
        w = np.zeros(a.shape); w[py0:py1, px0:px1] = 1; w = cv2.GaussianBlur(cv2.erode(w, np.ones((9, 9))), (7, 7), 0)[..., None]
        s = small(rgb * (1 - w) + rgb2 * w, a); X0, Y0, X1, Y1 = int((px0 - x0) * k), int((py0 - y0) * k), int((px1 - x0) * k) + 1, int((py1 - y0) * k) + 1
        eyes = [X0, Y0, X1 - X0, Y1 - Y0]; total += save(s[Y0:Y1, X0:X1], f"{name}_blink.png")
    rows.append((name, size, blush, eyes)); print(name, size, "blush", blush, "eyes", eyes)
lines = ["// Made by website_src/tools/make_poses.py - edit that, not this.", "pub struct Drawing {", "    pub name: &'static str,", "    pub png: &'static [u8],", "    /// where her blush is, in pixels: left, top, right, bottom",
         "    pub blush: [usize; 4],", "    /// the same eyes closed, and where they go: left, top, width, height", "    pub blink: Option<(&'static [u8], [f32; 4])>,", "}", f"pub const DRAWINGS: [Drawing; {len(rows)}] = ["]
for name, size, blush, eyes in rows:
    b = f'Some((include_bytes!("../assets/poses/{name}_blink.png"), [{", ".join(f"{v}.0" for v in eyes)}]))' if eyes[2] else "None"
    lines += ["    Drawing {", f'        name: "{name}",', f'        png: include_bytes!("../assets/poses/{name}.png"),', f"        blush: {blush},", f"        blink: {b},", "    },"]
(APP / "src/poses.rs").write_text("\n".join(lines + ["];", ""]), encoding="utf-8", newline="\n"); print(total // 1024, "KB")
