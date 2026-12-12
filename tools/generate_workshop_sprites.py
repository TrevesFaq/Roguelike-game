"""Draw the example Workshop mod's three sprites with the base game's palette."""

import math
from pathlib import Path

from generate_sprites import BRASS, COPPER, DARK, FLESH, GORE, INK, PALE, Canvas, player, sheet


WORKSHOP = Path(__file__).resolve().parents[1] / "examples" / "mods" / "workshop"
STEEL = (121, 122, 115)
STEEL_LIGHT = (174, 178, 160)
STEEL_DARK = (64, 69, 65)
OLIVE = (101, 111, 63)
ACID = (184, 209, 94)
TEAL = (75, 141, 146)
SPARK = (171, 230, 215)


def mutant():
    art = Canvas(48, 48)
    art.ellipse(24, 42, 17, 4, (17, 15, 13, 118))

    # Uneven stance and a heavy rubber apron.
    art.polygon([(14, 29), (34, 30), (37, 39), (41, 42), (39, 45),
                 (29, 45), (24, 37), (20, 42), (19, 45), (8, 45),
                 (6, 42), (11, 37)], INK)
    art.polygon([(16, 29), (23, 30), (22, 38), (18, 42), (11, 42),
                 (14, 36)], STEEL_DARK)
    art.polygon([(27, 30), (32, 30), (34, 38), (37, 41), (32, 42),
                 (27, 38)], DARK)
    art.rect(11, 41, 8, 2, STEEL)
    art.rect(32, 42, 6, 1, STEEL)
    art.polygon([(13, 14), (22, 12), (31, 16), (34, 22), (31, 31),
                 (34, 36), (14, 39), (11, 31), (11, 20)], INK)
    art.polygon([(15, 17), (25, 16), (30, 20), (28, 27), (32, 34),
                 (15, 36), (14, 27)], (110, 82, 50))
    art.line((16, 19), (17, 33), BRASS, 2)
    art.line((19, 32), (27, 30), COPPER, 1)
    art.rect(18, 26, 6, 2, DARK)
    art.rect(19, 26, 3, 1, BRASS)

    # A cracked chemical canister strapped to the left shoulder.
    art.polygon([(9, 9), (15, 8), (19, 12), (18, 25), (14, 28),
                 (8, 26), (6, 23), (6, 13)], INK)
    art.polygon([(8, 13), (11, 10), (15, 11), (17, 14), (16, 24),
                 (13, 26), (9, 24)], STEEL_DARK)
    art.rect(9, 15, 6, 7, OLIVE)
    art.rect(10, 18, 4, 4, ACID)
    art.rect(10, 12, 4, 2, STEEL_LIGHT)
    art.line((9, 24), (15, 24), STEEL, 2)
    art.line((13, 12), (15, 15), STEEL_LIGHT)
    art.line((12, 15), (13, 17), INK)
    art.line((11, 12), (11, 5), INK, 4)
    art.line((11, 5), (5, 5), INK, 4)
    art.line((11, 11), (11, 5), STEEL, 2)
    art.line((11, 5), (5, 5), COPPER, 2)
    art.rect(2, 3, 5, 5, INK)
    art.rect(3, 4, 3, 2, BRASS)
    art.line((8, 15), (5, 20), INK, 4)
    art.line((5, 20), (5, 26), INK, 4)
    art.line((7, 16), (5, 20), OLIVE, 2)
    art.line((5, 20), (5, 26), ACID, 2)

    # Crushed visor, open respirator and an acid-swollen jaw.
    art.polygon([(22, 5), (28, 3), (35, 5), (39, 10), (38, 17),
                 (42, 19), (38, 24), (31, 26), (25, 22), (20, 15),
                 (20, 9)], INK)
    art.polygon([(23, 8), (28, 5), (34, 6), (37, 10), (35, 12),
                 (23, 13)], COPPER)
    art.line((25, 8), (32, 6), BRASS)
    art.line((23, 12), (36, 11), STEEL_DARK, 2)
    art.polygon([(25, 14), (34, 13), (38, 16), (35, 19), (30, 19),
                 (27, 22), (24, 18)], FLESH)
    art.line((29, 14), (35, 14), (48, 61, 43), 2)
    art.rect(33, 14, 2, 1, ACID)
    art.rect(26, 16, 3, 4, STEEL_DARK)
    art.polygon([(30, 18), (38, 17), (40, 20), (36, 24), (31, 23)], OLIVE)
    art.line((34, 19), (39, 19), INK, 2)
    art.line((34, 21), (38, 20), ACID)
    art.line((38, 21), (39, 24), ACID, 2)
    art.pixel(40, 26, ACID)

    # Forearm reaching out, with a split glove and a feed hose.
    art.polygon([(28, 22), (35, 21), (40, 25), (45, 28), (45, 34),
                 (40, 35), (35, 32), (30, 33), (25, 28)], INK)
    art.polygon([(30, 23), (35, 23), (40, 27), (43, 29), (42, 32),
                 (38, 31), (34, 28), (29, 29)], GORE)
    art.line((32, 24), (37, 27), FLESH, 2)
    art.line((40, 28), (43, 30), OLIVE, 2)
    art.pixel(43, 33, PALE)
    art.line((12, 27), (17, 31), INK, 3)
    art.line((17, 31), (25, 28), INK, 3)
    art.line((25, 28), (29, 22), INK, 3)
    art.line((12, 26), (17, 30), OLIVE)
    art.line((17, 30), (24, 27), OLIVE)
    art.line((24, 27), (29, 21), OLIVE)
    return art


