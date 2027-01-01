#!/usr/bin/env python3
"""The project's own mods (a folder each here, with its mod.ini: src/runtime/mod_store.cpp) for the mods site:

  make_mods.py FOLDER [ID ...]   writes them into a checkout of github.com/gminustwo/mods, game folder FOLDER (e.g. ../mods/mgs-snakes):
                                 mod.json, the .zip and a picture of each (needs Pillow and numpy)

The pictures are drawn here (the dummy's from its model, make_dummy.py), and a look's is the same scene with the look on, worked out as the game's shader does it (Aurora patch 0076):
nothing of the game is in them."""
import io
import json
import math
import os
import random
import sys
import zipfile

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
DATE = '2027-01-01'
AI = 'Made with Claude.'
K = 2                                   # drawn at twice its size
W, H = 1280 * K, 720 * K


def mods():
    for name in sorted(os.listdir(HERE)):
        path = os.path.join(HERE, name, 'mod.ini')
        if not os.path.isfile(path):
            continue
        with open(path, encoding='utf-8') as f:
            text = f.read().replace('\r\n', '\n')
        m, section = {'text': [], 'look': {}}, None
        for line in text.split('\n'):
            if line.startswith('['):
                section = line
            elif section == '[character]':
                continue
            elif '=' in line:
                k, v = (x.strip() for x in line.split('=', 1))
                if section == '[look]':
                    m['look'][k] = [int(v[i:i + 2], 16) / 255 for i in (0, 2, 4)] if k == 'tint' else float(v)
                elif k == 'text':
                    m['text'].append(v)
                else:
                    m[k] = v
        assert text.startswith('[mod]\n') and m['id'] == name and len(m['about']) <= 70, name
        yield m, text


# ---------------------------------------------------------------- drawing
def font(size):
    for name in ('bahnschrift.ttf', 'DejaVuSans-Bold.ttf'):
        try:
            return ImageFont.truetype(name, size * K)
        except OSError:
            pass
    return ImageFont.load_default(size * K)


def add(im, color, mask, blur=0):
    """Light of that color where the mask is"""
    if blur:
        mask = mask.filter(ImageFilter.GaussianBlur(blur * K))
    a = np.asarray(im, np.float32) + np.asarray(mask, np.float32)[..., None] / 255 * np.array(color, np.float32)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def shape(draw):
    m = Image.new('L', (W, H))
    draw(ImageDraw.Draw(m))
    return m


def P(*xy):
    return [v * K for v in xy]


