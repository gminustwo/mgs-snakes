# Twin Snakes Decomp's own icon (no game artwork): two snakes twisted into a double helix over a
# radar scope, green phosphor on a dark rounded square (the launcher's look). Needs numpy and Pillow.
# usage: python tools/make_icon.py res [preview.png]
#   -> res/mgs_snakes.png (512: the AppImage's, scaled to 256), res/mgs_snakes.ico (16-256: the exe's;
#      32 px and less without the radar and with thicker snakes), and every size on a dark and a
#      light strip when a preview file is given (keep it out of the repository).
# usage: python tools/make_icon.py --android android/res [preview.png]
#   -> Android's adaptive icon (its launcher cuts the shape): mipmap-<density>/ic_launcher_background,
#      _foreground and _monochrome.png (108 dp, the middle 72 visible; the last for themed icons);
#      mipmap-anydpi-v26/ic_launcher.xml names them. The preview: cut to a circle and a squircle.
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 1024  # working size (supersampled 2x for the 512 PNG)


def lerp(a, b, t):
    return a + (b - a) * t


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return m


def background(detail, pad=0):
    """dark green-black square with a radar scope (rings, cross, sweep, blips); pad: that much more
    of the plain ground on every side (the adaptive icon's bleed)"""
    if pad:
        yy, xx = np.mgrid[0:S + 2 * pad, 0:S + 2 * pad].astype(np.float32) - pad
        r = np.hypot(xx - S * 0.5, yy - S * 0.5) / (S * 0.5)
        t = np.clip(r / 1.25, 0, 1)[..., None]
        out = np.array([14, 40, 28], np.float32) * (1 - t) + np.array([5, 12, 9], np.float32) * t
        out = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGB")
        out.paste(background(detail), (pad, pad))
        return out
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    cx, cy = S * 0.5, S * 0.5
    r = np.hypot(xx - cx, yy - cy) / (S * 0.5)
    # base: a soft radial glow in the middle
    base_in = np.array([14, 40, 28], np.float32)
    base_out = np.array([5, 12, 9], np.float32)
    t = np.clip(r / 1.25, 0, 1)[..., None]
    img = base_in * (1 - t) + base_out * t
    if detail:
        # sweep: bright at the leading edge (pointing up-right), fading counter-clockwise
        ang = np.arctan2(yy - cy, xx - cx)  # screen coordinates (y down)
        lead = math.radians(-35.0)
        behind = (lead - ang) % (2 * math.pi)  # 0 at the edge, grows behind it
        sweep = np.clip(1.0 - behind / math.radians(80.0), 0, 1) ** 2.2
        inside = (r < 0.86).astype(np.float32)
        img += np.array([40, 150, 90], np.float32) * (sweep * inside * 0.55)[..., None]
    img = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB")
    if detail:
        lay = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        d = ImageDraw.Draw(lay)
        ring = (70, 210, 130)
        for k, (rr, a, w) in enumerate([(0.86, 150, 10), (0.62, 80, 6), (0.38, 70, 6), (0.14, 60, 6)]):
            R = rr * S * 0.5
            d.ellipse((cx - R, cy - R, cx + R, cy + R), outline=ring + (a,), width=w)
        R = 0.86 * S * 0.5
        d.line((cx - R, cy, cx + R, cy), fill=ring + (55,), width=5)
        d.line((cx, cy - R, cx, cy + R), fill=ring + (55,), width=5)
        # ticks around the outer ring
        for k in range(36):
            a = math.radians(k * 10)
            r0, r1 = R * (0.93 if k % 3 else 0.89), R
            d.line((cx + r0 * math.cos(a), cy + r0 * math.sin(a), cx + r1 * math.cos(a), cy + r1 * math.sin(a)),
                   fill=ring + (110,), width=5)
        # the sweep's edge line
        a = math.radians(-35.0)
        d.line((cx, cy, cx + R * math.cos(a), cy + R * math.sin(a)), fill=(150, 255, 190, 150), width=6)
        # blips (in the sweep's wake)
        for (bx, by, br, ba) in [(0.70, 0.24, 15, 230), (0.80, 0.42, 11, 150), (0.27, 0.70, 9, 70)]:
            g = Image.new("RGBA", (S, S), (0, 0, 0, 0))
            ImageDraw.Draw(g).ellipse((bx * S - br * 2.4, by * S - br * 2.4, bx * S + br * 2.4, by * S + br * 2.4),
                                      fill=(90, 255, 150, ba // 3))
            g = g.filter(ImageFilter.GaussianBlur(br))
            lay = Image.alpha_composite(lay, g)
            ImageDraw.Draw(lay).ellipse((bx * S - br, by * S - br, bx * S + br, by * S + br), fill=(190, 255, 210, ba))
        img = Image.alpha_composite(img.convert("RGBA"), lay).convert("RGB")
    return img


class ZRender:
    """union-of-spheres renderer with a z-buffer: tubes that pass over and under each other"""

    def __init__(self):
        self.z = np.full((S, S), -1e9, np.float32)
        self.col = np.zeros((S, S, 3), np.float32)
        self.cov = np.zeros((S, S), np.float32)

    def stamp(self, x, y, r, depth, color, outline=0.0, zscale=1.0):
        R = r + outline
        x0, x1 = int(max(0, math.floor(x - R - 2))), int(min(S, math.ceil(x + R + 2)))
        y0, y1 = int(max(0, math.floor(y - R - 2))), int(min(S, math.ceil(y + R + 2)))
        if x0 >= x1 or y0 >= y1:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        dx, dy = xx - x, yy - y
        dist = np.hypot(dx, dy)
        # outline: a dark ring a little behind the surface (only shows against other things)
        if outline > 0:
            m = dist <= R
            zo = depth - 0.12 + np.sqrt(np.clip(1 - (dist / R) ** 2, 0, 1)) * 0.05 * zscale
            zb = self.z[y0:y1, x0:x1]
            w = m & (zo > zb)
            zb[w] = zo[w]
            self.col[y0:y1, x0:x1][w] = np.array([4, 14, 9], np.float32)
            self.cov[y0:y1, x0:x1][m] = 1.0
        m = dist <= r
        h = np.sqrt(np.clip(1 - (dist / max(r, 1e-3)) ** 2, 0, 1))
        zs = depth + h * 0.05 * zscale
        zb = self.z[y0:y1, x0:x1]
        w = m & (zs > zb)
        zb[w] = zs[w]
        # shading: light from the upper left, a rim of darker color, a specular dot
        nx, ny = dx / max(r, 1e-3), dy / max(r, 1e-3)
        nz = h
        L = np.array([-0.45, -0.55, 0.70])
        L = L / np.linalg.norm(L)
        diff = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1)
        spec = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1) ** 24
        c = np.array(color, np.float32)
        dark = c * 0.28
        shade = dark[None, None, :] + (c - dark)[None, None, :] * (0.25 + 0.85 * diff)[..., None]
        shade = shade + np.array([235, 255, 240], np.float32)[None, None, :] * (spec * 0.55)[..., None]
        self.col[y0:y1, x0:x1][w] = shade[w]
        self.cov[y0:y1, x0:x1][m] = 1.0


