#!/usr/bin/env python3
"""Original per-shell app icons for Writer++ and Notepad.  Usage: python3 res/make_icons.py  (needs Pillow)"""
import io, os, struct
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SS = 4   # supersampling for the smooth styles

def rgba(h, a=255): return tuple(int(h[i:i+2], 16) for i in (1, 3, 5)) + (a,)

class Art:
    """Drawing on a 256-unit grid, rendered at `size` pixels."""
    def __init__(s, size):
        s.size, s.n = size, size * SS
        s.k = s.n / 256
        s.im = Image.new("RGBA", (s.n, s.n))
        s.line = max(2.4, 256 / size)                    # at least one output pixel
    def pts(s, p): return [(x * s.k, y * s.k) for x, y in p]
    def mask(s, pts):
        m = Image.new("L", (s.n, s.n)); ImageDraw.Draw(m).polygon(s.pts(pts), fill=255); return m
    def gradient(s, pts, stops, vertical=False):
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        x0, y0, x1, y1 = [v * s.k for v in (min(xs), min(ys), max(xs), max(ys))]
        w, h = max(1, int(x1 - x0) + 1), max(1, int(y1 - y0) + 1)
        g = Image.new("L", (64, 64))
        g.putdata([int(255 * (y / 63 if vertical else (x + y) / 126)) for y in range(64) for x in range(64)])
        cols = [rgba(c) for c in stops]
        def at(t, i):
            u = t / 255 * (len(cols) - 1); j = min(int(u), len(cols) - 2); f = u - j
            return int(cols[j][i] * (1 - f) + cols[j + 1][i] * f)
        g = g.resize((w, h))
        rgb = Image.merge("RGB", [g.point([at(t, i) for t in range(256)]) for i in range(3)]).convert("RGBA")
        layer = Image.new("RGBA", (s.n, s.n)); layer.paste(rgb, (int(x0), int(y0)))
        s.im.paste(layer, (0, 0), s.mask(pts))
    def flat(s, pts, colour, alpha=255):
        layer = Image.new("RGBA", (s.n, s.n))
        ImageDraw.Draw(layer).polygon(s.pts(pts), fill=rgba(colour, alpha))
        s.im.alpha_composite(layer)
    def outline(s, pts, colour, width=None):
        p = s.pts(pts + pts[:2])
        ImageDraw.Draw(s.im).line(p, fill=rgba(colour), width=max(1, round((width or s.line) * s.k)), joint="curve")
    def shadow(s, pts, colour, opacity, dx, dy, blur):
        m = s.mask([(x + dx, y + dy) for x, y in pts])
        if s.size >= 40: m = m.filter(ImageFilter.GaussianBlur(blur * s.k))
        layer = Image.new("RGBA", (s.n, s.n), rgba(colour))
        layer.putalpha(m.point(lambda v: int(v * opacity)))
        s.im.alpha_composite(layer)
    def image(s): return s.im.resize((s.size, s.size), Image.LANCZOS)

def rect(x0, y0, x1, y1): return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
def oval(cx, cy, rx, ry=None):
    import math
    ry = ry or rx
    return [(cx + rx * math.cos(i / 40 * 6.2832), cy + ry * math.sin(i / 40 * 6.2832)) for i in range(40)]

def pen(a, body, band, nib, edge, gloss):
    """Fountain pen from upper right down to the lower left."""
    barrel = [(208, 82), (246, 120), (168, 208), (130, 170)]
    tip    = [(130, 170), (168, 208), (108, 240), (102, 234)]
    a.shadow(barrel + [], "#0b1830", .40, 5, 8, 4.5)
    a.gradient(barrel, body)
    a.gradient([(197, 94), (235, 132), (222, 147), (184, 109)], band)
    a.gradient(tip, nib)
    if gloss and a.size >= 40: a.flat([(204, 92), (214, 101), (143, 177), (135, 171)], "#ffffff", 120)
    a.outline(barrel, edge); a.outline(tip, "#7a5a18")
    if a.size >= 32: a.outline([(112, 232), (146, 194)], "#7a5a18")