def person(d, x, y, h, head=1.0, coat=(74, 86, 96), dark=(36, 42, 50), skin=(222, 178, 142), face='mask', rifle=True, flip=False):
    """Somebody in a winter uniform, feet at x, y and h tall (without what a large head adds)"""
    u, s = h / 100.0, -1 if flip else 1
    X = lambda v: x + s * v * u
    Y = lambda v: y - v * u

    def poly(pts, c):
        d.polygon([(X(a) * K, Y(b) * K) for a, b in pts], fill=c)

    def limb(pts, w, c):
        d.line([(X(a) * K, Y(b) * K) for a, b in pts], fill=c, width=int(w * u * K), joint='curve')
        for a, b in pts:
            r = w * u / 2
            d.ellipse(P(X(a) - r, Y(b) - r, X(a) + r, Y(b) + r), fill=c)
    light = tuple(min(255, int(c * 1.25)) for c in coat)
    limb([(-8, 44), (-10, 24), (-11, 5)], 11, dark)
    limb([(8, 44), (11, 24), (12, 5)], 11, dark)
    poly([(-18, 0), (-4, 0), (-5, 8), (-16, 8)], (18, 20, 24))
    poly([(5, 0), (20, 0), (18, 8), (6, 8)], (18, 20, 24))
    limb([(-16, 76), (-22, 60), (-9, 55)], 9, dark)
    poly([(-18, 78), (-10, 84), (10, 84), (18, 78), (15, 42), (-15, 42)], coat)
    poly([(-18, 78), (-10, 84), (-4, 84), (-7, 42), (-15, 42)], light)
    poly([(-15, 50), (15, 50), (15, 45), (-15, 45)], (24, 26, 30))
    if rifle:
        limb([(-22, 52), (30, 66)], 4.5, (20, 22, 26))
        poly([(-2, 58), (3, 59), (1, 45), (-4, 45)], (20, 22, 26))
        poly([(-28, 52), (-18, 56), (-18, 49), (-28, 44)], (52, 38, 28))
    limb([(16, 76), (22, 62), (14, 60)], 9, light)
    r, cy = 10.5 * head, 84 + 9.0 * head
    d.ellipse(P(X(0) - r * u, Y(cy + r * 1.12), X(0) + r * u, Y(cy - r * 1.12)), fill=skin if face == 'bare' else (46, 52, 60))
    if face == 'mask':
        d.rounded_rectangle(P(X(0) - r * .74 * u, Y(cy + r * .38), X(0) + r * .74 * u, Y(cy - r * .1)), radius=r * .24 * u * K, fill=skin)
    eye = r * .13
    for a in (-.36, .36):
        d.ellipse(P(X(0) + (a * r - eye) * u, Y(cy + r * .13 + eye * 1.3), X(0) + (a * r + eye) * u, Y(cy + r * .13 - eye * 1.3)), fill=(20, 22, 26))
    if face == 'bare':                  # hair, a headband with its ends, a beard of some days
        hair = (62, 44, 34)
        d.pieslice(P(X(0) - r * 1.06 * u, Y(cy + r * 1.24), X(0) + r * 1.06 * u, Y(cy - r * .86)), 180, 360, fill=hair)
        d.rectangle(P(X(0) - r * 1.02 * u, Y(cy + r * .56), X(0) + r * 1.02 * u, Y(cy + r * .3)), fill=(52, 82, 104))
        poly([(-r * .98, cy + r * .5), (-r * 2.1, cy + r * .2), (-r * 1.9, cy - r * .06), (-r * .98, cy + r * .32)], (52, 82, 104))
        d.pieslice(P(X(0) - r * .8 * u, Y(cy + r * .2), X(0) + r * .8 * u, Y(cy - r * 1.06)), 20, 160, fill=(150, 112, 90))
        d.line(P(X(0) - r * .25 * u, Y(cy - r * .5), X(0) + r * .25 * u, Y(cy - r * .5)), fill=(96, 60, 48), width=max(1, int(r * .09 * u * K)))
    else:
        d.pieslice(P(X(0) - r * 1.14 * u, Y(cy + r * 1.3), X(0) + r * 1.14 * u, Y(cy - r * .6)), 180, 360, fill=(58, 68, 76))
        d.rectangle(P(X(0) - r * 1.2 * u, Y(cy + r * .46), X(0) + r * 1.2 * u, Y(cy + r * .32)), fill=(40, 47, 54))