def mutant_frame(base, row, frame):
    art = Canvas(48, 48)
    attack = row == 2
    bob = (0, -1, 0, 1)[frame] if row <= 1 else 0
    lean = (-1, 2, 2, 0)[frame] if attack else (-3 + frame if row == 3 else 0)
    for y in range(48):
        for x in range(48):
            start = 4 * (y * 48 + x)
            r, g, b, alpha = base.pixels[start:start + 4]
            if not alpha:
                continue
            upper = y < 36
            step = ((0, 2, 0, -2)[frame] * (-1 if x < 24 else 1)
                    if row == 1 and not upper else 0)
            if row == 3 and frame <= 1:
                r, g, b = min(255, r + 78), min(255, g + 23), min(255, b + 8)
            dx = x + (lean if upper else step)
            dy = y + (bob if upper else 0)
            if row == 4:
                fall = (frame + 1) / 5
                dx += round((36 - y) * fall * .38)
                dy = round(42 + (y - 42) * (1 - fall))
                alpha = int(alpha * (1 - fall * .85))
            art.pixel(dx, dy, (r, g, b, alpha))
    if attack:
        # The valve lights up before the split jaw releases a fan of acid.
        glow = [OLIVE, (230, 244, 148), ACID, OLIVE][frame]
        art.rect(10 + lean, 18, 4, 4, glow)
        art.ellipse(37 + lean, 20, 5, 3 + frame % 2, INK)
        art.line((35 + lean, 20), (39 + lean, 20), glow, 2)
        if frame in (1, 2):
            for x, y in [(43, 16), (46, 20), (43, 24), (45, 28)]:
                art.rect(x, y, 2, 2, ACID)
    return art


def strip(name, size, painter):
    atlas = Canvas(size * 4, size)
    for frame in range(4):
        canvas = Canvas(size, size)
        painter(canvas, frame)
        atlas.paste(canvas, frame * size, 0)
    atlas.png(name, WORKSHOP)


def bolt(art, frame):
    halo = (70, 165, 181, 115)
    pulse = (0, 2, 0, -2)[frame]
    points = [(2, 19), (11, 13 + pulse), (15, 17), (25, 10), (28, 16)]
    for a, b in zip(points, points[1:]):
        art.line(a, b, halo, 4)
        art.line(a, b, TEAL, 2)
        art.line(a, b, SPARK)
    art.ellipse(27, 16, 3, 2, SPARK)
    art.pixel(28, 16, (239, 255, 216))
    art.line((9, 23), (16, 21 + pulse), (125, 201, 188))
    art.pixel(4 + frame * 2, 11, BRASS)


def acid(art, frame):
    art.polygon([(3, 18), (12, 14), (22, 10 + frame % 2), (28, 13), (29, 19),
                 (25, 22), (17, 22), (10, 20)], (39, 58, 37))
    art.polygon([(8, 18), (19, 13), (24, 12), (27, 15), (27, 19),
                 (21, 21), (16, 19)], OLIVE)
    art.line((16, 16), (24, 15), ACID, 2)
    art.rect(23, 14, 3, 1, (224, 242, 138))
    art.rect(7 + frame, 21, 3, 2, OLIVE)
    art.pixel(5, 13 + frame, ACID)