def snakes(detail):
    zr = ZRender()
    cx = S * 0.5
    top, bot = S * 0.255, S * 0.835
    turns = 1.25
    amp = S * 0.165
    body = S * (0.050 if detail else 0.060)
    outline = S * (0.009 if detail else 0.013)
    colors = [(60, 255, 140), (120, 235, 255)]  # phosphor green, cyan
    n = 1400
    heads = []
    for k in range(2):
        ph0 = math.pi / 2 + k * math.pi  # at the top both strands are at their widest, side by side
        pts = []
        for i in range(n + 1):
            t = i / n
            y = lerp(top, bot, t)
            th = ph0 + t * turns * 2 * math.pi
            x = cx + amp * math.sin(th) * (1 - 0.18 * t)
            depth = math.cos(th)
            taper = 1.0 if t < 0.55 else max(0.0, 1 - (t - 0.55) / 0.45) ** 0.8
            neck = 1.0 - 0.10 * math.exp(-((t - 0.035) / 0.03) ** 2)
            r = body * (0.18 + 0.82 * taper) * neck * (1 + 0.10 * depth)
            pts.append((x, y, r, depth, t))
        for (x, y, r, depth, t) in pts:
            # scales: a faint darker band pattern along the body
            band = 0.88 + 0.12 * math.cos(t * 2 * math.pi * 18)
            c = tuple(v * band for v in colors[k])
            zr.stamp(x, y, r, depth, c, outline=outline * (0.5 + 0.5 * min(1, r / body)))
        heads.append((pts[0], pts[6], k))
    # heads: a wedge-shaped head at the top of each strand, turned up and outward
    for (p0, p1, k) in heads:
        x, y, r, depth, _ = p0
        side = -1 if x < cx else 1
        ang = math.radians(-90 + side * 32)  # up, leaning outward
        dxh, dyh = math.cos(ang), math.sin(ang)
        px, py = -dyh, dxh  # perpendicular
        hl = body * 2.2
        # width along the head: neck, the jaw (widest), then a rounded snout
        prof_u = [0.0, 0.18, 0.40, 0.70, 0.88, 1.0]
        prof_w = [0.92, 1.25, 1.38, 1.12, 0.85, 0.55]
        for i in range(80):
            u = i / 79
            hx, hy = x + dxh * hl * u, y + dyh * hl * u
            w = body * float(np.interp(u, prof_u, prof_w))
            zr.stamp(hx, hy, w, depth + 0.02 + 0.01 * u, colors[k], outline=outline)
        if detail:
            # eyes near the back of the head, set to the sides
            for s in (-1, 1):
                ex = x + dxh * hl * 0.42 + px * body * 0.78 * s
                ey = y + dyh * hl * 0.42 + py * body * 0.78 * s
                zr.stamp(ex, ey, body * 0.24, depth + 0.6, (8, 22, 14))
                zr.stamp(ex - body * 0.07, ey - body * 0.08, body * 0.08, depth + 0.7, (235, 255, 240))
            # a short forked tongue from the snout
            tip = hl + body * 0.45
            tx, ty = x + dxh * tip, y + dyh * tip
            stem = body * 0.75
            pts = [(tx + dxh * stem * i / 20, ty + dyh * stem * i / 20) for i in range(21)]
            fx, fy = pts[-1]
            for s in (-1, 1):
                a = ang + s * math.radians(28)
                pts += [(fx + math.cos(a) * body * 0.38 * i / 10, fy + math.sin(a) * body * 0.38 * i / 10)
                        for i in range(11)]
            for (qx, qy) in pts:
                zr.stamp(qx, qy, body * 0.09, depth - 0.05, (230, 45, 40))
    return zr