def scene(people):
    """A base in the snow at night"""
    rnd = random.Random(1998)
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]
    top, low = np.array([8, 14, 38], np.float32), np.array([44, 84, 116], np.float32)
    sky = top + (low - top) * np.clip(yy / 0.62, 0, 1) ** 1.4
    im = Image.fromarray(np.repeat(np.clip(sky, 0, 255).astype(np.uint8)[:, None, :], W, 1))
    d = ImageDraw.Draw(im)
    for _ in range(260):
        x, y, r, c = rnd.uniform(0, 1280), rnd.uniform(0, 330), rnd.choice((.6, .8, 1.2)), rnd.randint(110, 235)
        d.ellipse(P(x - r, y - r, x + r, y + r), fill=(c, c, min(255, c + 20)))
    im = add(im, (70, 86, 110), shape(lambda m: m.ellipse(P(930, 30, 1090, 190), fill=255)), 30)
    d = ImageDraw.Draw(im)
    d.ellipse(P(968, 68, 1052, 152), fill=(232, 238, 246))
    for x, y, r in ((990, 96, 9), (1022, 120, 12), (1018, 88, 5)):
        d.ellipse(P(x - r, y - r, x + r, y + r), fill=(206, 214, 228))
    for base, rough, rock, snow in ((330, 120, (36, 58, 86), (122, 156, 190)), (400, 80, (22, 38, 58), (84, 118, 150))):
        x, pts = -40, []
        while x < 1340:
            pts.append((x, base - rnd.uniform(.15, 1) * rough))
            x += rnd.uniform(60, 120)
            pts.append((x, base - rnd.uniform(0, .35) * rough))
            x += rnd.uniform(40, 90)
        d.polygon([(a * K, b * K) for a, b in [(-50, 800)] + pts + [(1400, 800)]], fill=rock)
        for i in range(2, len(pts) - 1, 2):    # snow on the tops
            (p, q), (a, b), (l, m) = pts[i - 1], pts[i], pts[i + 1]
            at = lambda x, y, k: ((a + (x - a) * k) * K, (b + (y - b) * k) * K)
            d.polygon([(a * K, b * K), at(l, m, .5), at(l * .7 + p * .3, max(m, q), .3), at(l * .5 + p * .5, max(m, q), .48), at(l * .3 + p * .7, max(m, q), .28), at(p, q, .45)], fill=snow)
    # the ground, the building with its gate, a mast and a dish
    d.rectangle(P(0, 452, 1280, 720), fill=(118, 148, 178))
    for i in range(54):
        t = i / 53
        d.rectangle(P(0, 452 + 268 * t, 1280, 458 + 268 * t), fill=(int(78 + 96 * t), int(108 + 92 * t), int(142 + 78 * t)))
    d.polygon(P(330, 236, 900, 236, 950, 276, 950, 470, 300, 470, 300, 276), fill=(62, 72, 84))
    d.polygon(P(330, 236, 900, 236, 950, 276, 300, 276), fill=(168, 194, 216))
    for x in range(312, 950, 46):
        d.line(P(x, 276, x, 470), fill=(52, 61, 72), width=3 * K)
    d.rectangle(P(516, 320, 736, 470), fill=(30, 35, 42))
    d.rectangle(P(528, 332, 724, 470), fill=(196, 138, 58))
    d.rectangle(P(528, 332, 724, 384), fill=(44, 50, 58))
    for y in range(340, 384, 11):
        d.line(P(528, y, 724, y), fill=(66, 74, 84), width=2 * K)
    for i in range(10):                  # stripes beside the gate
        for x in (504, 736):
            d.polygon(P(x, 330 + i * 14, x + 12, 323 + i * 14, x + 12, 330 + i * 14, x, 337 + i * 14), fill=(226, 184, 40))
    for x in (352, 404, 800, 852):
        d.rectangle(P(x, 306, x + 32, 328), fill=(250, 218, 132))
        d.line(P(x + 16, 306, x + 16, 328), fill=(70, 78, 88), width=2 * K)
    d.line(P(1080, 452, 1100, 190, 1120, 452), fill=(44, 54, 66), width=5 * K)
    for i in range(8):
        y = 226 + i * 30
        w = 4 + (y - 190) * .076
        d.line(P(1100 - w, y, 1100 + w, y + 24), fill=(44, 54, 66), width=3 * K)
    d.polygon(P(160, 300, 270, 300, 262, 320, 168, 320), fill=(54, 64, 76))
    d.line(P(182, 320, 174, 470), fill=(44, 54, 66), width=8 * K)
    d.line(P(248, 320, 256, 470), fill=(44, 54, 66), width=8 * K)
    d.rectangle(P(184, 262, 246, 300), fill=(66, 78, 92))
    im = add(im, (210, 150, 70), shape(lambda m: m.rectangle(P(528, 384, 724, 470), fill=130)), 22)
    im = add(im, (96, 62, 20), shape(lambda m: m.polygon(P(528, 470, 724, 470, 860, 720, 380, 720), fill=170)), 16)
    im = add(im, (255, 210, 110), shape(lambda m: [m.rectangle(P(x, 306, x + 32, 328), fill=150) for x in (352, 404, 800, 852)]), 10)
    for x, y in ((1100, 190), (626, 306)):
        im = add(im, (255, 30, 30), shape(lambda m: m.ellipse(P(x - 11, y - 11, x + 11, y + 11), fill=255)), 7)
        ImageDraw.Draw(im).ellipse(P(x - 5, y - 5, x + 5, y + 5), fill=(255, 96, 84))
    im = add(im, (96, 116, 130), shape(lambda m: m.polygon(P(216, 276, 1010, 566, 760, 690), fill=110)), 9)
    im = add(im, (80, 84, 76), shape(lambda m: m.ellipse(P(700, 560, 1060, 690), fill=150)), 9)
    im = add(im, (220, 230, 240), shape(lambda m: m.ellipse(P(202, 264, 230, 290), fill=255)), 6)
    # crates
    d = ImageDraw.Draw(im)
    for x, y, w, h in ((1030, 486, 150, 116), (1140, 420, 100, 78), (1168, 504, 140, 130)):
        d.ellipse(P(x - 16, y + h - 12, x + w + 22, y + h + 16), fill=(92, 116, 142))
        d.rectangle(P(x, y, x + w, y + h), fill=(92, 84, 58))
        d.rectangle(P(x, y - 12, x + w, y + 4), fill=(206, 222, 236))
        d.rectangle(P(x + 8, y + 12, x + w - 8, y + h - 8), outline=(66, 60, 42), width=4 * K)
        d.line(P(x + 8, y + 12, x + w - 8, y + h - 8), fill=(66, 60, 42), width=4 * K)
    for x, y, h, *_ in people:
        d.ellipse(P(x - h * .3, y - h * .04, x + h * .36, y + h * .05), fill=(86, 110, 136))
    for x, y, h, how in people:
        person(d, x, y, h, **how)
    flakes = shape(lambda m: [m.ellipse(P(x - r, y - r, x + r, y + r), fill=rnd.randint(70, 220)) for x, y, r in
                              ((rnd.uniform(0, 1280), rnd.uniform(0, 720), rnd.choice((1, 1.4, 1.8, 2.6))) for _ in range(420))])
    return add(im, (220, 230, 240), flakes).resize((1280, 720), Image.LANCZOS)