def flash(art, frame):
    reach = [10, 24, 22, 12][frame]
    fade = [235, 255, 160, 90][frame]
    for branch in range(-2, 3):
        tip = (32 + reach - abs(branch) * 2, 32 + branch * (reach // 3 + 2))
        elbow = (36 + reach // 3, 32 + 2 * branch)
        art.line((29, 32), elbow, (73, 176, 190, fade // 2), 5)
        art.line(elbow, tip, (73, 176, 190, fade // 2), 4)
        art.line((30, 32), elbow, (207, 255, 236, fade), 2)
        art.line(elbow, tip, (171, 230, 215, fade), 2)
        art.pixel(tip[0] + 3, tip[1] + branch, (243, 183, 99, fade))


def wrench_arc(art, frame):
    start = [-1.12, -.77, -.31, .12][frame]
    for n in range(31):
        theta = start + n * .051
        x = round(32 + 27 * math.cos(theta))
        y = round(32 + 27 * math.sin(theta))
        alpha = min(235, (n + 4) * 9) * (4 - frame) // 4
        art.rect(x - 1, y - 1, 3, 3, (196, 115, 59, alpha // 2))
        art.pixel(x, y, (245, 204, 129, alpha))
        if n in (17, 24, 29):
            art.pixel(x + 2, y + 3, (245, 204, 129, alpha))


def wrench():
    art = Canvas(48, 48)
    art.polygon([(3, 38), (22, 20), (20, 14), (22, 8), (31, 2),
                 (36, 3), (36, 6), (30, 11), (30, 15), (34, 17),
                 (38, 16), (43, 10), (45, 10), (46, 16), (44, 21),
                 (38, 27), (30, 28), (13, 45), (7, 46), (3, 43)], INK)
    art.polygon([(6, 39), (25, 20), (23, 14), (25, 9), (32, 4),
                 (34, 5), (28, 10), (28, 16), (33, 20), (39, 18),
                 (44, 12), (44, 17), (42, 21), (37, 25), (29, 25),
                 (12, 43), (8, 44), (6, 42)], STEEL)
    art.line((7, 39), (25, 21), STEEL_LIGHT, 2)
    art.line((25, 13), (32, 6), PALE, 2)
    art.line((38, 21), (43, 16), STEEL_LIGHT, 2)
    art.line((12, 42), (29, 25), STEEL_DARK, 2)
    art.line((9, 40), (19, 30), COPPER, 4)
    art.line((9, 39), (19, 29), BRASS, 2)
    for x, y in [(10, 39), (13, 36), (16, 33)]:
        art.line((x - 1, y - 1), (x + 1, y + 1), DARK)
    art.ellipse(26, 23, 2, 2, STEEL_DARK)
    art.pixel(26, 22, STEEL_LIGHT)
    art.rect(6, 41, 3, 1, PALE)
    art.png("wrench", WORKSHOP)


def sparkgun():
    art = Canvas(48, 48)
    # Short steel frame with an exposed coil above a removable battery.
    art.polygon([(2, 19), (5, 14), (12, 14), (15, 10), (28, 10),
                 (32, 13), (39, 13), (39, 17), (45, 17), (45, 27),
                 (38, 27), (37, 30), (27, 31), (23, 38), (16, 39),
                 (14, 45), (5, 45), (3, 42), (9, 29), (2, 27)], INK)
    art.polygon([(4, 20), (7, 16), (14, 17), (17, 13), (27, 13),
                 (30, 15), (37, 15), (37, 18), (42, 19), (42, 24),
                 (35, 27), (21, 28), (14, 26), (5, 26)], STEEL_DARK)
    art.line((5, 20), (13, 20), STEEL_LIGHT, 2)
    art.line((7, 23), (34, 23), STEEL, 2)
    art.polygon([(9, 29), (16, 29), (13, 39), (11, 43), (6, 43),
                 (6, 40)], DARK)
    art.line((9, 33), (13, 32), COPPER, 2)
    art.line((8, 37), (11, 36), COPPER, 2)
    art.line((7, 41), (10, 40), COPPER, 2)
    art.polygon([(23, 27), (30, 27), (29, 32), (22, 36), (17, 35),
                 (18, 32)], STEEL)
    art.rect(19, 30, 8, 3, TEAL)
    art.rect(20, 30, 6, 1, SPARK)
    art.rect(13, 17, 21, 4, TEAL)
    art.rect(15, 17, 18, 1, SPARK)
    for x in (17, 23, 29):
        art.rect(x, 13, 3, 9, COPPER)
        art.rect(x, 14, 2, 2, BRASS)
        art.rect(x, 20, 2, 1, DARK)
    art.rect(34, 19, 9, 2, STEEL_LIGHT)
    art.rect(35, 23, 8, 2, STEEL)
    art.rect(42, 18, 2, 8, TEAL)
    art.line((43, 22), (46, 20), SPARK)
    art.pixel(46, 24, SPARK)
    art.pixel(45, 16, TEAL)
    art.png("sparkgun", WORKSHOP)


if __name__ == "__main__":
    base = mutant()
    base.png("mutant", WORKSHOP)
    atlas = Canvas(48 * 4, 48 * 5)
    for row in range(5):
        for frame in range(4):
            atlas.paste(mutant_frame(base, row, frame), 48 * frame, 48 * row)
    atlas.png("mutant_actions", WORKSHOP)
    wrench()
    sparkgun()
    strip("acid_drop", 32, acid)
    strip("spark_bolt", 32, bolt)
    strip("spark_flash", 64, flash)
    strip("wrench_arc", 64, wrench_arc)
    sheet("player_mod", 7, lambda canvas, row, frame: player(canvas, row, frame, draw_weapon=False))
