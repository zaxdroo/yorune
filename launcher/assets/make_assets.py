"""Turns the raw drawings in assets/concepts into the cutouts the launcher embeds."""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops
H = os.path.dirname(os.path.abspath(__file__))
C = os.path.join(H, "concepts")

# Trapped background pockets inside outer hair loops (in raw 1254x1254 idle coords).
# Keeps ear fluff, face/forehead, neck, bell, bare shoulder, and chest skin opaque.
BG_POCKET_SEEDS = [
    # Crown hair loop
    (626, 173),
    # Right outer hair loops
    (872, 324), (887, 396), (900, 572), (880, 641),
    (882, 685), (891, 712), (854, 745), (887, 783),
    # Left outer hair loops
    (312, 698), (351, 698), (362, 780), (292, 914),
    (331, 945), (269, 998), (324, 1014), (315, 1054),
]

def outside_mask(im, extra_seeds=()):
    """255 where the plain paper around the figure (and inside trapped outer hair loops) is."""
    g = im.convert("L").point(lambda v: 255 if v > 205 else 0)
    r, gg, b = im.split()
    paper = ImageChops.multiply(g, b.point(lambda v: 255 if v > 190 else 0))
    pad = Image.new("L", (im.width + 2, im.height + 1), 255)
    pad.paste(paper, (1, 1))
    ImageDraw.floodfill(pad, (0, 0), 128)
    for sx, sy in extra_seeds:
        px, py = sx + 1, sy + 1
        if 0 <= px < pad.width and 0 <= py < pad.height and pad.getpixel((px, py)) == 255:
            ImageDraw.floodfill(pad, (px, py), 128)
    return pad.crop((1, 1, im.width + 1, im.height + 1)).point(lambda v: 255 if v == 128 else 0)

def cutout_img(im, box, dst, height, alpha_mask=None):
    im = im.convert("RGB")
    out = alpha_mask if alpha_mask is not None else outside_mask(im).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.9))
    im = im.convert("RGBA")
    im.putalpha(ImageChops.invert(out))
    im = im.crop(box)
    # edge pixels carry paper colour: pull them to ink so there is no pale fringe
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if 0 < a < 250:
                px[x, y] = (21, 18, 15, a)
    w = round(im.width * height / im.height)
    im = im.resize((w, height), Image.LANCZOS)
    im.save(os.path.join(H, dst), optimize=True)
    print(dst, w, height)
    return im

def tint_cream(im, target_rgb):
    a = np.array(im, dtype=float)
    src = a[610, 620]
    scale = np.array(target_rgb, dtype=float) / np.maximum(src, 1.0)
    lum = a.mean(axis=2)
    is_cream = (lum > 180) & (np.abs(a[:, :, 0] - a[:, :, 2]) < 35)
    out = a.copy()
    out[is_cream] = np.clip(a[is_cream] * scale, 0, 255)
    return Image.fromarray(out.astype(np.uint8))

def face_mask(base_rgb, polys, blur=1.2):
    m = Image.new("L", base_rgb.size, 0)
    d = ImageDraw.Draw(m)
    for p in polys:
        d.polygon(p, fill=255)
    m = np.array(m.filter(ImageFilter.GaussianBlur(blur)), dtype=np.uint8)
    # Preserve coral blush ticks from idle so lower eye mask can generously cover eyelashes.
    arr = np.array(base_rgb, dtype=int)
    blush = (arr[:, :, 0] - arr[:, :, 2] > 55) & (arr[:, :, 0] > 170)
    m[blush] = 0
    return Image.fromarray(m)

# Exact square crop aligned to the flat bust baseline so she sits flush on window edges.
# Composite only eye/mouth regions onto idle so hair, halftone dots, sweater and alpha never flicker.
CROP_BOX = (150, 117, 1179, 1146)
LEFT_EYE = [(484, 502), (602, 472), (622, 580), (528, 606), (496, 566)]
RIGHT_EYE = [(688, 452), (808, 434), (812, 540), (702, 560)]
MOUTH = [(644, 606), (708, 600), (708, 650), (644, 654)]

idle_raw = Image.open(os.path.join(C, "yorune_mascot_idle.png")).convert("RGB")
idle_alpha = outside_mask(idle_raw, BG_POCKET_SEEDS).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.9))
cream_target = tuple(int(v) for v in np.array(idle_raw)[610, 620])

wave_raw = tint_cream(Image.open(os.path.join(C, "yorune_mascot_wave.png")).convert("RGB"), cream_target)
blink_raw = tint_cream(Image.open(os.path.join(C, "yorune_mascot_blink.png")).convert("RGB"), cream_target)
happy_raw = tint_cream(Image.open(os.path.join(C, "yorune_mascot_happy.png")).convert("RGB"), cream_target)

m_eyes = face_mask(idle_raw, [LEFT_EYE, RIGHT_EYE])
m_mouth = face_mask(idle_raw, [MOUTH])
m_happy = face_mask(idle_raw, [LEFT_EYE, RIGHT_EYE, MOUTH])

