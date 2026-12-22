"""The things people use: table, stools, stove, lamps, supper, camp and yard. Built from the same boards and turned pieces as
buildings.py, then painted onto shared sheets.

blender -b --factory-startup -P art/blender/props.py -- [A | B | SM_Name ...]      (nothing named: everything)

A painted prop shares its sheet with others, so naming one repaints the whole of its sheet. Axes are Unreal's, as in buildings.py.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
import paint
import buildings
from buildings import Kit, X, Y, Z, unit, ramp, streaks, REPEAT, four_walls

SIDE = 2048
PI2 = 2 * np.pi


# --- paints ----------------------------------------------------------------------------------------------------------

def paints():
    """Every colour a prop is painted from: the buildings' own textures, and small ones mixed here."""
    out = {n: paint.load(os.path.join(paint.OUT, n + ".png")) for n in ("T_Pine", "T_Planks", "T_Iron", "T_Bark", "T_Rock", "T_LogEnd", "T_TarPaper", "T_Whitewash")}
    s = (512, 512)
    soft = lambda seed: 0.10 * paint.noise(s, 9, seed) + 0.05 * paint.noise(s, 34, seed + 1)
    mix = lambda value, stops, size=6: paint.brush(ramp(value, stops), size)
    weave = lambda seed: 0.05 * streaks(s, 26, 1.0, seed) + 0.05 * streaks(s, 26, 1.0, seed + 1).T
    chips = lambda seed, rare: paint.smooth(rare, rare + 0.25, paint.noise(s, 16, seed) + 0.5 * paint.noise(s, 50, seed + 1))[:, :, None]
    dark = np.array([46, 42, 42]) / 255.0
    enamel = mix(0.55 + soft(1) + 0.10 * paint.smooth(1.2, 1.8, paint.noise(s, 90, 3)), [(92, 100, 98), (120, 128, 124), (144, 150, 143), (170, 173, 163)])
    c = chips(5, 2.0); out["enamel"] = enamel * (1 - c) + dark * c
    cream = mix(0.55 + soft(7), [(160, 150, 132), (190, 181, 162), (211, 203, 185), (226, 219, 203)])
    c = chips(9, 2.1); out["cream"] = cream * (1 - c) + dark * c
    out["tin"] = mix(0.5 + soft(11) + 0.05 * streaks(s, 40, 3, 13), [(84, 82, 80), (116, 114, 110), (146, 143, 136), (178, 174, 164)])
    out["brass"] = mix(0.45 + soft(15), [(72, 58, 40), (110, 92, 62), (142, 122, 86), (170, 150, 112)])
    out["wool"] = mix(0.5 + soft(17) + weave(19), [(84, 80, 74), (108, 102, 93), (130, 123, 111), (150, 143, 130)], 4)
    out["wool2"] = mix(0.5 + soft(21) + weave(23), [(72, 78, 72), (92, 98, 88), (112, 116, 103), (132, 134, 118)], 4)
    y = np.arange(512)[:, None]
    stripe = paint.smooth(3.4, 2.2, np.abs(y % 32 - 16)) + 0.6 * paint.smooth(1.6, 0.8, np.abs(y % 32 - 5))
    tick = mix(0.55 + soft(25) + weave(27), [(150, 142, 126), (182, 174, 157), (204, 197, 180)], 4)
    out["ticking"] = tick * (1 - 0.45 * np.clip(stripe, 0, 1)[:, :, None] * np.array([1.0, 0.92, 0.82]))
    out["rope"] = mix(0.5 + soft(29) + 0.16 * np.sin((np.arange(512)[None, :] + y) * PI2 / 16), [(104, 88, 66), (138, 120, 92), (168, 150, 119), (192, 176, 146)], 3)
    out["blacked"] = mix(0.5 + soft(53), [(58, 57, 60), (82, 80, 82), (108, 104, 103), (138, 132, 127)], 7)  # Stove iron, blacked and rubbed: a step paler than plain iron, or it is lost indoors.
    out["ash"] = mix(0.45 + soft(31) + 0.08 * paint.noise(s, 60, 33), [(52, 50, 50), (92, 88, 84), (132, 127, 120), (170, 165, 156)])
    out["char"] = mix(0.38 + soft(35) + 0.10 * streaks(s, 30, 4, 37), [(20, 19, 21), (38, 36, 37), (62, 58, 57), (104, 98, 92)])
    out["stew"] = mix(0.5 + 0.14 * paint.noise(s, 60, 39) + 0.08 * paint.noise(s, 20, 41), [(58, 42, 30), (88, 66, 46), (118, 92, 64), (150, 124, 90)], 5)
    out["coffee"] = mix(0.4 + soft(43), [(30, 24, 21), (44, 35, 30), (62, 50, 42)])
    out["glass"] = mix(0.6 + soft(45), [(176, 164, 140), (206, 194, 168), (226, 216, 192), (238, 230, 210)])
    out["page"] = mix(0.62 + soft(47) + weave(49) * 0.4, [(172, 160, 136), (200, 189, 164), (216, 207, 184), (228, 220, 200)], 4)
    for name, stops in (("cloth1", [(66, 70, 58), (90, 94, 78), (114, 117, 98)]), ("cloth2", [(84, 66, 50), (112, 90, 69), (138, 114, 90)]), ("cloth3", [(72, 68, 66), (96, 91, 87), (120, 114, 108)]), ("cloth4", [(118, 104, 78), (146, 131, 102), (170, 156, 126)])):
        out[name] = mix(0.5 + soft(sum(map(ord, name))) + weave(ord(name[-1])), stops, 4)
    out["calendar"] = calendar(out["page"])
    return out


FONT = {"0": "111101101101111", "1": "010110010010111", "2": "111001111100111", "3": "111001111001111", "4": "101101111001001", "5": "111100111001111", "6": "111100111101111", "7": "111001010010010",
        "8": "111101111101111", "9": "111101111001111", "A": "010101111101101", "P": "110101110100100", "R": "110101110101101", "I": "111010010010111", "L": "100100100100111"}