SNAKE = dict(coat=(62, 78, 92), dark=(40, 52, 64), face='bare', rifle=False)
SOLDIER = dict(coat=(196, 204, 210), dark=(150, 160, 170))
USUAL = [(470, 560, 190, dict(SOLDIER)), (880, 640, 250, dict(SOLDIER, flip=True)), (250, 690, 310, SNAKE)]


# ---------------------------------------------------------------- the looks, as the shader has them
def noise(at, seed):
    p = (at[..., [0, 1, 0]] * np.array([.1031, .1030, .0973]) + seed) % 1.0
    p = p + np.sum(p * (p[..., [1, 2, 0]] + 33.33), -1, keepdims=True)
    return ((p[..., 0] + p[..., 1]) * p[..., 2]) % 1.0


def smoothstep(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def sample(a, x, y):
    h, w = a.shape[:2]
    x, y = np.clip(x - .5, 0, w - 1), np.clip(y - .5, 0, h - 1)
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    x1, y1 = np.minimum(x0 + 1, w - 1), np.minimum(y0 + 1, h - 1)
    fx, fy = (x - x0)[..., None], (y - y0)[..., None]
    return (a[y0, x0] * (1 - fx) + a[y0, x1] * fx) * (1 - fy) + (a[y1, x0] * (1 - fx) + a[y1, x1] * fx) * fy


def looked(im, look):
    g = lambda key, usual=0.0: look.get(key, usual)
    a = np.asarray(im, np.float64) / 255
    h, w = a.shape[:2]
    size = np.array([w, h], float)
    yy, xx = np.mgrid[0:h, 0:w] + .5
    place = np.stack([xx, yy], -1) / size * 2 - 1
    yx = place[..., ::-1]
    place = place + place * yx * yx * np.array([.05, .08]) * g('curve')
    at = (place * .5 + .5) * size
    pixel = np.floor(at)
    if g('lines') > 0:
        side = h / g('lines')
        pixel = np.floor((at - size / 2) / side)
        center = size / 2 + (pixel + .5) * side
        rgb = sum(sample(a, center[..., 0] + i * side / 3, center[..., 1] + j * side / 3) for i in (-1, 0, 1) for j in (-1, 0, 1)) / 9
    else:
        rgb = sample(a, at[..., 0], at[..., 1])
    gray = np.sum(rgb * np.array([.2126, .7152, .0722]), -1, keepdims=True)
    rgb = gray + (rgb - gray) * g('saturation', 1)
    rgb = np.maximum((rgb - .18) * g('contrast', 1) + .18, 0) * g('brightness', 1) * np.array(look.get('tint', [1, 1, 1]))
    if g('grain') > 0:
        n = noise(np.floor(at / max(1.0, h / 720)), .37) - .5
        rgb = rgb + n[..., None] * g('grain') * (.08 + .35 * np.sqrt(np.clip(rgb[..., 1:2], 0, 1)))
    if g('colors') > 0:
        pattern = np.array([0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5], float)
        cell = pixel.astype(int) & 3
        offset = (pattern[cell[..., 1] * 4 + cell[..., 0]] + .5) / 16 - .5
        steps = g('colors') - 1
        rgb = np.floor(np.clip(rgb, 0, 1) * steps + .5 + offset[..., None] * g('dither')) / steps
    if g('scanlines') > 0:
        side = h / (g('lines') or 240)
        off = ((((at[..., 1] - h / 2) / side) % 1.0) - .5) * 2
        rgb = rgb * (1 - g('scanlines') * off * off * smoothstep(1.9, 3.0, side))[..., None]
    rgb = rgb * (1 - g('vignette') * smoothstep(.45, 1.5, np.hypot(place[..., 0], place[..., 1])))[..., None]
    if g('curve') > 0:
        rgb = rgb * (1 - smoothstep(.994, 1.0, np.abs(place).max(-1)))[..., None]
    return Image.fromarray((np.clip(rgb, 0, 1) * 255 + .5).astype(np.uint8))


# ---------------------------------------------------------------- the others' pictures
def big_heads(m):
    return scene([(470, 572, 190, dict(SOLDIER, head=1.75)), (880, 640, 240, dict(SOLDIER, flip=True, head=1.75)), (250, 700, 300, dict(SNAKE, head=1.75))])


def one_hit(m):
    im = scene([(890, 640, 250, dict(SOLDIER, flip=True)), (250, 690, 310, SNAKE)]).resize((W, H), Image.LANCZOS)
    im = add(im, (255, 40, 30), shape(lambda d: d.line(P(816, 476, 268, 480), fill=255, width=3 * K)), 1)
    im = add(im, (255, 60, 40), shape(lambda d: d.ellipse(P(244, 464, 276, 496), fill=255)), 6)
    d = ImageDraw.Draw(im)
    x, y, w = 60, 50, 520                # what is left of him
    d.text(P(x, y - 4), 'LIFE', font=font(30), fill=(224, 250, 234))
    d.rectangle(P(x, y + 40, x + w, y + 72), fill=(8, 20, 14), outline=(150, 220, 180), width=3 * K)
    d.rectangle(P(x + 5, y + 45, x + 20, y + 67), fill=(232, 40, 36))
    return im.resize((1280, 720), Image.LANCZOS)


def southpaw(m):
    line, bright, dim = (70, 210, 130), (196, 255, 214), (30, 84, 56)
    yy = np.linspace(0, 1, H, dtype=np.float32)[:, None]
    a = np.array([16, 46, 30], np.float32) * (1 - yy) + np.array([3, 10, 7], np.float32) * yy
    im = Image.fromarray(np.repeat(a.astype(np.uint8)[:, None, :], W, 1))
    d = ImageDraw.Draw(im)
    for x in range(0, 1281, 40):
        d.line(P(x, 0, x, 720), fill=(14, 42, 28), width=K)
    for y in range(0, 721, 40):
        d.line(P(0, y, 1280, y), fill=(14, 42, 28), width=K)
    f = font(38)
    for x, what in ((350, 'CAMERA'), (930, 'WALK')):
        im = add(im, (30, 120, 70), shape(lambda m: m.ellipse(P(x - 168, 192, x + 168, 528), fill=130)), 26)
        d = ImageDraw.Draw(im)
        d.ellipse(P(x - 150, 210, x + 150, 510), fill=(8, 26, 17), outline=line, width=6 * K)
        d.ellipse(P(x - 92, 268, x + 92, 452), fill=(28, 92, 60), outline=bright, width=6 * K)
        d.ellipse(P(x - 62, 298, x + 62, 422), outline=line, width=4 * K)
        for t in range(4):
            c, s = math.cos(t * math.pi / 2), math.sin(t * math.pi / 2)
            tip, q = 136, 13
            d.polygon([((x + c * a - s * b) * K, (360 + s * a + c * b) * K) for a, b in ((tip, 0), (tip - 20, q), (tip - 20, -q))], fill=line)
        d.text(P(x, 572), what, font=f, fill=bright, anchor='mm')
    swap = (255, 205, 92)
    for y, s in ((318, 1), (402, -1)):
        d.line(P(640 - 76 * s, y, 640 + 56 * s, y), fill=swap, width=14 * K)
        d.polygon(P(640 + 92 * s, y, 640 + 48 * s, y - 27, 640 + 48 * s, y + 27), fill=swap)
    return im.resize((1280, 720), Image.LANCZOS)


def test_dummy(m):
    import make_dummy as dummy
    dummy.body()
    at, out, uv = (np.array(a, float) for a in (dummy.positions, dummy.normals, dummy.coords))
    bone = np.array([w[0][0] for w in dummy.weights])
    for side, s in (('L', 1), ('R', -1)):  # the arms down
        for name, angle in ((f'UpperArm.{side}', 62), (f'LowerArm.{side}', 14)):
            below = [i for i, b in enumerate(dummy.BONES) if b[0] == name]
            for i, b in enumerate(dummy.BONES):
                if b[1] and dummy.INDEX[b[1]] in below:
                    below.append(i)
            on = np.isin(bone, below)
            c, n = math.cos(math.radians(angle)), -s * math.sin(math.radians(angle))
            turn = np.array([[c, -n, 0], [n, c, 0], [0, 0, 1]])
            at[on], out[on] = (at[on] - dummy.AT[name]) @ turn.T + dummy.AT[name], out[on] @ turn.T
            for i in below:
                dummy.AT[dummy.BONES[i][0]] = turn @ (dummy.AT[dummy.BONES[i][0]] - dummy.AT[name]) + dummy.AT[name]
    paint = np.asarray(dummy.picture(), float) / 255
    tris = np.array(dummy.triangles)
    # a test hall: a dark wall with a grid, a floor with hazard stripes
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32) / K
    back = np.stack([30 + 22 * np.exp(-((xx - 640) / 420) ** 2 - ((yy - 300) / 300) ** 2)] * 3, -1) * np.array([.9, 1.0, 1.1])
    back[((xx % 64) < 1.5) | ((yy % 64) < 1.5)] *= 1.45
    floor = yy > 600
    back[floor] = (64 - (yy[floor] - 600) * .22)[:, None] * np.array([.95, 1, 1.05])
    band = (yy > 600) & (yy < 628)
    back[band] = np.where((((xx + yy) % 56) < 28)[band][:, None], np.array([214, 160, 20]), np.array([26, 27, 30]))
    im = Image.fromarray(np.clip(back, 0, 255).astype(np.uint8))
    for x, r in ((330, 120), (640, 170), (950, 120)):
        im = Image.composite(Image.new('RGB', (W, H), (10, 11, 13)), im, shape(lambda d: d.ellipse(P(x - r, 656, x + r, 700), fill=170)).filter(ImageFilter.GaussianBlur(8 * K)))
    a = np.asarray(im, float) / 255
    for x, yaw, size in ((330, 90, 300), (950, 205, 300), (640, -24, 350)):
        draw_model(a, at, out, uv, tris, paint, x * K, 680 * K, size * K, math.radians(yaw))
    return Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).resize((1280, 720), Image.LANCZOS)


