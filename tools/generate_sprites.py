"""Generate the Foundry pixel art with Python's standard library."""

import math
import random
import struct
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1] / "assets"
SIZE = 64
FRAMES = 4
CLEAR = (0, 0, 0, 0)
INK = (25, 20, 19)
DARK = (43, 34, 30)
COPPER = (174, 108, 62)
BRASS = (226, 165, 92)
PALE = (227, 216, 193)
VISOR = (115, 163, 159)
MOSS = (153, 170, 83)


def tint(color, delta):
    return tuple(max(0, min(255, value + delta)) for value in color)


class Canvas:
    def __init__(self, width, height):
        self.width = width
        self.height = height
        self.pixels = bytearray(width * height * 4)

    def pixel(self, x, y, color):
        if 0 <= x < self.width and 0 <= y < self.height:
            i = 4 * (y * self.width + x)
            self.pixels[i:i + 4] = bytes((*color, 255) if len(color) == 3 else color)

    def rect(self, x, y, w, h, color):
        for row in range(y, y + h):
            for col in range(x, x + w):
                self.pixel(col, row, color)

    def ellipse(self, x, y, rx, ry, color):
        for row in range(y - ry, y + ry + 1):
            for col in range(x - rx, x + rx + 1):
                if (col - x) ** 2 * ry ** 2 + (row - y) ** 2 * rx ** 2 <= rx ** 2 * ry ** 2:
                    self.pixel(col, row, color)

    def polygon(self, points, color):
        for y in range(min(p[1] for p in points), max(p[1] for p in points) + 1):
            crossings = []
            for a, b in zip(points, points[1:] + points[:1]):
                if min(a[1], b[1]) <= y < max(a[1], b[1]):
                    crossings.append(a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]))
            crossings.sort()
            for left, right in zip(crossings[::2], crossings[1::2]):
                self.rect(math.ceil(left), y, math.floor(right) - math.ceil(left) + 1, 1, color)

    def line(self, a, b, color, width=1):
        steps = max(abs(a[0] - b[0]), abs(a[1] - b[1]), 1) * 2
        for step in range(steps + 1):
            x = round(a[0] + (b[0] - a[0]) * step / steps)
            y = round(a[1] + (b[1] - a[1]) * step / steps)
            self.rect(x - width // 2, y - width // 2, width, width, color)

    def paste(self, source, x, y):
        for row in range(source.height):
            start = row * source.width * 4
            dest = ((y + row) * self.width + x) * 4
            self.pixels[dest:dest + source.width * 4] = source.pixels[start:start + source.width * 4]

    def png(self, name):
        def chunk(tag, data):
            return (struct.pack(">I", len(data)) + tag + data +
                    struct.pack(">I", zlib.crc32(tag + data)))

        pitch = self.width * 4
        scanlines = b"".join(b"\0" + self.pixels[i:i + pitch]
                             for i in range(0, len(self.pixels), pitch))
        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        (ROOT / f"{name}.png").write_bytes(
            b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(scanlines, 9)) + chunk(b"IEND", b"")
        )


def sheet(name, rows, painter):
    atlas = Canvas(SIZE * FRAMES, SIZE * rows)
    for row in range(rows):
        for frame in range(FRAMES):
            image = Canvas(SIZE, SIZE)
            painter(image, row, frame)
            atlas.paste(image, frame * SIZE, row * SIZE)
    atlas.png(name)


