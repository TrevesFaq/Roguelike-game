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
GORE = (126, 48, 42)
FLESH = (163, 91, 77)
SLIME = (103, 116, 62)
WET = (169, 169, 94)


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

    def png(self, name, directory=ROOT):
        def chunk(tag, data):
            return (struct.pack(">I", len(data)) + tag + data +
                    struct.pack(">I", zlib.crc32(tag + data)))

        pitch = self.width * 4
        scanlines = b"".join(b"\0" + self.pixels[i:i + pitch]
                             for i in range(0, len(self.pixels), pitch))
        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        (directory / f"{name}.png").write_bytes(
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


def player(canvas, row, frame, draw_weapon=True):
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
    if row == 2 and draw_weapon:
        tips = [(hx - 9, hy - 13), (hx + 2, hy - 15), (hx + 12, hy - 7), (hx + 9, hy + 8)]
        canvas.line((hx, hy), tips[frame], INK, 5)
        canvas.line((hx, hy), tips[frame], (163, 151, 129), 2)
    if row == 4 and draw_weapon:
        canvas.rect(hx - 3, hy - 6, 15, 7, INK)
        canvas.rect(hx - 2, hy - 5, 12, 3, (149, 133, 111))
        canvas.rect(hx + 4, hy - 2, 4, 5, COPPER)
    if row == 3 and frame <= 1 and draw_weapon:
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
    "crawler": ("torso", (127, 81, 61), (198, 129, 83), 17, 12),
    "spitter": ("sack", (105, 117, 73), (168, 177, 80), 16, 16),
    "fused": ("flesh", (127, 72, 58), (181, 139, 96), 20, 18),
    "giant": ("flesh", (116, 65, 53), (190, 133, 84), 22, 23),
    "exploder": ("torso", (140, 78, 48), (241, 150, 66), 16, 12),
    "vomiter": ("sack", (98, 109, 65), (188, 192, 93), 19, 17),
    "boss": ("mass", (123, 61, 51), (208, 112, 80), 24, 21),
}


def human_mob(canvas, name, x, y, w, stride, lunge, color, light, dark, accent):
    head = 7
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
    else:
        canvas.rect(x + 1, y - 21, 13, 4, COPPER)
        canvas.rect(x + 9, y - 18, 9, 2, accent)


def worker_head(canvas, x, y, skin, helmet, facing=1):
    canvas.ellipse(x, y, 7, 7, INK)
    canvas.ellipse(x + facing, y + 1, 5, 6, skin)
    canvas.rect(x - 6, y - 6, 12, 4, helmet)
    canvas.line((x - 6, y - 3), (x + 6, y - 3), tint(helmet, 23), 2)
    canvas.rect(x + facing * 3 - 1, y + 1, 2, 1, INK)
    canvas.rect(x + facing * 3 - 1, y + 4, 3, 1, GORE)


def cut_worker(canvas, x, y, color, accent, stride, lunge, exploder):
    y += 6
    # One torso and two dragging arms. The rear silhouette is a torn waist.
    limb(canvas, [(x + 3, y - 6), (x + 12, y - 11 - stride), (x + 22, y - 6 - stride)], color, 5)
    canvas.polygon([(x - 22, y + 1), (x - 18, y - 8), (x - 6, y - 13), (x + 8, y - 12),
                    (x + 14, y - 2), (x + 10, y + 8), (x - 10, y + 11), (x - 21, y + 7)], INK)
    canvas.ellipse(x - 7, y, 14, 9, color)
    canvas.line((x - 19, y + 3), (x - 10, y + 5), FLESH, 3)
    canvas.line((x - 13, y + 3), (x - 24, y + 7), GORE, 3)
    canvas.line((x - 12, y + 5), (x - 21, y + 10), (188, 94, 78), 2)
    canvas.rect(x - 11, y - 5, 13, 3, accent)
    if exploder:
        canvas.ellipse(x - 7, y - 6, 11, 10, (83, 37, 26))
        canvas.ellipse(x - 7, y - 7, 9, 8, accent)
        canvas.ellipse(x - 10, y - 10, 4, 2, BRASS)
        canvas.line((x - 17, y - 3), (x - 4, y - 1), FLESH, 2)
        canvas.rect(x - 5, y - 7, 3, 2, PALE if lunge else GORE)
    worker_head(canvas, x + 12, y - 6, FLESH, COPPER if not exploder else GORE)
    limb(canvas, [(x + 5, y + 3), (x + 9, y + 10 + stride), (x + 21, y + 6 + stride)], tint(color, 24), 6)
    if lunge and not exploder:
        canvas.line((x + 17, y - 2), (min(63, x + 24), y + 1), SLIME, 3)
        canvas.rect(min(62, x + 23), y + 1, 2, 2, WET)