def snake_layers(detail):
    """the snakes, and the soft phosphor glow under them"""
    zr = snakes(detail)
    col = np.clip(zr.col, 0, 255).astype(np.uint8)
    a = (zr.z > -1e8).astype(np.uint8) * 255
    fg = Image.fromarray(np.dstack([col, a]), "RGBA")
    # a soft phosphor glow under the snakes
    glow = Image.fromarray(np.dstack([np.full((S, S), 60, np.uint8), np.full((S, S), 255, np.uint8),
                                      np.full((S, S), 150, np.uint8), (a * 0.55).astype(np.uint8)]), "RGBA")
    return zr, fg, glow.filter(ImageFilter.GaussianBlur(S * 0.03))


def android(res, preview):
    # 108 dp with the middle 72 visible at most: the whole scope there, the ground around it
    pad = S // 4
    full = S + 2 * pad
    bg = background(True, pad).convert("RGBA")
    zr, snake, glow = snake_layers(True)
    fg = Image.new("RGBA", (full, full), (0, 0, 0, 0))
    fg.paste(Image.alpha_composite(glow, snake), (pad, pad))
    # themed icons: the launcher paints the shape in one color - the snakes without their outlines,
    # so the strands still read as two
    lit = (zr.z > -1e8) & (zr.col.max(axis=2) > 40)
    mono = np.zeros((full, full, 4), np.uint8)
    mono[pad:pad + S, pad:pad + S, :3] = 255
    mono[pad:pad + S, pad:pad + S, 3] = lit.astype(np.uint8) * 255
    mono = Image.fromarray(mono, "RGBA")
    for density, px in (("mdpi", 108), ("hdpi", 162), ("xhdpi", 216), ("xxhdpi", 324), ("xxxhdpi", 432)):
        d = Path(res) / ("mipmap-" + density)
        d.mkdir(parents=True, exist_ok=True)
        bg.convert("RGB").resize((px, px), Image.LANCZOS).save(d / "ic_launcher_background.png", optimize=True)
        fg.resize((px, px), Image.LANCZOS).save(d / "ic_launcher_foreground.png", optimize=True)
        mono.resize((px, px), Image.LANCZOS).save(d / "ic_launcher_monochrome.png", optimize=True)
    print("wrote the adaptive icon's layers under", res)
    if preview:
        icon = Image.alpha_composite(bg, fg).crop((pad, pad, pad + S, pad + S))  # (what shows: 72 dp)
        sheet = Image.new("RGBA", (3 * 280, 280), (225, 228, 235, 255))
        for i, radius in enumerate((S // 2, int(S * 0.30))):
            cut = Image.new("RGBA", (S, S), (0, 0, 0, 0))
            cut.paste(icon, (0, 0), rounded_mask(S, radius))
            sheet.alpha_composite(cut.resize((240, 240), Image.LANCZOS), (20 + i * 280, 20))
        themed = Image.new("RGBA", (S, S), (28, 66, 50, 255))
        themed.paste((170, 240, 200, 255), (0, 0), mono.crop((pad, pad, pad + S, pad + S)).getchannel("A"))
        cut = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        cut.paste(themed, (0, 0), rounded_mask(S, S // 2))
        sheet.alpha_composite(cut.resize((240, 240), Image.LANCZOS), (20 + 2 * 280, 20))
        sheet.save(preview)


def compose(detail):
    _, fg, glow = snake_layers(detail)
    out = Image.alpha_composite(background(detail).convert("RGBA"), glow)
    out = Image.alpha_composite(out, fg)
    # rounded square with a thin bright rim
    radius = int(S * 0.19)
    rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((6, 6, S - 7, S - 7), radius=radius - 6, outline=(70, 220, 140, 120),
                                          width=10 if detail else 16)
    out = Image.alpha_composite(out, rim)
    mask = rounded_mask(S, radius)
    final = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    final.paste(out, (0, 0), mask)
    return final


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--android":
        return android(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
    outdir = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    outdir.mkdir(parents=True, exist_ok=True)
    big = compose(True)
    small = compose(False)  # no radar detail, thicker strands: for 32 px and less
    png = big.resize((512, 512), Image.LANCZOS)
    png.save(outdir / "mgs_snakes.png", optimize=True)
    sizes = [256, 128, 96, 64, 48, 40, 32, 24, 20, 16]
    imgs = [(big if s > 32 else small).resize((s, s), Image.LANCZOS) for s in sizes]
    imgs[0].save(outdir / "mgs_snakes.ico", format="ICO", sizes=[(s, s) for s in sizes], append_images=imgs[1:])
    print("wrote", outdir / "mgs_snakes.png", outdir / "mgs_snakes.ico")
    if len(sys.argv) < 3:
        return
    # preview: every size on a dark and a light strip
    W = sum(sizes) + 12 * (len(sizes) + 1) + 512 + 12
    prev = Image.new("RGBA", (W, 2 * 268 + 12), (30, 30, 30, 255))
    lightband = Image.new("RGBA", (W, 268), (235, 235, 235, 255))
    prev.paste(lightband, (0, 268 + 12))
    x = 12
    prev.alpha_composite(png.resize((256, 256), Image.LANCZOS), (x, 6))
    prev.alpha_composite(png.resize((256, 256), Image.LANCZOS), (x, 268 + 12 + 6))
    x += 256 + 12
    for im in imgs[1:]:
        s = im.size[0]
        prev.alpha_composite(im, (x, 6 + (256 - s) // 2))
        prev.alpha_composite(im, (x, 268 + 12 + 6 + (256 - s) // 2))
        x += s + 12
    prev.save(sys.argv[2])
    print("wrote", sys.argv[2])


if __name__ == "__main__":
    main()