def ground():
    rng = random.Random(490)
    slab = Canvas(96, 96)
    for y in range(96):
        for x in range(96):
            u, v = x * math.tau / 96, y * math.tau / 96
            grain = round(4 * math.sin(u * 3 + v * 2) + 3 * math.cos(u - v * 3) +
                          2 * math.sin(u * 7 - v * 5)) + rng.randint(-2, 2)
            slab.pixel(x, y, tint((69, 60, 53), grain))
    for x, y in [(13, 16), (42, 59), (80, 31), (22, 79), (64, 13)]:
        slab.line((x - 6, y + 1), (x, y - 2), (43, 36, 31))
        slab.line((x, y - 2), (x + 5, y + 1), (49, 40, 34))
        slab.line((x + 5, y + 1), (x + 10, y - 1), (51, 42, 35))
        slab.line((x - 4, y + 3), (x, y + 1), (87, 72, 58))
        for _ in range(8):
            slab.pixel(x + rng.randint(-7, 7), y + rng.randint(-5, 6),
                       rng.choice([(87, 69, 50), (74, 54, 41), (53, 43, 36)]))
    slab.png("floor")

    wall = Canvas(48, 48)
    wall.rect(0, 0, 48, 48, (61, 52, 48))
    for row, y in enumerate(range(0, 48, 12)):
        for x in range(-12 if row % 2 else 0, 48, 16):
            color = tint((92, 81, 72), rng.randint(-7, 7))
            wall.rect(x + 1, y + 1, 15, 11, color)
            wall.rect(x + 1, y + 1, 15, 2, tint(color, 14))
            wall.rect(x + 1, y + 10, 15, 2, tint(color, -13))
            for _ in range(9):
                wall.pixel(x + rng.randint(2, 14), y + rng.randint(3, 9), tint(color, rng.randint(-12, 4)))
    wall.png("wall")

    bridge = Canvas(48, 48)
    bridge.rect(0, 0, 48, 48, (73, 62, 53))
    for y in range(1, 48, 6):
        for x in range(2 + 3 * (y % 4 == 1), 46, 9):
            bridge.line((x, y + 2), (x + 3, y), (45, 37, 32), 2)
            bridge.line((x + 1, y + 3), (x + 4, y + 1), (100, 79, 59))
    bridge.png("bridge")

    stairs = Canvas(64, 64)
    stairs.polygon([(7, 5), (56, 5), (62, 13), (62, 53), (55, 59), (8, 59), (2, 52), (2, 13)], INK)
    stairs.rect(8, 8, 48, 48, (96, 77, 57))
    stairs.rect(12, 9, 40, 45, (39, 31, 28))
    for i in range(6):
        y = 12 + i * 7
        stairs.rect(13, y, 38, 6, tint((104, 89, 73), -i * 8))
        stairs.rect(13, y, 38, 1, tint((146, 127, 103), -i * 10))
        stairs.rect(16, y + 4, 32, 1, (43, 35, 29))
    for x in (8, 54):
        stairs.rect(x - 1, 10, 3, 41, COPPER)
        for y in (11, 40, 52):
            stairs.rect(x - 2, y, 5, 3, BRASS)
    stairs.png("stairs")


def limb(canvas, points, color, width):
    for a, b in zip(points, points[1:]):
        canvas.line(a, b, INK, width + 3)
    for a, b in zip(points, points[1:]):
        canvas.line(a, b, color, width)


def boot(canvas, x, y, color):
    canvas.polygon([(x, y), (x + 8, y), (x + 9, y + 7), (x + 12, y + 9),
                    (x + 12, y + 13), (x, y + 13), (x - 2, y + 10)], INK)
    canvas.rect(x, y + 2, 7, 8, color)
    canvas.rect(x + 6, y + 10, 5, 2, tint(color, -24))


