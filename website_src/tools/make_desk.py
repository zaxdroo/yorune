"""art_raw/desk/*.png -> the launcher's update screen: her at the computer, and small pictures of what moves."""
from pathlib import Path
import cv2, numpy as np
from PIL import Image
ROOT = Path(__file__).resolve().parents[2]
RAW = ROOT / "website_src/art_raw/desk"
OUT = next(p for p in (ROOT / "yorune-launcher/assets", ROOT / "launcher/assets") if p.is_dir())
WIDTH = 920
# what changes in each frame: (x0, y0, x1, y1) in the drawing, with some room around it
PARTS = dict(blink=(452, 300, 686, 436), happy=(452, 300, 686, 474), oops=(448, 262, 690, 478), left=(334, 700, 546, 866), right=(596, 708, 780, 866))

def cut(name):
    c = np.array(Image.open(RAW / f"{name}.png").convert("RGB"), float)
    green = np.clip(c[..., 1] - np.maximum(c[..., 0], c[..., 2]), 0, None) / 255
    a = np.clip(1 - green * 1.06, 0, 1); a[a < .04] = 0
    rgb = np.clip((c - (1 - a)[..., None] * [0, 255, 0]) / np.maximum(a, .05)[..., None], 0, 255)
    rgb[..., 1] = np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2]))
    return np.dstack([rgb, a * 255])
base = cut("base")
ys, xs = np.where(base[..., 3] > 40)
y0, y1, x0, x1 = ys.min() - 6, ys.max() + 1, xs.min() - 6, xs.max() + 7
k = WIDTH / (x1 - x0)
def small(im):
    im = im[y0:y1, x0:x1].copy(); a = im[..., 3:] / 255
    size = (WIDTH, round((y1 - y0) * k))
    rgb = cv2.resize(im[..., :3] * a, size, interpolation=cv2.INTER_AREA); a = cv2.resize(a[..., 0], size, interpolation=cv2.INTER_AREA)[..., None]
    return np.dstack([np.clip(rgb / np.maximum(a, .004), 0, 255), a * 255]).round().astype(np.uint8)
def save(im, name):
    Image.fromarray(im).quantize(160, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(OUT / name, optimize=True)
    print(name, im.shape[1], im.shape[0], (OUT / name).stat().st_size // 1024, "KB")
b = small(base); save(b, "desk.png")
for name, (px0, py0, px1, py1) in PARTS.items():
    frame = cut(name); mixed = base.copy()
    # soft edge, so a slightly different shade of paper does not show as a box
    m = np.zeros(base.shape[:2]); m[py0:py1, px0:px1] = 1
    m = cv2.GaussianBlur(cv2.erode(m, np.ones((13, 13))), (9, 9), 0)[..., None]
    mixed = base * (1 - m) + frame * m
    s = small(mixed)
    X0, Y0, X1, Y1 = int((px0 - x0) * k), int((py0 - y0) * k), int((px1 - x0) * k) + 1, int((py1 - y0) * k) + 1
    part = s[Y0:Y1, X0:X1]
    print(f'    ("{name}", [{X0}, {Y0}, {X1 - X0}, {Y1 - Y0}]), see-through: {(part[..., 3] < 250).mean():.3f}', end="  ")
    save(part, f"desk_{name}.png")
