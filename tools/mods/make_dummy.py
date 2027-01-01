#!/usr/bin/env python3
# Makes the character of the mod "Test Dummy": a crash test dummy, all of it drawn by this script, as a .glb file with a
# skeleton like the ones Blender writes. Also a small example of what such a file needs.
#   python3 tools/mods/make_dummy.py tools/mods/test-dummy/dummy.glb      (needs numpy and Pillow)
# Meters, y up, looking to +z, its left at +x, arms out to the sides.
import io
import json
import math
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

BONES = [  # name, parent, place
    ("Hips", None, (0, 1.00, 0)), ("Spine", "Hips", (0, 1.09, 0)), ("Chest", "Spine", (0, 1.24, 0)),
    ("Neck", "Chest", (0, 1.50, -0.01)), ("Head", "Neck", (0, 1.60, 0)),
]
for side, s in (("L", 1), ("R", -1)):
    BONES += [
        (f"Shoulder.{side}", "Chest", (0.04 * s, 1.44, -0.01)), (f"UpperArm.{side}", f"Shoulder.{side}", (0.195 * s, 1.44, -0.01)),
        (f"LowerArm.{side}", f"UpperArm.{side}", (0.475 * s, 1.44, -0.01)), (f"Hand.{side}", f"LowerArm.{side}", (0.715 * s, 1.44, 0.0)),
        (f"UpperLeg.{side}", "Hips", (0.105 * s, 0.95, 0)), (f"LowerLeg.{side}", f"UpperLeg.{side}", (0.105 * s, 0.50, 0.005)),
        (f"Foot.{side}", f"LowerLeg.{side}", (0.105 * s, 0.09, -0.02)), (f"Toes.{side}", f"Foot.{side}", (0.105 * s, 0.03, 0.10)),
    ]
INDEX = {b[0]: i for i, b in enumerate(BONES)}
AT = {b[0]: np.array(b[2], float) for b in BONES}

# The picture, 1024 x 1024: the shell (top half), the joints, a plate, the target
SHELL, JOINT, PLATE, TARGET = (0, 0, 1, 0.5), (0, 0.5, 0.5, 0.75), (0, 0.75, 0.5, 1), (0.5, 0.5, 1, 1)

positions, normals, coords, weights, triangles = [], [], [], [], []


def add(grid, area, bones, closed=True, flip=False, across=(0, 1), along=(0, 1)):
    """A grid of points (rows x columns x 3) as a smooth surface; bones: one name, or a name for every row, or pairs to blend."""
    rows, cols = grid.shape[:2]
    first = len(positions)
    # normals from the grid itself
    wrap = np.concatenate([grid[:, -2:-1], grid, grid[:, 1:2]], 1) if closed else np.pad(grid, ((0, 0), (1, 1), (0, 0)), "edge")
    du = wrap[:, 2:] - wrap[:, :-2]
    tall = np.pad(grid, ((1, 1), (0, 0), (0, 0)), "edge")
    dv = tall[2:] - tall[:-2]
    n = np.cross(du, dv)
    for r in range(rows):  # (the ends, where a row is one point)
        size = np.linalg.norm(n[r], axis=1)
        if size.max() < 1e-9 or np.linalg.norm(grid[r] - grid[r][0], axis=1).max() < 1e-6:
            near = grid[min(r + 1, rows - 1)] if r < rows / 2 else grid[max(r - 1, 0)]
            n[r] = grid[r] - near.mean(0)
    if flip:
        n = -n
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
    u0, v0, u1, v1 = area
    for r in range(rows):
        which = bones if isinstance(bones, str) else bones[r]
        for c in range(cols):
            positions.append(grid[r, c])
            normals.append(n[r, c])
            a, b = across[0] + (across[1] - across[0]) * c / (cols - 1), along[0] + (along[1] - along[0]) * r / (rows - 1)
            m = 3 / 1024
            coords.append((u0 + m + (u1 - u0 - 2 * m) * a, v0 + m + (v1 - v0 - 2 * m) * b))
            weights.append([(INDEX[which], 1.0)] if isinstance(which, str) else [(INDEX[w], x) for w, x in which])
    for r in range(rows - 1):
        for c in range(cols - 1):
            a, b, d, e = (first + r * cols + c, first + r * cols + c + 1, first + (r + 1) * cols + c, first + (r + 1) * cols + c + 1)
            for t in ((a, b, e), (a, e, d)):
                p = [positions[i] for i in t]
                if np.linalg.norm(np.cross(p[1] - p[0], p[2] - p[0])) > 1e-9:
                    triangles.append(t[::-1] if flip else t)


