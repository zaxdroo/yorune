"""art_raw/*.png (green background) -> docs/assets/<pose>.webp plus colour/outline masks in docs/assets/art.css
Her coral parts become a separate mask, so the page theme can recolour the hoodie."""
import base64, io
from pathlib import Path
import cv2, numpy as np
from PIL import Image
HERE = Path(__file__).resolve().parent
RAW, OUT = HERE.parent / "art_raw", HERE.parents[1] / "docs" / "assets"
OUT.mkdir(exist_ok=True)
CORAL = np.array([255, 112, 84.0])
SIZES = dict(lounge=1300, stand=760, leap=1200, box=820, nap=1200, look=720)   # longest useful width

def uri(alpha, q=60):
    a = np.clip(alpha * 255, 0, 255).astype(np.uint8)
    im = np.zeros((*a.shape, 4), np.uint8); im[..., 3] = a
    b = io.BytesIO(); Image.fromarray(im).save(b, "WEBP", quality=1, alpha_quality=q, method=6)
    return "data:image/webp;base64," + base64.b64encode(b.getvalue()).decode()

css = []
for name, width in SIZES.items():
    p = RAW / f"{name}.png"
    if not p.exists(): print("missing", name); continue
    c = np.array(Image.open(p).convert("RGB"), float)
    green = np.clip(c[..., 1] - np.maximum(c[..., 0], c[..., 2]), 0, None) / 255
    a = np.clip(1 - green * 1.06, 0, 1); a[a < .04] = 0
    rgb = (c - (1 - a)[..., None] * [0, 255, 0]) / np.maximum(a, .05)[..., None]
    rgb = np.clip(rgb, 0, 255); rgb[..., 1] = np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2]))
    # drop specks, then crop to the figure
    n, lab, st, _ = cv2.connectedComponentsWithStats((a > .3).astype(np.uint8), connectivity=8)
    small = np.isin(lab, [i for i in range(1, n) if st[i, 4] < 60]); a[small] = 0
    ys, xs = np.where(a > .2); pad = 14
    y0, y1, x0, x1 = max(ys.min() - pad, 0), ys.max() + pad, max(xs.min() - pad, 0), xs.max() + pad
    if name in ("lounge", "nap"): y1 = ys.max() - 6           # flat bottom that rests on a line
    a, rgb = a[y0:y1, x0:x1], rgb[y0:y1, x0:x1]
    m = np.clip(((rgb[..., 0] - rgb[..., 2]) - 38) / (CORAL[0] - CORAL[2] - 45), 0, 1) * (a > .3)
    # blush stays coral in every theme: thin marks with skin all round them
    n, lab, st, _ = cv2.connectedComponentsWithStats((m > .15).astype(np.uint8), connectivity=8)
    light = (rgb.min(2) > 195).astype(np.uint8)
    for i in range(1, n):
        if st[i, 4] < 420:
            x, y, w, h = st[i, :4]; s = np.s_[max(y - 4, 0):y + h + 4, max(x - 4, 0):x + w + 4]
            ring = (cv2.dilate((lab[s] == i).astype(np.uint8), np.ones((7, 7))) > 0) & (lab[s] != i)
            if light[s][ring].mean() > .8: m[s][lab[s] == i] = 0
    rest = np.clip((rgb - m[..., None] * CORAL) / np.maximum(1 - m, .08)[..., None], 0, 255)
    b = a * (1 - m)
    t = np.where(m > .03, a * m / np.maximum(1 - b, .02), 0)
    k = width / a.shape[1] if width < a.shape[1] else 1
    size = (round(a.shape[1] * k), round(a.shape[0] * k))
    rs = lambda x: cv2.resize(x, size, interpolation=cv2.INTER_AREA) if k < 1 else x
    bb = rs(b); col = rs(rest * b[..., None]) / np.maximum(bb, .004)[..., None]
    im = np.dstack([np.clip(col, 0, 255), bb * 255]).round().astype(np.uint8)
    Image.fromarray(im).save(OUT / f"{name}.webp", "WEBP", quality=82, alpha_quality=90, method=6)
    r = 9
    sil = cv2.dilate((rs(a) * 255).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2))
    sil = cv2.GaussianBlur(sil, (3, 3), 0) / 255
    # fill small holes between hair strands so the outline is one clean sticker shape
    inv = (sil < .5).astype(np.uint8); n, lab, st, _ = cv2.connectedComponentsWithStats(inv)
    for i in range(1, n):
        if st[i, 4] < 900: sil[lab == i] = 1
    tu, su = uri(rs(t)), uri(sil, 30)
    css.append(f".{name}{{--w:{size[0]};--h:{size[1]};--tint:url({tu});--edge:url({su})}}")
    print(name, size, (OUT / f"{name}.webp").stat().st_size // 1024, "KB; masks", len(tu) // 1024, len(su) // 1024, "KB")
w = Image.open(HERE.parents[1] / "launcher/assets/wordmark.png").convert("RGBA"); w = w.resize((1200, round(1200 * w.height / w.width)), Image.LANCZOS)
css.append(f":root{{--wordmark:url({uri(np.array(w)[..., 3] / 255., 80)})}}")
(OUT / "art.css").write_text("/* made by tools/make_art.py */\n" + "\n".join(css), encoding="utf-8")
print("art.css", (OUT / "art.css").stat().st_size // 1024, "KB", w.size)