# ---------------------------------------------------------------- Windows XP
def xp_page(a):
    page = [(34, 8), (140, 8), (190, 58), (190, 232), (34, 232)]
    if a.size >= 24: a.shadow(page, "#10203c", .34, 5, 6, 4.5)
    a.gradient(page, ["#ffffff", "#fbfdff", "#c3d3ee"])
    a.outline(page, "#5f749d")
    if a.size >= 24:
        for i, w in enumerate((76, 104, 112, 88, 66, 52, 40)):
            a.flat(rect(56, 44 + i * 25, 56 + w, 44 + i * 25 + max(8, 256 / a.size)), "#7f9fd6", 170)
    fold = [(140, 8), (190, 58), (140, 58)]
    a.gradient(fold, ["#8fa8d2", "#dfe9fa", "#ffffff"]); a.outline(fold, "#5f749d")

def xp_writer(size):
    a = Art(size); xp_page(a)
    pen(a, ["#8fc0ff", "#3a78d8", "#17418f"], ["#fff0b0", "#d99a1c"], ["#ffe9a0", "#c8901c"], "#2b4374", True)
    return a.image()

def xp_notepad(size):
    a = Art(size)
    pad = rect(40, 34, 212, 238)
    if size >= 24: a.shadow(pad, "#10203c", .38, 7, 9, 4.5)
    a.gradient(rect(50, 44, 222, 244), ["#9db4dc", "#4c679c"])      # page stack
    a.gradient(pad, ["#ffffff", "#eef5ff", "#b9cff2"])
    a.outline(pad, "#3f547d")
    head = rect(40, 34, 212, 74)
    a.gradient(head, ["#8fd0ff", "#2f7fd8", "#1c54a8"], vertical=True); a.outline(head, "#27457a")
    if size >= 24:
        for i, w in enumerate((128, 140, 112, 136, 84)):
            a.flat(rect(62, 100 + i * 27, 62 + w, 100 + i * 27 + max(8, 256 / size)), "#5f7fbe", 200)
    rings = (78, 174) if size < 24 else (68, 106, 146, 184)
    for x in rings:
        w = 13 if size < 32 else 8
        a.flat(oval(x, 56, 12, 9), "#14355f")
        a.gradient(rect(x - w, 12, x + w, 56), ["#ffffff", "#c8d2e4", "#6a7894"])
        a.outline(rect(x - w, 12, x + w, 56), "#46567a")
    return a.image()

# ---------------------------------------------------------------- Windows 7
def seven_writer(size):
    a = Art(size)
    if size >= 24: a.shadow(oval(126, 238, 100, 10), "#000814", .45, 0, 0, 7)
    page = [(46, 12), (150, 12), (198, 60), (204, 236), (34, 236)]
    a.gradient(page, ["#ffffff", "#f4f7fb", "#cbd6e6"], vertical=True); a.outline(page, "#7c8aa0", max(1.6, 256 / size))
    if size >= 32:
        a.flat(rect(66, 40, 120, 56), "#1f5fae")                      # heading
        a.flat(rect(140, 72, 178, 108), "#7fb24a")                    # inset picture
        a.flat([(142, 106), (156, 86), (166, 98), (170, 93), (177, 106)], "#3f6f2a")
        for i, w in enumerate((62, 62, 118, 106, 84, 70)):
            y = 72 + i * 20
            a.flat(rect(64 - i, y, 64 - i + w, y + max(6, 256 / size)), "#8796ad", 210)
    fold = [(150, 12), (198, 60), (154, 56)]
    a.shadow(fold, "#10203c", .3, -2, 4, 2)
    a.gradient(fold, ["#ffffff", "#aebbd0"]); a.outline(fold, "#8a98ae", max(1.4, 256 / size))
    pen(a, ["#79d8f4", "#1788c4", "#0a3e70", "#2a8fc8"], ["#ffffff", "#c9ced8", "#7d8492", "#eef0f4"],
        ["#fff4c4", "#e4b23a", "#8c6412"], "#0d3558", True)
    return a.image()