def fused_workers(canvas, x, y, color, accent, stride, lunge, giant):
    w = 22 if giant else 17
    boot(canvas, x - 13, 40 - stride, tint(color, -24))
    boot(canvas, x + 5, 40 + stride, tint(color, -31))
    limb(canvas, [(x - 10, y - 9), (x - w, y + 3), (x - w + 1, y + 14 - stride)], FLESH, 8 if giant else 6)
    limb(canvas, [(x + 12, y - 7), (x + w, y + 1), (min(x + w + 2, 59), y + 13 - lunge)], FLESH, 8 if giant else 6)
    canvas.ellipse(x, y, w, 18 if giant else 16, INK)
    canvas.ellipse(x - 7, y - 2, 13 if giant else 10, 14, color)
    canvas.ellipse(x + 7, y + 2, 13 if giant else 10, 13, tint(color, 15))
    canvas.line((x - 12, y - 3), (x - 9, y + 9), (111, 92, 72), 5)
    canvas.line((x + 11, y + 1), (x + 6, y + 13), (125, 97, 72), 5)
    canvas.line((x - 7, y - 10), (x + 3, y + 9), GORE, 5)
    canvas.line((x + 4, y - 8), (x - 3, y + 11), SLIME, 4)
    canvas.rect(x - 4, y + 5, 3, 6, WET)
    worker_head(canvas, x - 8, y - 16, FLESH, COPPER, -1)
    worker_head(canvas, x + 10, y - 10, tint(FLESH, 14), accent)
    if giant:
        worker_head(canvas, x + 1, y + 2, tint(FLESH, -13), tint(COPPER, -28))
        canvas.line((x - 13, y + 8), (x - 3, y + 12), FLESH, 4)
        canvas.line((x + 15, y + 4), (x + 16, y + 14), WET, 3)
    if lunge:
        canvas.line((x + 5, y + 11), (min(62, x + 25), y + 5), SLIME, 3)