def draw_model(a, at, out, uv, tris, paint, cx, floor, size, yaw):
    """size: pixels to a meter; its feet on the line floor"""
    turn = np.array([[math.cos(yaw), 0, math.sin(yaw)], [0, 1, 0], [-math.sin(yaw), 0, math.cos(yaw)]])
    p, n = at @ turn.T, out @ turn.T
    x, y, z = cx + p[:, 0] * size, floor - p[:, 1] * size, p[:, 2]
    depth = np.full(a.shape[:2], -1e9)
    light, rim = np.array([-.45, .62, .64]), np.array([.8, .25, -.55])
    half = light + [0, 0, 1]
    half /= np.linalg.norm(half)
    for t in tris:
        (x0, x1, x2), (y0, y1, y2) = x[t], y[t]
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if area >= -1e-9:                   # (from behind)
            continue
        l, r, u, d = int(max(min(x0, x1, x2), 0)), int(min(max(x0, x1, x2), a.shape[1] - 1)) + 1, int(max(min(y0, y1, y2), 0)), int(min(max(y0, y1, y2), a.shape[0] - 1)) + 1
        if l >= r or u >= d:
            continue
        gy, gx = np.mgrid[u:d, l:r] + .5
        b1 = ((gx - x0) * (y2 - y0) - (x2 - x0) * (gy - y0)) / area
        b2 = ((x1 - x0) * (gy - y0) - (gx - x0) * (y1 - y0)) / area
        b0 = 1 - b1 - b2
        zz = b0 * z[t[0]] + b1 * z[t[1]] + b2 * z[t[2]]
        on = (b0 >= 0) & (b1 >= 0) & (b2 >= 0) & (zz > depth[u:d, l:r])
        if not on.any():
            continue
        depth[u:d, l:r][on] = zz[on]
        w = np.stack([b0[on], b1[on], b2[on]], -1)
        nn = w @ n[t]
        nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
        c = w @ uv[t]
        color = sample(paint, c[:, 0] * paint.shape[1], c[:, 1] * paint.shape[0])
        lit = .2 + .85 * np.clip(nn @ light, 0, 1) + .3 * np.clip(nn @ rim, 0, 1)
        a[u:d, l:r][on] = color * lit[:, None] + .3 * (np.clip(nn @ half, 0, 1) ** 28)[:, None]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    to, only = sys.argv[1], sys.argv[2:]
    drawn = {'big-heads': big_heads, 'one-hit': one_hit, 'southpaw': southpaw, 'test-dummy': test_dummy}
    usual = None
    for m, text in mods():
        if only and m['id'] not in only:
            continue
        folder = os.path.join(to, m['id'])
        os.makedirs(folder, exist_ok=True)
        if m['look']:
            usual = usual or scene(USUAL)
            picture = looked(usual, m['look'])
        else:
            picture = drawn[m['id']](m)
        picture.save(os.path.join(folder, '1.png'), optimize=True)
        data = io.BytesIO()
        with zipfile.ZipFile(data, 'w', zipfile.ZIP_DEFLATED) as z:
            for name in ['mod.ini'] + sorted(n for n in os.listdir(os.path.join(HERE, m['id'])) if n.endswith('.glb')):
                e = zipfile.ZipInfo(name, tuple(int(x) for x in DATE.split('-')) + (0, 0, 0))
                e.compress_type, e.external_attr, e.create_system = zipfile.ZIP_DEFLATED, 0o644 << 16, 3
                with open(os.path.join(HERE, m['id'], name), 'rb') as f:
                    z.writestr(e, text if name == 'mod.ini' else f.read())
        with open(os.path.join(folder, m['id'] + '.zip'), 'wb') as f:
            f.write(data.getvalue())
        about = {'name': m['name'], 'author': m['author'], 'kind': m['kind'], 'version': m['version'], 'date': DATE, 'about': m['about'],
                 'description': m['text'], 'file': m['id'] + '.zip', 'pictures': ['1.png'], 'ai': AI}
        with open(os.path.join(folder, 'mod.json'), 'w', encoding='utf-8', newline='\n') as f:
            json.dump(about, f, ensure_ascii=False, indent=2)
            f.write('\n')
        print(folder)


if __name__ == '__main__':
    main()