def frame(axis, ahead=(0, 0, 1)):
    axis = np.array(axis, float) / np.linalg.norm(axis)
    side = np.cross(axis, ahead)
    side /= np.linalg.norm(side)
    return axis, side, np.cross(side, axis)


def lathe(start, end, profile, bones, area=SHELL, n=20, ahead=(0, 0, 1)):
    """Ellipses along a line: (how far, half width, half depth, shift ahead)"""
    n = max(8, round(n * 0.8))
    start, end = np.array(start, float), np.array(end, float)
    axis, side, front = frame(end - start, ahead)
    grid = []
    for t, w, d, *shift in profile:
        mid = start + (end - start) * t + front * (shift[0] if shift else 0)
        grid.append([mid + side * w * math.sin(a) - front * d * math.cos(a) for a in np.linspace(0, 2 * math.pi, n + 1)])
    add(np.array(grid), area, bones, flip=True)


def smooth(points, steps):
    """Between a few ellipses, soft ones"""
    points = np.array([tuple(p) + (0,) * (4 - len(p)) for p in points], float)
    t = np.linspace(0, len(points) - 1, steps)
    out = []
    for x in t:
        i = min(int(x), len(points) - 2)
        f = x - i
        p0, p1, p2, p3 = points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, len(points) - 1)]
        q = 0.5 * (2 * p1 + (p2 - p0) * f + (2 * p0 - 5 * p1 + 4 * p2 - p3) * f * f + (3 * p1 - p0 - 3 * p2 + p3) * f ** 3)
        q[1:3] = np.maximum(q[1:3], 0)
        out.append(tuple(q))
    out[0] = (points[0][0], 0, 0, points[0][3])
    out[-1] = (points[-1][0], 0, 0, points[-1][3])
    return out