def player(canvas, row, frame):
    if row == 6:
        canvas.ellipse(32, 46, 21, 7, (18, 14, 14, 145))
        canvas.polygon([(15, 35), (44, 35), (52, 40), (51, 47), (10, 48), (9, 43)], INK)
        canvas.rect(17, 37, 25, 7, (137, 128, 115))
        canvas.ellipse(44, 40, 8, 7, (155, 143, 126))
        canvas.rect(45, 39, 7, 3, (49, 67, 63))
        canvas.line((12, 48), (41, 47), (89, 38, 30), 2)
        return

    stride = (0, -3, 0, 3)[frame] if row == 1 else 0
    bob = (0, -1, 0, 1)[frame] if row in (0, 1) else 0
    recoil = (-1, -3, -1, 0)[frame] if row in (4, 5) else 0
    x, y = 32 + recoil, 21 + bob
    suit = (175, 169, 151)
    if row == 5:
        suit = [(250, 192, 154), (211, 117, 87), (178, 134, 111), suit][frame]
    light, shade = tint(suit, 34), tint(suit, -57)
    canvas.ellipse(31, 52, 17, 5, (19, 15, 14, 150))
    boot(canvas, x - 12, 39 - stride, shade)
    boot(canvas, x + 3, 39 + stride, tint(shade, 12))
    canvas.polygon([(x - 15, y + 4), (x - 8, y + 2), (x - 10, y + 23),
                    (x - 17, y + 23), (x - 19, y + 19), (x - 18, y + 8)], INK)
    canvas.rect(x - 16, y + 7, 5, 14, shade)
    canvas.rect(x - 15, y + 8, 3, 6, COPPER)
    canvas.polygon([(x - 11, y + 4), (x + 10, y + 4), (x + 14, y + 11), (x + 12, y + 25),
                    (x - 10, y + 25), (x - 15, y + 20), (x - 16, y + 11)], INK)
    canvas.polygon([(x - 10, y + 7), (x + 8, y + 7), (x + 11, y + 12),
                    (x + 10, y + 22), (x - 10, y + 22), (x - 13, y + 18)], suit)
    canvas.rect(x - 10, y + 13, 4, 8, shade)
    canvas.rect(x + 4, y + 12, 3, 8, shade)
    canvas.rect(x - 11, y + 20, 22, 3, (84, 74, 63))
    canvas.rect(x - 3, y + 19, 6, 4, COPPER)
    canvas.rect(x - 6, y + 10, 9, 3, light)

    hx, hy = x + 15, y + 18 + stride
    if row == 2:
        hx += [-1, 3, 9, 5][frame]
        hy += [-9, -11, -4, 4][frame]
    elif row in (3, 4):
        hx += [0, 6, 5, 1][frame]
        hy -= [4, 8, 7, 4][frame]
    elif row == 5:
        hy -= (3 - frame) * 2
    limb(canvas, [(x + 8, y + 12), (hx, hy)], suit, 5)
    canvas.ellipse(hx, hy, 3, 3, shade)
    if row == 2:
        tips = [(hx - 9, hy - 13), (hx + 2, hy - 15), (hx + 12, hy - 7), (hx + 9, hy + 8)]
        canvas.line((hx, hy), tips[frame], INK, 5)
        canvas.line((hx, hy), tips[frame], (163, 151, 129), 2)
    if row == 4:
        canvas.rect(hx - 3, hy - 6, 15, 7, INK)
        canvas.rect(hx - 2, hy - 5, 12, 3, (149, 133, 111))
        canvas.rect(hx + 4, hy - 2, 4, 5, COPPER)
    if row == 3 and frame <= 1:
        canvas.ellipse(hx + 2, hy - 3, 4, 4, COPPER)
        canvas.rect(hx + 1, hy - 4, 2, 2, INK)

    canvas.ellipse(x + 1, y, 13, 13, INK)
    canvas.ellipse(x + 1, y - 1, 11, 11, light)
    canvas.polygon([(x - 7, y - 7), (x + 3, y - 10), (x + 10, y - 5), (x + 12, y + 2),
                    (x + 9, y + 8), (x - 1, y + 10), (x - 7, y + 5)], suit)
    canvas.rect(x - 9, y - 5, 3, 9, shade)
    canvas.rect(x - 8, y - 6, 3, 2, PALE)
    canvas.polygon([(x + 1, y - 6), (x + 10, y - 5), (x + 13, y + 1), (x + 9, y + 7),
                    (x + 1, y + 6), (x - 2, y + 2)], INK)
    canvas.polygon([(x + 2, y - 4), (x + 9, y - 4), (x + 11, y + 1), (x + 8, y + 5),
                    (x + 2, y + 4), (x, y + 1)], (64, 95, 92))
    canvas.line((x + 3, y - 2), (x + 8, y - 2), VISOR)
    canvas.rect(x + 7, y + 2, 3, 1, (101, 135, 127))