def seven_notepad(size):
    a = Art(size)
    if size >= 24: a.shadow(oval(132, 238, 100, 10), "#000814", .45, 0, 0, 7)
    back = [(54, 40), (220, 36), (228, 236), (50, 242)]
    a.gradient(back, ["#6f8fae", "#2d4763"])
    pad = [(44, 36), (210, 32), (216, 230), (36, 236)]
    a.gradient(pad, ["#ffffff", "#e6f5fd", "#a9d8f2"], vertical=True); a.outline(pad, "#46749a", max(1.6, 256 / size))
    head = [(44, 36), (210, 32), (211, 66), (42, 70)]
    a.gradient(head, ["#c9efff", "#63bce8", "#2687bd"], vertical=True)
    if size >= 24:
        for i in range(5):
            y = 98 + i * 27
            a.flat([(60, y), (192 - (i == 4) * 60, y - 3), (192 - (i == 4) * 60, y - 3 + max(6, 256 / size)),
                    (60, y + max(6, 256 / size))], "#4e86ad", 190)
    if size >= 40: a.flat([(46, 38), (150, 35), (46, 190)], "#ffffff", 55)     # glass sheen
    for x in ((80, 172) if size < 24 else (68, 104, 142, 180)):
        w = 13 if size < 32 else 7
        a.flat(oval(x, 55, 11, 8), "#123a58")
        a.gradient(rect(x - w, 14, x + w, 56), ["#5b6470", "#f4f6f8", "#aab2bd", "#4a525e"])
        a.outline(rect(x - w, 14, x + w, 56), "#49515c", max(1.2, 256 / size))
    return a.image()

# ---------------------------------------------------------------- Windows 2000
# Pixel art at native size: no smoothing, 16-colour VGA palette, black lower/right edges.
BLACK, WHITE, GREY, SILVER = "#000000", "#ffffff", "#808080", "#c0c0c0"
NAVY, BLUE, TEAL, AQUA, YELLOW, OLIVE = "#000080", "#0000ff", "#008080", "#00ffff", "#ffff00", "#808000"

def w2k(size, kind):
    base = 16 if size == 16 else 32
    im = Image.new("RGBA", (base, base)); d = ImageDraw.Draw(im); d.fontmode = "1"
    c = lambda h: rgba(h)
    small = base == 16
    if kind == "writer":
        page = [(1, 0), (8, 0), (11, 3), (11, 14), (1, 14)] if small else [(4, 1), (18, 1), (24, 7), (24, 29), (4, 29)]
        d.polygon(page, fill=c(WHITE), outline=c(GREY))
        d.line(page[2:], fill=c(BLACK))
        d.polygon([page[1], page[2], (page[1][0], page[2][1])], fill=c(SILVER), outline=c(BLACK))
        for y in (range(4, 12, 2) if small else range(7, 26, 3)):
            d.line([(3, y), (8, y)] if small else [(7, y), (20 - (y % 2) * 4, y)], fill=c(NAVY))
        barrel = [(13, 4), (15, 6), (9, 12), (7, 10)] if small else [(27, 9), (31, 13), (20, 24), (16, 20)]
        tip    = [(7, 10), (9, 12), (5, 14)]          if small else [(16, 20), (20, 24), (12, 28)]
        d.polygon(barrel, fill=c(TEAL), outline=c(BLACK))
        d.polygon(tip, fill=c(YELLOW), outline=c(BLACK))
        d.line([barrel[0], barrel[3]] if small else [(26, 11), (17, 20)], fill=c(AQUA))
        if not small: d.line([(27, 13), (24, 10)], fill=c(YELLOW), width=2)
    else:
        x0, y0, x1, y1 = (2, 2, 12, 14) if small else (5, 4, 25, 29)
        d.rectangle([x0 + 1, y0 + 1, x1 + 1, y1 + 1], fill=c(BLACK))        # hard drop edge
        d.rectangle([x0, y0, x1, y1], fill=c(WHITE), outline=c(NAVY))
        d.rectangle([x0, y0, x1, y0 + (2 if small else 5)], fill=c(BLUE), outline=c(NAVY))
        for y in (range(7, 13, 2) if small else range(13, 27, 3)):
            d.line([(x0 + 2, y), (x1 - 2, y)], fill=c(TEAL))
        for x in (range(x0 + 2, x1, 3) if small else range(x0 + 3, x1 - 1, 5)):
            d.rectangle([x, 0 if small else 1, x if small else x + 1, y0 + 1 if small else y0 + 3], fill=c(SILVER), outline=None if small else c(BLACK))
            if small: d.point((x, y0 + 2), fill=c(BLACK))
    return im if size == base else im.resize((size, size), Image.NEAREST)