def ball(place, radius, bone, area=JOINT, n=16):
    place = np.array(place, float)
    rows = [(0.5 - 0.5 * math.cos(a), radius * math.sin(a), radius * math.sin(a)) for a in np.linspace(0, math.pi, n // 2 + 1)]
    lathe(place - (0, radius, 0), place + (0, radius, 0), rows, bone, area, n)


def disc(place, out, radius, bone, area=TARGET, bulge=0.25, up=(0, 1, 0), wide=1.0, n=24):
    """A round badge that stands off the surface a little"""
    out, side, top = frame(out, up)
    place = np.array(place, float)
    first = len(positions)
    u0, v0, u1, v1 = area
    for ring in (0, 0.5, 1, 1):
        edge = len(positions) - first > 2 * (n + 1)
        for k in range(n + 1):
            a = 2 * math.pi * k / n
            x, y = math.sin(a) * ring, math.cos(a) * ring
            lift = (1 - ring * ring) * bulge * radius if not edge else -0.35 * radius
            positions.append(place + side * x * radius * wide + top * y * radius + out * lift)
            slope = side * x + top * y
            normals.append(slope if edge else (out + slope * bulge) / np.linalg.norm(out + slope * bulge))
            coords.append(((u0 + u1) / 2 + x * (u1 - u0) * 0.485, (v0 + v1) / 2 - y * (v1 - v0) * 0.485))
            weights.append([(INDEX[bone], 1.0)])
    for r in range(3):
        for k in range(n):
            a, b = first + r * (n + 1) + k, first + (r + 1) * (n + 1) + k
            if r:
                triangles.append((a, b + 1, a + 1))
            triangles.append((a, b, b + 1))


def body():
    # hips, a belly of rubber rings, the chest
    lathe((0, 0.865, 0), (0, 1.085, 0), smooth([(0, 0, 0), (0.1, 0.085, 0.085), (0.45, 0.165, 0.118, -0.006), (0.8, 0.152, 0.108), (0.97, 0.118, 0.085), (1, 0, 0)], 15), "Hips", n=28)
    rings = []
    for i in range(13):
        big = 1.0 if i % 2 else 0.86
        rings.append((i / 12, 0.122 * big, 0.088 * big))
    low, mid, high = [("Hips", 1.0)], [("Spine", 1.0)], [("Chest", 1.0)]
    blend = [low, low, low, [("Hips", 0.6), ("Spine", 0.4)], [("Hips", 0.3), ("Spine", 0.7)], mid, mid, mid, [("Spine", 0.7), ("Chest", 0.3)], [("Spine", 0.4), ("Chest", 0.6)], high, high, high]
    lathe((0, 1.055, 0), (0, 1.215, 0), rings, blend, JOINT, 24)
    lathe((0, 1.175, 0), (0, 1.505, 0), smooth([(0, 0, 0), (0.06, 0.112, 0.085), (0.35, 0.148, 0.118, 0.012), (0.66, 0.172, 0.122, 0.012), (0.86, 0.15, 0.094), (0.97, 0.072, 0.06, -0.008), (1, 0, 0)], 18), "Chest", n=32)
    lathe((0, 1.48, -0.01), (0, 1.625, 0), [(0, 0.052, 0.052), (0.25, 0.046, 0.046), (0.3, 0.053, 0.053), (0.45, 0.053, 0.053), (0.5, 0.046, 0.046), (0.75, 0.046, 0.046), (1, 0.046, 0.046)],
          [low and [("Chest", 1.0)], [("Neck", 1.0)], [("Neck", 1.0)], [("Neck", 1.0)], [("Neck", 1.0)], [("Head", 1.0)], [("Head", 1.0)]], JOINT, 20)
    # the head: a jaw, a brow, and a nose that somebody has hit a wall with
    lathe((0, 1.573, 0.012), (0, 1.832, 0), smooth([(0, 0, 0), (0.05, 0.048, 0.052, 0.022), (0.28, 0.07, 0.083, 0.012), (0.55, 0.079, 0.097, 0.0), (0.8, 0.073, 0.091, -0.006), (0.95, 0.042, 0.055, -0.008), (1, 0, 0)], 18), "Head", n=28)
    lathe((0, 1.715, 0.078), (0, 1.655, 0.092), smooth([(0, 0, 0), (0.35, 0.011, 0.014), (0.8, 0.017, 0.022), (1, 0, 0)], 9), "Head", n=12)
    for s in (1, -1):
        disc((0.0285 * s, 1.716, 0.0925), (0.35 * s, 0.05, 1), 0.0135, "Head", JOINT_SPOT, 0.5)
        disc((0.0765 * s, 1.712, 0.0), (s, 0.06, 0), 0.034, "Head")
    disc((0, 1.782, 0.0835), (0, 0.4, 1), 0.021, "Head")
    # what says who it is
    plate(0.104, 0.06, (0, 1.335, 0.1335), (0, 0.0, 1), "Chest")
    plate(0.104, 0.06, (0, 1.36, -0.113), (0, 0.06, -1), "Chest")
    for side, s in (("L", 1), ("R", -1)):
        disc((0.095 * s, 1.425, 0.109), (0.28 * s, 0.25, 1), 0.03, "Chest")
        arm(side, s)
        leg(side, s)


JOINT_SPOT = (0.02, 0.52, 0.10, 0.60)


def plate(w, h, place, out, bone):
    """A flat sign with a rim"""
    out, side, top = frame(out, (0, 1, 0))
    side = -side  # (to the right of who reads it)
    place = np.array(place, float)
    first = len(positions)
    u0, v0, u1, v1 = PLATE
    corners = [(-1, 1), (1, 1), (1, -1), (-1, -1)]
    for lift, n in ((0.006, True), (0.006, False), (-0.02, False)):
        for x, y in corners:
            positions.append(place + side * x * w / 2 + top * y * h / 2 + out * lift)
            slope = (side * x + top * y) / math.sqrt(2)
            normals.append(out if n else slope)
            coords.append(((u0 + u1) / 2 + x * (u1 - u0) * 0.49, (v0 + v1) / 2 - y * (v1 - v0) * 0.49) if n else (0.03, 0.53))
            weights.append([(INDEX[bone], 1.0)])
    triangles.extend([(first, first + 2, first + 1), (first, first + 3, first + 2)])
    for k in range(4):
        a, b = first + 4 + k, first + 4 + (k + 1) % 4
        triangles.extend([(a, b, b + 4), (a, b + 4, a + 4)])


def arm(side, s):
    x = lambda v, y=1.44, z=-0.01: (v * s, y, z)
    up, low, hand = f"UpperArm.{side}", f"LowerArm.{side}", f"Hand.{side}"
    ball(x(0.19), 0.062, up)
    lathe(x(0.205), x(0.455), smooth([(0, 0, 0), (0.06, 0.05, 0.05), (0.3, 0.054, 0.054), (0.75, 0.043, 0.043), (0.96, 0.036, 0.036), (1, 0, 0)], 12), up, n=18, ahead=(0, 1, 0))
    ball(x(0.475), 0.04, low)
    lathe(x(0.495), x(0.70), smooth([(0, 0, 0), (0.07, 0.036, 0.036), (0.3, 0.042, 0.042), (0.8, 0.031, 0.031), (0.96, 0.027, 0.027), (1, 0, 0)], 12), low, n=18, ahead=(0, 1, 0))
    ball(x(0.715, z=0), 0.027, hand)
    disc(x(0.325, z=0.0445), (0, 0, 1), 0.027, up)
    # a hand, half closed (its palm down)
    lathe(x(0.725, z=0.002), x(0.822, 1.438, 0.002), smooth([(0, 0, 0), (0.12, 0.026, 0.017), (0.6, 0.041, 0.019), (0.92, 0.038, 0.016), (1, 0, 0)], 10), hand, n=16, ahead=(0, 1, 0))
    for i, z in enumerate((0.032, 0.012, -0.009, -0.029)):
        long = (0.94, 1.0, 0.96, 0.82)[i]
        joints = [np.array(x(0.808, 1.44, z)), np.array(x(0.808 + 0.038 * long, 1.433, z)), np.array(x(0.808 + 0.046 * long, 1.433 - 0.032 * long, z)), np.array(x(0.808 + 0.022 * long, 1.433 - 0.045 * long, z))]
        for a, b in zip(joints, joints[1:]):
            finger(a, b, 0.0098, hand)
    thumb = [np.array(x(0.752, 1.436, 0.03)), np.array(x(0.785, 1.424, 0.055)), np.array(x(0.812, 1.405, 0.056))]
    for a, b in zip(thumb, thumb[1:]):
        finger(a, b, 0.0108, hand)


def finger(a, b, r, bone):
    d = (b - a) / np.linalg.norm(b - a)
    long = np.linalg.norm(b - a) + 2 * r
    k = r / long
    lathe(a - d * r, b + d * r, [(0, 0, 0), (k * 0.35, r * 0.75, r * 0.75), (k, r, r), (1 - k, r, r), (1 - k * 0.35, r * 0.75, r * 0.75), (1, 0, 0)], bone, n=10, ahead=(0.01, 0.02, 1))


def leg(side, s):
    up, low, foot, toes = f"UpperLeg.{side}", f"LowerLeg.{side}", f"Foot.{side}", f"Toes.{side}"
    x = 0.105 * s
    ball((x, 0.95, 0), 0.078, up)
    lathe((x, 0.945, 0), (x, 0.53, 0.005), smooth([(0, 0, 0), (0.06, 0.066, 0.07), (0.28, 0.081, 0.085), (0.7, 0.062, 0.066), (0.96, 0.05, 0.054), (1, 0, 0)], 14), up, n=22)
    ball((x, 0.50, 0.005), 0.054, low)
    lathe((x, 0.475, 0.005), (x, 0.105, -0.018), smooth([(0, 0, 0), (0.06, 0.05, 0.052), (0.3, 0.058, 0.064, -0.01), (0.75, 0.041, 0.043), (0.96, 0.034, 0.035), (1, 0, 0)], 14), low, n=20)
    disc((x, 0.503, 0.057), (0, 0.03, 1), 0.037, low)
    disc((x + 0.083 * s, 0.80, 0.0), (s, 0, 0), 0.034, up)
    ball((x, 0.085, -0.02), 0.036, foot)
    # a boot: heel to ball, and the toes
    sole = lambda t, w, h, y: (t, w, h, y)
    lathe((x, 0.045, -0.095), (x, 0.04, 0.115), smooth([(0, 0, 0), (0.06, 0.03, 0.03, 0), (0.3, 0.04, 0.046, 0.002), (0.65, 0.045, 0.036, -0.004), (0.95, 0.046, 0.028, -0.01), (1, 0, 0, -0.01)], 12), foot, n=18, ahead=(0, 1, 0))
    lathe((x, 0.03, 0.095), (x, 0.027, 0.185), smooth([(0, 0, 0), (0.08, 0.045, 0.026), (0.5, 0.043, 0.024), (0.88, 0.029, 0.017), (1, 0, 0)], 9), toes, n=18, ahead=(0, 1, 0))


def picture():
    size = 1024
    rng = np.random.default_rng(7)
    px = np.zeros((size, size, 3), float)
    y, x = np.mgrid[0:size, 0:size] / size
    # the shell: yellow, darker towards the ends of a part, two seams down its sides, scuffs
    v = np.clip(y / 0.5, 0, 1)
    ends = 1 - 0.34 * np.clip(1 - np.minimum(v, 1 - v) / 0.16, 0, 1) ** 1.5
    for c, k in enumerate((238, 172, 18)):
        px[..., c] = k * ends
    seam = np.minimum(abs(x - 0.25), abs(x - 0.75)) * size
    px[seam < 1.6] *= 0.62
    px[(seam >= 1.6) & (seam < 3.2)] *= 1.1
    noise = Image.fromarray((rng.random((64, 64)) * 255).astype("uint8")).resize((size, size), Image.BICUBIC).filter(ImageFilter.GaussianBlur(3))
    px *= (0.93 + 0.11 * np.asarray(noise, float) / 255)[..., None]
    # the joints: black rubber
    w = np.clip((y - 0.5) / 0.25, 0, 1)
    dark = 44 + 20 * np.sin(w * math.pi)
    px[y >= 0.5] = np.stack([dark, dark * 1.02, dark * 1.08], -1)[y >= 0.5]
    im = Image.fromarray(np.clip(px, 0, 255).astype("uint8"))
    d = ImageDraw.Draw(im)
    for _ in range(70):  # scuffs
        a, b, l, t = rng.integers(0, size), rng.integers(10, size // 2 - 10), rng.integers(6, 46), rng.random() * math.pi
        d.line((a, b, a + l * math.cos(t), min(b + l * math.sin(t), size // 2 - 4)), fill=(176, 122, 16), width=int(rng.integers(1, 3)))
    # the target
    big = Image.new("RGB", (1024, 1024), (24, 25, 28))
    t = ImageDraw.Draw(big)
    t.ellipse((16, 16, 1008, 1008), fill=(24, 25, 28))
    for k in range(4):
        t.pieslice((70, 70, 954, 954), 90 * k, 90 * k + 90, fill=(24, 25, 28) if k % 2 else (240, 240, 232))
    im.paste(big.resize((512, 512), Image.LANCZOS), (512, 512))
    # the plate
    sign = Image.new("RGB", (512, 256), (24, 25, 28))
    t = ImageDraw.Draw(sign)
    t.rounded_rectangle((12, 12, 500, 244), 22, fill=(238, 238, 230))
    for k in range(-2, 24):
        t.polygon([(12 + k * 44, 64), (34 + k * 44, 64), (64 + k * 44, 12), (42 + k * 44, 12)], fill=(24, 25, 28))
    t.rectangle((0, 0, 11, 255), fill=(24, 25, 28)), t.rectangle((501, 0, 511, 255), fill=(24, 25, 28))
    letters(t, "TEST 07", 44, 92, 62, 120, 13, (24, 25, 28))
    im.paste(sign, (0, 768))
    return im


# strokes of the few letters it needs, in a box of 1 x 1
STROKES = {"T": [(0, 0, 1, 0), (0.5, 0, 0.5, 1)], "E": [(0, 0, 0, 1), (0, 0, 1, 0), (0, 0.5, 0.8, 0.5), (0, 1, 1, 1)], "S": [(1, 0, 0, 0), (0, 0, 0, 0.5), (0, 0.5, 1, 0.5), (1, 0.5, 1, 1), (1, 1, 0, 1)],
           "0": [(0, 0, 1, 0), (1, 0, 1, 1), (1, 1, 0, 1), (0, 1, 0, 0)], "7": [(0, 0, 1, 0), (1, 0, 0.35, 1)], " ": []}


def letters(draw, text, x, y, step, tall, width, color):
    for ch in text:
        for a, b, c, d in STROKES[ch]:
            wide = step * 0.66
            p, q = (x + a * wide, y + b * tall), (x + c * wide, y + d * tall)
            draw.line((*p, *q), fill=color, width=width)
            for e in (p, q):
                draw.ellipse((e[0] - width / 2, e[1] - width / 2, e[0] + width / 2, e[1] + width / 2), fill=color)
        x += step if ch != " " else step * 0.5


def write(path):
    body()
    data = io.BytesIO()
    views, accessors = [], []

    def view(b, target=None):
        while data.tell() % 4:
            data.write(b"\0")
        views.append({"buffer": 0, "byteOffset": data.tell(), "byteLength": len(b), **({"target": target} if target else {})})
        data.write(b)
        return len(views) - 1

    def accessor(a, kind, component, target=None, bounds=False):
        item = {"bufferView": view(a.tobytes(), target), "componentType": component, "count": len(a), "type": kind}
        if bounds:
            item["min"], item["max"] = a.min(0).tolist(), a.max(0).tolist()
        accessors.append(item)
        return len(accessors) - 1

    joints, much = np.zeros((len(positions), 4), "<u1"), np.zeros((len(positions), 4), "<f4")
    for i, w in enumerate(weights):
        for k, (b, x) in enumerate(w):
            joints[i, k], much[i, k] = b, x
    unbind = np.tile(np.eye(4, dtype="<f4"), (len(BONES), 1, 1))
    for i, (_, _, p) in enumerate(BONES):
        unbind[i, 3, :3] = [-c for c in p]  # (columns after one another)
    png = io.BytesIO()
    picture().save(png, "PNG", optimize=True)
    attributes = {
        "POSITION": accessor(np.array(positions, "<f4"), "VEC3", 5126, 34962, True), "NORMAL": accessor(np.array(normals, "<f4"), "VEC3", 5126, 34962),
        "TEXCOORD_0": accessor(np.array(coords, "<f4"), "VEC2", 5126, 34962), "JOINTS_0": accessor(joints, "VEC4", 5121, 34962), "WEIGHTS_0": accessor(much, "VEC4", 5126, 34962)}
    indices = accessor(np.array(triangles, "<u2").reshape(-1), "SCALAR", 5123, 34963)
    binds = accessor(unbind.reshape(-1, 16), "MAT4", 5126)
    nodes = [{"name": n, "translation": [float(a - (AT[p][k] if p else 0)) for k, a in enumerate(at)], "children": [INDEX[c] for c, q, _ in BONES if q == n]} for n, p, at in BONES]
    for n in nodes:
        if not n["children"]:
            del n["children"]
    nodes += [{"name": "Dummy", "mesh": 0, "skin": 0}, {"name": "Skeleton", "children": [0, len(BONES)]}]
    root = {
        "asset": {"version": "2.0", "generator": "Twin Snakes Decomp, tools/mods/make_dummy.py"}, "scene": 0, "scenes": [{"nodes": [len(nodes) - 1]}], "nodes": nodes,
        "meshes": [{"name": "Dummy", "primitives": [{"attributes": attributes, "indices": indices, "material": 0}]}], "skins": [{"joints": list(range(len(BONES))), "inverseBindMatrices": binds}],
        "materials": [{"name": "Vinyl", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 0.6}}], "textures": [{"source": 0}],
        "images": [{"name": "Vinyl", "mimeType": "image/png", "bufferView": view(png.getvalue())}], "accessors": accessors, "bufferViews": views}
    while data.tell() % 4:
        data.write(b"\0")
    root["buffers"] = [{"byteLength": data.tell()}]
    j = json.dumps(root, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4)
    b = data.getvalue()
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(b)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(b), 0x004E4942) + b)
    print(f"{path}: {len(triangles)} triangles, {len(positions)} points")


if __name__ == "__main__":
    write(sys.argv[1])