# Each monster has a distinct silhouette, coat color, and feature color.
MOBS = {
    "worker": ("human", (132, 95, 73), (211, 145, 86), 14, 18),
    "screamer": ("human", (137, 78, 71), (220, 127, 99), 13, 20),
    "crawler": ("legs", (121, 82, 77), (197, 138, 106), 17, 12),
    "spitter": ("sack", (105, 117, 73), (168, 177, 80), 16, 16),
    "spider": ("legs", (115, 82, 98), (187, 131, 117), 20, 15),
    "giant": ("human", (101, 76, 64), (187, 126, 78), 20, 21),
    "exploder": ("sack", (153, 91, 52), (238, 158, 69), 16, 17),
    "vomiter": ("sack", (98, 109, 65), (188, 192, 93), 19, 17),
    "boss": ("mass", (123, 61, 51), (208, 112, 80), 24, 21),
}


def human_mob(canvas, name, x, y, w, stride, lunge, color, light, dark, accent):
    head = 9 if name == "giant" else 7
    boot(canvas, x - 12, 40 - stride, (87, 70, 60))
    boot(canvas, x + 3, 40 + stride, (87, 70, 60))
    limb(canvas, [(x - w + 6, y - 5), (x - w - 2, y + 4), (x - w + 1, y + 12 + stride)], dark, 6)
    canvas.polygon([(x - w, y - 10), (x - 6, y - 16), (x + 8, y - 16), (x + w, y - 9),
                    (x + w - 2, y + 12), (x + 5, y + 17), (x - 13, y + 15)], INK)
    canvas.polygon([(x - w + 3, y - 8), (x - 6, y - 13), (x + 7, y - 13), (x + w - 3, y - 7),
                    (x + w - 5, y + 11), (x + 5, y + 14), (x - 10, y + 13)], color)
    canvas.line((x - w + 5, y - 7), (x, y - 12), light, 3)
    canvas.line((x - 8, y + 8), (x + 7, y + 10), dark, 4)
    canvas.rect(x - 2, y + 3, 5, 3, accent)
    limb(canvas, [(x + w - 7, y - 5), (x + w - 2, y + 2),
                  (x + min(w + lunge + 2, 25), y + 10 - lunge * 2)], light, 6)
    canvas.ellipse(x + 6, y - 13, head + 2, head + 1, INK)
    canvas.ellipse(x + 7, y - 13, head, head - 1, light)
    canvas.rect(x + 5, y - 15, head, 3, dark)
    canvas.rect(x + 7, y - 15, 3, 2, accent)
    canvas.rect(x + head + 3, y - 15, 2, 2, accent)
    if name == "screamer":
        canvas.ellipse(x + 10, y - 8, 4 + lunge // 2, 4 + lunge, INK)
        canvas.rect(x + 9, y - 9, 5, 2, PALE)
    elif name == "giant":
        canvas.rect(x - 16, y - 10, 11, 5, (117, 111, 97))
        canvas.rect(x + 10, y - 9, 8, 5, (123, 114, 97))
        canvas.rect(x - 14, y - 9, 2, 2, BRASS)
    else:
        canvas.rect(x + 1, y - 21, 13, 4, COPPER)
        canvas.rect(x + 9, y - 18, 9, 2, accent)


def draw_mob(canvas, row, frame, name):
    kind, color, accent, width, height = MOBS[name]
    if row == 4:
        canvas.ellipse(32, 45, width - frame * 2, 6 - frame, (34, 22, 21, 200 - frame * 48))
        for i in range(9):
            x, y = 18 + i * 4 + (-1) ** i * frame * 2, 40 + (i * 7) % 9 - i % 3 * frame
            canvas.rect(x, y, 4 - frame, 2, (*accent, 225 - frame * 50))
        if frame <= 1:
            canvas.ellipse(31, 42, max(3, width - 7), 5 - frame, color)
        return

    light, dark = tint(color, 23), tint(color, -31)
    if row == 3:
        color, light = [(239, 177, 149), (199, 110, 91), (163, 105, 85), color][frame], PALE
    stride = (0, -4, 0, 4)[frame] if row == 1 else 0
    lunge = 0
    if row == 2:
        attack_frames = (0, 2, 3, 1) if kind == "mass" else (0, 3, 5, 1)
        lunge = attack_frames[frame]
    x = 31 + lunge - ((3 - frame) if row == 3 else 0)
    y = 33 + (0, -1, 0, 1)[frame]
    canvas.ellipse(31, 49, min(width, 24), 6, (18, 14, 14, 145))
    if kind == "human":
        human_mob(canvas, name, x, y, width, stride, lunge, color, light, dark, accent)
        return

    if kind in ("legs", "mass"):
        arms = 4 if name == "spider" or kind == "mass" else 3
        for i in range(arms):
            dy = (i - 1) * 6
            sway = stride if i % 2 == 0 else -stride
            for side in (-1, 1):
                start = (x + side * (width - 7), y + dy)
                knee = (x + side * (width - 2), y + dy - 7)
                toes = (x + side * (width + 3), y + dy + 3 + sway)
                limb(canvas, [start, knee, toes], dark if side < 0 else light, 4)
                canvas.rect(toes[0] - 1, toes[1], 3, 2, accent)
    else:
        boot(canvas, x - 11, 40 - stride, dark)
        boot(canvas, x + 3, 40 + stride, dark)

    canvas.ellipse(x, y, width, height, INK)
    canvas.ellipse(x, y, width - 2, height - 2, color)
    canvas.ellipse(x - 5, y - 5, max(5, width - 9), height - 6, light)
    canvas.ellipse(x + 4, y + 6, width - 9, height - 8, dark)
    for i in range(7):
        xx, yy = x - 13 + i * 3, y - 6 + (i * 13 + i * i) % 14
        canvas.rect(xx, yy, 2 + i % 2, 2, accent if i % 3 == 0 else dark)
    if kind == "legs":
        canvas.ellipse(x + 9, y, 7, 8, dark)
        for i in range(3):
            canvas.rect(x + 7 + i * 3, y - 4 + i % 2 * 3, 2, 2, accent)
        canvas.line((x + 6, y + 5), (x + 14, y + 6), INK, 2)
        if name == "crawler":
            canvas.line((x - 12, y - 5), (x + 3, y - 2), accent, 2)
    elif kind == "mass":
        for i, (ox, oy) in enumerate([(-12, -9), (3, -10), (-11, 8), (13, 1), (4, 10)]):
            canvas.ellipse(x + ox, y + oy, 7, 6, INK)
            canvas.ellipse(x + ox, y + oy, 6, 5, light if i % 2 else dark)
            canvas.ellipse(x + ox + 1, y + oy, 3, 2, accent)
            canvas.rect(x + ox + 2, y + oy, 2, 2, INK)
        canvas.ellipse(x + 10, y + 7, 9, 4 + lunge // 2, INK)
        for i in range(5):
            canvas.rect(x + 4 + i * 3, y + 5, 2, 3, PALE)
    elif name == "exploder":
        for i in range(3):
            canvas.rect(x - 10 + i * 7, y - 9, 4, 14, COPPER)
            canvas.rect(x - 9 + i * 7, y - 8, 2, 9, BRASS if row != 2 or frame % 2 == 0 else PALE)
        canvas.rect(x + 7, y + 3, 7, 5, INK)
        canvas.rect(x + 9, y + 4, 3, 2, accent)
    else:
        canvas.ellipse(x + 10, y + 3, 8 + lunge // 2, 6 + lunge // 2, INK)
        canvas.rect(x + 4, y + 1, 9, 2, PALE)
        canvas.rect(x + 5, y + 5, 8 + lunge, 2, accent)
        canvas.rect(x + 5, y - 7, 4, 3, accent)
        canvas.rect(x + 12, y - 6, 2, 2, accent)
        canvas.line((x - 10, y - 5), (x - 1, y - 9), accent, 2)


def projectile(canvas, row, frame):
    if row == 0:
        angle = frame * math.pi / 8
        for i in range(8):
            a = angle + i * math.tau / 8
            x, y = round(32 + 11 * math.cos(a)), round(32 + 11 * math.sin(a))
            canvas.rect(x - 3, y - 3, 7, 7, INK)
            canvas.rect(x - 2, y - 2, 5, 5, COPPER)
        canvas.ellipse(32, 32, 12, 12, INK)
        canvas.ellipse(32, 32, 10, 10, (165, 135, 101))
        canvas.ellipse(32, 32, 5, 5, CLEAR)
        canvas.line((25, 27), (32, 24), PALE, 2)
    elif row == 1:
        canvas.line((12 - frame, 32), (43, 32), (*BRASS, 140), 2)
        canvas.polygon([(24, 28), (47, 28), (54, 32), (47, 36), (24, 36)], INK)
        canvas.line((25, 31), (52, 31), PALE, 2)
        canvas.rect(24, 28, 4, 8, COPPER)
    else:
        canvas.ellipse(32, 32, 9 + frame % 2, 9, DARK)
        canvas.ellipse(32, 32, 7, 7, (111, 130, 62))
        canvas.ellipse(35, 29, 4, 4, MOSS)
        canvas.rect(35, 27, 2, 2, (221, 218, 125))
        canvas.rect(20 - frame, 31, 5, 2, (*MOSS, 170))


def effect(canvas, row, frame):
    if row == 0:  # Pipe trail, pointing to the right.
        center = -0.84 + frame * .55
        for i in range(26):
            angle = center - .56 + i * .049
            for r in range(23, 30):
                x, y = round(31 + r * math.cos(angle)), round(32 + r * math.sin(angle))
                canvas.pixel(x, y, (*(PALE if r >= 26 else BRASS), 238 - frame * 47))
    elif row == 1:
        spread = (5, 10, 7, 4)[frame]
        canvas.polygon([(12, 30), (23, 28), (32, 32 - spread), (35, 29), (57 - frame * 3, 31),
                        (39, 35), (34, 32 + spread), (25, 34), (12, 35)], (*BRASS, 240 - frame * 52))
        canvas.line((15, 32), (42, 32), (*PALE, 250 - frame * 55), 3)
    elif row == 2:
        canvas.line((20 - frame, 31), (51, 28 + frame), (*COPPER, 230 - frame * 52), 3)
        canvas.line((22, 34), (49, 33 + frame), (*PALE, 215 - frame * 48), 2)
    else:  # A brief spray of sparks or a larger explosion.
        palette = (BRASS, PALE, COPPER) if row == 3 else (COPPER, BRASS, (207, 87, 61))
        rng = random.Random(849 + row)
        for i in range(13 if row == 3 else 24):
            angle = rng.uniform(0, math.tau)
            r = rng.randint(4, 14) + frame * (4 if row == 3 else 5)
            x, y = round(32 + math.cos(angle) * r), round(32 + math.sin(angle) * r)
            canvas.rect(x, y, max(1, 4 - frame), max(1, 3 - frame),
                        (*palette[i % 3], 240 - frame * 52))


if __name__ == "__main__":
    ROOT.mkdir(exist_ok=True)
    ground()
    sheet("player", 7, player)
    for monster in MOBS:
        sheet(monster, 5, lambda canvas, row, frame: draw_mob(canvas, row, frame, monster))
    sheet("projectiles", 3, projectile)
    sheet("effects", 5, effect)