comp_wave = Image.composite(wave_raw, idle_raw, m_mouth)
comp_blink = Image.composite(blink_raw, idle_raw, m_eyes)
comp_wave_blink = Image.composite(wave_raw, comp_blink, m_mouth)
comp_happy = Image.composite(happy_raw, idle_raw, m_happy)

hood = cutout_img(idle_raw, CROP_BOX, "girl_hood.png", 1020, idle_alpha)
cutout_img(comp_wave, CROP_BOX, "girl_wave.png", 1020, idle_alpha)
cutout_img(comp_blink, CROP_BOX, "girl_blink.png", 1020, idle_alpha)
cutout_img(comp_wave_blink, CROP_BOX, "girl_wave_blink.png", 1020, idle_alpha)
cutout_img(comp_happy, CROP_BOX, "girl_happy.png", 1020, idle_alpha)

# Sync Menu Style preview mask alpha with the cleaned cutout so it shares the same punched-out pockets.
hw_path = os.path.join(H, "hood_weights.png")
if os.path.isfile(hw_path):
    hw = Image.open(hw_path).convert("RGBA")
    hw.putalpha(hood.getchannel("A").resize(hw.size, Image.LANCZOS))
    hw.save(hw_path, optimize=True)
    print("hood_weights.png alpha synced", hw.size)

# Credits tab Minecraft-hoodie variant (exact same catgirl bust & face, animated & pocket-free cutout).
MC_BG_SEEDS = [
    (626, 173),
    (871, 323), (887, 396), (900, 572), (879, 641),
    (882, 685), (891, 711), (854, 712),
    (311, 697), (352, 698), (339, 746), (292, 913),
    (269, 997), (318, 999), (312, 1054),
]
mc_src = os.path.join(C, "yorune_mascot_mc_outfit.png")
if os.path.isfile(mc_src):
    mc_raw = tint_cream(Image.open(mc_src).convert("RGB"), cream_target)
    mc_alpha = outside_mask(mc_raw, MC_BG_SEEDS).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.9))
    mc_wave = Image.composite(wave_raw, mc_raw, m_mouth)
    mc_blink = Image.composite(blink_raw, mc_raw, m_eyes)
    mc_wave_blink = Image.composite(wave_raw, mc_blink, m_mouth)
    mc_happy = Image.composite(happy_raw, mc_raw, m_happy)
    cutout_img(mc_raw, CROP_BOX, "girl_mc_hood.png", 1020, mc_alpha)
    cutout_img(mc_wave, CROP_BOX, "girl_mc_wave.png", 1020, mc_alpha)
    cutout_img(mc_blink, CROP_BOX, "girl_mc_blink.png", 1020, mc_alpha)
    cutout_img(mc_wave_blink, CROP_BOX, "girl_mc_wave_blink.png", 1020, mc_alpha)
    cutout_img(mc_happy, CROP_BOX, "girl_mc_happy.png", 1020, mc_alpha)

# Keep existing wordmark & regenerate banner only if wordmark source exists.
wm_src = os.path.join(C, "wordmark.png")
if os.path.isfile(wm_src):
    wm = Image.open(wm_src).convert("L").crop((40, 330, 1500, 725))
    a = wm.point(lambda v: max(0, min(255, int((200 - v) * 255 / 150))))
    w = Image.new("RGBA", wm.size, (21, 18, 15, 0))
    w.putalpha(a)
    w.save(os.path.join(H, "wordmark.png"), optimize=True)
    print("wordmark", w.size)

    bw = w.resize((1400, round(w.height * 1400 / w.width)), Image.LANCZOS)
    pad = Image.new("L", (1920, 1080), 0)
    pad.paste(bw.getchannel("A"), (260, (1080 - bw.height) // 2))
    edge = pad.filter(ImageFilter.GaussianBlur(16)).point(lambda v: max(0, min(255, (v - 14) * 12)))
    ban = Image.new("RGBA", (1920, 1080), (241, 236, 224, 0))
    ban.putalpha(edge)
    ban.alpha_composite(bw, (260, (1080 - bw.height) // 2))
    ban.save(os.path.join(H, "banner.png"), optimize=True)

# app icon: her tilted head & cat ears on a rounded paper tile (generous margin around both ears)
face = hood.crop((32, 0, 778, 635))
S = 1024
tile = Image.new("RGBA", (S, S), (0, 0, 0, 0))
m = Image.new("L", (S, S), 0)
ImageDraw.Draw(m).rounded_rectangle((16, 16, S - 16, S - 16), 220, fill=255)
bg = Image.new("RGBA", (S, S), (241, 236, 224, 255))
fw = 960
fh = round(face.height * fw / face.width)
f = face.resize((fw, fh), Image.LANCZOS)
bg.alpha_composite(f, ((S - fw) // 2, S - fh - 16))
tile.paste(bg, (0, 0), m)
ImageDraw.Draw(tile).rounded_rectangle((16, 16, S - 16, S - 16), 220, outline=(21, 18, 15, 255), width=34)
tile.resize((256, 256), Image.LANCZOS).save(os.path.join(H, "icon.png"))
tile.resize((256, 256), Image.LANCZOS).save(
    os.path.join(H, "icon.ico"),
    sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
)
print("icon.png / icon.ico updated")