def reactor_mass(canvas, x, y, color, accent, stride, lunge):
    # An asymmetrical heap of pinned torsos and viscous lobes.
    canvas.polygon([(3, 47), (10, 35), (16, 26), (24, 21), (29, 13), (39, 15),
                    (47, 21), (53, 26), (59, 38), (62, 49), (49, 55), (21, 54)], INK)
    for i, (ox, oy, rx, ry) in enumerate([(-13, 3, 15, 10), (-5, -6, 14, 13), (8, -8, 12, 13),
                                         (15, 4, 12, 11), (0, 10, 18, 8), (14, 11, 11, 7)]):
        cx = min(x + ox, 61 - rx)
        cy = y + oy + (stride // 2 if i % 2 else -stride // 2)
        canvas.ellipse(cx, cy, rx, ry, GORE)
        canvas.ellipse(cx - 1, cy - 1, rx - 2, ry - 2, tint(color, 13 * (i % 3)))
        canvas.line((cx - rx // 2, cy - 2), (cx, cy - ry // 2), accent, 2)
    for ox, oy, helmet in [(-11, -7, (132, 84, 55)), (6, -12, COPPER), (11, 4, (142, 113, 71))]:
        worker_head(canvas, x + ox, y + oy, FLESH, helmet)
    canvas.line((x - 21, y + 10), (x - 10, y + 6), FLESH, 5)
    canvas.line((x - 10, y + 6), (x - 6, y + 12), FLESH, 4)
    for ox in (-13, -2, 10, 18):
        canvas.line((x + ox, y + 1), (x + ox + (2 if lunge else -2), y + 15), SLIME, 4)
        canvas.rect(x + ox, y + 15, 3, 2, WET)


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
    if kind == "torso":
        cut_worker(canvas, x, y, color, accent, stride, lunge, name == "exploder")
        return
    if kind == "flesh":
        fused_workers(canvas, x, y, color, accent, stride, lunge, name == "giant")
        return
    if kind == "mass":
        reactor_mass(canvas, x, y, color, accent, stride, lunge)
        return

    boot(canvas, x - 11, 40 - stride, dark)
    boot(canvas, x + 3, 40 + stride, dark)

    canvas.ellipse(x, y, width, height, INK)
    canvas.ellipse(x, y, width - 2, height - 2, color)
    canvas.ellipse(x - 5, y - 5, max(5, width - 9), height - 6, light)
    canvas.ellipse(x + 4, y + 6, width - 9, height - 8, dark)
    for i in range(7):
        xx, yy = x - 13 + i * 3, y - 6 + (i * 13 + i * i) % 14
        canvas.rect(xx, yy, 2 + i % 2, 2, accent if i % 3 == 0 else dark)
    canvas.ellipse(x + 10, y + 3, 8 + lunge // 2, 6 + lunge // 2, INK)
    canvas.rect(x + 4, y + 1, 9, 2, PALE)
    canvas.rect(x + 5, y + 5, 8 + lunge, 2, accent)
    canvas.rect(x + 5, y - 7, 4, 3, accent)
    canvas.rect(x + 12, y - 6, 2, 2, accent)
    canvas.line((x - 10, y - 5), (x - 1, y - 9), accent, 2)
    if name == "vomiter":
        canvas.line((x - 14, y + 2), (x - 10, y + 13), SLIME, 4)
        canvas.line((x + 3, y + 5), (x + 13, y + 13), WET, 3)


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
    elif row == 5:
        # A connected, ragged stream and flecks breaking off its edges.
        alpha = (238, 242, 219, 164)[frame]
        shift = frame % 2 * 3
        canvas.polygon([(2, 29), (15, 27 + shift), (23, 23), (31, 26), (39, 19 + shift),
                        (50, 20), (56, 16 + shift), (61, 21), (55, 24), (63, 26),
                        (59, 34), (63, 37), (55, 41), (57, 48 - shift), (45, 43), (41, 47),
                        (34, 41), (25, 38 + shift), (18, 35), (7, 35), (2, 33)], (63, 63, 33, alpha))
        canvas.polygon([(3, 30), (18, 28), (29, 28 - shift), (39, 25), (53, 23 + shift),
                        (60, 28), (54, 35), (59, 38), (49, 41), (36, 36), (23, 34),
                        (10, 33), (3, 32)], (131, 135, 62, alpha))
        canvas.line((8, 31), (26 + shift, 30), (190, 166, 83, alpha), 2)
        canvas.line((30, 30), (46, 26 + shift), (170, 150, 72, alpha), 3)
        canvas.line((37, 39), (51, 41 - shift), (102, 110, 53, alpha), 2)
        for i in range(13):
            x = 26 + (i * 11 + 5 * frame) % 35
            y = 16 + (i * 7 + 4 * frame) % 34
            canvas.rect(x, y, 2 + i % 3, 1 + i % 2, (160, 152, 72, alpha - 35))
    else:  # A brief spray of sparks or a larger explosion.
        palette = (BRASS, PALE, COPPER) if row == 3 else (COPPER, BRASS, (207, 87, 61))
        rng = random.Random(849 + row)
        for i in range(13 if row == 3 else 24):
            angle = rng.uniform(0, math.tau)
            r = rng.randint(4, 14) + frame * (4 if row == 3 else 5)
            x, y = round(32 + math.cos(angle) * r), round(32 + math.sin(angle) * r)
            canvas.rect(x, y, max(1, 4 - frame), max(1, 3 - frame),
                        (*palette[i % 3], 240 - frame * 52))


def scraps(canvas, frame, slimy):
    rng = random.Random(1471 + frame)
    dark = (64, 34, 29, 161)
    fluid = (*SLIME, 180) if slimy else (*GORE, 183)
    highlight = (*WET, 191) if slimy else (*FLESH, 197)
    for i in range(10):
        x, y = 16 + rng.randrange(31), 26 + rng.randrange(15)
        canvas.ellipse(x, y, rng.randint(8, 15), rng.randint(3, 8), dark)
        canvas.ellipse(x, y - 1, rng.randint(5, 10), rng.randint(2, 4), fluid)
        if i % 2:
            canvas.rect(x, y - 2, 2 + i % 4, 1, highlight)
    for i in range(4):
        x, y = 12 + i * 10, 28 + (i * 3 + frame) % 12
        canvas.line((x, y + 3), (x + 5, y - 2), GORE, 4)
        canvas.line((x + 5, y - 2), (x + 10, y + 2), GORE, 4)
        canvas.line((x + 10, y + 2), (x + 13, y - 1), FLESH, 3)
        canvas.line((x + 1, y + 2), (x + 5, y - 1), tint(FLESH, 17), 2)


def reactor(canvas, frame):
    scraps(canvas, 0, True)
    canvas.ellipse(32, 46, 28, 12, INK)
    for x, y in [(10, 37), (46, 45), (9, 48), (22, 53), (55, 37)]:
        canvas.line((32, 33), (x, y), GORE, 7)
        canvas.line((32, 37), (x - 3, y + 2), SLIME, 4)
    canvas.polygon([(7, 37), (10, 18), (18, 8), (28, 6), (50, 11),
                    (57, 22), (54, 46), (46, 52), (20, 53), (10, 48)], INK)
    canvas.polygon([(11, 34), (13, 19), (20, 10), (27, 8), (48, 14),
                    (53, 23), (51, 43), (46, 48), (19, 50), (13, 44)], (96, 83, 69))
    canvas.ellipse(32, 25, 19, 15, (114, 102, 80))
    canvas.ellipse(32, 24, 15, 11, INK)
    canvas.ellipse(32, 24, 12, 8, (86, 73, 52))
    canvas.ellipse(32, 24, 9, 6, (147, 63, 39))
    canvas.ellipse(32, 24, 6, 4, tint((222, 113, 56), (0, 9, 17, 7)[frame]))
    canvas.rect(31, 22, 3, 2, BRASS)
    for x, y in [(12, 31), (22, 39), (46, 33), (41, 46)]:
        canvas.rect(x - 1, y - 1, 7, 6, INK)
        canvas.rect(x, y, 5, 4, (142, 113, 75))
        canvas.rect(x + 1, y + 1, 2, 1, (194, 169, 105))
    for x, y, dy in [(13, 24, 12), (47, 21, 21), (26, 34, 20), (51, 32, 12)]:
        canvas.line((x, y), (x - 3, y + dy), GORE, 5)
        canvas.line((x + 2, y + 4), (x + 3, y + dy + 2), SLIME, 4)
        canvas.rect(x + 2, y + dy, 3, 2, WET)


def survivor(canvas, frame):
    canvas.ellipse(31, 47, 26, 8, (47, 25, 22, 143))
    canvas.ellipse(22, 47, 11, 4, (91, 39, 32, 163))
    limb(canvas, [(32, 37), (43, 41), (56, 38)], (88, 76, 63), 6)
    limb(canvas, [(31, 41), (40, 49), (49, 49)], (98, 79, 63), 7)
    canvas.ellipse(29, 36, 15, 10, INK)
    breath = (0, -1, -1, 0)[frame]
    canvas.ellipse(29, 35 + breath, 12, 8, (132, 108, 72))
    canvas.line((25, 30 + breath), (32, 39), (175, 134, 83), 4)
    canvas.line((21, 36), (33, 39), GORE, 4)
    for x, y in [(24, 33), (30, 39), (34, 33), (44, 41)]:
        canvas.rect(x, y, 3, 2, (91, 45, 37))
    limb(canvas, [(23, 35), (17, 44), (8, 47)], tint(FLESH, -19), 5)
    canvas.ellipse(17, 28, 8, 8, INK)
    canvas.ellipse(17, 28, 6, 6, (191, 131, 98))
    canvas.rect(13, 23, 8, 2, (91, 66, 53))
    canvas.rect(14, 29, 4, 1, DARK)
    canvas.rect(19, 32, 3, 2, GORE)
    canvas.ellipse(8, 35, 6, 3, (131, 98, 60))


def encounter(canvas, row, frame):
    if row == 0:
        reactor(canvas, frame)
    elif row == 1:
        survivor(canvas, frame)
    elif row in (2, 3):
        scraps(canvas, frame, row == 3)
    else:
        rng = random.Random(136)
        for i in range(25):
            x, y = rng.randrange(10, 54), rng.randrange(11, 53)
            x += (frame - 1) * (1 if i % 2 else -1)
            y -= frame
            if (x - 32) ** 2 + (y - 32) ** 2 > 490:
                continue
            radius = 4 + i % 7
            canvas.ellipse(x, y, radius, 3 + i % 5, (*tint(SLIME, i % 4 * 13), 32 + i % 3 * 20))
            if i % 4 == 0:
                canvas.rect(x - 1, y - 1, 2, 2, (*WET, 121))


if __name__ == "__main__":
    ROOT.mkdir(exist_ok=True)
    ground()
    sheet("player", 7, player)
    sheet("player_mod", 7, lambda canvas, row, frame: player(canvas, row, frame, draw_weapon=False))
    for monster in MOBS:
        sheet(monster, 5, lambda canvas, row, frame: draw_mob(canvas, row, frame, monster))
    sheet("projectiles", 3, projectile)
    sheet("effects", 6, effect)
    sheet("encounter", 5, encounter)