def calendar(page):
    """April 1903, printed plainly. 46 x 62 at 11 dots a centimetre, laid out for its left edge at u 0 and its foot at v 0."""
    wide, high = 506, 682
    sheet = np.tile(page, (2, 1, 1))[:high, :wide].copy()
    ink = np.zeros((high, wide), dtype=np.float32)

    def put(text, x, top, dot):
        for ch in text:
            if ch != " ":
                for k, on in enumerate(FONT[ch]):
                    if on == "1":
                        r0 = int(top - (k // 3 + 1) * dot); c0 = int(x + (k % 3) * dot)
                        ink[r0:r0 + int(np.ceil(dot)), c0:c0 + int(np.ceil(dot))] = 1
            x += 4 * dot
    cm = lambda x, z: ((23 + x) * 11, (31 + z) * 11)
    x, top = cm(-11.2, 28.2)
    put("APRIL 1903", x, top, 6.0)
    cell, tall = 36 / 7, 8.0  # The day the game marks, 12 across and 4 under the middle, falls in the fourth week.
    for k in range(8):
        a, b = cm(-18 + cell * k, 24)[0], None; z0, z1 = cm(0, -16)[1], cm(0, 24)[1]
        ink[int(z0):int(z1), int(a) - 1:int(a) + 1] = 0.75
    for k in range(6):
        z = cm(0, 24 - tall * k)[1]; a, b = cm(-18, 0)[0], cm(18, 0)[0]
        ink[int(z) - 1:int(z) + 1, int(a):int(b)] = 0.75
    for day in range(1, 31):
        slot = day + 2  # The first was a Wednesday.
        x, z = cm(-18 + cell * (slot % 7) + 0.7, 24 - tall * (slot // 7) - 0.9)
        put(str(day), x, z, 2.6 * 1.15)
    for k in range(3):  # Ruled lines for notes, left empty.
        z = cm(0, -20.5 - 3.2 * k)[1]; ink[int(z):int(z) + 1, int(cm(-18, 0)[0]):int(cm(18, 0)[0])] = 0.4
    ink = np.clip(ink * (0.86 + 0.1 * paint.noise(ink.shape, 30, 51)), 0, 1)[:, :, None] * 0.80
    return sheet * (1 - ink) + np.array([58, 50, 44]) / 255.0 * ink


WHOLE = {"calendar"}  # Paints laid on once, corner to corner.


# --- the props -------------------------------------------------------------------------------------------------------

def table(d):
    """180 x 80, top at 75.5: a plain secondhand table. Four boards, square legs, an old scorch, and one leg (at +80, +31) 1.6 cm short."""
    kit = Kit(d, 61)
    lines = [-40, -20.5, 0.5, 19, 40]
    for k, (a, b) in enumerate(zip(lines, lines[1:])) if d < 2 else ((0, (-40, 40)),):
        kit.board((0, 0, 71), X, Y, Z, (a + 0.25, b - 0.25) if d < 2 else (a, b), -90, 90, 4.5, "T_Pine", (0.50, 0.58, 0.47, 0.54)[k], back=True, ragged=0.5, edge=0.9, segs=[0, 0.12, 0.88, 1] if d == 0 else [0, 1])
    for y in (-31, 31):
        kit.beam((-77, y, 65.5), (77, y, 65.5), 2.6, 11, "T_Planks", shade=0.50, ends=(False, False))
    for x in (-80, 80):
        kit.beam((x, -28, 65.5), (x, 28, 65.5), 2.6, 11, "T_Planks", shade=0.50, ends=(False, False))
        for y in (-31, 31):
            foot = 1.6 if (x, y) == (80, 31) else 0.0
            if d < 2:  # Square at the top, tapering on the inner faces.
                kit.beam((x, y, 56), (x, y, 71), 8, 8, "T_Pine", up=X, ends=(False, False), edge=0.7, shade=0.50)
                kit.lathe((x - np.sign(x) * 0, y, foot), [(3.9, 0), (4.2, 3), (5.45, 56.2 - foot)], 4, "T_Pine", [0.36, 0.46, 0.52], smooth=False, caps=(True, False), start=np.pi / 4)
            else:
                kit.beam((x, y, foot), (x, y, 71), 7, 7, "T_Pine", up=X, ends=(False, False))
    if d == 0:
        for x in (-62, 62):  # Battens under the top.
            kit.beam((x, -34, 69.5), (x, 34, 69.5), 6, 3, "T_Planks", shade=0.42)
        for x in (-80, 80):
            for a, b, c in zip(lines, lines[1:], range(4)):
                kit.lathe((x, (a + b) / 2, 75.5), [(0.55, 0), (0.45, 0.08), (0, 0.1)], 5, "T_Iron", 0.5)
    return kit


def stool(d):
    kit = Kit(d, 62)
    n = (16, 10, 6)[d]
    kit.lathe((0, 0, 37.6), [(15.6, 0), (17, 1.0), (17, 3.4), (16.2, 4.4), (0.01, 4.1)] if d == 0 else [(16.5, 0), (17, 4.2), (0.01, 4.2)], n, "T_Pine", [0.35, 0.45, 0.62, 0.70, 0.50] if d == 0 else 0.55, caps=(True, False), repeat=0.3)
    # The seat's boards are flat on top, not turned: lay the grain straight across.
    for k, (pts, nrm, uv, mat, sh) in enumerate(kit.faces):
        if nrm.mean(axis=0)[2] > 0.9 or nrm.mean(axis=0)[2] < -0.9:
            kit.faces[k] = (pts, nrm, np.stack([pts[:, 0] / REPEAT + 0.62, 0.44 + pts[:, 1] / 34 * 0.115], axis=1), mat, sh)
    feet = []
    for k in range(3):
        a = PI2 * k / 3 + 0.5; w = np.array([np.cos(a), np.sin(a), 0]); feet.append(w)
        kit.rod(w * 15.6, w * 9.5 + Z * 38, 1.9, 2.4, (8, 5, 3)[d], "T_Pine", [0.38, 0.55], caps=(d < 2, False))
    if d < 2:
        for k in range(3):
            a, b = feet[k], feet[(k + 1) % 3]; z = 13 + 3 * k
            r = 15.6 - 6.1 * z / 38
            kit.rod(a * r + Z * z, b * r + Z * z, 1.1, 1.1, 6 if d == 0 else 4, "T_Planks", 0.55, caps=(False, False))
    return kit


def stove(d):
    """A box stove, top at 90, its door to +y. Low sides, a lid, four bent legs, an ash lip."""
    kit = Kit(d, 63)
    four = lambda hx, hy, z0, z1, shade, edge=1.2: [kit.beam((-hx, 0, (z0 + z1) / 2), (hx, 0, (z0 + z1) / 2), 2 * hy, z1 - z0, "blacked", shade=shade, edge=edge)]
    four(30, 24.5, 24, 82, 0.44, 2.0)
    four(32, 26.5, 21, 27, 0.52); four(31.4, 26, 78, 84, 0.50); four(35, 30, 85, 90, 0.52, 1.0)
    if d < 2:
        four(33, 28, 83.4, 85.4, 0.4, 0.4)
        for s in (-1, 1):  # Ribbed side panels.
            for z0, z1 in ((32, 51), (55, 74)):
                kit.board((s * 30, 0, 0), Z, Y, X * s, (-18, 18), z0, z1, 1.2, "blacked", 0.52, segs=[0, 1])
        kit.lathe((-14, 4, 90), [(11.5, 0), (11.5, 0.7), (10.8, 1.0), (0.01, 1.0)], 16 if d == 0 else 8, "blacked", [0.4, 0.6, 0.66, 0.48])
        kit.lathe((15, 0, 90), [(10.5, 0), (9.2, 1.5), (7.6, 2.2), (7.4, 5)], 14 if d == 0 else 8, "blacked", 0.55)
        # The door, its latch, and the draught slide below.
        kit.board((0, 24.5, 0), Z, X, Y, (-17, 17), 36, 70, 2.0, "blacked", 0.55, segs=[0, 1], edge=1.0)
        kit.board((0, 26.5, 0), Z, X, Y, (-12.5, 12.5), 41, 65, 0.9, "blacked", 0.44, segs=[0, 1])
        kit.board((0, 24.5, 0), Z, X, Y, (-12, 12), 28.5, 34, 1.4, "blacked", 0.5, segs=[0, 1])
        kit.beam((-22, 34, 24), (22, 34, 24), 16, 2.6, "blacked", shade=0.5)
        kit.lathe((13.5, 27, 53), [(1.4, 0), (1.2, 2), (2.3, 3), (2.0, 5), (0.01, 5.6)], 8 if d == 0 else 5, "tin", 0.6, axis=Y)
        if d == 0:
            for z in (42, 63):
                kit.rod((-18, 26.5, z - 3), (-18, 26.5, z + 3), 1.3, 1.3, 6, "blacked", 0.62)
            for x in (-7, 0, 7):
                kit.board((x, 25.95, 31.2), X, Z, Y, (-1.3, 1.3), -2.2, 2.2, 0.05, "T_TarPaper", 0.05, sides=False, ends=(False, False), segs=[0, 1], edge=0)
            kit.bend([(-14, -1, 91.5), (-14, 1, 94), (-14, 7, 94), (-14, 9, 91.5)], 0.6, 5, "tin", 0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            a = np.array([sx * 26, sy * 21, 24.0]); w = np.array([sx, sy, 0]) / 1.414
            if d == 0:
                kit.bend([a, a + w * 5 - Z * 7, a + w * 4 - Z * 16, a + w * 6.5 - Z * 24], 2.5, 6, "blacked", 0.5, caps=(False, True))
            else:
                kit.rod(a, a + w * 6 - Z * 24, 3, 2.4, 4 if d == 1 else 3, "blacked", 0.5, caps=(False, False))
    return kit


def stove_pipe(d):
    """14 across, 350 long: from the stove's collar up through the reading room's roof, with its cap."""
    kit = Kit(d, 64)
    n = (12, 8, 5)[d]
    kit.lathe((0, 0, 0), [(7, 0), (7, 95), (7, 190), (7, 285), (7, 350)] if d == 0 else [(7, 0), (7, 350)], n, "blacked", [0.42, 0.5, 0.46, 0.52, 0.42] if d == 0 else 0.48, repeat=1)
    if d < 2:
        for z in (62, 126, 192, 258):
            kit.lathe((0, 0, z), [(7, 0), (7.7, 0.6), (7.7, 1.6), (7, 2.2)], n, "blacked", 0.62)
        kit.lathe((0, 0, 356), [(13.5, 0), (0.01, 7)], n, "blacked", 0.56); kit.lathe((0, 0, 356), [(13.5, 0), (0.01, 6.5)], n, "blacked", 0.2, axis=Z)
        kit.lathe((0, 0, 294), [(12.5, 0), (7, 9)], n, "blacked", 0.5)
        for k in range(3 if d == 0 else 2):
            a = PI2 * k / 3; w = np.array([np.cos(a), np.sin(a), 0])
            kit.rod(w * 7 + Z * 346, w * 8 + Z * 358, 0.5, 0.5, 3, "blacked", 0.5, caps=(False, False))
        kit.bend([(7, 0, 40), (11, 0, 40), (11, 0, 44)], 0.6, 4, "tin", 0.6)  # The damper's key.
    return kit


def ring_handle(kit, at, out, wide, high, thick, mat, sides=6, steps=7):
    """A loop handle standing out from `at` along `out`."""
    at, out = np.asarray(at, float), unit(out)
    kit.bend([at + out * wide * np.sin(np.pi * t) + Z * high * (0.5 - t) for t in np.linspace(0, 1, steps)], thick, sides, mat, 0.58, caps=(False, False))


def coffee_pot(d):
    kit = Kit(d, 65); n = (18, 10, 6)[d]
    kit.lathe((0, 0, 0), [(9, 0), (9.2, 1.0), (8.6, 6), (7.2, 14), (6.2, 17.2), (6.5, 17.8)] if d == 0 else [(9, 0), (6.4, 17.8)], n, "enamel", [0.34, 0.5, 0.52, 0.54, 0.6, 0.7] if d == 0 else 0.5, caps=(True, False), repeat=0.6)
    kit.lathe((0, 0, 17.6), [(6.5, 0), (5.6, 1.6), (2.0, 3.0), (0.01, 3.1)] if d == 0 else [(6.4, 0), (0.01, 3)], n, "enamel", 0.56, repeat=0.4)
    if d < 2:
        kit.lathe((0, 0, 20.4), [(0.8, 0), (1.5, 1), (1.1, 2.0), (0.01, 2.3)], 8 if d == 0 else 5, "T_Iron", 0.6)
        ring_handle(kit, (-7.4, 0, 9.6), -X, 6.6, 11.5, 0.75, "enamel", 6 if d == 0 else 4, 8 if d == 0 else 5)
    kit.lathe((6.6, 0, 7.6), [(2.6, 0), (1.6, 6), (1.2, 10.5)], 8 if d == 0 else 5 if d == 1 else 3, "enamel", 0.55, axis=(0.62, 0, 0.78), caps=(False, False))
    return kit


def stew_pot(d):
    kit = Kit(d, 66); n = (20, 12, 7)[d]
    kit.lathe((0, 0, 0), [(8, 1.6), (13, 2.4), (15.6, 6.5), (16, 11), (15, 16.5), (15.2, 18.4), (15.9, 19.4), (14.6, 19.5), (14.2, 16.0)] if d == 0 else [(10, 1.0), (16, 7), (15.6, 19.4), (14.2, 19.4), (14.2, 16)] if d == 1 else [(12, 0), (15.8, 19)], n, "blacked", [0.3, 0.38, 0.46, 0.5, 0.5, 0.56, 0.74, 0.7, 0.3] if d == 0 else 0.48, caps=(True, False), repeat=0.6)
    kit.lathe((0, 0, 16.2 if d < 2 else 19), [(14.3 if d < 2 else 15.6, 0), (0.01, 0.25)], n, "stew", 0.55)
    if d < 2:
        for k in range(3):
            a = PI2 * k / 3 + 0.5; w = np.array([np.cos(a), np.sin(a), 0])
            kit.rod(w * 9.5, w * 9 + Z * 3.2, 1.0, 1.5, 6 if d == 0 else 4, "blacked", 0.5)
        arc = [np.array([np.cos(t) * 16.4, np.sin(t) * 9 + 3.5 * np.sin(t), 17.5 + np.sin(t) * -0.5]) for t in np.linspace(0, np.pi, 11 if d == 0 else 6)]
        kit.bend([a + Z * 1.6 for a in arc], 0.45, 5 if d == 0 else 3, "blacked", 0.62, caps=(False, False))
        kit.bend([(4, -3, 17.0), (9, -9, 22), (15, -17, 30.5)], 0.65, 5 if d == 0 else 3, "tin", 0.62)  # The ladle.
    if d == 0:
        for _ in range(9):
            a, r = kit.r.uniform(0, PI2), kit.r.uniform(2, 11)
            kit.stone((np.cos(a) * r, np.sin(a) * r, 16.3), (kit.r.uniform(2.2, 3.6), kit.r.uniform(2, 3), 1.7), mat="T_Pine", shade=0.42, sides=(2, 5))
    return kit


def bowl(d):
    kit = Kit(d, 67); n = (18, 10, 6)[d]
    kit.lathe((0, 0, 0), [(4.4, 0), (4.8, 0.7), (7.6, 2.6), (8.8, 4.8), (9.0, 5.1), (8.5, 5.05), (7.8, 3.6)] if d == 0 else [(4.6, 0), (9, 5), (7.8, 3.6)] if d == 1 else [(5, 0), (9, 4.6)], n, "cream", [0.3, 0.42, 0.5, 0.58, 0.72, 0.66, 0.42] if d == 0 else 0.5, caps=(True, False), repeat=0.35)
    kit.lathe((0, 0, 3.5 if d < 2 else 4.4), [(7.9 if d < 2 else 8.6, 0), (0.01, 0.2)], n, "stew", 0.5)
    if d == 0:
        for _ in range(4):
            a, r = kit.r.uniform(0, PI2), kit.r.uniform(1, 5)
            kit.stone((np.cos(a) * r, np.sin(a) * r, 3.7), (2.6, 2.2, 1.3), mat="T_Pine", shade=0.42, sides=(2, 5))
    return kit


def cup(d):
    kit = Kit(d, 68); n = (14, 8, 5)[d]
    kit.lathe((0, 0, 0), [(3.2, 0), (3.4, 0.5), (3.6, 8.6), (3.85, 9.0), (3.5, 9.0), (3.35, 6.6)] if d == 0 else [(3.4, 0), (3.8, 9), (3.4, 6.6)] if d == 1 else [(3.4, 0), (3.7, 8.6)], n, "tin", [0.3, 0.45, 0.54, 0.75, 0.68, 0.3] if d == 0 else 0.5, caps=(True, False), repeat=0.3)
    kit.lathe((0, 0, 6.6 if d < 2 else 8.6), [(3.4 if d < 2 else 3.7, 0), (0.01, 0.05)], n, "coffee", 0.45)
    if d < 2:
        ring_handle(kit, (3.5, 0, 4.7), X, 2.7, 5.6, 0.38, "tin", 5 if d == 0 else 3, 7 if d == 0 else 4)
    return kit


def sheet_of(kit, nx, ny, place, mat, shade=0.5, scale=1.0):
    """A cloth: place(s, t) for s, t from 0 to 1 gives a point; smooth normals."""
    grid = np.array([[place(i / nx, j / ny) for j in range(ny + 1)] for i in range(nx + 1)])
    ds, dt = np.gradient(grid, axis=0), np.gradient(grid, axis=1)
    n = np.cross(ds, dt); n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
    if n[..., 2].mean() < 0:
        n = -n
    run = np.linalg.norm(ds, axis=2).cumsum(axis=0) / REPEAT * scale; over = np.linalg.norm(dt, axis=2).cumsum(axis=1) / REPEAT * scale
    for i in range(nx):
        for j in range(ny):
            ids = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            kit.face([grid[k] for k in ids], [n[k] for k in ids], [(run[k], over[k]) for k in ids], mat, shade if not callable(shade) else [shade(k[0] / nx, k[1] / ny) for k in ids])


def bedroll(d):
    """80 x 190: a straw tick on the floor, two blankets, the top one turned back, a rolled coat for a pillow at +y."""
    kit = Kit(d, 69); r = kit.r
    nx, ny = ((10, 18), (6, 8), (3, 3))[d]
    lump = lambda x, y, k: 0.9 * np.sin(x * 0.11 + k) * np.cos(y * 0.07 + 2 * k) + 0.6 * np.sin(x * 0.05 - y * 0.09 + k)
    def pad(half, y0, y1, high, k, wave=0.0):
        def place(s, t):
            u = s * 2 - 1
            side = np.clip((1 - abs(u)) * 5, 0, 1) ** 0.5; end = np.clip(min(t, 1 - t) * 14, 0, 1) ** 0.5
            x, y = u * half + wave * np.sin(t * 9 + k), y0 + (y1 - y0) * t
            return np.array([x, y, high * side * end + (lump(x, y, k) if side * end > 0.6 else 0) * (0.5 + 0.5 * side)])
        return place
    sheet_of(kit, nx, ny, pad(39, -94, 94, 7.5, 1), "ticking", 0.48)
    sheet_of(kit, nx, ny, lambda s, t: pad(40, -95, 40, 10.0, 2, 0.6)(s, t), "wool", lambda s, t: 0.46 + 0.05 * np.sin(s * 9))
    if d < 2:
        # Turned back at the head, showing the second blanket.
        sheet_of(kit, nx, 5 if d == 0 else 2, lambda s, t: pad(39.6, 18, 47, 13.0, 2, 0.6)(s, t), "wool2", 0.52)
    kit.lathe((-30, 72, 13), [(0.01, 0), (6.5, 0.6), (8.4, 6), (8.8, 30), (8.2, 54), (6.3, 59.4), (0.01, 60)] if d == 0 else [(0.01, 0), (8.4, 2), (8.4, 58), (0.01, 60)], (12, 7, 4)[d], "cloth2", 0.5, axis=X)
    if d == 0:
        for x in (-16, 16):
            kit.lathe((x, 72, 13), [(8.7, -1.2), (9.5, -0.6), (9.5, 0.6), (8.7, 1.2)], 12, "rope", 0.6, axis=X)
    return kit


def calendar_page(d):
    """46 x 62, its back to the wall at y 1.2 and its face to -y. A nail, and a foot that has started to curl."""
    kit = Kit(d, 70)
    nx, ny = ((4, 8), (2, 4), (1, 1))[d]
    out = lambda u, v: 0.9 - 0.15 - (1.6 * (1 - v) ** 4 * (0.6 + 0.4 * np.cos(u * 3 + 1)) + 0.25 * np.sin(u * 5) * (1 - v))
    P = lambda u, v: np.array([23 - 46 * u, out(u, v), -31 + 62 * v])  # Seen from -y, +x is on the reader's left.
    for i in range(nx):
        for j in range(ny):
            c = [(i / nx, j / ny), ((i + 1) / nx, j / ny), ((i + 1) / nx, (j + 1) / ny), (i / nx, (j + 1) / ny)]
            kit.face([P(*q) for q in c], -Y, c, "calendar", 0.5)
    kit.board((0, 1.2, 30), X, Z, -Y, (-1.2, 1.4), -23.3, 23.3, 1.4, "T_Pine", 0.5, segs=[0, 1])
    if d < 2:
        kit.lathe((0, -0.2, 30.2), [(0.7, 0), (0.6, 0.4), (0, 0.5)], 6 if d == 0 else 4, "T_Iron", 0.6, axis=-Y)
    return kit


def crate(d):
    """60 x 44 x 40, open slats, a lid that doesn't quite fit."""
    kit = Kit(d, 71)
    hx, hy, top = 30, 22, 38
    if d == 2:
        kit.beam((-hx, 0, 20), (hx, 0, 20), 44, 40, "T_Pine"); return kit
    def wall(name, half):
        long = name in ("front", "back")
        for k in range(3):
            z = 0.8 + 12.6 * k
            kit.board((0, 1.8, 0), X, Z, -Y, (z, z + 11.6), -half, half, 1.8, "T_Pine", segs=[0, 1], ragged=0.4, back=True)
        for s in (-1, 1) if not long else ():
            kit.board((s * (half - 4.4), 0, 0), Z, X, -Y, (-3.2, 3.2), 0, top, 1.6, "T_Planks", segs=[0, 1])
            if d == 0:
                for k in range(3):
                    kit.lathe((s * (half - 4.4), -1.6, 6.6 + 12.6 * k), [(0.6, 0), (0.4, 0.25), (0, 0.3)], 4, "T_Iron", 0.5, axis=-Y)
    four_walls(kit, hx - 1.6, hy, 0, top, wall)
    kit.panel((0, 0, 1), X, Y, Z, -hx + 3, hx - 3, -hy + 2, hy - 2, "T_Pine", 0.15)
    kit.push(2.2, (0.6, 0.5, 38.2))
    for k in range(3):
        kit.board((0, 0, 0), X, Y, Z, (-22 + 14.8 * k, -8 + 14.8 * k), -30, 30, 1.8, "T_Pine", ragged=0.7, segs=[0, 1], back=True)
    for x in (-22, 22):
        kit.board((x, 0, 1.8), Y, X, Z, (-3, 3), -21, 21, 1.4, "T_Planks", segs=[0, 1])
    kit.pop()
    return kit


def barrel(d):
    """56 across the belly, 84 high."""
    kit = Kit(d, 72); n = (20, 12, 7)[d]
    curve = lambda z: 23.5 + 4.5 * (1 - ((z - 42) / 42.0) ** 2)
    levels = {0: [0, 14, 30, 42, 54, 70, 84], 1: [0, 24, 60, 84], 2: [0, 42, 84]}[d]
    for k in range(n):
        a0, a1 = PI2 * k / n, PI2 * (k + 1) / n; a = (a0 + a1) / 2
        lay = kit.lay("T_Planks", 9); shade = 0.52 + kit.r.normal(0, 0.09) * (d < 2)
        w0, w1, m = (np.array([np.cos(q), np.sin(q), 0]) for q in (a0, a1, a))
        for z0, z1 in zip(levels, levels[1:]):
            slope = (curve(z0) - curve(z1)) / (z1 - z0)
            ns = [unit((w * 0.6 + m * 0.4) + Z * slope) for w in (w0, w1, w1, w0)]
            kit.face([w0 * curve(z0) + Z * z0, w1 * curve(z0) + Z * z0, w1 * curve(z1) + Z * z1, w0 * curve(z1) + Z * z1], ns, [lay(z0, 0), lay(z0, 8.8), lay(z1, 8.8), lay(z1, 0)], "T_Planks", shade)
    for z in (5, 19, 65, 79) if d < 2 else (12, 72):
        r = curve(z) + 0.2
        kit.lathe((0, 0, z), [(curve(z - 2.4) + 0.1, -2.4), (curve(z - 2.2) + 0.9, -2.2), (curve(z + 2.2) + 0.9, 2.2), (curve(z + 2.4) + 0.1, 2.4)] if d == 0 else [(r + 0.7, -2.4), (r + 0.7, 2.4)], n, "T_Iron", [0.4, 0.55, 0.66, 0.6] if d == 0 else 0.5)
    kit.lathe((0, 0, 84), [(23.5, 0), (22, 0.3), (21.8, -2.5)], n, "T_Planks", [0.7, 0.66, 0.3]) if d < 2 else None
    lay = [(-22, -7), (-7, 8), (8, 22)]
    for a, b in lay if d < 2 else ((-20, 20),):
        c = lambda y: np.sqrt(max(22.2 ** 2 - y * y, 4.0))
        kit.board((0, 0, 80.6 if d < 2 else 83), X, Y, Z, (a + 0.1, b - 0.1), (-c(a), -c(b)), (c(a), c(b)), 1.0, "T_Pine", 0.42, sides=False, ends=(False, False), segs=[0, 1], edge=0.2)
    return kit


def lantern(d):
    """A barn lantern. Origin: the middle of its glass. The bail's top is 26 up."""
    kit = Kit(d, 73); n = (14, 8, 5)[d]
    kit.lathe((0, 0, -20), [(8.2, 0), (8.6, 0.8), (8.6, 5.6), (7.6, 7.4), (4.6, 8.6), (4.6, 10.4), (6.0, 10.6)] if d == 0 else [(8.4, 0), (8.4, 6), (5.5, 10.4)], n, "tin", [0.3, 0.44, 0.52, 0.6, 0.44, 0.5, 0.62] if d == 0 else 0.48, caps=(True, d > 0), repeat=0.5)
    kit.lathe((0, 0, 9.4), [(6.3, 0), (7.4, 0.8), (6.2, 3.2), (4.0, 4.8), (4.0, 8.0), (5.2, 8.4), (0.01, 10.6)] if d == 0 else [(6.8, 0), (4, 5), (4.2, 8), (0.01, 10.4)], n, "tin", [0.3, 0.6, 0.52, 0.42, 0.45, 0.66, 0.6] if d == 0 else 0.5, repeat=0.4)
    if d < 2:
        for s in (-1, 1):
            kit.bend([(0, s * 6.5, -13.2), (0, s * 9.6, -10.5), (0, s * 9.6, 9.5), (0, s * 6.4, 13.6), (0, s * 3.4, 14.6)] if d == 0 else [(0, s * 8, -13), (0, s * 9.4, 9), (0, s * 3.8, 14)], 0.8, 6 if d == 0 else 3, "tin", 0.6, caps=(False, False))
        kit.bend([np.array([0, np.cos(t) * 9.6, 9.0 + np.sin(t) * 17]) for t in np.linspace(0, np.pi, 11 if d == 0 else 6)], 0.32, 4 if d == 0 else 3, "T_Iron", 0.62, caps=(False, False))
    if d == 0:  # The guard wires cross in front of the glass.
        for z in (-3.5, 3.5):
            kit.bend([np.array([np.cos(t) * 7.7, np.sin(t) * 9.4, z]) for t in np.linspace(0, PI2, 15)], 0.22, 3, "T_Iron", 0.6, caps=(False, False))
    return kit


def lantern_glass(d):
    kit = Kit(d, 74); n = (14, 9, 6)[d]
    kit.lathe((0, 0, 0), [(4.8, -9.5), (5.9, -6.5), (6.5, -1), (6.2, 4), (5.0, 8), (4.9, 9.5)] if d == 0 else [(4.9, -9.5), (6.5, 0), (4.9, 9.5)], n, "glass", [0.5, 0.55, 0.6, 0.6, 0.5, 0.45] if d == 0 else 0.55, repeat=0.3)
    return kit


def hanging_lamp(d):
    """Over the table. Origin: the middle of its glass; its hook goes up 86 to the beam at z 318."""
    kit = Kit(d, 75); n = (18, 10, 6)[d]
    kit.lathe((0, 0, -31), [(0.01, 0), (2.4, 0.5), (7.2, 4), (8.8, 8.5), (8.0, 13), (4.2, 15.6), (3.2, 17.4), (4.6, 18.2), (4.8, 20.4)] if d == 0 else [(0.01, 0), (8, 5), (8, 12), (4, 17), (4.8, 20)], n, "brass", [0.3, 0.36, 0.46, 0.56, 0.62, 0.5, 0.42, 0.62, 0.66] if d == 0 else 0.5, repeat=0.5)
    # A tin shade, bright underneath.
    kit.lathe((0, 0, 8.5), [(18.5, 0), (18.3, 0.8), (11, 5.4), (5.2, 8.4), (5.0, 11)] if d == 0 else [(18.5, 0), (5, 9.5)], n, "tin", [0.72, 0.56, 0.44, 0.46, 0.5] if d == 0 else 0.46, repeat=0.6)
    kit.lathe((0, 0, 8.3), [(18.4, 0), (5.0, 8.0)], n, "cream", 0.62, repeat=0.5)
    under = len(kit.faces) - n
    for k in range(under, len(kit.faces)):  # Its lower face looks down.
        p, nn, uv, m, sh = kit.faces[k]; kit.faces[k] = (p, -nn, uv, m, sh)
    for s in (-1, 1):
        kit.bend([(0, s * 8.6, -21), (0, s * 13.2, -14), (0, s * 13.2, 11), (0, s * 1.2, 44)] if d < 2 else [(0, s * 12, -18), (0, s * 1, 44)], 0.42, (5, 3, 3)[d], "T_Iron", 0.58, caps=(False, False))
    kit.rod((0, 0, 43), (0, 0, 86), 0.55, 0.55, (6, 4, 3)[d], "T_Iron", 0.52)
    if d == 0:
        kit.lathe((0, 0, 42.4), [(1.6, 0), (1.6, 1.6)], 8, "T_Iron", 0.6, caps=(True, True))
        kit.lathe((0, 0, 20), [(5.6, 0), (7.4, 1.4), (5.2, 3), (0.01, 3.4)], 14, "tin", 0.56)
    return kit


def hanging_lamp_glass(d):
    kit = Kit(d, 76); n = (16, 9, 6)[d]
    kit.lathe((0, 0, 0), [(4.2, -11), (6.6, -8), (7.8, -4), (7.0, 0.5), (4.4, 4), (3.6, 8), (3.6, 11)] if d == 0 else [(4.4, -11), (7.8, -4), (3.7, 5), (3.6, 11)], n, "glass", [0.5, 0.58, 0.62, 0.6, 0.52, 0.45, 0.4] if d == 0 else 0.56, repeat=0.3)
    return kit


def shelf(d):
    """100 wide, 24 deep. Origin: against the wall (y 0, it stands out to -y), at the board's top. Seven books and a jar of pencils."""
    kit = Kit(d, 77); r = kit.r
    kit.beam((-50, -12, -1.3), (50, -12, -1.3), 24, 2.6, "T_Pine", shade=0.55)
    for x in (-36, 36):
        kit.board((x, 0, 0), Z, X, -Y, (-2.5, 2.5), -26, -2.6, 2.2, "T_Planks", segs=[0, 1])
        kit.beam((x, -1.5, -23), (x, -19, -4), 3, 4, "T_Planks", ends=(False, False))
    at = -34.0
    for k, (thick, high, deep, cloth) in enumerate(((3.6, 21, 14, "cloth1"), (2.6, 18.5, 12, "cloth4"), (4.6, 23, 15.5, "cloth2"), (3.0, 19, 13, "cloth3"), (2.2, 17, 11.5, "cloth4"), (4.0, 21.5, 14, "cloth1"), (3.0, 19.5, 13, "cloth2"))):
        kit.push(0, (at + (4.5 if k == 6 else 0), -15.5, 0), pitch=-13 if k == 6 else 0)
        kit.beam((0, 0, high / 2 + (0.6 if k == 6 else 0)), (thick, 0, high / 2 + (0.6 if k == 6 else 0)), deep, high, cloth, edge=0.45, shade=0.5)
        if d == 0:
            kit.beam((0.4, 0.5, high + 0.05), (thick - 0.4, 0.5, high + 0.05), deep - 1.4, 0.15, "page", edge=0, shade=0.55)
            for z in (high * 0.2, high * 0.8):
                kit.board((0, -deep / 2, z), X, Z, -Y, (-0.35, 0.35), 0.1, thick - 0.1, 0.12, "page", 0.35, segs=[0, 1], edge=0)
        kit.pop(); at += thick + 0.15
    if d < 2:
        kit.lathe((26, -12, 0), [(4.2, 0), (4.4, 0.6), (4.4, 9.6), (4.0, 10.4), (3.6, 10.2), (3.6, 7)], 12 if d == 0 else 7, "tin", [0.35, 0.5, 0.55, 0.7, 0.6, 0.2], caps=(True, False))
        for k in range(4 if d == 0 else 2):
            a = 1.4 * k; w = np.array([np.cos(a), np.sin(a), 0])
            kit.rod(np.array([26, -12, 5]) + w * 1.0, np.array([26, -12, 15 + k]) + w * 3.4, 0.38, 0.38, 5 if d == 0 else 3, "T_Pine", 0.6)
    return kit


def campfire(d):
    """No flames: those are the Fire System's. Ring 52 out, ash, five charred sticks leaning together."""
    kit = Kit(d, 78); r = kit.r
    for k in range(11):
        a = PI2 * k / 11; big = 21 + 5 * np.sin(k * 2.3)
        kit.push(np.degrees(a) + r.uniform(-20, 20), (np.cos(a) * 52, np.sin(a) * 52, 5.5))
        kit.stone((0, 0, 0), (big * 0.95, big * 1.28, big * 0.82), shade=0.27 + r.normal(0, 0.07), sides=((5, 9), (3, 6), (2, 4))[d])
        kit.pop()
    n = (14, 9, 6)[d]
    kit.lathe((0, 0, 0.4), [(46, 0), (34, 1.4), (18, 3.4), (0.01, 4.4)] if d == 0 else [(46, 0), (0.01, 4)], n, "ash", [0.3, 0.42, 0.52, 0.62] if d == 0 else 0.45)
    for k in range(5):
        a = np.radians(72 * k + 8); w = np.array([np.cos(a), np.sin(a), 0]); side = np.array([-w[1], w[0], 0])
        foot, tip = w * 37 + Z * 3.5, -w * 3 + side * 3 + Z * (27 + 2 * (k % 3))
        middle = foot + (tip - foot) * 0.45
        kit.rod(foot, middle, 4.6, 4.2, (8, 5, 3)[d], "T_Bark", [0.34, 0.05], cap_mat="T_LogEnd" if d < 2 else None, caps=(d < 2, False))
        kit.rod(middle, tip, 4.2, 2.6, (8, 5, 3)[d], "char", [0.45, 0.55], caps=(False, d < 2))
    if d == 0:
        for k in range(7):
            a, q = r.uniform(0, PI2), r.uniform(8, 32)
            kit.stone((np.cos(a) * q, np.sin(a) * q, 3.4), (r.uniform(4, 9), r.uniform(3, 6), 4), mat="char", shade=0.4, sides=(2, 5))
    return kit


def coil(d):
    """A coil of rope, 42 across."""
    kit = Kit(d, 79)
    turns, steps, sides = ((4, 16, 5), (3, 10, 4), (1, 7, 3))[d]
    rope = 1.5 if d < 2 else 4.5
    for k in range(turns):
        r, z = 18.5 - 1.6 * (k % 2), rope + k * (2.5 if d == 0 else 3.3)
        c = kit.r.normal(0, 0.8, 2)
        kit.bend([np.array([c[0] + np.cos(t) * r, c[1] + np.sin(t) * r * 0.96, z + 0.5 * np.sin(3 * t + k)]) for t in np.linspace(0, PI2, steps + 1)], rope, sides, "rope", 0.44 + 0.05 * k, caps=(False, False))
    if d < 2:
        kit.bend([(16, 6, 9), (22, 1, 6), (25, -7, 1.6), (21, -16, 1.5)], 1.5, sides, "rope", 0.55)
    return kit


def bucket(d):
    """30 across the top, 28 high, staves and two hoops, its bail down."""
    kit = Kit(d, 80); n = (16, 10, 6)[d]
    kit.lathe((0, 0, 0), [(12, 0), (12.2, 0.5), (15, 28), (13.8, 28), (11.6, 3)] if d < 2 else [(12, 0), (15, 28), (11.6, 3)], n, "T_Planks", [0.4, 0.46, 0.62, 0.56, 0.2] if d < 2 else 0.5, caps=(True, True), smooth=False)
    for z in (5, 22) if d < 2 else (20,):
        r = 12.2 + 2.8 * z / 28
        kit.lathe((0, 0, z), [(r + 0.1, -1.4), (r + 0.8, -1.2), (r + 0.95, 1.2), (r + 0.3, 1.4)] if d == 0 else [(r + 0.6, -1.4), (r + 0.8, 1.4)], n, "T_Iron", 0.56)
    if d < 2:
        kit.bend([np.array([np.cos(t) * 15.3, -np.sin(t) * 15.8, 25.5 - np.sin(t) * 3]) for t in np.linspace(0, np.pi, 11 if d == 0 else 6)], 0.4, 4 if d == 0 else 3, "T_Iron", 0.6, caps=(False, False))
    return kit


# --- logs: big plain surfaces, so they wear the tiling bark --------------------------------------------------------------

def log(kit, a, b, ra, rb, sides, rings, wobble=0.05, ends="T_LogEnd", mat="T_Bark", shade=0.5):
    """A lumpy log: its ends are sawn or split flat."""
    r = kit.r
    a, b = np.asarray(a, float), np.asarray(b, float); axis = unit(b - a); long = np.linalg.norm(b - a)
    U = unit(np.cross(axis, X if abs(axis[0]) < 0.9 else Y)); V = np.cross(axis, U)
    bump = 1 + (r.normal(0, wobble, (rings + 1, sides)) if kit.detail == 0 else np.zeros((rings + 1, sides)))
    way = [U * np.cos(PI2 * k / sides) + V * np.sin(PI2 * k / sides) for k in range(sides)]
    grid = [[a + axis * long * i / rings + way[k] * (ra + (rb - ra) * i / rings) * bump[i, k] for k in range(sides)] for i in range(rings + 1)]
    slide, turns = r.random(2), max(1, round(PI2 * ra / 110))
    for i in range(rings):
        for k in range(sides):
            q = (k + 1) % sides
            kit.face([grid[i][k], grid[i][q], grid[i + 1][q], grid[i + 1][k]], [way[k], way[q], way[q], way[k]],
                [(slide[0] + turns * 0.5 * k / sides, slide[1] + long * i / rings / 200), (slide[0] + turns * 0.5 * (k + 1) / sides, slide[1] + long * i / rings / 200), (slide[0] + turns * 0.5 * (k + 1) / sides, slide[1] + long * (i + 1) / rings / 200), (slide[0] + turns * 0.5 * k / sides, slide[1] + long * (i + 1) / rings / 200)],
                mat, [shade + 0.10 * way[m][2] for m in (k, q, q, k)])
    for i, s in ((0, -1), (rings, 1)):
        cell = r.integers(4)
        kit.face(grid[i], axis * s, [((cell % 2) / 2 + 0.25 + 0.235 * np.cos(PI2 * k / sides), (cell // 2) / 2 + 0.25 + 0.235 * np.sin(PI2 * k / sides)) for k in range(sides)], ends, 0.55)


def log_seat(d):
    kit = Kit(d, 81)
    log(kit, (0, 0, -2), (0, 0, 40), 19, 17.4, (14, 9, 6)[d], (3, 1, 1)[d], 0.035)
    return kit


def fallen_log(d):
    """640 long, 54 thick, lying along x: bark, snapped boughs, a sawn end and a torn one."""
    kit = Kit(d, 82)
    log(kit, (-320, 0, 26), (320, 0, 25), 27, 23, (14, 9, 6)[d], (9, 3, 1)[d], 0.045)
    if d < 2:
        for x, y, z, long, r in ((-150, -0.6, 0.8, 46, 6.5), (40, 0.7, 0.72, 62, 7), (150, -0.2, 1, 34, 5), (235, 0.9, 0.3, 40, 5)):
            w = unit(np.array([0.35, y, z]))
            log(kit, np.array([x, 0, 26]) + w * 18, np.array([x, 0, 26]) + w * (26 + long), r, r * 0.6, 7 if d == 0 else 4, 2 if d == 0 else 1, 0.06)
    return kit


def heap(kit, rows, long, radius, sides, along=X, spread=0.0, mat="T_Bark"):
    across = np.cross(Z, along)
    for level, count in enumerate(rows):
        for k in range(count):
            r = radius * kit.r.uniform(0.84, 1.1)
            c = across * ((k - (count - 1) / 2) * radius * 2.05) + Z * (radius + level * radius * 1.76)
            slip, turn = kit.r.uniform(-1, 1) * spread, kit.r.uniform(-1, 1) * spread * 0.4
            log(kit, c - along * (long / 2 + slip) + across * turn, c + along * (long / 2 - slip) - across * turn, r, r * 0.93, sides, 1, 0.05, mat=mat)


def log_pile(d):
    """Six logs, 180 long."""
    kit = Kit(d, 83)
    heap(kit, (3, 2, 1), 180, 13, (10, 6, 4)[d], spread=7)
    return kit


def wood_stack(d):
    """Split stove wood between two posts: 180 x 42 x 105."""
    kit = Kit(d, 84); r = kit.r
    for x in (-92, 92):
        buildings.split_post(kit, x, 0, -20, 112, 8)
    if d == 2:
        kit.beam((-86, 0, 51), (86, 0, 51), 38, 102, "T_LogEnd"); kit.panel((0, 0, 102.4), X, Y, Z, -86, 86, -19, 19, "T_Bark"); return kit
    kit.beam((-86, 0, 50), (86, 0, 50), 28, 96, "T_Bark", shade=0.0, edge=0)  # The dark between the pieces.
    size = 11.5 if d == 0 else 21
    z = 0.0
    while z < 100:
        x = -86.0
        while x < 84:
            w = size * r.uniform(0.75, 1.25); w = min(w, 88 - x); h = size * r.uniform(0.85, 1.05)
            long = 19 + r.uniform(-2.5, 2)
            cx, cz = x + w / 2, z + size / 2
            kind = r.integers(3) if d == 0 else 0
            corners = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)] if kind else [(-w / 2, -h / 2), (w / 2, -h / 2), (w * 0.12, h / 2)] if d == 0 else [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]
            if kind == 0 and r.random() < 0.5:
                corners = [(a, -b) for a, b in corners][::-1]
            cell = r.integers(4)
            for s in (-1, 1):
                kit.face([(cx + a, s * long, cz + b) for a, b in corners], Y * s, [((cell % 2) / 2 + 0.25 + a / w * 0.3, (cell // 2) / 2 + 0.25 + b / h * 0.3) for a, b in corners], "T_LogEnd", 0.5 + r.normal(0, 0.12))
            for (a0, b0), (a1, b1) in zip(corners, corners[1:] + corners[:1]):
                n = unit(np.array([b1 - b0, 0, -(a1 - a0)]));
                if n[2] < 0.2 and cz < 95:
                    continue
                bark = r.random() < 0.5; q = r.random()
                kit.face([(cx + a0, -long, cz + b0), (cx + a1, -long, cz + b1), (cx + a1, long, cz + b1), (cx + a0, long, cz + b0)], n if n[2] > 0 else -n, [(q, 0), (q + w / 200, 0), (q + w / 200, 0.19), (q, 0.19)] if bark else [(q, 0.02), (q, 0.08), (q + 0.19, 0.08), (q + 0.19, 0.02)], "T_Bark" if bark else "T_Pine", 0.5)
            x += w + 0.4
        z += size
    return kit


# --- sheets --------------------------------------------------------------------------------------------------------------

# name: (maker, how finely it is painted, how fine its paint's own marks are, origin, size, what it replaces, extras)
SHEETS = {
    "A": {
        "SM_Table": (table, 1.0, 1.0, "floor, middle; the short leg is at (+80, +31)", [180, 80, 75.5], "Table"),
        "SM_Stool": (stool, 1.15, 1.0, "floor, middle", [34, 34, 42], "stools in SupperThings"),
        "SM_CoffeePot": (coffee_pot, 2.2, 2.5, "its foot, middle", [36, 19, 23], "the pot on the stove; place at StoveAt + (-10, 8, 90)"),
        "SM_StewPot": (stew_pot, 1.8, 2.0, "its foot, middle", [33, 33, 31], "SupperThings' pot; place at (0, 0, 75.5)"),
        "SM_Bowl": (bowl, 2.4, 3.0, "its foot, middle", [18, 18, 5], "SupperThings' plates; z 75.5"),
        "SM_Cup": (cup, 2.6, 3.0, "its foot, middle; handle to +x", [10, 8, 9], "SupperThings' cups; z 75.5"),
        "SM_CalendarPage": (calendar_page, 2.1, 1.0, "middle; back to the wall at +y, face to -y", [47, 3, 64], "calendar and its lines; place at FPlaces::Calendar + (0, 7, 0)"),
        "SM_Lantern": (lantern, 1.7, 2.5, "middle of its glass", [18, 20, 47], "Lantern's cone and cap; place at At"),
        "SM_LanternGlass": (lantern_glass, 1.5, 2.0, "middle", [13, 13, 19], "Lantern's glass; place at At"),
        "SM_HangingLamp": (hanging_lamp, 1.5, 2.0, "middle of its glass", [37, 37, 117], "Lamp; place at (0, 0, 232) in Lamp"),
        "SM_HangingLampGlass": (hanging_lamp_glass, 1.5, 2.0, "middle", [16, 16, 22], "Lamp's glass; place at (0, 0, 232) in Lamp"),
        "SM_Shelf": (shelf, 1.3, 1.6, "against the wall (it stands out to -y), top of the board", [100, 24, 49], "nothing: new"),
    },
    "B": {
        "SM_Stove": (stove, 1.1, 1.3, "floor, middle; door to +y", [70, 72, 95], "stove; at FPlaces::StoveAt"),
        "SM_StovePipe": (stove_pipe, 0.7, 1.0, "its foot, middle", [27, 27, 363], "stove pipe; place at StoveAt + (15, 0, 90). It goes up through the new roof"),
        "SM_Crate": (crate, 1.0, 1.0, "floor, middle", [62, 47, 41], "nothing now: Archie's crate"),
        "SM_Barrel": (barrel, 1.0, 1.0, "floor, middle", [57, 57, 84], "nothing: new"),
        "SM_Bedroll": (bedroll, 0.9, 1.6, "floor, middle; head to +y", [82, 190, 22], "bedroll; at FPlaces::Bedroll"),
        "SM_Campfire": (campfire, 1.1, 1.3, "ground, middle", [132, 132, 32], "ATNWKGreyboxFire's stones, ash and sticks; at FPlaces::Fire"),
        "SM_Coil": (coil, 1.4, 3.0, "floor, middle", [46, 40, 13], "nothing: new"),
        "SM_Bucket": (bucket, 1.3, 1.0, "floor, middle", [32, 32, 29], "nothing: new"),
    },
}
SM_ = {
    "SM_LogSeat": (log_seat, "ground, middle", [38, 38, 40], "the fire's seats (FireSeat, Fire + (-150, 85), Fire + (120, 125)); z 0"),
    "SM_FallenLog": (fallen_log, "ground, middle; lies along x", [640, 90, 100], "Log; also Sunday Pool's log at x scale 0.52, y and z 0.88"),
    "SM_LogPile": (log_pile, "ground, middle; logs along x", [195, 80, 70], "nothing: new"),
    "SM_WoodStack": (wood_stack, "ground, middle; faces to +-y", [192, 42, 112], "nothing: new"),
}


def edges_of(kit):
    """For each face, how each of its edges turns: 1 an outer corner, -1 an inner one, 0 flat or open."""
    key = lambda p: tuple(np.round(p, 1))
    owners = {}
    for index, (pts, ns, *_r) in enumerate(kit.faces):
        n = unit(ns.mean(axis=0))
        for i in range(len(pts)):
            owners.setdefault(frozenset((key(pts[i]), key(pts[(i + 1) % len(pts)]))), []).append((index, n, pts.mean(axis=0)))
    out = []
    for index, (pts, ns, *_r) in enumerate(kit.faces):
        n = unit(ns.mean(axis=0)); own = []
        for i in range(len(pts)):
            a = pts[i]; mark = 0
            for other, m, c in owners[frozenset((key(a), key(pts[(i + 1) % len(pts)])))]:
                if other != index and n @ m < 0.8:
                    mark = 1 if (c - a) @ n < 0 else -1
            own.append(mark)
        out.append(own)
    return out


def flat_mesh(name, faces):
    """Points shared between faces, so the unwrap sees one surface. Corner order is kept."""
    index, points, polys = {}, [], []
    for pts in faces:
        ids = []
        for p in pts:
            k = tuple(np.round(p, 2))
            if k not in index:
                index[k] = len(points); points.append(tuple(p))
            ids.append(index[k])
        polys.append(ids)
    mesh = bpy.data.meshes.new(name); mesh.from_pydata(points, [], polys)
    return mesh


# Things that hang or are fitted to others: no floor under them to shade their feet.
HUNG = {"SM_CalendarPage", "SM_Shelf", "SM_HangingLamp", "SM_HangingLampGlass", "SM_Lantern", "SM_LanternGlass"}


def paint_sheet(letter, colours, topic="props"):
    """Paints and writes one sheet. A name that starts with _ is painted but not written: it is a piece of something put together
    later from what this returns, {(name, detail): its kit, wearing the sheet}."""
    props = SHEETS[letter]
    texture = "T_Props" + letter
    buildings.fresh()
    parts = []  # (name, detail, kit, corner light)
    for name, (maker, fine, grain, *_r) in props.items():
        for d in range(3):
            kit = maker(d)
            for k, (pts, ns, uv, mat, sh) in enumerate(kit.faces):  # Two points on one spot make no face.
                keep = [i for i in range(len(pts)) if np.linalg.norm(pts[i] - pts[i - 1]) > 0.02]
                kit.faces[k] = (pts[keep], ns[keep], uv[keep], mat, sh[keep])
            kit.faces = [f for f in kit.faces if len(f[0]) > 2]
            hung = name in HUNG
            size = max(f[0].max() for f in kit.faces) - min(f[0].min() for f in kit.faces)
            parts.append((name, d, kit, buildings.light(kit, rays=20, reach=float(np.clip(size * 0.45, 7, 45)), ground=not hung, dark=0.25)))
    # One unwrap for the whole sheet, the farther levels at half and a fifth of the size.
    faces, at = [], 0.0
    for name, d, kit, _ in parts:
        fine = props[name][1] * (1.0, 0.5, 0.22)[d]
        for pts, *_r in kit.faces:
            faces.append(pts * fine + X * at)
        at += 900
    mesh = flat_mesh("Sheet", faces); mesh.uv_layers.new(name="UV")
    thing = bpy.data.objects.new("Sheet", mesh); bpy.context.scene.collection.objects.link(thing)
    bpy.context.view_layer.objects.active = thing; thing.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(50), island_margin=0.0016, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="ADD", margin=0.0012, shape_method="AABB")
    bpy.ops.object.mode_set(mode="OBJECT")
    uv = np.empty(len(mesh.loops) * 2, dtype=np.float32); mesh.uv_layers.active.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
    starts = [p.loop_start for p in mesh.polygons]
    if len(starts) != len(faces):
        raise RuntimeError("the unwrap lost faces")

    picture = np.zeros((SIDE, SIDE, 3), dtype=np.float32); filled = np.zeros((SIDE, SIDE), dtype=bool)
    index = 0
    laid = {}
    for name, d, kit, lit in parts:
        grain = props[name][2]
        turns = edges_of(kit) if d < 2 else None
        own_uv = []
        for k, (pts, ns, tile, mat, shades) in enumerate(kit.faces):
            corner = uv[starts[index]:starts[index] + len(pts)]; index += 1
            own_uv.append(corner)
            px = corner * SIDE
            source = colours[mat]; h, w = source.shape[:2]
            rate = 1.0 if mat in WHOLE or mat in buildings.STRIPS or mat == "T_LogEnd" else grain
            for i in range(1, len(pts) - 1):
                ids = [0, i, i + 1]; a, b, c = px[ids]
                x0, y0 = np.maximum(np.floor(px[ids].min(axis=0)).astype(int) - 1, 0); x1, y1 = np.minimum(np.ceil(px[ids].max(axis=0)).astype(int) + 1, SIDE)
                area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
                if abs(area) < 1e-6 or x1 <= x0 or y1 <= y0:
                    continue
                gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
                wb = ((gx - a[0]) * (c[1] - a[1]) - (gy - a[1]) * (c[0] - a[0])) / area
                wc = ((b[0] - a[0]) * (gy - a[1]) - (b[1] - a[1]) * (gx - a[0])) / area
                wa = 1 - wb - wc
                slack = 0.9 / max(np.sqrt(abs(area)), 0.7)
                inside = (wa > -slack) & (wb > -slack) & (wc > -slack)
                if not inside.any():
                    continue
                weight = np.clip(np.stack([wa, wb, wc], axis=-1)[inside], 0, 1); weight /= weight.sum(axis=1, keepdims=True)
                t = weight @ tile[ids] * rate
                tx, ty = t[:, 0] * w - 0.5, t[:, 1] * h - 0.5
                fx, fy = np.floor(tx).astype(int), np.floor(ty).astype(int); rx, ry = (tx - fx)[:, None], (ty - fy)[:, None]
                pick = lambda ix, iy: source[iy % h, ix % w]
                colour = (pick(fx, fy) * (1 - rx) + pick(fx + 1, fy) * rx) * (1 - ry) + (pick(fx, fy + 1) * (1 - rx) + pick(fx + 1, fy + 1) * rx) * ry
                reach = np.clip(weight @ np.asarray(lit[k])[ids], 0, 1)[:, None]
                tone = weight @ shades[ids]
                spot = weight @ pts[ids]
                if turns:
                    for e, turn in enumerate(turns[k]):
                        if turn:
                            p, q = pts[e], pts[(e + 1) % len(pts)]; way = unit(q - p)
                            away = np.linalg.norm(np.cross(spot - p, way), axis=1) * props[name][1]
                            tone = tone + (0.22 * np.exp(-(away / 0.7) ** 2) if turn > 0 else -0.30 * np.exp(-away / 1.6))
                colour = colour * (np.array([0.40, 0.44, 0.50]) + (np.array([1.05, 1.02, 0.96]) - np.array([0.40, 0.44, 0.50])) * reach)
                colour = colour * (0.70 + 0.62 * np.clip(tone, 0, 1.1))[:, None]
                picture[y0:y1, x0:x1][inside] = colour; filled[y0:y1, x0:x1][inside] = True
        laid[(name, d)] = own_uv
    share = filled.mean()
    known = filled.copy()
    for _ in range(6):
        total = np.zeros_like(picture); hits = np.zeros((SIDE, SIDE), dtype=np.float32)
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            near = np.roll(known, way, axis); total += np.roll(picture, way, axis) * near[..., None]; hits += near
        new = ~known & (hits > 0); picture[new] = total[new] / hits[new][:, None]; known |= new
    picture[~known] = picture[filled].mean(axis=0)
    paint.save(texture, picture)
    print(f"sheet {letter}: {share:.0%} painted", flush=True)

    entries = []
    counts = {}
    for name, d, kit, lit in parts:
        kit.faces = [(pts, ns, own, texture, sh) for (pts, ns, _t, _m, sh), own in zip(kit.faces, laid[(name, d)])]
        kit.lit = lit
        if name.startswith("_"):
            continue
        count, low, high = buildings.write(name, d, kit, lit, [texture])
        counts.setdefault(name, []).append(count)
        if d == 0:
            _maker, _f, _g, origin, size, replaces = props[name]
            entries.append({"mesh": name, "kind": "static", "surface": "painted", "texture": texture, "origin": origin, "size": size, "replaces": replaces, "min": [round(float(v), 1) for v in low], "max": [round(float(v), 1) for v in high], "triangles": counts[name]})
    for e in entries:
        print("built", e["mesh"], e["triangles"], e["min"], e["max"])
    buildings.record(topic, entries)
    return {(name, d): kit for name, d, kit, _ in parts}


def plain(names):
    entries = []
    for name in names:
        maker, origin, size, replaces = SM_[name]
        buildings.fresh()
        kits = [maker(d) for d in range(3)]; mats = sorted({f[3] for k in kits for f in k.faces}); counts = []
        for d, kit in enumerate(kits):
            count, a, b = buildings.write(name, d, kit, buildings.light(kit, rays=20, reach=60.0), mats); counts.append(count)
            if d == 0:
                low, high = a, b
        print("built", name, counts, np.round(low, 1), np.round(high, 1), mats, flush=True)
        entries.append({"mesh": name, "kind": "static", "surface": "tiled", "materials": mats, "origin": origin, "size": size, "replaces": replaces, "min": [round(float(v), 1) for v in low], "max": [round(float(v), 1) for v in high], "triangles": counts})
    buildings.record("props", entries)


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    letters = [k for k, own in SHEETS.items() if not wanted or k in wanted or set(own) & set(wanted)]
    if letters:
        mixed = paints()
        for letter in letters:
            paint_sheet(letter, mixed)
    plain([n for n in SM_ if not wanted or n in wanted])
