"""Builds Mercy, Riggs Station and the valley's buildings, board by board, and paints the tiling textures they wear.

blender -b --factory-startup -P art/blender/buildings.py -- [textures | SM_Name ...]      (nothing named: everything)

Everything here is written in Unreal's own axes (cm, x forward, y to the right, z up), so the numbers match the C++ that
places each piece; write() turns y over on the way out. props.py builds its things from the same boards.
Vertex colour "Light": R how much light reaches the point, B the board's own shade (0.5 neutral, worn edges above it).
"""
import json
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import paint

MESHES = os.path.join(paint.OUT, "meshes")
MANIFEST = os.path.join(paint.ROOT, "art", "manifest")
REPEAT = 200.0  # Centimetres to one repeat of a tiling texture.


# --- textures ------------------------------------------------------------------------------------------------------

def streaks(shape, along, across, seed):
    """Noise drawn out along u, tiling; mean 0, spread 1. Sizes in pixels."""
    field = np.random.default_rng(seed).standard_normal(shape).astype(np.float32)
    y, x = paint._offsets(shape)
    kernel = np.exp(-(x * x / (2 * along * along) + y * y / (2 * across * across)))
    field = paint._convolve(field, np.fft.rfft2(kernel / kernel.sum()))
    return (field - field.mean()) / field.std()


def ramp(value, stops):
    stops = np.array(stops, dtype=np.float32) / 255.0
    at = np.clip(value, 0, 1) * (len(stops) - 1)
    low = np.clip(at.astype(int), 0, len(stops) - 2)
    part = (at - low)[..., None]
    return stops[low] * (1 - part) + stops[low + 1] * part


def drift(shape, seed, much=1.0):
    return paint.noise(shape, 7, seed)[:, :, None] * np.array([0.014, 0.003, -0.014]) * much