# ---------------------------------------------------------------- 16 and 20 px, fitted by hand
def tiny(size, kind, pal):
    """Coordinates are output pixels, so outlines land on the pixel grid."""
    n, q = size * 8, size / 16
    im = Image.new("RGBA", (n, n)); d = ImageDraw.Draw(im)
    def poly(pts, fill): d.polygon([(x * q * 8, y * q * 8) for x, y in pts], fill=rgba(fill))
    def box(x0, y0, x1, y1, fill): poly(rect(x0, y0, x1, y1), fill)
    edge, paper, ink, head, body = pal
    if kind == "writer":
        poly([(1, 0), (9, 0), (13, 4), (13, 16), (1, 16)], edge)
        poly([(2, 1), (8.6, 1), (12, 4.4), (12, 15), (2, 15)], paper)
        poly([(8.5, 1), (12, 4.5), (8.5, 4.5)], "#9db3d8")
        for y in (3, 6, 9): box(3, y, 7, y + 1, ink)
        poly([(12.2, 4.8), (16, 8.6), (9.2, 15.4), (5.4, 11.6)], "#10264f")       # pen outline
        poly([(12.2, 6.2), (14.6, 8.6), (9.4, 13.8), (7, 11.4)], body)
        poly([(5.4, 11.6), (9.2, 15.4), (4, 16)], "#7a5410")
        poly([(6.4, 12.2), (8.6, 14.4), (5, 15)], "#f2bc34")
    else:
        box(2, 2, 14, 16, edge)
        box(3, 3, 13, 15, paper)
        box(3, 3, 13, 5, head)
        for y in (7, 10, 12.5): box(4, y, 12, y + 1, ink)
        for x in (3.5, 7, 10.5):
            box(x, 0, x + 2, 4, "#2c3a58"); box(x + .5, .5, x + 1.5, 3, "#e8edf6")
    return im.resize((size, size), Image.LANCZOS)

XP_TINY    = ("#3f547d", "#ffffff", "#5b7fc4", "#2a72d0", "#3f7fe0")
SEVEN_TINY = ("#42607f", "#f6fbff", "#5a86ad", "#3aa0d6", "#1b86c2")

# ---------------------------------------------------------------- .ico
def write_ico(path, images):
    blobs = []
    for im in images:
        s = im.width
        if s == 256:
            out = io.BytesIO(); im.save(out, "PNG"); blobs.append(out.getvalue()); continue
        flip = im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        pixels = flip.tobytes("raw", "BGRA")
        row = (s + 31) // 32 * 4
        mask = bytearray(row * s)
        for y in range(s):
            for x in range(s):
                if flip.getpixel((x, y))[3] == 0: mask[y * row + x // 8] |= 0x80 >> x % 8
        blobs.append(struct.pack("<IiiHHIIiiII", 40, s, s * 2, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0) + pixels + bytes(mask))
    offset = 6 + 16 * len(images)
    index = struct.pack("<HHH", 0, 1, len(images))
    for im, blob in zip(images, blobs):
        index += struct.pack("<BBBBHHII", im.width % 256, im.width % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    with open(path, "wb") as f: f.write(index + b"".join(blobs))

FULL = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
SETS = {}
for app, xp, seven in (("writer", xp_writer, seven_writer), ("notepad", xp_notepad, seven_notepad)):
    SETS[app + "_2k"] = [w2k(s, app) for s in (16, 32, 48)]
    SETS[app + "_xp"] = [tiny(s, app, XP_TINY) if s <= 20 else xp(s) for s in FULL]
    SETS[app + "_7"]  = [tiny(s, app, SEVEN_TINY) if s <= 20 else seven(s) for s in FULL]

if __name__ == "__main__":
    for name, images in SETS.items():
        write_ico(os.path.join(HERE, name + ".ico"), images)
