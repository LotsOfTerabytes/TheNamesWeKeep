"""Paints the plant sheet: every tree, bush and tuft in the valley shares this one picture, so each plant is one draw.

A 4 x 4 sheet of 512-pixel cells, row 0 at the bottom:
  row 0  pine sprays, four          row 1  aspen leaf sprays, four
  row 2  grass tufts, four          row 3  scrub, two; then bark strips (pine, aspen)
blender -b --factory-startup -P art/blender/leaves.py
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import numpy as np
import paint

CELL = 512
sheet = np.zeros((CELL * 4, CELL * 4, 3), dtype=np.float32)
cover = np.zeros((CELL * 4, CELL * 4), dtype=np.float32)
C = lambda r, g, b: np.array([r, g, b], dtype=np.float32) / 255.0


class Cell:
    """One picture. x runs 0 to 1 across, y 0 to 1 up; the plant grows from the bottom middle."""

    def __init__(self, column, row, base):
        self.colour = np.tile(np.asarray(base, dtype=np.float32), (CELL, CELL, 1))
        self.alpha = np.zeros((CELL, CELL), dtype=np.float32)
        self.place = (row * CELL, column * CELL)

    def dab(self, start, end, wide0, wide1, colour, strength=1.0):
        """A tapering stroke, one brush mark."""
        a, b = np.array(start) * CELL, np.array(end) * CELL
        w0, w1 = wide0 * CELL, wide1 * CELL
        pad = max(w0, w1) + 2
        x0, x1 = int(max(0, min(a[0], b[0]) - pad)), int(min(CELL, max(a[0], b[0]) + pad + 1))
        y0, y1 = int(max(0, min(a[1], b[1]) - pad)), int(min(CELL, max(a[1], b[1]) + pad + 1))
        if x1 <= x0 or y1 <= y0:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32) + 0.5
        d = b - a
        t = np.clip(((xx - a[0]) * d[0] + (yy - a[1]) * d[1]) / max(float(d @ d), 1e-3), 0, 1)
        gap = np.hypot(xx - a[0] - t * d[0], yy - a[1] - t * d[1])
        ink = np.clip(w0 + (w1 - w0) * t - gap + 0.5, 0, 1) * strength
        part = self.colour[y0:y1, x0:x1]
        shade = np.asarray(colour, dtype=np.float32) * (0.92 + 0.16 * t)[:, :, None]  # A stroke lightens as it goes.
        part += (shade - part) * ink[:, :, None]
        self.alpha[y0:y1, x0:x1] = np.maximum(self.alpha[y0:y1, x0:x1], ink)

    def done(self):
        # Clear of its own border, or a neighbour's edge shows when the picture is drawn small.
        margin = np.minimum(np.arange(CELL), np.arange(CELL)[::-1])
        fade = np.clip((margin - 4) / 4.0, 0, 1)
        self.alpha *= fade[None, :] * np.where(np.arange(CELL) < CELL / 2, 1, fade)[:, None]
        y, x = self.place
        sheet[y:y + CELL, x:x + CELL] = self.colour
        cover[y:y + CELL, x:x + CELL] = self.alpha


def mix(colours, t):
    colours = np.array(colours)
    at = np.clip(t, 0, 1) * (len(colours) - 1)
    low = min(int(at), len(colours) - 2)
    return colours[low] + (colours[low + 1] - colours[low]) * (at - low)


PINE = [C(38, 58, 48), C(62, 90, 60), C(98, 124, 72), C(146, 160, 92)]
for column in range(4):
    r = np.random.default_rng(10 + column)
    cell = Cell(column, 0, C(58, 82, 56))
    # A bough: a stem that sags, side twigs, and needles laid on in clumps from the dark underside up.
    bend = r.uniform(-0.05, 0.05)
    stem = lambda t: np.array([0.5 + bend * np.sin(t * 3.0), 0.01 + 0.95 * t])
    twigs = []
    for t in np.linspace(0.04, 0.97, 21):
        for side in (-1, 1):
            long = (0.44 * (1 - t) ** 0.72 + 0.06) * r.uniform(0.78, 1.08)
            root = stem(t)
            tip = root + np.array([side * long * 0.90, long * r.uniform(0.38, 0.62)])
            twigs.append((root, tip))
    for layer in range(3):
        for root, tip in twigs:
            along = tip - root
            for s in np.linspace(0.05, 1.0, int(5 + 24 * np.hypot(*along))):
                at = root + along * s + r.normal(0, 0.007, 2)
                for _ in range(2):
                    turn = np.arctan2(along[1], along[0]) + r.normal(0, 0.62)
                    size = r.uniform(0.038, 0.068) * (1.15 - 0.25 * s)
                    end = at + np.array([np.cos(turn), np.sin(turn)]) * size
                    tone = 0.08 + 0.27 * layer + 0.24 * s + r.normal(0, 0.09)
                    cell.dab(at + [0, 0.006 * layer], end + [0, 0.006 * layer], 0.0066, 0.0024, mix(PINE, tone))
        if layer == 0:
            for t in np.linspace(0, 0.85, 14):
                cell.dab(stem(t), stem(t + 0.07), 0.011 * (1 - t) + 0.003, 0.011 * (0.93 - t) + 0.003, C(70, 52, 40))
    cell.done()

ASPEN = [C(62, 80, 46), C(92, 110, 58), C(124, 138, 74), C(160, 166, 100)]
for column in range(4):
    r = np.random.default_rng(30 + column)
    cell = Cell(column, 1, C(118, 136, 60))
    twigs = [(np.array([0.5, 0.0]), np.array([0.5 + r.uniform(-0.06, 0.06), 0.55]))]
    for t in np.linspace(0.12, 0.95, 9):
        root = twigs[0][0] + (twigs[0][1] - twigs[0][0]) * t
        turn = np.pi / 2 + r.uniform(0.35, 1.15) * (1 if r.random() < 0.5 else -1)
        twigs.append((root, root + np.array([np.cos(turn), np.sin(turn)]) * r.uniform(0.24, 0.40)))
    for root, tip in twigs:
        cell.dab(root, tip, 0.008, 0.003, C(146, 136, 112))
    for layer in range(3):
        for root, tip in twigs:
            for _ in range(17):
                at = root + (tip - root) * r.uniform(0.25, 1.1) + r.normal(0, 0.052, 2)
                turn = r.uniform(0, 2 * np.pi)
                size = r.uniform(0.016, 0.030)
                tone = 0.05 + 0.28 * layer + 0.35 * at[1] + r.normal(0, 0.10)
                cell.dab(at, at + np.array([np.cos(turn), np.sin(turn)]) * size, size * 0.72, size * 0.42, mix(ASPEN, tone))
    cell.done()

GRASS = [[C(60, 70, 42), C(92, 100, 58), C(126, 128, 78), C(164, 158, 106)],
         [C(80, 72, 48), C(118, 106, 70), C(152, 138, 94), C(186, 172, 126)]]
for column in range(4):
    r = np.random.default_rng(50 + column)
    colours = GRASS[column // 2]
    cell = Cell(column, 2, colours[1])
    for blade in range(74 if column % 2 == 0 else 46):
        foot = np.array([0.5 + np.clip(r.normal(0, 0.15), -0.42, 0.42), 0.0])
        tall = r.uniform(0.40, 0.95) * (1 - 0.8 * abs(foot[0] - 0.5))
        lean = (foot[0] - 0.5) * 0.9 + r.normal(0, 0.10)
        wide = r.uniform(0.006, 0.011)
        shade = r.uniform(-0.12, 0.16)
        old = foot
        for step in range(1, 7):
            t = step / 6
            new = foot + np.array([lean * t ** 1.8, tall * (t - 0.10 * t ** 3)])
            cell.dab(old, new, wide * (1.02 - t * 0.85 + 0.14), wide * (1.02 - t * 0.85), mix(colours, t * 0.85 + shade))
            old = new
        if column % 2 and blade % 3 == 0:  # Seed heads.
            for seed in range(7):
                at = old + np.array([r.normal(0, 0.006), -seed * 0.012])
                cell.dab(at, at + np.array([lean * 0.03, 0.018]), 0.0055, 0.003, mix(colours, 0.95))
    cell.done()

SAGE = [C(62, 70, 54), C(98, 106, 80), C(136, 142, 110), C(176, 176, 144)]
for column in range(2):
    r = np.random.default_rng(70 + column)
    cell = Cell(column, 3, C(104, 110, 84))
    for stick in range(13):
        turn = np.pi / 2 + r.uniform(-1.05, 1.05)
        cell.dab([0.5, 0.0], 0.5 * np.array([1, 0]) + np.array([np.cos(turn), np.sin(turn)]) * r.uniform(0.3, 0.6), 0.010, 0.004, C(82, 66, 52))
    for layer in range(3):
        for _ in range(430):
            turn = np.pi / 2 + np.clip(r.normal(0, 0.62), -1.35, 1.35)
            out = r.uniform(0.16, 0.86) ** 0.75 * (0.80 - 0.18 * abs(turn - np.pi / 2))
            at = np.array([0.5 + np.cos(turn) * out * 0.72, np.sin(turn) * out + 0.02])
            way = turn + r.normal(0, 0.5)
            size = r.uniform(0.016, 0.034)
            tone = 0.05 + 0.26 * layer + 0.40 * at[1] + r.normal(0, 0.1)
            cell.dab(at, at + np.array([np.cos(way), np.sin(way)]) * size, 0.0072, 0.003, mix(SAGE, tone))
    cell.done()

# Bark strips. They repeat up the trunk, one cell to a length.
bark = paint.load("pine_bark_Diffuse.jpg", CELL)
bark = paint.palette(paint.brush(bark, 5), np.array([(44, 33, 28), (84, 62, 48), (122, 92, 70), (160, 130, 102)]), 0.3)
sheet[CELL * 3:, CELL * 2:CELL * 3] = bark
cover[CELL * 3:, CELL * 2:CELL * 3] = 1
pale = np.array([(150, 140, 120), (190, 182, 162), (214, 208, 190), (232, 228, 212)])
smudge = np.repeat(paint.noise((CELL, CELL), 22, 4)[:, :, None], 3, axis=2) * 0.1 + 0.5
sheet[CELL * 3:, CELL * 3:] = paint.palette(smudge, pale, 0)
cover[CELL * 3:, CELL * 3:] = 1
r = np.random.default_rng(90)
for _ in range(46):  # The dark eyes and scars of an aspen.
    y, x, wide, high = r.integers(20, CELL - 20), r.integers(0, CELL), r.uniform(8, 46), r.uniform(2, 7)
    yy, xx = np.mgrid[0:CELL, 0:CELL].astype(np.float32)
    ink = np.clip(1.4 - np.hypot((xx - x) / wide, (yy - y) / high), 0, 1)[:, :, None] * 0.85
    part = sheet[CELL * 3:, CELL * 3:]
    part += (C(58, 50, 44) - part) * ink

# Colour carries on past every edge, so nothing pale rings the leaves when they are drawn small.
paint.save("T_Plants", paint.shrink(sheet, 2048), paint.shrink(cover, 2048))