def wood(seed, stops, tones, contrast=1.0, knots=9, n=1024, strips=8):
    """Eight boards side by side, grain along u, each with its own cut of tree. Returns colour, height and the plain value."""
    r = np.random.default_rng(seed)
    y, x = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
    tall = n // strips
    warp, warp2 = streaks((n, n), 150, 10, seed + 1), streaks((n, n), 60, 22, seed + 2)
    field = np.zeros((n, n), dtype=np.float32)
    dark = np.zeros((n, n), dtype=np.float32)
    lift = np.zeros((n, n), dtype=np.float32)
    for k in range(strips):
        rows = slice(k * tall, (k + 1) * tall)
        yl = (y[rows] - k * tall) / tall
        xx = x[rows]
        if r.random() < 0.6:  # Cut through the heart: long nested arches.
            f = ((yl - r.uniform(0.35, 0.65)) * r.uniform(3.0, 4.2)) ** 2 + r.uniform(0.6, 1.5) * (1 - np.cos(2 * np.pi * (xx / n + r.random())))
        else:  # Cut from the side: straight grain.
            f = yl * r.uniform(4, 7) + 0.25 * np.sin(2 * np.pi * (xx / n + r.random()))
        lift[rows] = tones[k]
        field[rows] = f
    for _ in range(knots):
        kx, k, ky, size = r.uniform(0, n), r.integers(0, strips), r.uniform(0.25, 0.75), r.uniform(4, 9)
        cy = (k + ky) * tall
        dx = np.abs(x - kx); dx = np.minimum(dx, n - dx)
        d = np.sqrt((dx * 0.55) ** 2 + (y - cy) ** 2) / size
        own = (y // tall) == k
        field += own * 1.6 * np.exp(-(d / 2.6) ** 2)
        dark += own * paint.smooth(1.45, 0.7, d) * 0.9
    rings = np.sin(2 * np.pi * (field * 1.15 + warp * 0.10 + warp2 * 0.08))
    rings = np.where(rings > 0, np.abs(rings) ** 0.7, -np.abs(rings) ** 1.5)
    value = 0.52 + lift + contrast * (0.085 * rings + 0.05 * streaks((n, n), 80, 1.3, seed + 3) + 0.055 * streaks((n, n), 220, 18, seed + 4)) - 0.36 * dark
    yl = (y % tall) / tall
    colour = paint.brush(ramp(value, stops), 5)
    colour = 0.7 * colour + 0.3 * paint.brush(ramp(value, stops), 3)
    # A painter's light on each upper edge, shade under the lower one.
    edge = np.minimum(yl, 1 - yl) * tall
    colour += (paint.smooth(9, 2, (1 - yl) * tall) * 0.05 - paint.smooth(10, 2, yl * tall) * 0.05)[:, :, None]
    colour *= (0.30 + 0.70 * paint.smooth(0.5, 2.6, edge + 0.6 * streaks((n, n), 40, 2, seed + 6)))[:, :, None]
    return colour + drift((n, n), seed + 5), value, edge


def paint_textures(only=None):
    n = 1024
    want = lambda name: not only or name in only
    if want("T_Pine"):  # Raw boards, a few winters indoors.
        colour, value, _ = wood(11, [(88, 70, 56), (134, 111, 88), (170, 146, 117), (196, 174, 146), (213, 196, 171)], [0.02, -0.08, 0.10, -0.02, 0.06, -0.12, 0.13, 0.0], 1.25)
        paint.save("T_Pine", colour)
    if want("T_Whitewash"):
        bare, value, edge = wood(23, [(82, 72, 63), (117, 104, 90), (146, 132, 115), (172, 158, 139)], [0, 0.05, -0.05, 0.02, -0.04, 0.05, 0, -0.03], 1.0)
        lime = ramp(0.55 + 0.10 * streaks((n, n), 90, 9, 31) + 0.06 * streaks((n, n), 26, 3, 32) + np.repeat([0.05, -0.06, 0.0, 0.07, -0.03, 0.03, -0.08, 0.05], n // 8)[:, None], [(158, 152, 142), (190, 185, 173), (212, 207, 194), (228, 224, 211)])
        worn = 0.9 * streaks((n, n), 95, 6, 33) + 0.7 * streaks((n, n), 34, 3, 34) + 0.8 * paint.smooth(9, 1, edge) - (value - 0.5) * 2.0
        worn = paint.smooth(1.05, 1.75, worn)[:, :, None]
        colour = paint.brush(lime * (1 - worn) + bare * worn, 4)
        colour *= (0.42 + 0.58 * paint.smooth(0.5, 2.6, edge + 0.5 * streaks((n, n), 40, 2, 35)))[:, :, None]
        paint.save("T_Whitewash", colour + drift((n, n), 36, 0.6))
    if want("T_Shingles"):  # Ten courses to a repeat; split shakes, silvered by weather. The butt of each course is at its lower edge.
        r = np.random.default_rng(41)
        value = np.zeros((n, n), dtype=np.float32); warmth = np.zeros((n, n), dtype=np.float32); gap = np.ones((n, n), dtype=np.float32)
        x = np.arange(n)
        for course in range(10):
            y0, y1 = round(course * n / 10), round((course + 1) * n / 10)
            cuts = np.cumsum(r.uniform(42, 92, 40)); cuts = cuts[cuts < n - 34]; start = r.uniform(0, 60)
            cuts = np.concatenate([[0], cuts]) + start
            own = (np.searchsorted(cuts, np.where(x < start, x + n, x), side="right") - 1)
            tone, warm, droop = r.normal(0, 0.115, 60), r.random(60), r.uniform(0, 7, 60)
            near = np.min(np.abs((x[:, None] - cuts[None, :] + n / 2) % n - n / 2), axis=1)
            yl = np.arange(y1 - y0)[:, None]
            value[y0:y1] = 0.50 + tone[own][None, :] + 0.16 * paint.smooth(6, 60, yl) - 0.05
            warmth[y0:y1] = warm[own][None, :]
            gap[y0:y1] = np.minimum(paint.smooth(0.6, 3.0, near)[None, :], paint.smooth(droop[own][None, :], droop[own][None, :] + 5, yl))
            value[y0:y1] += 0.13 * paint.smooth(12, 5, yl - droop[own][None, :])  # Light on the butt.
            value[y0:y1] -= 0.30 * paint.smooth((y1 - y0) - 22, (y1 - y0), yl)  # In the shade of the course above.
        value += 0.10 * streaks((n, n), 45, 1.6, 42).T + 0.05 * paint.noise((n, n), 6, 43)
        colour = ramp(value, [(48, 45, 46), (82, 76, 74), (118, 110, 104), (150, 141, 130), (176, 166, 150)])
        colour *= 1 + (warmth[:, :, None] - 0.5) * np.array([0.09, 0.02, -0.07])
        colour = paint.brush(colour, 5) * (0.30 + 0.70 * gap)[:, :, None]
        paint.save("T_Shingles", colour + drift((n, n), 44, 0.7))
    if want("T_TarPaper"):
        value = 0.42 + 0.10 * paint.noise((n, n), 9, 51) + 0.07 * streaks((n, n), 60, 5, 52).T + 0.05 * paint.noise((n, n), 60, 53)
        y = np.arange(n)[:, None] % 512
        value = value + 0.16 * paint.smooth(9, 3, np.abs(y - 10)) - 0.22 * paint.smooth(7, 1, y)
        colour = paint.brush(ramp(value, [(28, 28, 33), (48, 47, 52), (70, 68, 71), (98, 94, 92), (128, 122, 116)]), 7)
        paint.save("T_TarPaper", colour + drift((n, n), 54, 0.7))
    if want("T_Iron"):
        value = 0.40 + 0.09 * paint.noise((n, n), 14, 61) + 0.07 * paint.noise((n, n), 50, 62)
        rust = paint.smooth(0.9, 2.1, paint.noise((n, n), 11, 63) + 0.5 * paint.noise((n, n), 40, 64))[:, :, None]
        colour = ramp(value, [(30, 30, 35), (52, 51, 56), (78, 75, 77), (112, 106, 102)])
        colour = colour * (1 - rust * 0.7) + ramp(value + 0.1, [(50, 41, 37), (82, 65, 55), (108, 88, 74)]) * rust * 0.7
        paint.save("T_Iron", paint.brush(colour, 7))
    if want("T_Brick"):  # Ten bricks and 28 courses to a repeat; every seventh course laid end-on.
        r = np.random.default_rng(71)
        y, x = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij")
        x = x + 1.2 * paint.noise((n, n), 40, 72); y = y + 1.0 * paint.noise((n, n), 40, 73)
        course = np.floor(y / n * 28).astype(int) % 28
        header = course % 7 == 0
        wide = np.where(header, n / 20, n / 10)
        shift = np.where(header, 0.25 * n / 10, np.where(course % 2 == 0, 0, 0.5 * n / 10))
        brick = np.floor((x + shift) / wide).astype(int) % np.where(header, 20, 10)
        ex = ((x + shift) % wide); ex = np.minimum(ex, wide - ex); ey = y % (n / 28); ey = np.minimum(ey, n / 28 - ey)
        inside = paint.smooth(1.6, 3.4, np.minimum(ex, ey) + 0.8 * paint.noise((n, n), 90, 74))
        tone = r.normal(0, 0.13, (28, 20))[course, brick]; burnt = (r.random((28, 20)) < 0.09)[course, brick]
        value = 0.50 + tone - 0.24 * burnt + 0.06 * paint.noise((n, n), 60, 75) + 0.06 * paint.noise((n, n), 5, 76)
        value += 0.10 * paint.smooth(8, 3, n / 28 - (y % (n / 28)))  # Light along the top of each brick.
        colour = ramp(value, [(60, 45, 43), (92, 66, 58), (118, 85, 74), (140, 106, 92), (160, 130, 114)])
        mortar = ramp(0.45 + 0.15 * paint.noise((n, n), 30, 77), [(96, 88, 80), (128, 119, 107), (152, 143, 129)])
        colour = paint.brush(mortar * (1 - inside[:, :, None]) + colour * inside[:, :, None], 4)
        paint.save("T_Brick", colour + drift((n, n), 78, 0.8))
    if want("T_LogEnd"):  # Four cut ends.
        m = 512; out = np.zeros((m, m, 3), dtype=np.float32)
        y, x = np.meshgrid(np.linspace(-1, 1, m // 2), np.linspace(-1, 1, m // 2), indexing="ij")
        for k in range(4):
            wob = 0.10 * paint.noise((m // 2, m // 2), 3, 80 + k); a = np.arctan2(y, x)
            d = np.sqrt((x + 0.08) ** 2 + (y - 0.05) ** 2) * (1 + wob)
            value = 0.62 + 0.10 * np.sin(d * 46) + 0.05 * paint.noise((m // 2, m // 2), 30, 90 + k) - 0.10 * d
            crack = np.exp(-(np.angle(np.exp(1j * (a - k * 1.7))) * d * 26) ** 2) * paint.smooth(0.1, 0.4, d)
            value -= 0.35 * crack + 0.5 * paint.smooth(0.86, 0.97, np.sqrt(x * x + y * y))
            tile = paint.brush(ramp(value, [(52, 42, 37), (106, 85, 67), (152, 128, 101), (186, 163, 133)]), 3)
            out[(k // 2) * m // 2:(k // 2 + 1) * m // 2, (k % 2) * m // 2:(k % 2 + 1) * m // 2] = tile
        paint.save("T_LogEnd", out)
    if want("T_Pane"):  # Old glass by day: a dark room, a streak of sky.
        m = 256; y, x = np.meshgrid(np.linspace(0, 1, m), np.linspace(0, 1, m), indexing="ij")
        value = 0.18 + 0.25 * y + 0.10 * paint.noise((m, m), 4, 95) + 0.34 * paint.smooth(0.10, 0.0, np.abs(x * 0.7 + y - 1.05 + 0.03 * paint.noise((m, m), 5, 96))) + 0.18 * paint.smooth(0.05, 0.0, np.abs(x * 0.7 + y - 0.78))
        paint.save("T_Pane", paint.brush(ramp(value, [(30, 33, 40), (52, 60, 70), (92, 106, 118), (150, 164, 170)]), 6))
    if want("T_Company"):  # A long company board, limed over. The old letters still show, but can't be read.
        high, wide = 256, 2048
        r = np.random.default_rng(101)
        def tall_noise(cells, seed):
            f = np.random.default_rng(seed).standard_normal((high, wide)).astype(np.float32)
            f = paint.blur(f, wide / cells * 0.35); return (f - f.mean()) / f.std()
        y, x = np.meshgrid(np.arange(high), np.arange(wide), indexing="ij")
        ghost = np.zeros((high, wide), dtype=np.float32); at = 150.0
        while at < wide - 180:
            if r.random() < 0.14:
                at += 60; continue
            w, pen = r.uniform(52, 84), 17
            for _ in range(r.integers(2, 4)):  # Strokes that suggest a letter and never make one.
                kind = r.integers(0, 3); y0, y1 = 62, 194
                if kind == 0:
                    px = at + r.choice([0, w - pen]); ghost[(x >= px) & (x < px + pen) & (y > y0) & (y < y1)] = 1
                elif kind == 1:
                    py = r.choice([y0, 118, y1 - pen]); ghost[(y >= py) & (y < py + pen) & (x > at) & (x < at + w)] = 1
                else:
                    d = np.abs(np.hypot((x - at - w / 2) / (w / 2), (y - 128) / 66.0) - 0.86); ghost[(d < 0.15) & (x > at + r.uniform(-0.2, 0.4) * w) & (x < at + w)] = 1
            at += w + 24
        ghost = paint.blur(ghost, 2.5) * paint.smooth(-1.0, 0.8, tall_noise(26, 103) + 0.5)
        grain = streaks((high, wide), 110, 2.2, 104)
        lime = ramp(0.52 + 0.09 * tall_noise(18, 105) + 0.05 * grain, [(150, 145, 136), (184, 179, 167), (206, 201, 188), (222, 218, 205)])
        bare = ramp(0.5 + 0.14 * grain, [(84, 70, 58), (128, 108, 86), (164, 142, 114)])
        worn = paint.smooth(1.1, 1.9, 0.9 * streaks((high, wide), 100, 7, 106) + 0.7 * grain)[:, :, None]
        colour = lime * (1 - 0.23 * ghost[:, :, None] * np.array([0.8, 0.92, 1.0]))
        colour = paint.brush(colour * (1 - worn) + bare * worn, 4)
        paint.save("T_Company", colour)


# Where the boards lie on the textures that show boards: (which way the grain runs, edges of each board, 0 to 1).
_INSIDE = [24, 80, 129, 185, 243, 302, 358, 408, 464, 516, 568, 620, 677, 729, 780, 832, 887, 940, 992]
STRIPS = {
    "T_Pine": ("u", [(k / 8, (k + 1) / 8) for k in range(8)]),
    "T_Whitewash": ("u", [(k / 8, (k + 1) / 8) for k in range(8)]),
    "T_Planks": ("v", [(a / 1024, b / 1024) for a, b in zip([172, 287, 403, 516, 746, 862], [287, 403, 516, 631, 862, 974])]),
    "T_PlanksInside": ("u", [(1 - b / 1024, 1 - a / 1024) for a, b in zip(_INSIDE, _INSIDE[1:]) if a not in (24, 243, 408, 516, 568, 832)]),  # Six rows hold near-black boards: too loud.
}


# --- boards --------------------------------------------------------------------------------------------------------

X, Y, Z = np.eye(3)


def unit(v):
    v = np.asarray(v, dtype=float)
    return v / max(np.linalg.norm(v), 1e-9)


class Kit:
    """A pile of faces being nailed together. detail: 0 near, 1 middle, 2 far."""

    def __init__(self, detail=0, seed=1):
        self.detail, self.r = detail, np.random.default_rng(seed)
        self.faces = []  # (points, normals, uvs, material, shades)
        self.turn, self.shift = np.eye(3), np.zeros(3)
        self.stack = []
        self.lean = False  # Bigger buildings, seen from farther off: fewer cuts to a board.

    def push(self, yaw=0.0, at=(0, 0, 0), pitch=0.0, roll=0.0):
        """Everything until pop() is built turned by yaw and moved, as an Unreal actor would be. Pitch tips x up; roll tips y up."""
        self.stack.append((self.turn, self.shift))
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw)); turn = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
        c, s = np.cos(np.radians(pitch)), np.sin(np.radians(pitch)); turn = turn @ np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
        c, s = np.cos(np.radians(roll)), np.sin(np.radians(roll)); turn = turn @ np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
        self.shift = self.turn @ np.asarray(at, float) + self.shift
        self.turn = self.turn @ turn
        return self

    def pop(self):
        self.turn, self.shift = self.stack.pop()

    def face(self, points, normal, uvs, mat, shade=0.5):
        points = np.asarray(points, float)
        normal = np.asarray(normal, float)
        if normal.ndim == 1:
            normal = np.repeat(normal[None], len(points), axis=0)
        shades = np.full(len(points), float(shade)) if np.isscalar(shade) else np.asarray(shade, float)
        self.faces.append((points @ self.turn.T + self.shift, normal @ self.turn.T, np.asarray(uvs, float), mat, shades))

    def lay(self, mat, width):
        """Picks a board on the texture for one `width` cm wide: returns a function from (along, across) cm to UV."""
        r = self.r
        slide = r.random()
        if mat == "T_Company":
            return lambda a, b: (a / 560.0, b / 70.0)
        if mat not in STRIPS:
            other = r.random()
            return lambda a, b: (a / REPEAT + slide, b / REPEAT + other)
        way, strips = STRIPS[mat]
        low, high = strips[r.integers(len(strips))]
        low, high = low + 0.006, high - 0.006
        room = high - low
        need = width / REPEAT
        if need < room:
            low, scale = low + r.random() * (room - need), 1 / REPEAT
        else:
            scale = room / width
        flip = r.random() < 0.5
        def uv(a, b):
            across = low + np.clip((width - b) if flip else b, 0, width) * scale
            along = a / REPEAT + slide
            return (along, across) if way == "u" else (across, along)
        return uv

    def board(self, o, L, W, N, across, start, end, thick, mat, shade=None, edge=None, segs=None, sides=True, ends=(True, True), tilt=(0, 0), back=False, ragged=0.0, bow=0.0):
        """A plank. o: any point on its back; L along, W across, N the way it faces. across: (from, to). start, end: one length, or
        one for each long side, for a slanting cut. tilt: how far each long side stands proud. bow lifts the middle."""
        r, d = self.r, self.detail
        o, L, W, N = np.asarray(o, float), unit(L), unit(W), unit(N)
        w0, w1 = across
        start = (start, start) if np.isscalar(start) else start
        end = (end, end) if np.isscalar(end) else end
        if ragged and d == 0:
            start = tuple(np.add(start, r.uniform(-ragged, ragged, 2))); end = tuple(np.add(end, r.uniform(-ragged, ragged, 2)))
        width = w1 - w0
        if self.lean and max(end) - min(start) > 60 and edge is None:
            if width < 8:
                segs, ends = segs or [0, 1], (False, False)
            elif not sides:
                edge = 0
        shade = 0.5 + r.normal(0, 0.09) if shade is None else shade
        edge = (min(1.1, width * 0.12, thick * 0.6) if d == 0 else 0) if edge is None else (edge if d == 0 else 0)
        span = max(end) - min(start)
        if segs is None:
            segs = [0, 1] if d or span < 60 else [0, min(0.14, 22 / span), 1 - min(0.14, 22 / span), 1]
        uv = self.lay(mat, width)
        # The section, left to right: where across, how proud, brighter or not.
        full = thick
        if edge:
            section = [(w0, 0), (w0, full - edge), (w0 + edge, full), (w1 - edge, full), (w1, full - edge), (w1, 0)]
            lights = [-0.06, 0.20, 0.0, 0.20, -0.06]
        else:
            section = [(w0, 0), (w0, full), (w1, full), (w1, 0)]
            lights = [-0.06, 0.0, -0.06]
        def at(k, t):
            w, n = section[k]
            f = (w - w0) / width
            a = start[0] + (start[1] - start[0]) * f; b = end[0] + (end[1] - end[0]) * f
            lean = tilt[0] + (tilt[1] - tilt[0]) * f
            s = a + (b - a) * t
            return o + L * s + W * w + N * (n + (lean if n > 0 or back else 0) + bow * 4 * t * (1 - t)), s
        across_uv = {k: (section[k][0] - w0 if 0 < k < len(section) - 1 else (min(thick, width) * 0.5 if k == 0 else width - min(thick, width) * 0.5)) for k in range(len(section))}
        for k in range(len(section) - 1):
            side = k == 0 or k == len(section) - 2
            if side and (not sides or (sides == "low" and k)):
                continue
            for t0, t1 in zip(segs, segs[1:]):
                (a, sa), (b, sb), (c, sc), (e, se) = at(k, t0), at(k, t1), at(k + 1, t1), at(k + 1, t0)
                normal = np.cross(b - a, e - a)
                if normal @ (N if not side else (W if k else -W)) < 0:
                    normal = -normal
                tone = [shade + lights[k] - (0.07 if d == 0 and t in (0, 1) and len(segs) > 2 else 0) for t in (t0, t1, t1, t0)]
                self.face([a, b, c, e], unit(normal), [uv(sa, across_uv[k]), uv(sb, across_uv[k]), uv(sc, across_uv[k + 1]), uv(se, across_uv[k + 1])], mat, tone)
        if back:
            (a, sa), (b, sb), (c, sc), (e, se) = at(0, 0), at(0, 1), at(len(section) - 1, 1), at(len(section) - 1, 0)
            self.face([a, b, c, e], -N, [uv(sa, 0), uv(sb, 0), uv(sc, width), uv(se, width)], mat, shade - 0.05)
        for which, t in enumerate((0, 1)):
            if ends[which] and d < 2:
                pts = [at(k, t)[0] for k in range(len(section))]
                self.face(pts, L * (1 if t else -1), [uv(at(k, t)[1] + section[k][1], section[k][0] - w0) for k in range(len(section))], mat, shade - 0.12)

    def beam(self, a, b, wide, deep, mat, up=Z, shade=None, ends=(True, True), edge=None):
        """A squared timber from a to b, all four sides. `deep` is measured along `up`."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        L = unit(b - a)
        W = unit(np.cross(up, L)); N = np.cross(L, W)
        shade = 0.5 + self.r.normal(0, 0.08) if shade is None else shade
        self.board(a - N * deep / 2, L, W, N, (-wide / 2, wide / 2), 0, float(np.linalg.norm(b - a)), deep, mat, shade, edge=edge, ends=ends, back=True)

    def panel(self, o, U, V, N, u0, u1, v0, v1, mat, shade=0.5, loose=False):
        """One flat sheet, its texture lying true to the wall (or anywhere, if loose). v0, v1 may be functions of u."""
        o, U, V, N = np.asarray(o, float), np.asarray(U, float), np.asarray(V, float), np.asarray(N, float)
        f0 = v0 if callable(v0) else (lambda u: v0); f1 = v1 if callable(v1) else (lambda u: v1)
        corners = [(u0, f0(u0)), (u1, f0(u1)), (u1, f1(u1)), (u0, f1(u0))]
        grain_u = mat in STRIPS and STRIPS[mat][0] == "u"
        slide = self.r.random(2) if loose else (0, 0)
        # V is the way boards run. On a grain-along-u texture that is u.
        uvs = [((v if grain_u else u) / REPEAT + slide[0], (u if grain_u else v) / REPEAT + slide[1]) for u, v in corners]
        self.face([o + U * u + V * v for u, v in corners], N, uvs, mat, shade)

    def fill(self, o, U, V, N, u0, u1, v0, v1, mat, step=22.0, holes=(), gap=0.7, thick=2.5, battens=None, joint=None, tilt=0.35, lap=0.0, backing=None, ragged=0.0, shade=None, breaks=(), sides=None, wander=0.09, edge=None, flat=False, levels=()):
        """Covers a wall, floor or roof slope with boards that run along V, laid side by side along U.
        holes: (u0, u1, v0, v1). mat: a name, or a function of (u, v). battens: (material, width, thickness) over each gap.
        joint: longest board. lap: how far each board's lower edge stands proud (clapboards). v0, v1 may be functions of u."""
        d, r = self.detail, self.r
        o, U, V, N = (np.asarray(a, float) for a in (o, U, V, N))
        f0 = v0 if callable(v0) else (lambda u: v0); f1 = v1 if callable(v1) else (lambda u: v1)
        pick = mat if callable(mat) else (lambda u, v: mat)
        cuts = sorted({u0, u1, *breaks, *[min(max(h[0], u0), u1) for h in holes], *[min(max(h[1], u0), u1) for h in holes]})
        for a, b in zip(cuts, cuts[1:]):
            if b - a < 0.5:
                continue
            middle = (a + b) / 2
            inside = sorted([(h[2], h[3]) for h in holes if h[0] <= middle <= h[1]])
            runs, low = [], None
            for h0, h1 in inside:
                runs.append((low, h0)); low = h1
            runs.append((low, None))
            count = max(1, round((b - a) / step))
            if d == 2 or flat:
                count = 1 if not (callable(v1) or callable(v0)) else 2
            lines = np.linspace(a, b, count + 1)
            if d == 0 and count > 1:
                lines[1:-1] += r.uniform(-0.06, 0.06, count - 1) * step
            for low, high in runs:
                bottom = (lambda u, low=low: f0(u) if low is None else low); top = (lambda u, high=high: f1(u) if high is None else high)
                for p, q in zip(lines, lines[1:]):
                    if max(top(p) - bottom(p), top(q) - bottom(q)) < 1.0:
                        continue
                    if d == 2 or flat:
                        stops = [bottom, *[(lambda u, v=v: min(max(v, bottom(u)), top(u))) for v in levels if d < 2], top]
                        for low_, high_ in zip(stops, stops[1:]):
                            if max(high_(p) - low_(p), high_(q) - low_(q)) > 0.5:
                                self.panel(o + N * thick, U, V, N, p, q, low_, high_, pick((p + q) / 2, (bottom(p) + top(p)) / 2), 0.5 if shade is None else shade)
                        continue
                    g = gap / 2 if d == 0 else 0
                    s0, s1, e0, e1 = bottom(p + g), bottom(q - g), top(p + g), top(q - g)
                    stops = [None]
                    long = max(e0, e1) - min(s0, s1)
                    if joint and long > joint:
                        n = int(np.ceil(long / joint))
                        base = min(s0, s1)
                        stops += [base + long * (k + r.uniform(-0.28, 0.28)) / n for k in range(1, n)]
                    stops += [None]
                    for j in range(len(stops) - 1):
                        first = (s0, s1) if stops[j] is None else (stops[j] + g, stops[j] + g)
                        last = (e0, e1) if stops[j + 1] is None else (stops[j + 1] - g, stops[j + 1] - g)
                        own = (0.5 if shade is None else shade) + r.normal(0, wander)
                        self.board(o, V, U, N, (p + g, q - g), first, last, thick, pick((p + q) / 2, (first[0] + last[0]) / 2), own,
                            tilt=(r.uniform(-tilt, tilt) + lap, r.uniform(-tilt, tilt)) if d == 0 else (lap, 0), sides=(d == 0) if sides is None else sides, ends=(False, False) if sides in (False, "low") else (d == 0, d == 0), ragged=ragged, edge=edge)
                if battens and d < 2:
                    bm, bw, bt = battens
                    for line in lines[1:-1] if len(cuts) > 2 else lines[1:-1]:
                        s, e = bottom(line), top(line)
                        if e - s < 4:
                            continue
                        self.board(o + N * (thick - 0.2), V, U, N, (line - bw / 2, line + bw / 2), (bottom(line - bw / 2), bottom(line + bw / 2)), (top(line - bw / 2), top(line + bw / 2)), bt, bm(line, 0) if callable(bm) else bm,
                            0.54 + r.normal(0, 0.10), ends=(d == 0, d == 0), segs=[0, 1] if d else None, ragged=ragged)
                if backing and d < 2 and top(middle) - bottom(middle) > 1:
                    if callable(v1) or callable(v0):  # A gable is cut where its slope turns.
                        for p, q in zip(np.linspace(a, b, 3), np.linspace(a, b, 3)[1:]):
                            self.panel(o + N * 0.1, U, V, N, p, q, bottom, top, backing, 0.15)
                    else:
                        self.panel(o + N * 0.1, U, V, N, a, b, bottom, top, backing, 0.15)

    def lathe(self, o, profile, sides, mat, shade=0.5, axis=Z, caps=(False, False), smooth=True, cap_mat=None, repeat=None, start=0.0, arc=1.0):
        """Turned things: profile is (radius, height) from bottom to top. repeat: how often the texture goes round."""
        o, axis = np.asarray(o, float), unit(axis)
        U = unit(np.cross(axis, X if abs(axis[0]) < 0.9 else Y)); V = np.cross(axis, U)
        spin = [start + 2 * np.pi * arc * k / sides for k in range(sides + 1)]
        ways = [U * np.cos(a) + V * np.sin(a) for a in spin]
        girth = 2 * np.pi * max(r for r, _ in profile) * arc
        slide, other = self.r.random(2)
        around = (repeat if repeat else max(0.05, girth / REPEAT))
        grain_u = mat in STRIPS and STRIPS[mat][0] == "u"
        band = None
        if mat in STRIPS:
            strips = STRIPS[mat][1]; band = strips[self.r.integers(len(strips))]
        run = np.concatenate([[0], np.cumsum([np.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(profile, profile[1:])])])
        shades = [shade] * len(profile) if np.isscalar(shade) else shade
        for k, ((r0, h0), (r1, h1)) in enumerate(zip(profile, profile[1:])):
            slope = unit([h1 - h0, r0 - r1])
            for s in range(sides):
                w0, w1 = ways[s], ways[s + 1]
                pts = [o + w0 * r0 + axis * h0, o + w1 * r0 + axis * h0, o + w1 * r1 + axis * h1, o + w0 * r1 + axis * h1]
                n0, n1 = w0 * slope[0] + axis * slope[1], w1 * slope[0] + axis * slope[1]
                if not smooth:
                    n0 = n1 = unit(n0 + n1)
                a0, a1 = around * s / sides + slide, around * (s + 1) / sides + slide
                b0, b1 = run[k] / REPEAT + other, run[k + 1] / REPEAT + other
                if band:  # Grain runs along the axis.
                    a0, a1 = (band[0] + 0.008 + (band[1] - band[0] - 0.016) * (abs(((q * 2) % 2) - 1)) for q in (s / sides, (s + 1) / sides))
                uvs = [(a0, b0), (a1, b0), (a1, b1), (a0, b1)]
                if grain_u:
                    uvs = [(b, a) for a, b in uvs]
                keep = [0, 1, 2, 3] if r0 > 1e-6 and r1 > 1e-6 else ([0, 1, 2] if r0 > 1e-6 else [0, 2, 3])
                self.face([pts[i] for i in keep], [[n0, n1, n1, n0][i] for i in keep], [uvs[i] for i in keep], mat, [[shades[k], shades[k], shades[k + 1], shades[k + 1]][i] for i in keep])
        for which, (r0, h0) in enumerate((profile[0], profile[-1])):
            if caps[which]:
                m = cap_mat or mat
                cell = self.r.integers(4)
                spot = lambda a: ((cell % 2) / 2 + 0.25 + 0.243 * np.cos(a), (cell // 2) / 2 + 0.25 + 0.243 * np.sin(a)) if m == "T_LogEnd" else (slide + r0 * np.cos(a) / REPEAT, other + r0 * np.sin(a) / REPEAT)
                self.face([o + w * r0 + axis * h0 for w in ways[:-1]], axis * (1 if which else -1), [spot(a) for a in spin[:-1]], m, (shades[0], shades[-1])[which])

    def rod(self, a, b, ra, rb, sides, mat, shade=0.5, caps=(True, True), cap_mat=None, repeat=None):
        a, b = np.asarray(a, float), np.asarray(b, float)
        self.lathe(a, [(ra, 0), (rb, float(np.linalg.norm(b - a)))], sides, mat, shade, axis=b - a, caps=caps, cap_mat=cap_mat, repeat=repeat)

    def bend(self, points, radius, sides, mat, shade=0.5, caps=(True, True)):
        """A bent bar or rope through several points."""
        for k, (a, b) in enumerate(zip(points, points[1:])):
            self.rod(a, b, radius, radius, sides, mat, shade, caps=(caps[0] and k == 0, caps[1] and k == len(points) - 2))

    def stone(self, at, size, mat="T_Rock", shade=None, squash=0.75, sides=None):
        """A field stone: a box with its corners knocked off."""
        r = self.r
        at, size = np.asarray(at, float), np.asarray(size, float) / 2
        shade = 0.5 + r.normal(0, 0.10) if shade is None else shade
        lat = {0: (4, 8), 1: (3, 6), 2: (2, 5)}[self.detail] if sides is None else sides
        ring, turn = [], r.random() * 6.28
        lumps = r.uniform(0.86, 1.08, (lat[0] + 1, lat[1]))
        for i in range(lat[0] + 1):
            p = np.pi * i / lat[0]
            row = []
            for j in range(lat[1]):
                q = turn + 2 * np.pi * j / lat[1]
                v = np.array([np.sin(p) * np.cos(q), np.sin(p) * np.sin(q), -np.cos(p)])
                v = np.sign(v) * np.abs(v) ** squash
                row.append(v * size * (lumps[i, j] if 0 < i < lat[0] else 0.9) + at)
            ring.append(row)
        slide = r.random(2)
        for i in range(lat[0]):
            for j in range(lat[1]):
                k = (j + 1) % lat[1]
                pts = [ring[i][j], ring[i][k], ring[i + 1][k], ring[i + 1][j]]
                pts = pts[1:] if i == 0 else (pts[:3] if i == lat[0] - 1 else pts)
                n = np.zeros(3)
                for a, b, c in ((0, 1, 2), (0, 2, 3 % len(pts))):
                    n += np.cross(pts[b] - pts[a], pts[c] - pts[a])
                n = unit(n)
                if n @ (np.mean(pts, axis=0) - at) < 0:
                    n = -n
                soft = [unit(n * 0.75 + unit((p - at) / (size * size)) * 0.5) for p in pts]
                big = np.argmax(np.abs(n)); keep = [a for a in range(3) if a != big]
                self.face(pts, soft, [(p[keep[0]] / REPEAT + slide[0], p[keep[1]] / REPEAT + slide[1]) for p in pts], mat, [shade + 0.14 * max(0, (p[2] - at[2]) / size[2]) for p in pts])


# --- light, and writing out ----------------------------------------------------------------------------------------

def _hemisphere(count):
    k = np.arange(count) + 0.5
    up = np.sqrt(1 - k / count); out = np.sqrt(k / count); turn = k * 2.399963
    return np.stack([out * np.cos(turn), out * np.sin(turn), up], axis=1)


def light(kit, around=(), reach=160.0, rays=22, ground=True, floor=0.0, dark=0.22):
    """How open to the air each corner is: the soft shade under eaves, in corners and along the foot of a wall."""
    points, faces = [], []
    for part in (kit, *around):
        for pts, *_ in part.faces:
            faces.append(list(range(len(points), len(points) + len(pts)))); points += [tuple(p) for p in pts]
    tree = BVHTree.FromPolygons(points, faces, epsilon=0.0)
    ways = _hemisphere(rays)
    out = []
    for pts, normals, *_ in kit.faces:
        middle = pts.mean(axis=0); own = []
        n = unit(normals.mean(axis=0))
        a = unit(np.cross(n, X if abs(n[0]) < 0.8 else Y)); b = np.cross(n, a)
        turned = ways @ np.stack([a, b, n])
        for p in pts:
            pull = min(0.3, 6.0 / max(np.linalg.norm(middle - p), 1e-6))  # Look from just inside the board's own edge.
            eye = p + (middle - p) * pull + n * 0.7
            here = Vector(eye); total = 0.0
            for way in turned:
                hit = tree.ray_cast(here, Vector(way), reach)[3]
                open_ = 1.0 if hit is None else (hit / reach) ** 0.7
                if ground and way[2] < -0.05:
                    down = (eye[2] - floor) / -way[2]
                    if 0 <= down < reach:
                        open_ = min(open_, 0.45 + 0.55 * (down / reach) ** 0.7)
                total += open_
            own.append(dark + (1 - dark) * total / rays)
        out.append(own)
    return out


def write(name, detail, kit, lit, mats):
    """One level of detail as an FBX, y turned over for Unreal."""
    mesh = bpy.data.meshes.new(name)
    points, faces, normals, uvs, colours, slots = [], [], [], [], [], []
    for (pts, ns, uv, mat, shades), own in zip(kit.faces, lit):
        order = list(range(len(pts)))
        p, n = pts * (1, -1, 1), ns * (1, -1, 1)
        area = sum(np.cross(p[i] - p[0], p[i + 1] - p[0]) for i in range(1, len(p) - 1))
        if area @ n.mean(axis=0) < 0:
            order.reverse()
        faces.append(list(range(len(points), len(points) + len(order))))
        for i in order:
            points.append(tuple(p[i])); normals.append(tuple(unit(n[i]))); uvs.append(tuple(uv[i])); colours.append((min(own[i], 1), 0.0, float(np.clip(shades[i], 0, 1)), 1.0))
        slots.append(mats.index(mat))
    mesh.from_pydata(points, [], faces)
    layer = mesh.uv_layers.new(name="UV"); layer.data.foreach_set("uv", np.array(uvs, dtype=np.float32).ravel())
    light_ = mesh.color_attributes.new("Light", "FLOAT_COLOR", "CORNER"); light_.data.foreach_set("color", np.array(colours, dtype=np.float32).ravel())
    for mat in mats:
        mesh.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat))
    mesh.polygons.foreach_set("material_index", slots)
    mesh.normals_split_custom_set(normals)
    mesh.update()
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    send(thing, f"{name}_LOD{detail}")
    missing = [m for k, m in enumerate(mats) if k not in slots]
    if missing:
        print("  note:", name, "level", detail, "has nothing of", missing)
    count = sum(len(f) - 2 for f in faces); at = np.array(points) * (1, -1, 1)
    return count, at.min(axis=0), at.max(axis=0)


def send(thing, file):
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True); bpy.context.view_layer.objects.active = thing
    os.makedirs(MESHES, exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(MESHES, file + ".fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="OFF", colors_type="LINEAR",
        add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z")


def record(topic, entries):
    """Adds or replaces entries in art/manifest/<topic>.json."""
    file = os.path.join(MANIFEST, topic + ".json")
    old = json.load(open(file, encoding="utf8")) if os.path.exists(file) else []
    names = {e["mesh"] for e in entries}
    every = [e for e in old if e["mesh"] not in names] + entries
    every.sort(key=lambda e: e["mesh"])
    with open(file, "w", encoding="utf8", newline="\n") as out:
        out.write("[\n" + ",\n".join("  " + json.dumps(e) for e in every) + "\n]\n")


def fresh():
    for kind in (bpy.data.objects, bpy.data.meshes):
        for old in list(kind):
            kind.remove(old)
    bpy.context.scene.unit_settings.scale_length = 0.01  # One unit is a centimetre.


# --- parts every building shares -------------------------------------------------------------------------------------

def strap_hinge(kit, o, along, out, length_, pin=True):
    """The one family of iron: a tapering strap with a spear end, three bolts, and an eye that lifts off its pin."""
    o, along, out = np.asarray(o, float), unit(along), unit(out)
    across = np.cross(out, along)
    kit.board(o, along, across, out, (-2.6, 2.6), 0, length_ * 0.86, 0.8, "T_Iron", 0.46, edge=0.25, ends=(True, False))
    if kit.detail == 2:
        return
    tip = [o + along * length_ * 0.86 + across * 2.6 + out * 0.8, o + along * length_ * 0.93 + across * 3.6 + out * 0.8, o + along * length_ + out * 0.8, o + along * length_ * 0.93 - across * 3.6 + out * 0.8, o + along * length_ * 0.86 - across * 2.6 + out * 0.8]
    kit.face(tip, out, [(p @ along / REPEAT, p @ across / REPEAT) for p in tip], "T_Iron", 0.60)
    if kit.detail == 0:
        for share in (0.14, 0.45, 0.76):
            kit.lathe(o + along * length_ * share + out * 0.8, [(1.3, 0), (0.9, 0.7), (0, 0.9)], 6, "T_Iron", 0.68, axis=out)
        kit.lathe(o - along * 0.4 + out * 0.9 - across * 3.0, [(1.9, 0), (1.9, 6.0)], 8, "T_Iron", 0.52, axis=across, caps=(True, True))
    if pin and kit.detail == 0:
        kit.lathe(o - along * 0.4 + out * 0.9 + across * 3.0, [(0.9, 0), (0.9, 2.2), (0, 2.6)], 6, "T_Iron", 0.66, axis=across)


def stirrup(kit, o, out, up=Z):
    """An open iron hook that a door bar drops into."""
    o, out = np.asarray(o, float), unit(out)
    side = np.cross(up, out)
    kit.board(o - up * 16, up, side, out, (-6, 6), 0, 34, 1.0, "T_Iron", 0.45, edge=0.3)
    kit.board(o - up * 4, out, side, up, (-5, 5), 0, 21, 1.6, "T_Iron", 0.48, edge=0.3, back=True, ends=(False, True))
    kit.board(o + out * 19.4 - up * 2.4, up, side, out, (-5, 5), 0, 25, 1.6, "T_Iron", 0.55, edge=0.3, back=True)
    if kit.detail == 0:
        for h in (-11, 12):
            kit.lathe(o + up * h + out, [(1.5, 0), (1.0, 0.9), (0, 1.1)], 6, "T_Iron", 0.7, axis=out)


def leaf(kit, wide, high, mat="T_Planks", thick=2.8, ledges=True, handle=True, straps=(45, 175), count=4, low=1.0):
    """A board-and-batten door seen from -y: hinge edge at x 0, face at y -2.5, ledges and a brace behind."""
    kit.fill((0, 0.3, 0), X, Z, -Y, 0, wide, low, high, mat, step=wide / count, thick=thick, tilt=0.12, gap=0.5, ragged=0.4)
    if kit.detail < 2 and ledges:
        for z in straps:
            kit.board((0, 0.3, z), X, Z, Y, (-8, 8), 3, wide - 3, 2.2, mat, 0.5)
        a, b = np.array([6, 0.3, straps[0] + 8]), np.array([wide - 8, 0.3, straps[1] - 8])
        kit.board(a, b - a, np.cross(Y, unit(b - a)), Y, (-6, 6), 0, np.linalg.norm(b - a), 2.0, mat, 0.46)
    elif kit.detail < 2:
        pass
    else:
        kit.panel((0, 0.5, 0), X, Z, Y, 0, wide, low, high, mat)
    if ledges:
        for x, n in ((0, -X), (wide, X)):
            kit.panel((x, 0, 0), Y, Z, n, -2.4, 0.4, low, high, mat, 0.42)
    for z in straps:
        strap_hinge(kit, (0, -2.5, z), X, -Y, wide * 0.72)
    if handle and kit.detail < 2:
        kit.lathe((wide - 8, -2.5, 100), [(2.8, 0), (2.8, 0.6)], 8, "T_Iron", 0.45, axis=-Y, caps=(False, True))
        kit.bend([(wide - 8, -3, 108), (wide - 8, -7.5, 105), (wide - 8, -7.5, 95), (wide - 8, -3, 92)], 0.9, 6 if kit.detail == 0 else 4, "T_Iron", 0.6)
        if ledges and kit.detail == 0:
            kit.bend([(wide - 8, 0.3, 106), (wide - 8, 5, 103), (wide - 8, 5, 97), (wide - 8, 0.3, 94)], 0.8, 5, "T_Iron", 0.55)


def frame(kit, u0, u1, z0, z1, wide=9.0, proud=2.6, mat="T_Pine", sill=True, depth=0.0, head=3.0, ear=0.0):
    """Trim round an opening in the wall y = 0, facing -y. depth: how far the lining runs back into the wall."""
    for a, b in ((u0 - wide, u0), (u1, u1 + wide)):
        kit.board((0, 0, 0), Z, X, -Y, (a, b), z0 - (0 if sill else 0), z1, proud, mat, segs=[0, 1])
    kit.board((0, 0, z1), X, Z, -Y, (0, wide + 1.5), u0 - wide - head, u1 + wide + head, proud + 0.7, mat, segs=[0, 1])
    if sill:
        kit.board((0, 0, z0), X, Z, -Y, (-5.0, 0), u0 - wide - 2, u1 + wide + 2, proud + 3.5, mat, 0.58, segs=[0, 1])
    if depth and kit.detail < 2:
        for u, n in ((u0, X), (u1, -X)):
            kit.board((u, 0, 0), Z, Y, n, (-0.5, depth), z0, z1, 0.4, mat, 0.46, segs=[0, 1], ends=(False, False), sides=False)
        kit.board((0, 0, z1), X, Y, -Z, (-0.5, depth), u0, u1, 0.4, mat, 0.40, segs=[0, 1], ends=(False, False), sides=False)
        if sill:
            kit.board((0, 0, z0), X, Y, Z, (-0.5, depth), u0, u1, 0.4, mat, 0.56, segs=[0, 1], ends=(False, False), sides=False)


def pane(kit, u0, u1, z0, z1, back, bars=(2, 2), mat="T_Whitewash", bar=3.0, sash=4.5):
    """Dark glass `back` cm behind the wall face, with its sash and glazing bars in front of it."""
    kit.face([(u0, back, z0), (u1, back, z0), (u1, back, z1), (u0, back, z1)], -Y, [(0.02, 0.02), (0.98, 0.02), (0.98, 0.98), (0.02, 0.98)], "T_Pane", 0.5)
    if kit.detail == 2:
        return
    ends = (False, False)
    for a, b in ((u0, u0 + sash), (u1 - sash, u1)):
        kit.board((0, back, 0), Z, X, -Y, (a, b), z0, z1, 2.4, mat, 0.52, segs=[0, 1], ends=ends, edge=0)
    for a, b in ((z0, z0 + sash), (z1 - sash, z1)):
        kit.board((0, back, 0), X, Z, -Y, (a, b), u0 + sash, u1 - sash, 2.4, mat, 0.52, segs=[0, 1], ends=ends, edge=0)
    for k in range(1, bars[0]):
        u = u0 + (u1 - u0) * k / bars[0]
        kit.board((0, back, 0), Z, X, -Y, (u - bar / 2, u + bar / 2), z0 + sash, z1 - sash, 2.0, mat, 0.55, segs=[0, 1], ends=ends, edge=0)
    for k in range(1, bars[1]):
        z = z0 + (z1 - z0) * k / bars[1]
        kit.board((0, back, 0), X, Z, -Y, (z - bar / 2, z + bar / 2), u0 + sash, u1 - sash, 2.0, mat, 0.55, segs=[0, 1], ends=ends, edge=0)


def roof_slope(kit, half_x, y0, z0, y1, z1, cover="T_Shingles", thick=3.5, side=1, patch=None, step=20.0, chunk=130.0):
    """The weather side of one slope, from the eave (y0, z0) up to the ridge (y1, z1), running from -half_x to half_x."""
    r, d = kit.r, kit.detail
    eave, ridge = np.array([0, y0, z0]), np.array([0, y1, z1])
    up = unit(ridge - eave); tall = np.linalg.norm(ridge - eave)
    out = np.cross(X, up); out = out if out[2] > 0 else -out
    if d == 2:
        kit.panel(eave + out * thick, X, up, out, -half_x, half_x, 0, tall, cover, 0.5)
        kit.panel(eave, X, out, unit(np.array([0, y0 - y1, 0])), -half_x, half_x, 0, thick, cover, 0.35)
        return
    if d == 1 or cover == "T_TarPaper":
        rows = 1 if d == 1 else max(1, int(np.ceil(tall / 92)))
        for k in range(rows):
            a, b = tall * k / rows, tall * (k + 1) / rows
            pieces = 1 if d == 1 else int(np.ceil(2 * half_x / 180))
            xs = np.linspace(-half_x, half_x, pieces + 1)
            sag = r.uniform(0, 1.0, pieces + 1) if d == 0 else np.zeros(pieces + 1)
            for i in range(pieces):
                lift = [thick + (1.6 if rows > 1 else 0) - sag[i], thick + (1.6 if rows > 1 else 0) - sag[i + 1]]
                pts = [eave + X * xs[i] + up * a + out * lift[0], eave + X * xs[i + 1] + up * a + out * lift[1], eave + X * xs[i + 1] + up * b + out * thick, eave + X * xs[i] + up * b + out * thick]
                kit.face(pts, out, [(xs[i] / REPEAT, a / REPEAT + 0.5 * k), (xs[i + 1] / REPEAT, a / REPEAT + 0.5 * k), (xs[i + 1] / REPEAT, b / REPEAT + 0.5 * k), (xs[i] / REPEAT, b / REPEAT + 0.5 * k)], cover, 0.5 + r.normal(0, 0.05))
                if k == 0 or d == 0:
                    foot = [pts[0] - out * (lift[0] if k == 0 else 1.6), pts[1] - out * (lift[1] if k == 0 else 1.6), pts[1], pts[0]]
                    kit.face(foot, -up, [(xs[i] / REPEAT, 0), (xs[i + 1] / REPEAT, 0), (xs[i + 1] / REPEAT, 0.02), (xs[i] / REPEAT, 0.02)], cover, 0.62)
            if cover == "T_TarPaper" and d == 0:  # Laths nailed along each lap.
                kit.board(eave + up * (a + 3) + out * (thick + 1.4), X, up, out, (-2.2, 2.2), -half_x + 1, half_x - 1, 1.4, "T_Pine", 0.5, segs=[0, 1], edge=0)
        if cover == "T_TarPaper" and d == 0:
            for x in np.arange(-half_x + 45, half_x - 20, 150):
                kit.board(eave + X * x + out * (thick + 1.5), up, X, out, (-2.2, 2.2), 1, tall - 4, 1.4, "T_Pine", 0.48, segs=[0, 1], edge=0)
        return
    courses = int(np.ceil(tall / step))
    if kit.lean:
        chunk = min(290.0, half_x * 1.2)
    for k in range(courses):
        a, b = k * step, min((k + 1) * step, tall)
        cuts = [-half_x]
        while cuts[-1] < half_x - chunk * 0.6:
            cuts.append(cuts[-1] + r.uniform(0.6, 1.3) * chunk)
        cuts[-1] = half_x
        shift = r.integers(0, 10) / 10
        for x0, x1 in zip(cuts, cuts[1:]):
            if patch and patch(x0, x1, a):
                continue
            lift0, lift1 = thick + r.uniform(0.2, 1.7), thick + r.uniform(0.2, 1.7)
            drop = r.uniform(-1.4, 1.0)
            pts = [eave + X * x0 + up * (a + drop) + out * lift0, eave + X * x1 + up * (a + drop) + out * lift1, eave + X * x1 + up * b + out * (thick - 1.2), eave + X * x0 + up * b + out * (thick - 1.2)]
            v0, v1 = shift + 0.004, shift + (b - a) / step * 0.1 - 0.002
            shade = 0.5 + r.normal(0, 0.075)
            kit.face(pts, out, [(x0 / REPEAT, v0), (x1 / REPEAT, v0), (x1 / REPEAT, v1), (x0 / REPEAT, v1)], cover, shade)
            low = 2.6 if k else thick + 0.5
            kit.face([pts[0] - out * low, pts[1] - out * low, pts[1], pts[0]], -up, [(x0 / REPEAT, v0 + 0.010), (x1 / REPEAT, v0 + 0.010), (x1 / REPEAT, v0 + 0.018), (x0 / REPEAT, v0 + 0.018)], cover, shade + 0.16)


def gable_roof(kit, half_x, half_y, z_wall, rise, over_x=45.0, over_y=35.0, cover="T_Shingles", trim="T_Planks", under="T_Pine", rafters=True, patch=None, soffit=True, rafter_step=100.0, over_back=None):
    """Ridge along x. z_wall is where the slope's underside meets the wall face at y = half_y."""
    slope = rise / half_y
    d = kit.detail
    for side in (-1, 1):
        over = over_y if side < 0 or over_back is None else over_back
        y0, z0 = side * (half_y + over), z_wall - slope * over
        z_ridge = z_wall + rise
        roof_slope(kit, half_x + over_x, y0, z0 + 2.4, 0, z_ridge + 2.4, cover, side=side, patch=patch if side == 1 else None)
        up = unit(np.array([0, -y0, z_ridge - z0])); tall = np.hypot(y0, z_ridge - z0)
        out = np.cross(X, up); out = out if out[2] > 0 else -out
        eave = np.array([0, y0, z0])
        if soffit and d < 2:  # The boards you see from below.
            kit.fill(eave + out * 2.4, up, X, -out, 0, tall, -half_x - over_x + 1, half_x + over_x - 1, under, step=24, thick=2.4, joint=460 if d == 0 else None, sides=False, tilt=0.15, shade=0.42)
            kit.panel(eave + out * 2.5, X, up, -out, -half_x - over_x + 1, half_x + over_x - 1, 0, tall, under, 0.1)  # So no sky shows between them.
        elif d < 2:
            kit.panel(eave, X, up, -out, -half_x - over_x, half_x + over_x, 0, over / np.cos(np.arctan(slope)) + 12, under, 0.36)
            for a, b in ((-half_x - over_x, -half_x + 12), (half_x - 12, half_x + over_x)):  # And beyond each gable.
                kit.panel(eave, X, up, -out, a, b, over / np.cos(np.arctan(slope)) + 12, tall, under, 0.36)
        else:
            kit.panel(eave, X, up, -out, -half_x - over_x, half_x + over_x, 0, tall, under, 0.36)
        if rafters and d < 2:
            xs = np.arange(-half_x + 5, half_x + 1, rafter_step) if d == 0 else np.linspace(-half_x + 5, half_x - 5, max(2, int(half_x / rafter_step) + 1))
            for x in xs:
                kit.board(eave + X * x, up, X, -out, (-4, 4), 3, tall - 3, 13, under, segs=[0, 1], ends=(True, False), edge=1.0 if soffit else 0)
        # Barge boards up each gable, a fascia along the eave.
        if d < 2:
            for x, n in ((-half_x - over_x, -X), (half_x + over_x, X)):
                kit.board(np.array([x, y0, z0]), up, out, n, (-11, 5.6), (-2, -2), (tall - 11 * slope, tall + 5.6 * slope), 2.6, trim, back=True, segs=[0, 1])
    if d < 2:
        for side in (-1, 1):  # Ridge boards.
            up = unit(np.array([0, side * half_y, -rise])); out = np.cross(X, up); out = out if out[2] > 0 else -out
            kit.board(np.array([0, 0, z_wall + rise + 2.4]) + out * 5.0, X, up, out, (-1, 13), -half_x - over_x - 2, half_x + over_x + 2, 2.2, trim, 0.58, segs=[0, 1], back=False)


def gable_wall(kit, half_y, z_wall, rise, mat, x, out, step=22, battens=None, backing="T_TarPaper", thick=2.5, inside=False, shade=None):
    """The triangle under the roof at the end wall x, facing `out` (+1 or -1)."""
    top = lambda u: z_wall + rise * (1 - abs(u) / half_y)
    if inside:
        kit.fill((x, 0, 0), Y, Z, X * out, -half_y, half_y, z_wall, top, mat, step=step, thick=thick, breaks=(0,), sides=False, shade=shade)
    else:
        kit.fill((x, 0, 0), Y, Z, X * out, -half_y, half_y, z_wall, top, mat, step=step, thick=thick, battens=battens, backing=backing, breaks=(0,), shade=shade)


def four_walls(kit, half_x, half_y, z0, z1, wall):
    """Calls wall(length to each side, holes' side name) with the kit turned so each wall is y = 0 facing -y."""
    for name, yaw, at, half in (("front", 0, (0, -half_y, 0), half_x), ("right", 90, (half_x, 0, 0), half_y), ("back", 180, (0, half_y, 0), half_x), ("left", -90, (-half_x, 0, 0), half_y)):
        kit.push(yaw, at); wall(name, half); kit.pop()


def footing(kit, half_x, half_y, deep, high=14.0, proud=5.0, big=46.0):
    """Field stones under the walls, going down into the slope."""
    if kit.detail == 2:
        four_walls(kit, half_x + proud, half_y + proud, 0, 0, lambda name, half: kit.panel((0, 0, 0), X, Z, -Y, -half, half, -deep, high, "T_Rock", 0.45))
        return
    def wall(name, half):
        kit.panel((0, 1.5, 0), X, Z, -Y, -half, half, -deep, high, "T_Rock", 0.30)
        kit.panel((0, 0, high), X, Y, Z, -half, half, 1.5, 9, "T_Rock", 0.55)
        if kit.detail == 0:
            at = -half
            while at < half - 10:
                wide = kit.r.uniform(0.6, 1.35) * big; wide = min(wide, half - at)
                kit.stone((at + wide / 2, 1.5, high - 13 - kit.r.uniform(0, 6)), (wide * 1.03, 15, 34), sides=(3, 6))
                at += wide
    four_walls(kit, half_x + proud, half_y + proud, 0, 0, wall)


def corner_boards(kit, half_x, half_y, z0, z1, mat, wide=11, thick=2.6, at=2.5):
    if kit.detail == 2:
        return
    def wall(name, half):
        for a, b in ((-half - thick, -half - thick + wide), (half + thick - wide, half + thick)):
            kit.board((0, -at, 0), Z, X, -Y, (a, b), z0, z1, thick, mat, segs=[0, 1], ends=(False, True))
    four_walls(kit, half_x, half_y, z0, z1, wall)


def stovepipe(kit, x, y, low, high, radius=8.0):
    sides = (10, 7, 5)[kit.detail]
    kit.lathe((x, y, low), [(radius * 2.1, 0), (radius * 1.15, 5), (radius, 6), (radius, high - low)] if kit.detail < 2 else [(radius, 0), (radius, high - low)], sides, "T_Iron", 0.48)
    if kit.detail < 2:
        kit.lathe((x, y, high + 7), [(radius * 2.0, 0), (0, 9)], sides, "T_Iron", 0.55)
        kit.lathe((x, y, high + 7), [(0.1, 6), (radius * 2.0, 0)], sides, "T_Iron", 0.2)
        if kit.detail == 0:
            for a in (0.4, 2.5, 4.6):
                kit.rod((x + np.cos(a) * radius, y + np.sin(a) * radius, high - 6), (x + np.cos(a) * radius * 1.2, y + np.sin(a) * radius * 1.2, high + 8), 0.6, 0.6, 4, "T_Iron", 0.5, caps=(False, False))


def brick_stack(kit, x, y, wide, deep, low, high, cap=True):
    """A square brick stack with a corbelled top."""
    steps = [(0, low, high - 26)] + ([(4, high - 26, high - 18), (8, high - 18, high - 8), (4, high - 8, high)] if cap and kit.detail < 2 else [(0, high - 26, high)])
    for out, a, b in steps:
        hx, hy = wide / 2 + out, deep / 2 + out
        def wall(name, half):
            kit.panel((0, 0, 0), X, Z, -Y, -half, half, a, b, "T_Brick", 0.5 + 0.03 * out)
        kit.push(0, (x, y, 0)); four_walls(kit, hx, hy, a, b, wall)
        kit.panel((0, 0, b), X, Y, Z, -hx, hx, -hy, hy, "T_Brick", 0.55)
        if out:
            kit.panel((0, 0, a), X, Y, -Z, -hx, hx, -hy, hy, "T_Brick", 0.3)
        kit.pop()


# --- 1. the reading room ---------------------------------------------------------------------------------------------
# Origin: middle of the room, floor level; it stands at (0, 1200, 0). Walls are 20 thick round 780 x 580 and 300 high.

ROOM_X, ROOM_Y = 400.0, 300.0
ROOF_RISE, ROOF_FOOT = 196.0, 312.0


def reading_room(d):
    kit = Kit(d, 3)
    door = (-43, 43, 0, 210)
    windows = [(-200, -100, 100, 200), (100, 200, 100, 200)]  # Along the east wall, by y.
    raw = lambda chance, old, new: (lambda u, v: new if kit.r.random() < chance else old)

    # Outside: board and batten. `front` is the doorway's wall (y = -300).
    def outside(name, half):
        holes = {"front": [door], "right": windows}.get(name, [])
        extra = []
        if name == "left" and d < 2:  # Siding isn't finished here: tar paper, held by laths.
            extra = [(-62, 114, 13, 262)]
        kit.fill((0, 7.5, 0), X, Z, -Y, -half - 10, half + 10, 12, 300, raw(0.12, "T_Planks", "T_Pine"), step=24, holes=[(a, b, c, e) for a, b, c, e in holes + extra], thick=2.4,
            battens=(raw(0.13, "T_Planks", "T_Pine"), 5.5, 2.0), backing="T_TarPaper", ragged=0.5, sides=False)
        for a, b, c, e in extra:
            kit.panel((0, 6.6, 0), X, Z, -Y, a, b, c, e, "T_TarPaper", 0.5)
            if d == 0:
                for u in (a + 28, a + 88, a + 148):
                    kit.board((0, 6.6, 0), Z, X, -Y, (u - 2.4, u + 2.4), c + 2, e - 3, 1.5, "T_Pine", 0.52)
                for u in (a + 6.5, ):  # The next board, up already but not yet battened.
                    kit.board((0, 6.4, 0), Z, X, -Y, (a + 0.5, a + 22), c + 1, e - 2, 2.4, "T_Pine", 0.58)
        # The sill the walls stand on, broken by the doorway.
        for a, b in ([(-half - 14, -43), (43, half + 14)] if name == "front" else [(-half - 14, half + 14)]):
            kit.board((0, 8, 0), X, Z, -Y, (0, 13), a, b, 7.5, "T_Planks", 0.44, ends=(True, True))
    four_walls(kit, ROOM_X + 10 - 0, ROOM_Y + 10 - 0, 0, 300, lambda n, h: (kit.push(0, (0, 0, 0)), outside(n, h - 10), kit.pop()))
    corner_boards(kit, ROOM_X + 10 - 2.5, ROOM_Y + 10 - 2.5, 12, 300, "T_Pine", wide=13)

    # Inside: planks laid level. Somebody has started whitewashing, from the north wall round, and stopped for the night.
    def inside(name, half):
        holes = {"front": [door], "right": windows}.get(name, [])
        # From inside, walls face the middle: each is y = 0 facing +y here, so along it left and right change over.
        def pick(z, x):
            if z < 92:
                return "T_Planks" if kit.r.random() < 0.10 else "T_Pine"
            if name == "back":
                return "T_Whitewash"
            if name == "left" and x < -20 + 46 * np.sin(z * 0.9) + 60:
                return "T_Whitewash"
            return "T_Planks" if kit.r.random() < 0.09 else "T_Pine"
        kit.fill((0, 12.4, 0), Z, X, Y, 9, 300, -half, half, pick, step=20, holes=[(c, e, a, b) for a, b, c, e in holes], thick=2.6, joint=330, backing="T_TarPaper", breaks=(92,), tilt=0.25, gap=0.6, wander=0.075, sides=False)
        for a, b in ([(-half, -43 - 9), (43 + 9, half)] if name == "front" else [(-half, half)]):
            kit.board((0, 15, 0), X, Z, Y, (0, 11), a, b, 1.8, "T_Pine", 0.42, ends=(False, False))
        kit.board((0, 15, 0), X, Z, Y, (90.5, 95.5), -half, -43 - 11 if name == "front" else half, 2.6, "T_Pine", 0.56, ends=(False, False), segs=[0, 1]) if name in ("front", "back", "left") else None
        if name == "front":
            kit.board((0, 15, 0), X, Z, Y, (90.5, 95.5), 54, half, 2.6, "T_Pine", 0.56, ends=(False, False), segs=[0, 1])
        for a, b, c, e in holes:
            low = 9 if name == "right" else 9
            for p, q in ((a - low, a), (b, b + low)):
                kit.board((0, 15, 0), Z, X, Y, (p, q), c, e, 2.0, "T_Pine", segs=[0, 1])
            kit.board((0, 15, e), X, Z, Y, (0, 11), a - 13, b + 13, 2.6, "T_Pine", segs=[0, 1])
            if name == "right":
                kit.board((0, 15, c), X, Z, Y, (-4, 0), a - 12, b + 12, 6, "T_Pine", 0.6, segs=[0, 1])
        if d < 2:  # Corner posts.
            for s in (-1, 1):
                kit.board((0, 15, 0), Z, X, Y, (min(s * half, s * (half - 9)), max(s * half, s * (half - 9))), 0, 300, 5, "T_Pine", 0.47, ends=(False, False))
    four_walls(kit, ROOM_X + 5, ROOM_Y + 5, 0, 300, lambda n, h: inside(n, h - 15))

    # Linings through the thickness of the wall, and the trim outside.
    kit.push(0, (0, -ROOM_Y - 4.9, 0))
    frame(kit, *door, wide=11, proud=4.8, sill=False, depth=19, head=4)
    if d < 2:
        kit.board((0, 0, 0), X, Y, Z, (-7, 18), -43, 43, 1.0, "T_Planks", 0.6)  # The threshold, level with the floor.
        for z in (45, 175):  # What the door hangs on.
            kit.board((-43, -1, z - 5), Z, Y, X, (0, 5), -5, 10, 0.9, "T_Iron", 0.45)
            kit.rod((-41.4, 1.5, z - 7), (-41.4, 1.5, z + 1), 1.0, 0.9, 6, "T_Iron", 0.62)
    kit.pop()
    kit.push(90, (ROOM_X + 4.9, 0, 0))
    for hole in windows:
        frame(kit, *hole, wide=9, proud=4.2, depth=19, head=2)
    kit.pop()

    # Wall plates and the beams across; the lamp hangs from the first.
    for y in (-ROOM_Y, ROOM_Y):
        kit.beam((-ROOM_X - 12, y, 306), (ROOM_X + 12, y, 306), 19, 12, "T_Pine", ends=(True, True))
    for x in (-ROOM_X, ROOM_X):
        kit.beam((x, -ROOM_Y + 9, 306), (x, ROOM_Y - 9, 306), 19, 12, "T_Pine")
    for x in (-210, 0, 210):
        kit.beam((x, -ROOM_Y + 6, 311), (x, ROOM_Y - 6, 311), 13, 17, "T_Pine", edge=1.4)

    # The company's old name board, limed over, still nailed across the front.
    if d < 2:
        for low, high in ((0, 18.4), (19, 37.6), (38.2, 57)):
            kit.push(0, (0, -ROOM_Y - 14.2, 0))
            kit.board((-280, 0, 223), X, Z, -Y, (low, high), 0, 560, 2.2, "T_Company", 0.5 + kit.r.normal(0, 0.04), segs=[0, 0.3, 0.7, 1] if d == 0 else [0, 1], ragged=0.8)
            kit.pop()
        # That board's own place on its texture.
        for k in range(len(kit.faces)):
            pts, n, uv, mat, shades = kit.faces[k]
            if mat == "T_Company":
                kit.faces[k] = (pts, n, np.stack([(pts[:, 0] + 280) / 560, (pts[:, 2] - 223) / 57], axis=1), mat, shades)
        # An iron arm for the lantern by the door.
        arm, y = [(110, -ROOM_Y - 12, 270), (110, -ROOM_Y - 62, 270), (110, -ROOM_Y - 65, 266), (110, -ROOM_Y - 65, 262)], 0
        kit.bend(arm, 0.9, 6 if d == 0 else 4, "T_Iron", 0.55)
        kit.bend([(110, -ROOM_Y - 12, 244), (110, -ROOM_Y - 46, 269)], 0.7, 5 if d == 0 else 3, "T_Iron", 0.5)
        kit.board((110, -ROOM_Y - 12, 236), Z, X, -Y, (-3, 3), 0, 40, 0.9, "T_Iron", 0.45)
    else:
        kit.face([(-280, -ROOM_Y - 16, 223), (280, -ROOM_Y - 16, 223), (280, -ROOM_Y - 16, 280), (-280, -ROOM_Y - 16, 280)], -Y, [(0, 0), (1, 0), (1, 1), (0, 1)], "T_Company", 0.5)
    return kit


def reading_room_roof(d):
    kit = Kit(d, 5)
    # The last of the shingling, on the east end of the south slope, isn't done: tar paper under laths.
    bare = lambda x0, x1, a: x0 > 190 and a > 225 - 0.25 * (x0 - 190)
    gable_roof(kit, ROOM_X + 10, ROOM_Y + 10, ROOF_FOOT, ROOF_RISE, over_x=38, over_y=38, trim="T_Pine", patch=(lambda x0, x1, a: x1 < -170 and a > 130 + 0.28 * (x0 + 460)) if d == 0 else None)
    if d == 0:  # Under the gap in the shingles.
        slope = ROOF_RISE / (ROOM_Y + 10)
        y0, z0 = ROOM_Y + 48, ROOF_FOOT - slope * 38 + 2.4
        up = unit(np.array([0, -y0, ROOF_FOOT + ROOF_RISE + 2.4 - z0])); out = np.cross(X, up); out = out if out[2] > 0 else -out; tall = np.hypot(y0, ROOF_FOOT + ROOF_RISE + 2.4 - z0)
        kit.panel(np.array([0, y0, z0]) + out * 0.8, X, up, out, -ROOM_X - 48, -100, 100, tall, "T_TarPaper", 0.5)
        for a in (178, 268, 340):
            kit.board(np.array([0, y0, z0]) + up * a + out * 0.8, X, up, out, (-2.4, 2.4), -ROOM_X - 46, -190 + kit.r.uniform(-30, 20), 1.6, "T_Pine", 0.55, segs=[0, 1])
    elif d == 1:
        slope = ROOF_RISE / (ROOM_Y + 10)
        y0, z0 = ROOM_Y + 48, ROOF_FOOT - slope * 38 + 2.4
        up = unit(np.array([0, -y0, ROOF_FOOT + ROOF_RISE + 2.4 - z0])); out = np.cross(X, up); out = out if out[2] > 0 else -out; tall = np.hypot(y0, ROOF_FOOT + ROOF_RISE + 2.4 - z0)
        kit.panel(np.array([0, y0, z0]) + out * 4.2, X, up, out, -ROOM_X - 46, -190, 170, tall, "T_TarPaper", 0.5)
    pick = lambda u, v: "T_Pine" if kit.r.random() < 0.15 else "T_Planks"
    for x, out in ((-ROOM_X - 10, -1), (ROOM_X + 10, 1)):
        gable_wall(kit, ROOM_Y + 6, ROOF_FOOT - 2, ROOF_RISE - 6, pick, x - out * 7.5, out, step=24, battens=(pick, 5.5, 2.0) if d == 0 else None, thick=2.4)
        if d < 2:
            gable_wall(kit, ROOM_Y - 8, ROOF_FOOT, ROOF_RISE - 12, "T_Pine", x - out * 14, -out, step=30, inside=True, shade=0.45)
    if d == 2:
        kit.panel((-150, ROOM_Y + 48, 0), X, Z, Y, -10, 10, ROOF_FOOT - 26, ROOF_FOOT - 20, "T_TarPaper", 0.3)
    return kit


def reading_room_floor(d):
    """Boards from wall to wall, their tops at or under 1 cm; the chalk mark for the press lies on top of them."""
    kit = Kit(d, 7)
    pick = lambda u, v: "T_Planks" if kit.r.random() < 0.3 else "T_Pine"
    if d == 2:
        kit.panel((0, 0, 0.9), Y, X, Z, -290, 290, -390, 390, "T_Pine", 0.42); kit.panel((0, 0, 0.92), Y, X, Z, -290, -280, -390, 390, "T_Planks")
        return kit
    # The way boards are walked: paler from the door to the table, darker by the walls.
    kit.fill((0, 0, 0.1), Y, X, Z, -290, 290, -390, 390, pick, step=20.7, thick=0.75, joint=320, tilt=0.0, gap=0.7, sides=False, wander=0.07)
    kit.panel((0, 0, 0.05), Y, X, Z, -290, 290, -390, 390, "T_Planks", 0.0)
    for k, (pts, n, uv, mat, shades) in enumerate(kit.faces):
        walked = np.exp(-((pts[:, 0] + 60) / 210) ** 2 - ((pts[:, 1] + 120) / 210) ** 2)
        kit.faces[k] = (pts, n, uv, mat, np.clip(shades - 0.12 + 0.18 * walked, 0, 1) if pts[0][2] > 0.3 else shades)
    return kit


def chalk_press(d):
    """The press's place, chalked on the floor: 150 x 100, drawn by hand and gone over twice."""
    kit = Kit(d, 8)
    r = kit.r
    corners = [(-75, -50), (75, -50), (75, 50), (-75, 50)]
    for go in range(2 if d == 0 else 1):
        for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
            a = np.array([ax, ay, 1.05 + 0.05 * go]) + np.append(r.normal(0, 1.1, 2), 0); b = np.array([bx, by, 1.05 + 0.05 * go]) + np.append(r.normal(0, 1.1, 2), 0)
            way = unit(b - a); a, b = a - way * r.uniform(1, 6), b + way * r.uniform(1, 6)
            side = np.cross(Z, way); n = 10 if d == 0 else 1
            marks = [a + (b - a) * k / n + side * r.normal(0, 0.35) * (d == 0) for k in range(n + 1)]
            for p, q in zip(marks, marks[1:]):
                if d == 0 and go and r.random() < 0.3:
                    continue  # Where the chalk skipped.
                w = r.uniform(0.7, 1.4)
                kit.face([p - side * w, q - side * w, q + side * w, p + side * w], Z, [(0.1, 0.05), (0.2, 0.05), (0.2, 0.06), (0.1, 0.06)], "T_Whitewash", 0.80)
    return kit


# --- 2. the door -----------------------------------------------------------------------------------------------------

def door(d):
    """Origin at the hinge edge, floor level; closed, its face is to -y and it opens inwards."""
    kit = Kit(d, 9)
    leaf(kit, 84, 207)
    return kit


# --- 3. the other buildings ------------------------------------------------------------------------------------------
# The valley's cabins keep the grey-box plan: door at 0.18 of the length, a window at -0.22, a stack at (0.36, 0.2),
# and walls that go 80 cm into the ground, because the land under them slopes.

def siding(kit, style, name, half, z0, z1, holes, mat, second=None, chance=0.0):
    """One wall, y = 0, facing -y; the boards' faces come to about y = 0."""
    d = kit.detail
    pick = lambda u, v: second if second and kit.r.random() < chance else mat
    turned = [(c, e, a, b) for a, b, c, e in holes]
    if style == "batten":
        kit.fill((0, 4.6, 0), X, Z, -Y, -half, half, z0, z1, pick, step=26, holes=holes, thick=2.4, battens=(pick, 5.5, 2.0), backing="T_TarPaper", ragged=0.6, sides=False)
    elif style == "rough":
        kit.fill((0, 3, 0), X, Z, -Y, -half, half, z0, z1, pick, step=23, holes=holes, thick=2.8, backing="T_TarPaper", ragged=2.0, gap=1.5, tilt=0.7)
    elif style == "clap":
        kit.fill((0, 3.2, 0), Z, X, -Y, z0, z1, -half, half, pick, step=17, holes=turned, thick=1.6, lap=1.5, joint=420, tilt=0.12, gap=0.3, backing="T_TarPaper", sides="low" if d == 0 else False, wander=0.06)
    elif style == "log":
        kit.fill((0, 6, 0), Z, X, -Y, z0, z1, -half, half, pick, step=25, holes=turned, thick=8, tilt=0.8, gap=3.5, backing="T_Whitewash", edge=4.0, sides=False, wander=0.08)
    elif style == "brick":
        kit.fill((0, 0, 0), X, Z, -Y, -half, half, z0, z1, mat, holes=holes, thick=0, flat=True, levels=(z0 + 50, z1 - 50))


def cabin(kit, X_, Y_, Z_, style, mat, cover, second=None, chance=0.0, windows=(), back=(), ends=(), stack="pipe", trim="T_Planks", frames="T_Pine", rise=0.34, sash="T_Whitewash", hood=False, corner=None, over_x=45, gable_mat=None):
    hx, hy, d = X_ / 2, Y_ / 2, kit.detail
    at = X_ * 0.18
    door = (at - 46, at + 46, 0, 204)
    front = [(-X_ * 0.22 - 45, -X_ * 0.22 + 45, 110, 190), *windows]
    holes = {"front": [door, *front], "back": list(back), "right": list(ends), "left": list(ends)}
    footing(kit, hx, hy, 80, high=8)
    def wall(name, half):
        own = holes[name]
        siding(kit, style, name, half, 6, Z_, own, mat, second, chance)
        for hole in own:
            is_door = hole is door
            frame(kit, *hole, wide=9, proud=3.2, mat=frames, sill=not is_door, depth=8)
            if not is_door:
                pane(kit, *hole, back=8, bars=(2, 2), mat=sash)
        if name == "front":
            kit.push(0, (door[0] + 1, 6, 0)); leaf(kit, 90, 203, ledges=False); kit.pop()
            if d < 2:
                kit.board((0, -2, 3), X, Y, Z, (-46, 6), door[0] - 12, door[1] + 12, 4, "T_Planks", 0.6, back=False)
                for y in (-40, -8):
                    kit.beam((door[0] - 6, y, -8), (door[1] + 6, y, -8), 14, 22, "T_Planks", shade=0.4)
            if hood:
                roof_slope(kit, 82, -78, 222, 0, 254, "T_Shingles" if cover != "T_TarPaper" else cover, thick=2.5) if False else None
                kit.push(0, (at, 0, 0)); awning(kit, 80, 80, 222, 252, "T_Shingles", 2); kit.pop()
    four_walls(kit, hx, hy, 0, Z_, wall)
    if style == "log":
        if d < 2:  # Notched corners: every other log runs past.
            for k in range(int((Z_ - 6) / 25)):
                z = 6 + (Z_ - 6) / round((Z_ - 6) / 25) * (k + 0.5)
                for sx in (-1, 1):
                    for sy in (-1, 1):
                        long = kit.r.uniform(17, 24)
                        if k % 2:
                            kit.beam((sx * (hx - 12), sy * (hy - 8), z), (sx * (hx + long), sy * (hy - 8), z), 17, 20, mat, edge=3.5, shade=0.52)
                        else:
                            kit.beam((sx * (hx - 8), sy * (hy - 12), z), (sx * (hx - 8), sy * (hy + long), z), 17, 20, mat, edge=3.5, shade=0.52)
    elif corner or style in ("clap", "batten"):
        corner_boards(kit, hx, hy, 6, Z_, corner or trim, at=0.2, thick=3.4)
    gable_roof(kit, hx, hy, Z_ + 2, Y_ * rise, over_x=over_x, over_y=30, cover=cover, trim=trim, under="T_Planks", rafters=d == 0, soffit=False)
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        top = lambda u: Z_ + 7 + Y_ * rise * (1 - abs(u) / hy)
        gm = gable_mat or (second if style == "log" and second else mat)
        kit.fill((0, 4.6, 0), X, Z, -Y, -hy, hy, Z_, top, gm, step=26, thick=2.4, battens=(gm, 5.5, 2.0) if style == "batten" else None, backing="T_TarPaper", breaks=(0,), sides=False)
        kit.pop()
    sx, sy = X_ * 0.36, Y_ * 0.2
    top = Z_ + Y_ * 0.45 + 60
    if stack == "pipe":
        stovepipe(kit, sx, sy, Z_ + Y_ * rise * 0.52, top, 9)
    elif stack == "brick":
        brick_stack(kit, sx, sy, 62, 62, Z_ + 10, top)
    elif stack == "stone":  # Up the outside of the end wall, as on a homestead.
        chimney_stone(kit, hx + 34, 0, top + 20)


def awning(kit, half, deep, z0, z1, cover, brackets, posts=False):
    """A shed roof over a door or a front: wall is y = 0, facing -y."""
    d = kit.detail
    roof_slope(kit, half, -deep, z0, 0, z1, cover, thick=3.0)
    kit.panel((0, -deep, z0 - 0.2), X, unit([0, deep, z1 - z0]), -np.cross(X, unit([0, deep, z1 - z0])), -half, half, 0, np.hypot(deep, z1 - z0) + 6, "T_Planks", 0.40)
    if d == 2:
        return
    kit.board((0, -deep, z0), X, Z, -Y, (-9, 3.4), -half - 1, half + 1, 2.4, "T_Planks", 0.55, segs=[0, 1], back=True)
    for x in np.linspace(-half + 6, half - 6, brackets):
        kit.beam((x, -2, z1 - 12), (x, -deep + 3, z0 - 5), 6.5, 9, "T_Planks", ends=(False, True))
        kit.beam((x, -2, z1 - 92), (x, -deep * 0.66, z0 + (z1 - z0) * 0.34 - 10), 6.5, 6.5, "T_Planks", ends=(False, False))
        kit.board((x, 0, 0), Z, X, -Y, (-4, 4), z1 - 104, z1 - 10, 4.5, "T_Planks", segs=[0, 1])


def chimney_stone(kit, x, y, top):
    d = kit.detail
    for low, high, wide, deep in ((-80, 120, 150, 74), (120, 165, 120, 66), (165, top, 84, 60)):
        kit.push(0, (x, y, 0))
        four_walls(kit, deep / 2, wide / 2, low, high, lambda name, half: kit.panel((0, 2, 0), X, Z, -Y, -half, half, low, high, "T_Rock", 0.34))
        kit.panel((0, 0, high), X, Y, Z, -deep / 2, deep / 2, -wide / 2, wide / 2, "T_Rock", 0.5)
        if d == 0:
            z = max(low, -20)
            while z < high - 8:
                tall = kit.r.uniform(20, 32)
                for name, yaw, off, half in (("e", 90, (deep / 2, 0, 0), wide / 2), ("s", 0, (0, -wide / 2, 0), deep / 2), ("n", 180, (0, wide / 2, 0), deep / 2)):
                    kit.push(yaw, off); a = -half
                    while a < half - 9:
                        w = min(kit.r.uniform(26, 48), half - a)
                        kit.stone((a + w / 2, 1, z + tall / 2), (w * 1.0, 11, tall), sides=(3, 5)); a += w
                    kit.pop()
                z += tall * 0.95
        kit.pop()


def bunkhouse(d):
    kit = Kit(d, 21); kit.lean = True
    more = [(-1100 * 0.41 - 45, -1100 * 0.41 + 45, 110, 190), (1100 * 0.38 - 45, 1100 * 0.38 + 45, 110, 190)]
    cabin(kit, 1100, 560, 270, "batten", "T_Planks", "T_TarPaper", "T_Pine", 0.07, windows=more, back=[(x - 45, x + 45, 110, 190) for x in (-360, 0, 360)], rise=0.30, hood=True)
    return kit


def cookhouse(d):
    kit = Kit(d, 22); kit.lean = True
    cabin(kit, 760, 520, 260, "clap", "T_Whitewash", "T_Shingles", "T_Planks", 0.05, windows=[(290, 360, 110, 190)], back=[(-200, -110, 100, 190), (60, 150, 100, 190)], ends=[(-45, 45, 110, 200)], stack="brick", trim="T_Planks", hood=True, frames="T_Planks")
    if d < 2:  # Tom's stove wood, ricked under the end wall's eave.
        r = kit.r
        for row in range(5):
            for k in range(9 if d == 0 else 4):
                step = 13 if d == 0 else 29
                kit.rod((-390 - r.uniform(0, 4), -150 + k * step + (row % 2) * 6, 6 + row * 11.5 + 4), (-430 - r.uniform(0, 5), -150 + k * step + (row % 2) * 6 + r.uniform(-2, 2), 6 + row * 11.5 + 4), 6.2 if d == 0 else 9, 6.0 if d == 0 else 9, 6 if d == 0 else 4, "T_Planks", 0.45 + r.normal(0, 0.1), caps=(False, True))
    return kit


def line_shack(d):
    kit = Kit(d, 23)
    cabin(kit, 480, 380, 230, "rough", "T_Planks", "T_TarPaper", rise=0.33, over_x=30, frames="T_Planks", sash="T_Planks")
    return kit


def claim_cabin(d):
    kit = Kit(d, 24); kit.lean = True
    cabin(kit, 720, 500, 250, "log", "T_Pine", "T_Shingles", "T_Pine", 0.0, back=[(-45, 45, 110, 190)], stack="stone", trim="T_Pine", rise=0.36)
    return kit


def company_house(d):
    """One of the company's row: 500 square, gable to the yard (-x), lime over clapboard. The two front windows stand where the
    game hangs its glowing panes (2 cm outside the wall face); by day there is dark glass 5 cm behind the face."""
    kit = Kit(d, 25); kit.lean = True
    top, rise = 284, 170
    front = [(103, 177, 113, 197), (-127, -53, 113, 197)]
    door_ = (-37, 49, 0, 206)
    footing(kit, 250, 250, 30, high=10, proud=3)
    def wall(name, half):
        own = {"left": [*front, door_], "back": [(-90, 0, 105, 195)], "front": [(-45, 45, 105, 195)], "right": [(-140, -60, 105, 195)]}[name]
        siding(kit, "clap", name, half, 9, top, own, "T_Whitewash", "T_Planks", 0.04)
        for hole in own:
            is_door = hole is door_
            frame(kit, *hole, wide=7 if name == "left" else 9, proud=5.0 if name == "left" else 3.4, mat="T_Planks", sill=not is_door, depth=7)
            if not is_door:
                pane(kit, *hole, back=6, bars=(2, 2), bar=3.4)
        if name == "left":
            kit.push(0, (door_[0] + 1, 5, 0)); leaf(kit, 84, 205, ledges=False); kit.pop()
            awning(kit, 236, 118, 243, 277, "T_Shingles", 4)
            if d < 2:
                kit.board((0, -2, 9), X, Y, Z, (-44, 4), -52, 64, 4, "T_Planks", 0.62)
                kit.beam((-48, -38, 4), (60, -38, 4), 12, 10, "T_Planks", shade=0.4); kit.beam((-48, -10, 4), (60, -10, 4), 12, 10, "T_Planks", shade=0.4)
                kit.rod((40, -55, 253), (40, -55, 263), 0.7, 0.7, 4, "T_Iron", 0.5)  # The lamp hangs here.
    four_walls(kit, 250, 250, 0, top, wall)
    corner_boards(kit, 250, 250, 9, top, "T_Planks", at=0.4, thick=3.4, wide=12)
    gable_roof(kit, 250, 250, top + 1, rise, over_x=26, over_y=28, trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    for x, out in ((-250, -1), (250, 1)):
        kit.push(90 * out, (x, 0, 0))
        half = lambda z: 250 * (1 - (z - top) / rise)
        for a, b in ((-250, 0), (0, 250)) if d < 2 else ():
            kit.panel((0, 3.4, 0), X, Z, -Y, a, b, top - 2, lambda u: top + 6 + rise * (1 - abs(u) / 250), "T_TarPaper", 0.15)
        kit.fill((0, 3.2, 0), Z, X, -Y, top, top + rise - 6, lambda z: -half(z), half, "T_Whitewash", step=17, thick=1.6, lap=1.5, tilt=0.1, gap=0.3, backing=None, sides=False, wander=0.06) if d < 2 else kit.fill((0, 3.2, 0), X, Z, -Y, -250, 250, top, lambda u: top + rise * (1 - abs(u) / 250), "T_Whitewash", breaks=(0,), thick=1.6)
        kit.pop()
    stovepipe(kit, 120, 90, top + rise * 0.55, 500, 8)
    return kit


def archive(d):
    """Black Creek's brick archive. Its door wears the same iron as the reading room's and the bunkhouse's."""
    kit = Kit(d, 26); kit.lean = True
    hx, hy, high = 750, 450, 460
    door_ = (224, 316, 0, 204)
    tall = [(-612, -502, 185, 335), (-385, -275, 185, 335), (-60, 50, 185, 335), (490, 600, 185, 335)]
    footing(kit, hx, hy, 80, high=26, proud=9, big=70)
    def wall(name, half):
        own = {"front": [door_, *tall], "back": [(x - 55, x + 55, 185, 335) for x in (-420, 0, 420)], "right": [], "left": [(-55, 55, 185, 335)]}[name]
        siding(kit, "brick", name, half, 0, high, own, "T_Brick")
        piers = np.linspace(-half + 18, half - 18, 5 if half > 600 else 3)
        for hole in own:
            a, b, c, e = hole
            if d < 2:
                for u, n in ((a, X), (b, -X)):
                    kit.panel((u, 0, 0), Y, Z, n, 0, 16, c, e, "T_Brick", 0.45)
                kit.panel((0, 0, e), X, Y, -Z, a, b, 0, 16, "T_Brick", 0.35)
                kit.board((0, 0, e), X, Z, -Y, (0, 20), a - 14, b + 14, 2.4, "T_Rock", 0.72, segs=[0, 1])  # A stone lintel.
                if hole is not door_:
                    kit.board((0, 0, c), X, Z, -Y, (-13, 0), a - 9, b + 9, 7, "T_Rock", 0.74, segs=[0, 1])
            if hole is door_:
                kit.push(0, (a + 1, 12, 0)); leaf(kit, 90, 203, ledges=False); kit.pop()
                for u in (a - 26, b + 26):
                    stirrup(kit, (u, 0, 118), -Y)
            else:
                pane(kit, a, b, c, e, back=14, bars=(3, 4), mat="T_Iron", bar=2.4, sash=3)
                if d < 2:  # Iron shutters, folded back.
                    for p, q in ((a - 54, a - 3), (b + 3, b + 54)):
                        kit.board((0, -2.5, 0), Z, X, -Y, (p, q), c - 2, e - 2, 1.4, "T_Iron", 0.42, segs=[0, 1])
                        if d == 0:
                            for z in (c + 20, e - 24):
                                kit.board((0, -3.9, z), X, Z, -Y, (-3, 3), p, q, 0.9, "T_Iron", 0.58, segs=[0, 1])
        for u in piers:
            if any(a - 60 < u < b + 60 for a, b, c, e in own):
                continue
            kit.board((0, 0, 0), Z, X, -Y, (u - 22, u + 22), 0, high - 40, 11, "T_Brick", 0.52, segs=[0, 0.15, 0.85, 1] if d == 0 else [0, 1], edge=0)
        for k, (z, out) in enumerate(((high - 40, 6), (high - 26, 12), (high - 12, 18))):  # Corbelled brick under the eaves.
            if d == 2 and k:
                continue
            kit.board((0, 0, z), X, Z, -Y, (0, 14 if d < 2 else 40), -half - out, half + out, out, "T_Brick", 0.52, segs=[0, 1], edge=0)
        if name == "front" and d < 2:
            for k, deep in enumerate((92, 52)):
                kit.board((0, 0, -11 + 11 * k), X, Y, Z, (-deep, 0), 190, 350, 11, "T_Rock", 0.62, segs=[0, 1])
    four_walls(kit, hx, hy, 0, high, wall)
    gable_roof(kit, hx, hy, high + 2, 300, over_x=22, over_y=32, trim="T_Planks", under="T_Planks", rafters=False, soffit=False)
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        kit.fill((0, 0, 0), X, Z, -Y, -hy, hy, high, lambda u: high + 300 * (1 - abs(u) / hy), "T_Brick", thick=0, flat=True, breaks=(0,), levels=(high + 60,))
        if d < 2:
            kit.lathe((0, 0, high + 120), [(34, 0), (34, 3), (26, 3.2)], 16 if d == 0 else 8, "T_Brick", 0.62, axis=-Y); kit.lathe((0, -1, high + 120), [(26, 0), (0.01, 0.1)], 16 if d == 0 else 8, "T_Iron", 0.2, axis=-Y)
        kit.pop()
    brick_stack(kit, 540, 180, 70, 70, high + 60, high + 0.45 * 900 - 20)
    return kit


# --- Riggs Station ---------------------------------------------------------------------------------------------------

def platform(d):
    kit = Kit(d, 31)
    kit.fill((0, 0, 16), X, Y, Z, -750, 750, -400, 400, "T_Planks", step=25, thick=4, joint=420, tilt=0.15, sides=False, gap=1.0, ragged=1.0)
    kit.panel((0, 0, 14), X, Y, Z, -748, 748, -398, 398, "T_Planks", 0.0)
    def wall(name, half):
        kit.board((0, 0, 0), X, Z, -Y, (-6, 15.6), -half, half, 0.5 if d == 2 else 3, "T_Planks", 0.45, segs=[0, 1])
    four_walls(kit, 746, 396, 0, 20, wall)
    return kit


def depot(d):
    """Riggs Station: 700 x 260, on the platform, its front roof carried out over the post counter."""
    kit = Kit(d, 32); kit.lean = True
    hx, hy, top, slope = 350, 130, 338, 0.44
    door_ = (150, 236, 0, 206); ticket = (-190, -90, 104, 194)
    def wall(name, half):
        own = {"front": [door_, ticket, (270, 330, 110, 200)], "back": [(-240, -150, 105, 200), (-45, 45, 105, 200), (150, 240, 105, 200)], "left": [(-45, 45, 105, 200)], "right": [(-45, 45, 105, 200)]}[name]
        siding(kit, "batten", name, half, 4, top, own, "T_Planks", "T_Pine", 0.05)
        for hole in own:
            frame(kit, *hole, wide=9, proud=3.4, mat="T_Whitewash", sill=hole is not door_, depth=8)
            if hole is not door_:
                pane(kit, *hole, back=8, bars=(2, 3) if hole is not ticket else (4, 1), mat="T_Whitewash" if hole is not ticket else "T_Iron", bar=3 if hole is not ticket else 1.6)
        kit.board((0, 0, 0), X, Z, -Y, (-0.5, 12), -half, 150 - 10 if name == "front" else half, 3, "T_Planks", 0.42, segs=[0, 1])
        if name == "front":
            kit.push(0, (door_[0] + 1, 5, 0)); leaf(kit, 84, 205, ledges=False); kit.pop()
    four_walls(kit, hx, hy, 0, top, wall)
    corner_boards(kit, hx, hy, 0, top, "T_Whitewash", at=0.4, thick=3.4)
    gable_roof(kit, hx, hy, top, hy * slope, over_x=58, over_y=178, over_back=78, trim="T_Planks", under="T_Pine", rafters=True, soffit=d < 2, rafter_step=88)
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        kit.fill((0, 4.6, 0), X, Z, -Y, -hy, hy, top, lambda u: top + hy * slope * (1 - abs(u) / hy), "T_Planks", step=26, thick=2.4, breaks=(0,), sides=False)
        kit.pop()
    y, low = -290, top - 160 * slope - 14
    kit.beam((-hx - 50, y, low - 7), (hx + 50, y, low - 7), 14, 16, "T_Planks")
    for x in (-385, 60, 385):
        kit.beam((x, y, 0), (x, y, low - 14), 14, 14, "T_Planks", up=X)
        if d < 2:
            for s in (-1, 1):
                if abs(x + s * 60) < 400:
                    kit.beam((x + s * 4, y, low - 72), (x + s * 58, y, low - 14), 8, 8, "T_Planks", ends=(False, False))
            kit.board((x, y, 0), Z, X, -Y, (-10, 10), 0, 12, 10, "T_Planks", 0.45, back=True) if d == 0 else None
    stovepipe(kit, 180, 50, top + 30, 455, 9)
    return kit


def post_counter(d):
    kit = Kit(d, 33)
    def wall(name, half):
        kit.fill((0, 3, 0), X, Z, -Y, -half, half, 9, 94, "T_Pine", step=21, thick=3, sides=False, backing="T_TarPaper", gap=0.5)
        if d < 2:
            kit.board((0, 0, 0), X, Z, -Y, (0, 10), -half - 1.5, half + 1.5, 1.8, "T_Planks", 0.42, segs=[0, 1])
            kit.board((0, 0, 0), X, Z, -Y, (85, 94), -half - 1.5, half + 1.5, 1.6, "T_Pine", 0.55, segs=[0, 1])
            for a, b in ((-half - 1.5, -half + 7), (half - 7, half + 1.5)):
                kit.board((0, 0, 0), Z, X, -Y, (a, b), 10, 85, 1.6, "T_Pine", 0.52, segs=[0, 1])
    four_walls(kit, 126, 19, 0, 94, wall)
    for a, b in ((-24, -8), (-7.6, 8), (8.4, 24)):
        kit.board((0, 0, 94), X, Y, Z, (a, b), -132, 132, 6, "T_Pine", 0.58, back=d < 2, ragged=0.3)
    if d == 2:
        kit.panel((0, -19.5, 0), X, Z, -Y, -126, 126, 0, 9, "T_Planks", 0.4); kit.panel((0, -19.4, 0), X, Z, -Y, -126, 126, 0, 5, "T_TarPaper", 0.4)
    return kit


def tank(kit, radius, low, high, staves, hoops, lean=0.985):
    d = kit.detail
    n = (staves, staves // 2, 12)[d]
    for k in range(n):
        a0, a1 = 2 * np.pi * k / n, 2 * np.pi * (k + 1) / n
        a = (a0 + a1) / 2; out = np.array([np.cos(a), np.sin(a), 0]); side = np.array([-np.sin(a), np.cos(a), 0])
        half = radius * np.tan(np.pi / n)
        up = unit(np.array([0, 0, high - low]) - out * radius * (1 - lean))
        off = kit.r.uniform(-0.5, 0.5) if d == 0 else 0
        kit.board(out * (radius - 5 + off) + Z * low, up, side, out, (-half, half), 0, high - low + (kit.r.uniform(-1.5, 1.5) if d == 0 else 0), 5, "T_Planks", segs=[0, 0.12, 0.88, 1] if d == 0 else [0, 1], sides=False, edge=0.8, ends=(False, d == 0))
    for k in range(hoops if d < 2 else 2):
        z = low + (high - low) * (0.06 + 0.88 * (k / max((hoops if d < 2 else 2) - 1, 1)) ** 1.2)
        r = radius * (1 - (1 - lean) * (z - low) / (high - low)) / np.cos(np.pi / n)
        kit.lathe((0, 0, z), [(r + 0.2, -2.6), (r + 1.3, -2.4), (r + 1.3, 2.4), (r + 0.2, 2.6)] if d == 0 else [(r + 1, -2.6), (r + 1, 2.6)], min(n, 32), "T_Iron", 0.50)
    kit.lathe((0, 0, low), [(0.1, 0), (radius / np.cos(np.pi / n) - 1, 0.1)], n, "T_Planks", 0.25)


def cone_roof(kit, radius, z0, z1, n=12, bottom=True):
    """Shingled wedges with a board over each hip."""
    d = kit.detail
    n = (n, n, 8)[d]
    long = np.hypot(radius, z1 - z0); courses = max(2, int(long / 24)) if d == 0 else 1
    for k in range(n):
        a = 2 * np.pi * (k + 0.5) / n; out = np.array([np.cos(a), np.sin(a), 0]); side = np.array([-np.sin(a), np.cos(a), 0])
        half = radius * np.tan(np.pi / n)
        up = unit(Z * (z1 - z0) - out * radius); face = unit(np.cross(side, up)); face = face if face[2] > 0 else -face
        slide = kit.r.integers(0, 10) / 10
        for c in range(courses):
            t0, t1 = c / courses, (c + 1) / courses
            lift = 2.2 if d == 0 else 0
            pts = [out * radius + Z * z0 + side * s * half * (1 - t) + up * long * t + face * l for s, t, l in ((-1, t0, lift), (1, t0, lift), (1, t1, 0), (-1, t1, 0))]
            if t1 > 0.999:
                pts = pts[:3]
            uv = [((p @ side) / REPEAT + slide, (t * long) / REPEAT + 0.004) for p, t in zip(pts, (t0, t0, t1, t1))]
            shade = 0.5 + kit.r.normal(0, 0.06)
            kit.face(pts, face, uv, "T_Shingles", shade)
            if d == 0:
                kit.face([pts[0] - face * 2.6, pts[1] - face * 2.6, pts[1], pts[0]], -up, [(uv[0][0], 0.005), (uv[1][0], 0.005), (uv[1][0], 0.013), (uv[0][0], 0.013)], "T_Shingles", shade + 0.15)
        if d == 0:
            h = 2 * np.pi * k / n; ridge = np.array([np.cos(h), np.sin(h), 0]) * radius / np.cos(np.pi / n)
            way = unit(Z * z1 - ridge - Z * z0); wide = unit(np.cross(Z, ridge))
            kit.board(ridge + Z * z0 + Z * 2.0, way, wide, unit(np.cross(way, wide)) * (1 if np.cross(way, wide)[2] > 0 else -1), (-3.5, 3.5), -2, np.linalg.norm(ridge - Z * (z1 - z0)) - 2, 1.6, "T_Planks", segs=[0, 1], edge=0)
    if bottom:
        kit.lathe((0, 0, z0), [(0.1, 0), (radius / np.cos(np.pi / n), 0.1)], n, "T_Planks", 0.25)


def braced(kit, legs, low, high, mat="T_Planks", size=9):
    """X braces between neighbouring legs, and a girt at top and bottom."""
    for a, b in zip(legs, legs[1:] + legs[:1]):
        a, b = np.array([*a, 0.0]), np.array([*b, 0.0])
        kit.beam(a + Z * low, b + Z * high, size * 0.6, size, mat, ends=(False, False)); kit.beam(b + Z * low, a + Z * high, size * 0.6, size, mat, ends=(False, False))
        kit.beam(a + Z * low, b + Z * low, size, size * 1.2, mat, ends=(False, False))


def water_tower(d):
    """Mercy's: legs at (+-130, +-130), tank 430 across from 500 to 800."""
    kit = Kit(d, 34)
    legs = [(-130, -130), (130, -130), (130, 130), (-130, 130)]
    for x, y in legs:
        kit.beam((x, y, -40), (x, y, 478), 24, 24, "T_Planks", up=X, edge=2.2, ends=(False, False))
        if d < 2:
            kit.stone((x, y, 0), (64, 64, 34))
    if d < 2:
        braced(kit, legs, 60, 240); braced(kit, legs, 250, 455)
    for y in (-130, 130):
        kit.beam((-205, y, 474), (205, y, 474), 20, 22, "T_Planks")
    for x in (np.linspace(-190, 190, 7) if d == 0 else (-160, 0, 160)):
        kit.beam((x, -205, 492), (x, 205, 492), 12, 16, "T_Planks")
    tank(kit, 215, 500, 796, 56, 6)
    cone_roof(kit, 240, 794, 925)
    if d < 2:  # A ladder up the side facing the yard, and the pipe down.
        for y in (-22, 22):
            kit.beam((-228, y, 0), (-228, y, 800), 5, 7, "T_Planks", up=Y)
        for z in np.arange(30, 800, 33 if d == 0 else 66):
            kit.beam((-228, -22, z), (-228, 22, z), 3.4, 3.4, "T_Pine", ends=(False, False), edge=0)
        kit.rod((0, 0, -20), (0, 0, 500), 8, 8, 10 if d == 0 else 6, "T_Iron", 0.5, caps=(False, False))
    else:
        kit.rod((0, 0, -20), (0, 0, 500), 8, 8, 4, "T_Iron", 0.5, caps=(False, False)); kit.beam((-228, 0, 0), (-228, 0, 60), 4, 4, "T_Pine")
        kit.panel((0, 0, 2), X, Y, Z, -140, -120, -140, -120, "T_Rock")
    return kit


def water_tank(d):
    """Riggs: the railway's, 340 across from 270 to 530 on a round timber base, its spout to the rails (+y)."""
    kit = Kit(d, 35)
    ring = [(np.cos(a) * 100, np.sin(a) * 100) for a in np.linspace(0, 2 * np.pi, 9)[:-1] + np.pi / 8]
    for x, y in ring:
        kit.beam((x, y, -10), (x, y, 246), 20, 20, "T_Planks", up=X, edge=2.0, ends=(False, False))
    if d < 2:
        braced(kit, ring, 30, 225, size=8)
        kit.lathe((0, 0, 0), [(118, -10), (118, 14), (0.1, 15)], 16 if d == 0 else 8, "T_Rock", 0.52, smooth=False)
    else:
        kit.panel((0, 0, 1), X, Y, Z, -80, 80, -80, 80, "T_Rock")
    for y in (-85, 85):
        kit.beam((-150, y, 246), (150, y, 246), 18, 18, "T_Planks")
    for x in (np.linspace(-140, 140, 6) if d == 0 else (-120, 0, 120)):
        kit.beam((x, -150, 262), (x, 150, 262), 12, 15, "T_Planks")
    tank(kit, 170, 270, 528, 46, 6)
    cone_roof(kit, 182, 527, 590, n=12)
    pipe = [(0, 168, 330), (0, 196, 336), (0, 270, 318), (0, 318, 270)]
    kit.bend(pipe, 11, (10, 6, 4)[d], "T_Iron", 0.5, caps=(False, False))
    if d < 2:
        kit.lathe((0, 318, 270), [(11, 0), (15, 20)], 10 if d == 0 else 6, "T_Iron", 0.5, axis=(0, 0.35, -1))
        kit.bend([(0, 172, 440), (0, 262, 324)], 0.8, 4, "T_Iron", 0.6)
        kit.rod((0, 0, 0), (0, 0, 268), 9, 9, 8, "T_Iron", 0.45, caps=(False, False))
    return kit


# --- Black Creek, 1891 -----------------------------------------------------------------------------------------------

def bunkhouse_end(d):
    """The end wall with the east door, seen from -y by moonlight. Its face is y = 200; the long building runs back to 1600.
    The bar rests in the stirrups at (0, 190, 123)."""
    kit = Kit(d, 41); kit.lean = True
    kit.push(0, (0, 900, 0))
    hx, hy, top, rise = 580, 700, 296, 250
    door_ = (-80, 80, 0, 210)
    footing(kit, hx, hy, 12, high=10, proud=3, big=60)
    def wall(name, half):
        front = name == "front"
        own = [door_] if front else []
        pick = lambda u, v: "T_Planks"
        kit.fill((0, 4.6 if front else 5, 0), X, Z, -Y, -half, half, 6, top, pick, step=26 if front else 40, holes=own, thick=2.4, battens=(pick, 6, 2.0) if front or d == 0 else None, backing="T_TarPaper" if front else None, ragged=0.8, sides=False)
        if front:
            frame(kit, *door_, wide=13, proud=4.5, mat="T_Planks", sill=False, depth=26, head=5)
            for s in (1, -1):  # Two leaves, hung from their outer edges.
                kit.push(0 if s > 0 else 180, (-79 if s > 0 else 79, 27.5, 0))
                if s > 0:
                    leaf(kit, 78.5, 208, ledges=False, handle=False, count=3)
                else:
                    kit.pop(); kit.push(0, (0.5, 27.5, 0)); kit.fill((0, 0.3, 0), X, Z, -Y, 0, 78.5, 1, 208, "T_Planks", step=26, thick=2.8, tilt=0.12, gap=0.5)
                    for z in (45, 175):
                        strap_hinge(kit, (78.5, -2.5, z), -X, -Y, 56)
                kit.pop()
            kit.panel((0, 31, 0), X, Z, -Y, -110, 110, -5, 225, "T_Planks", 0.0)  # Nothing shows through the cracks.
            for x in (-98, 98):
                stirrup(kit, (x, 0, 118.4), -Y)
    four_walls(kit, hx, hy, 0, top, wall)
    corner_boards(kit, hx, hy, 6, top, "T_Planks", at=0.4, thick=3.4, wide=14)
    kit.push(90, (0, 0, 0))
    gable_roof(kit, hy, hx, top + 2, rise, over_x=46, over_y=40, trim="T_Planks", under="T_Planks", rafters=False, soffit=False)
    kit.pop()
    kit.fill((0, -hy + 4.6, 0), X, Z, -Y, -hx, hx, top, lambda u: top + 9 + rise * (1 - abs(u) / hx), "T_Planks", step=26, thick=2.4, battens=("T_Planks", 6, 2.0), backing="T_TarPaper", breaks=(0,), sides=False)
    if d < 2:
        kit.board((0, -hy, 8), X, Y, Z, (-34, 0), -96, 96, 4, "T_Planks", 0.55)
    kit.pop()
    return kit


def door_bar(d):
    """Origin at its middle; 236 x 12 x 14."""
    kit = Kit(d, 42)
    kit.beam((-118, 0, 0), (118, 0, 0), 12, 14, "T_Pine", edge=1.8, shade=0.44)
    if d == 0:
        for x in (-98, 98):  # Rubbed bright where the iron holds it.
            kit.board((x, 0, 7.02), Y, X, Z, (-5, 5), -4, 4, 0.05, "T_Pine", 0.8, sides=False, ends=(False, False), segs=[0, 1], edge=0)
    return kit


def ruin_chimney(d):
    kit = Kit(d, 43)
    r = kit.r
    hx, hy = 75, 85
    def block(low, high, hx, hy, x=0.0, y=0.0, hole=None, shade=0.5):
        kit.push(0, (x, y, 0))
        def wall(name, half):
            kit.fill((0, 0, 0), X, Z, -Y, -half, half, low, high, "T_Brick", holes=[hole] if hole and name == "right" else (), thick=0, flat=True, shade=shade)
        four_walls(kit, hx, hy, low, high, wall)
        kit.panel((0, 0, high), X, Y, Z, -hx, hx, -hy, hy, "T_Brick", 0.55)
        kit.pop()
    block(-40, 150, hx, hy, hole=(-48, 48, 0, 88))
    # The fireplace, black inside.
    kit.push(90, (hx, 0, 0))
    for u, n in ((-48, X), (48, -X)):
        kit.panel((u, 0, 0), Y, Z, n, 0, 55, 0, 88, "T_Brick", 0.05)
    kit.panel((0, 55, 0), X, Z, -Y, -48, 48, 0, 88, "T_TarPaper", 0.1); kit.panel((0, 0, 88), X, Y, -Z, -48, 48, 0, 55, "T_TarPaper", 0.05); kit.panel((0, 0, 0.5), X, Y, Z, -48, 48, 0, 55, "T_TarPaper", 0.3)
    if d < 2:
        kit.board((0, 0, 88), X, Z, -Y, (0, 16), -62, 62, 3, "T_Rock", 0.6, segs=[0, 1])
    kit.pop()
    block(150, 176, hx - 9, hy - 10); block(176, 372, hx - 20, hy - 22)
    if d < 2:  # Where the top came down.
        for k in range(3):
            block(372, 372 + (46, 30, 15)[k] - 0.0, 15 + 3 * k, hy - 24, x=-36 + 32 * k)
        for k in range(10 if d == 0 else 4):
            kit.push(r.uniform(0, 180), (hx + r.uniform(20, 95), r.uniform(-90, 90), 0))
            kit.beam((-10, 0, 3), (10, 0, 3 + r.uniform(0, 4)), 9, 7, "T_Brick", edge=0)
            kit.pop()
    else:
        block(372, 402, 40, hy - 24)
        kit.panel((hx + 0.5, 0, 0), Y, Z, X, -62, 62, 88, 104, "T_Rock", 0.6)
    return kit


def ruin_footing(d):
    """A tumbled footing 800 long; the shorter walls use it at 0.775."""
    kit = Kit(d, 44)
    r = kit.r
    if d == 2:
        for a, b, h in ((-400, -120, 42), (-120, 180, 26), (180, 400, 48)):
            kit.beam((a, 0, h - 45), (b, 0, h - 45), 40, 90, "T_Rock", ends=(True, True))
        return kit
    kit.beam((-396, 0, -18), (396, 0, -18), 30, 62, "T_Rock", shade=0.3, edge=0)
    for row, step in ((0, 48), (1, 44)):
        at = -400.0
        while at < 392:
            w = r.uniform(0.7, 1.35) * step * (1 if d == 0 else 1.6)
            broken = np.sin(at / 95.0 + 1.2) > -0.15
            if row == 0 or broken:
                kit.stone((at + w / 2, r.uniform(-3, 3), 4 + row * 24 + r.uniform(-4, 4)), (w * 1.02, 42 - 5 * row, 32), sides=(3, 6) if d == 0 else (2, 5))
            at += w
    return kit


def charred_beam(d):
    kit = Kit(d, 45)
    kit.beam((-260, 0, 0), (120, 0, 0), 24, 21, "T_TarPaper", edge=3, shade=0.35, ends=(True, False))
    kit.beam((120, 0, 0), (260, 2, -2), 17, 15, "T_TarPaper", edge=3, shade=0.25, ends=(d < 2, True))
    return kit


# --- 4. the yard and the roads -----------------------------------------------------------------------------------------

def bridge(d):
    """Origin: middle of the deck, 5 cm under its top, x along the road. Deck 3000 x 380; the ends lie on the banks."""
    kit = Kit(d, 51)
    r = kit.r
    kit.fill((0, 0, -3), X, Y, Z, -1500, 1500, -190, 190, lambda u, v: "T_Pine" if r.random() < 0.10 else "T_Planks", step=30, thick=8, tilt=0.5, gap=1.6, ragged=5, sides=False, wander=0.11)
    kit.panel((0, 0, -3), X, Y, Z, -1498, 1498, -182, 182, "T_Planks", 0.0)
    if d < 2:
        for x in (-1500, 1500):
            kit.panel((x, 0, 0), Y, Z, X * np.sign(x), -188, 188, -22, 5, "T_Planks", 0.4)
    for y in (-150, -50, 50, 150) if d < 2 else (-170, 170):
        kit.beam((-1490, y, -16), (1490, y, -16), 22, 26, "T_Planks")
    for y in (-184, 184):
        for k in range(9):
            x = -1320 + 330 * k
            kit.beam((x, y, -45), (x, y, 96 + (r.uniform(-2, 3) if d == 0 else 0)), 14, 14, "T_Planks", up=X, edge=1.5)
            if d == 0 and k % 2 == 0:
                kit.beam((x, y + np.sign(y) * 44, -14), (x, y + np.sign(y) * 6, 50), 8, 8, "T_Planks")
        for a, b in zip((-1350, -450, 450), (-450, 450, 1350)):
            kit.beam((a - 6, y - np.sign(y) * 9, 88), (b + 6, y - np.sign(y) * 9, 88 + (r.uniform(-1.5, 1.5) if d == 0 else 0)), 6, 15, "T_Planks")
            if d < 2:
                kit.beam((a - 6, y - np.sign(y) * 9, 44), (b + 6, y - np.sign(y) * 9, 44), 5, 13, "T_Planks")
        kit.beam((-1490, y - np.sign(y) * 8, 11), (1490, y - np.sign(y) * 8, 11), 14, 12, "T_Planks")  # Wheel guard.
    for x in (-500, 500):
        for y in (-130, 0, 130) if d < 2 else (-130, 130):
            kit.rod((x, y * 1.18, -335), (x, y, -34), 18, 16, (10, 6, 4)[d], "T_Bark", 0.5, caps=(False, False))
        kit.beam((x, -190, -40), (x, 190, -40), 28, 26, "T_Planks")
        if d < 2:
            kit.beam((x + 17, -150, -260), (x + 17, 140, -60), 6, 18, "T_Planks"); kit.beam((x - 17, 150, -260), (x - 17, -140, -60), 6, 18, "T_Planks")
    if d < 2:
        for x in (-1400, 1400):  # Cribbed stone where the deck meets the bank.
            for k in range(8 if d == 0 else 4):
                kit.stone((x + r.uniform(-30, 30), -170 + k * (340 / (7 if d == 0 else 3)), -52 + r.uniform(-8, 8)), (90, 62 if d == 0 else 120, 58), sides=(3, 6))
    else:
        for x in (-1400, 1400):
            kit.beam((x, -190, -52), (x, 190, -52), 90, 58, "T_Rock", edge=0)
        kit.panel((0, 0, 5.2), X, Y, Z, 300, 330, -190, 190, "T_Pine")
    return kit


def split_post(kit, x, y, low, high, size, mat="T_Planks", turn=0.0):
    """A post split from a log: not quite square, its top cut to shed rain."""
    kit.push(turn, (x, y, 0))
    s = size / 2
    lean = kit.r.uniform(-1.5, 1.5, 2) if kit.detail == 0 else (0, 0)
    a, b = np.array([0, 0, low]), np.array([*lean, high])
    up = X
    kit.beam(a, b, size, size, mat, up=up, edge=size * 0.17, ends=(False, True))
    kit.pop()


def fence_rail(d):
    """One bay: a post at the origin and two rails running 300 along x to the next."""
    kit = Kit(d, 52)
    split_post(kit, 0, 0, -30, 135, 15)
    for z, y in ((60, -9), (115, -9)):
        kit.beam((-14, y - 1.6, z + 1.2), (314, y + 1.4, z - 1.2), 5.5, 13, "T_Planks", edge=1.6, shade=0.54)
        if d == 0:
            kit.lathe((0, y - 4.2, z), [(1.0, 0), (0.8, 0.5), (0, 0.6)], 5, "T_Iron", 0.7, axis=-Y)
    if d:
        kit.panel((-1, -13.4, 114), X, Z, -Y, 0, 2, 0, 2, "T_Iron", 0.6)
    return kit


def fence_post(d):
    kit = Kit(d, 53)
    split_post(kit, 0, 0, -30, 125, 13)
    return kit


def hitching_rail(d):
    kit = Kit(d, 54)
    for x in (-110, 110):
        split_post(kit, x, 0, -30, 104, 15)
        if d == 0:
            kit.lathe((x, -8, 72), [(1.0, 0), (1.0, 1.2)], 6, "T_Iron", 0.6, axis=-Y)
            ring = [np.array([x + np.cos(a) * 4, -10, 67 + np.sin(a) * 4]) for a in np.linspace(0, 2 * np.pi, 9)]
            kit.bend(ring, 0.6, 4, "T_Iron", 0.62, caps=(False, False))
    if d:
        kit.panel((-111, -7.8, 70), X, Z, -Y, 0, 2, 0, 2, "T_Iron", 0.6)
    kit.rod((-142, 0, 109), (142, 0, 107), 6.4, 5.6, (10, 6, 4)[d], "T_Pine", [0.50, 0.55], caps=(True, True), cap_mat="T_LogEnd")
    return kit


def trough(d):
    """300 x 90 x 56, open: 278 x 68 inside, so the game's water fits."""
    kit = Kit(d, 55)
    hx, hy = 150, 45
    for s in (-1, 1):
        for z0, z1 in ((4, 21), (21.4, 38), (38.4, 55.5)) if d < 2 else ((4, 55.5),):
            kit.board((0, s * 34.5, 0), X, Z, Y * s, (z0, z1), -hx + 4, hx - 4, 5, "T_Planks", back=True, segs=[0, 0.1, 0.5, 0.9, 1] if d == 0 else [0, 1])
        kit.board((s * 139.5, 0, 0), Y, Z, X * s, (4, 55.5), -34.5, 34.5, 5, "T_Planks", back=True, segs=[0, 1])
        for x in (-120, 0, 120) if d < 2 else ():
            kit.board((x, s * 39.5, 0), Z, X, Y * s, (-5, 5), 0, 52, 5, "T_Planks", 0.44, segs=[0, 1])
            if d == 0:
                kit.board((x, s * 44.5, 46), X, Z, Y * s, (-1.6, 1.6), -5.4, 5.4, 0.6, "T_Iron", 0.55, segs=[0, 1], edge=0)
    kit.panel((0, 0, 8), X, Y, Z, -139.5, 139.5, -34.5, 34.5, "T_Planks", 0.25)
    for x in (-105, 105):
        kit.beam((x, -44, 2), (x, 44, 2), 16, 5, "T_Planks", up=Z)
    if d:
        kit.panel((149.8, 0, 50), Y, Z, X, 0, 2, 0, 2, "T_Iron", 0.5)
    return kit


def sign_post(d):
    kit = Kit(d, 56)
    split_post(kit, 0, 0, -30, 245, 13)
    if d < 2:
        for k in range(5 if d == 0 else 3):
            a = k * 1.3
            kit.stone((np.cos(a) * 15, np.sin(a) * 15, 1), (22, 20, 14), sides=(3, 5))
    else:
        kit.panel((0, 0, 1), X, Y, Z, -14, 14, -14, 14, "T_Rock")
    return kit


def sign_board(d):
    """176 x 25 x 5, middle at the origin, both faces smooth and pale enough to letter. The +x end is cut to a point."""
    kit = Kit(d, 57)
    outline = [(-88, -12.5), (76, -12.5), (88, 0), (76, 12.5), (-88, 12.5), (-86, 3)]
    if d == 0:
        outline = [(-88, -12.5), (-20, -12.1), (76, -12.5), (88, 0), (76, 12.4), (10, 12.6), (-87, 12.5), (-86, 4)]
    uv = kit.lay("T_Pine", 25)
    for s in (-1, 1):
        inset = 0.8 if d == 0 else 0
        small = [(x * (1 - inset / 88), z * (1 - inset / 12.5)) for x, z in outline]
        kit.face([(x, s * 2.5, z) for x, z in small], Y * s, [uv(x + 88, z + 12.5) for x, z in small], "T_Pine", 0.60)
        for k in range(len(outline)):
            a, b, sa, sb = outline[k], outline[(k + 1) % len(outline)], small[k], small[(k + 1) % len(outline)]
            n = np.array([b[1] - a[1], 0, -(b[0] - a[0])]); n = unit(n if n @ np.array([(a[0] + b[0]) / 2 * 0.1, 0, a[1] + b[1]]) > 0 else -n)
            edge = 2.5 - inset
            if d == 0:
                kit.face([(a[0], s * edge, a[1]), (b[0], s * edge, b[1]), (sb[0], s * 2.5, sb[1]), (sa[0], s * 2.5, sa[1])], unit(n + Y * s), [uv(a[0] + 88, 1), uv(b[0] + 88, 1), uv(b[0] + 88, 2), uv(a[0] + 88, 2)], "T_Pine", 0.8)
            if s == 1:
                kit.face([(a[0], -edge, a[1]), (b[0], -edge, b[1]), (b[0], edge, b[1]), (a[0], edge, a[1])], n, [uv(a[0] + 88, 1), uv(b[0] + 88, 1), uv(b[0] + 88, 5), uv(a[0] + 88, 5)], "T_Pine", 0.45)
        if d == 0:
            for x in (-3, 3):
                kit.lathe((x - 74, s * 2.5, 0), [(0.9, 0), (0.7, 0.4), (0, 0.5)], 5, "T_Iron", 0.6, axis=Y * s)
    if d:
        kit.panel((-74, -2.6, 0), X, Z, -Y, 0, 1, 0, 1, "T_Iron", 0.6)
    return kit


def lamp_post(d):
    """The lantern hangs at (32, 0, 204)."""
    kit = Kit(d, 58)
    split_post(kit, 0, 0, -30, 246, 12)
    kit.beam((-9, 0, 232), (40, 0, 232), 6, 8, "T_Planks", edge=0.9)
    kit.beam((4, 0, 196), (27, 0, 228), 4.5, 6, "T_Planks", ends=(False, False))
    if d < 2:
        kit.bend([(32, 0, 229), (32, 0, 227)], 0.8, 5, "T_Iron", 0.6)
    else:
        kit.panel((32, -3.1, 230), X, Z, -Y, 0, 1, 0, 1, "T_Iron", 0.6)
    return kit


def window_boards(d):
    """One window boarded over until C3_05 mends it: 116 x 116 x 6, middle at the origin, face to -y (turn it 90 for the east wall)."""
    kit = Kit(d, 59)
    kit.fill((0, 3, 0), Z, X, -Y, -58, 58, -58, 58, lambda u, v: "T_Pine" if kit.r.random() < 0.2 else "T_Planks", step=19, thick=2.6, gap=1.6, ragged=2.2, tilt=0.4)
    kit.fill((0, 3, 0), Z, X, Y, -58, 58, -58, 58, "T_Planks", step=19, thick=0.0, gap=1.6, sides=False)
    kit.panel((0, 0, 0), X, Z, -Y, -57, -56, 0, 1, "T_Pine")
    for x in (-34, 34):
        kit.board((x, 0.4, 0), Z, X, -Y, (-5, 5), -55, 55, 2.4, "T_Planks", segs=[0, 1])
    return kit


# --- light and output for each piece ---------------------------------------------------------------------------------

PIECES = {}  # name: (maker, manifest entry, how to light it)


def piece(name, maker, origin, size, replaces, around=None, **how):
    PIECES[name] = (maker, {"origin": origin, "size": size, "replaces": replaces}, around, how)


piece("SM_ReadingRoom", reading_room, "floor, middle of the room", [844, 650, 325], "L_ProofMercy ReadingRoom_* walls and Rafter/FramingPost boxes; at (0, 1200, 0)", around=[reading_room_roof])
piece("SM_ReadingRoomRoof", reading_room_roof, "floor, middle of the room (the same as SM_ReadingRoom)", [896, 696, 520], "nothing: the room was open to the sky; at (0, 1200, 0)", around=[reading_room])
piece("SM_ReadingRoomFloor", reading_room_floor, "floor, middle of the room", [780, 580, 1], "nothing: the yard showed; at (0, 1200, 0)", around=[reading_room], reach=110.0)
piece("SM_ChalkPress", chalk_press, "floor, middle", [160, 110, 1.1], "ChalkedPressRectangle; at (0, 1300, 0)")
piece("SM_Door", door, "hinge edge, floor level; x along the door, face to -y", [84, 13, 206], "Door in BuildSets")

GROUND = "middle of the footprint, ground level"
piece("SM_Bunkhouse", bunkhouse, GROUND, [1190, 700, 460], "Cabin(-2700, 2500, yaw 180)")
piece("SM_Cookhouse", cookhouse, GROUND, [850, 640, 550], "Cabin(2700, -1700, yaw 90)")
piece("SM_LineShack", line_shack, GROUND, [540, 470, 460], "Cabin(66500, -23500, yaw -35)")
piece("SM_ClaimCabin", claim_cabin, GROUND, [830, 560, 560], "Cabin(31500, 35900, yaw 135)")
piece("SM_CompanyHouse", company_house, GROUND + "; front is -x", [620, 560, 510], "L_ProofMercy Store, House_A, House_B; at (1400, 0 / 800 / 1600, 0)")
piece("SM_Archive", archive, GROUND, [1545, 990, 850], "Cabin(-23100, 73900, yaw 180) and its three back windows")
piece("SM_Platform", platform, GROUND, [1500, 800, 20], "RoadSet cube at (900, StationY + 900, 10)")
piece("SM_Depot", depot, "middle of the building, on the platform", [816, 640, 460], "RoadSet cubes at (1100, StationY + 1050, 180) and (1100, StationY + 1000, 350); place at (1100, StationY + 1050, 20)")
piece("SM_PostCounter", post_counter, "middle, on the platform", [264, 48, 100], "RoadSet cube at (950, StationY + 830, 70); place at (950, StationY + 830, 20)")
piece("SM_WaterTower", water_tower, GROUND, [490, 490, 925], "Yard legs, cylinder and cone at (3000, 3000)")
piece("SM_WaterTank", water_tank, GROUND, [370, 520, 590], "RoadSet cylinders at (-500, StationY + 1100)")
piece("SM_BunkhouseEnd", bunkhouse_end, "the Bunkhouse place itself, ground level; the wall's face is y = 200", [1240, 1500, 560], "Creek walls, lintel, door, roof and stirrups; at FPlaces::Bunkhouse", ground=True)
piece("SM_DoorBar", door_bar, "middle", [236, 12, 14], "Bar", ground=False)
piece("SM_RuinChimney", ruin_chimney, "middle, ground level; hearth to +x", [240, 180, 460], "ruin chimney at (-380, 0) in each house")
piece("SM_RuinFooting", ruin_footing, "middle, ground level", [800, 44, 90], "ruin footings at (0, -260) and, at x scale 0.775, (0, 260)")
piece("SM_CharredBeam", charred_beam, "middle", [520, 26, 22], "the fallen beam at (150, 40, 20)", ground=False)
piece("SM_Bridge", bridge, "middle of the deck, 5 cm under its top", [3000, 440, 435], "the creek bridge set, same origin", floor=-300.0)
piece("SM_FenceRail", fence_rail, "foot of its post; rails run 300 along +x", [328, 18, 135], "corral rails and posts, edge gates (3 bays)")
piece("SM_FencePost", fence_post, "foot", [13, 13, 125], "roadside and claim posts")
piece("SM_HitchingRail", hitching_rail, "middle, ground level", [284, 24, 115], "nothing: new")
piece("SM_Trough", trough, "middle, ground level", [300, 90, 56], "Yard cube at (-1900, 260, 28)")
piece("SM_SignPost", sign_post, "foot", [40, 40, 245], "Sign's cylinder")
piece("SM_SignBoard", sign_board, "middle of the board; x along it, pointed end +x", [176, 5, 25], "Sign's boards", ground=False)
piece("SM_LampPost", lamp_post, "foot; arm to +x", [50, 13, 246], "NightLamps posts and arms at (-470, -130) and (-960, -390)")
piece("SM_WindowBoards", window_boards, "middle; face to -y", [116, 116, 6], "WindowBoards in L_Mercy_OldWindows; at (413, 1050 / 1350, 150), yaw 90", ground=False)


def build(names):
    entries = []
    for name in names:
        maker, entry, around, how = PIECES[name]
        fresh()
        counts, low, high = [], None, None
        kits = [maker(d) for d in range(3)]
        mats = sorted({f[3] for f in kits[0].faces})
        kits = [k for k in kits]
        for d, kit in enumerate(kits):
            others = [m(min(d, 1)) for m in around] if around else []
            stray = {f[3] for f in kit.faces} - set(mats)
            if stray:
                raise RuntimeError(f"{name}: level {d} has {stray}, which level 0 has not")
            count, a, b = write(name, d, kit, light(kit, others, rays=(22, 16, 12)[d], **how), mats)
            counts.append(count)
            if d == 0:
                low, high = a, b
        print("built", name, counts, "triangles", np.round(low, 1), "to", np.round(high, 1), mats, flush=True)
        entries.append({"mesh": name, "kind": "static", "surface": "tiled", "materials": mats, **entry, "min": [round(float(v), 1) for v in low], "max": [round(float(v), 1) for v in high], "triangles": counts})
    record("buildings", entries)


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not wanted or "textures" in wanted:
        paint_textures()
    if [w for w in wanted if w.startswith("T_")]:
        paint_textures([w for w in wanted if w.startswith("T_")])
    build([n for n in PIECES if not wanted or n in wanted])
