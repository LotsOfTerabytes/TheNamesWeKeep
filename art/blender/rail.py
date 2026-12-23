"""The rail corridor: track, engine and tender, three cars, and what stands beside the line. Same boards as buildings.py.

blender -b --factory-startup -P art/blender/rail.py -- [textures | T_Name | SM_Name ...]      (nothing named: everything)

Axes are Unreal's, as in buildings.py. Everything that runs on the line is made for the same origin as SM_Track: the ground, in the
middle of the rails. So the wheels stand on z 30, the top of the rail, and a train put at the track's own height is on it. Every
vehicle's couplers end exactly at half its length: put two at (half + half) apart and they are coupled.
The engine is our own design, an eight-wheeler of a kind any small line had by 1903. No lettering anywhere: plates are blank.
The pay car alone wears the company's blue-black and gilt. How it all looks is a proposal, waiting for the owner.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings as b
import county
from buildings import Kit, X, Y, Z, unit, ramp, streaks, REPEAT, four_walls

TOP = 30.0        # Top of the rail.
RAIL = 75.0       # Middle of each rail, from the middle of the line.
FLOOR = 130.0     # Floor of the cars.
COUPLER = 114.0   # Middle of every coupler.
PI2 = 2 * np.pi

for name in ("T_Oxide", "T_Livery"):
    b.STRIPS[name] = ("u", [(k / 8, (k + 1) / 8) for k in range(8)])


# --- paints ----------------------------------------------------------------------------------------------------------------

# T_Rail: small pictures, 8 across and 4 up, used as T_Office is.
CELLS = ["bright", "steel", "brass", "copper", "black", "oxide", "red", "white",
         "cream", "gilt", "rust", "railtop", "coal", "lens", "lensred", "lensgreen",
         "dial", "wood", "handle", "leather", "grease", "canvas", "tin", "reflector",
         "plate", "dark", "straw", "blanket", "tick", "green", "ash", "rope"]


def rail_sheet():
    n = 256; s = (n, n)
    y, x = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij")
    soft = lambda k: 0.10 * paint.noise(s, 6, k) + 0.05 * paint.noise(s, 24, k + 1)
    weave = lambda k: 0.05 * streaks(s, 16, 1.0, k) + 0.05 * streaks(s, 16, 1.0, k + 1).T
    mix = lambda v, stops, size=4: paint.brush(ramp(v, stops), size)
    chip = lambda k, rare: paint.smooth(rare, rare + 0.3, paint.noise(s, 14, k) + 0.5 * paint.noise(s, 44, k + 1))[:, :, None]
    over = lambda base, k, rare, colour: base * (1 - chip(k, rare)) + np.array(colour) / 255 * chip(k, rare)
    c = {}
    c["bright"] = mix(0.55 + soft(1) + 0.07 * streaks(s, 50, 3, 3), [(96, 98, 100), (134, 136, 135), (170, 170, 164), (204, 201, 191)])
    c["steel"] = mix(0.5 + soft(5) + 0.05 * streaks(s, 40, 3, 7), [(62, 63, 67), (90, 91, 93), (120, 119, 116), (152, 148, 140)])
    c["brass"] = mix(0.5 + soft(9) + 0.05 * streaks(s, 40, 4, 11), [(78, 62, 40), (118, 98, 64), (152, 131, 90), (182, 163, 120)])
    c["copper"] = mix(0.45 + soft(13), [(70, 48, 40), (104, 74, 60), (136, 100, 82), (164, 130, 108)])
    c["black"] = over(mix(0.46 + soft(15), [(34, 35, 38), (50, 51, 54), (70, 70, 71), (98, 96, 93)]), 17, 2.0, (92, 82, 74))
    c["oxide"] = over(mix(0.5 + soft(19), [(66, 42, 36), (92, 58, 48), (116, 76, 62), (140, 98, 80)]), 21, 1.9, (62, 52, 48))
    c["red"] = over(mix(0.5 + soft(23), [(112, 42, 38), (138, 56, 48), (158, 74, 62), (176, 98, 82)]), 25, 2.0, (96, 74, 64))
    c["white"] = over(mix(0.6 + soft(27), [(168, 164, 152), (196, 192, 180), (216, 212, 199), (230, 226, 214)]), 29, 2.0, (120, 106, 92))
    c["cream"] = mix(0.55 + soft(31), [(150, 138, 108), (178, 166, 134), (200, 189, 158), (216, 206, 178)])
    c["gilt"] = mix(0.5 + soft(33) + 0.06 * streaks(s, 40, 3, 35), [(118, 92, 44), (152, 122, 62), (180, 148, 82), (204, 176, 112)])
    c["rust"] = mix(0.5 + soft(37) + 0.07 * paint.noise(s, 50, 39), [(60, 47, 42), (88, 68, 57), (114, 90, 74), (138, 114, 94)])
    c["railtop"] = mix(0.55 + 0.14 * streaks(s, 90, 5, 41) + 0.05 * paint.noise(s, 20, 43), [(108, 108, 110), (146, 147, 147), (180, 180, 176), (212, 210, 202)], 3)
    lump = paint.noise(s, 16, 45) + 0.7 * paint.noise(s, 34, 46)
    c["coal"] = mix(0.34 + 0.12 * lump + 0.16 * paint.smooth(0.9, 1.6, lump), [(20, 20, 23), (36, 36, 40), (58, 58, 63), (98, 99, 104), (150, 150, 150)], 5)
    r = np.hypot(x - 128, y - 128) / 128
    c["lens"] = mix(0.55 - 0.30 * np.abs(np.sin(r * 9)) * 0.5 + 0.35 * paint.smooth(0.25, 0.0, np.abs((x - y) / 128 + 0.5)) + soft(47) * 0.5, [(96, 104, 106), (142, 150, 148), (188, 192, 184), (226, 226, 214)], 5)
    c["lensred"] = mix(0.5 - 0.35 * r + 0.5 * paint.smooth(0.3, 0.0, np.hypot(x - 92, y - 168) / 128) + soft(49) * 0.4, [(74, 20, 24), (112, 32, 34), (150, 52, 50), (196, 120, 110)], 5)
    c["lensgreen"] = mix(0.5 - 0.35 * r + 0.5 * paint.smooth(0.3, 0.0, np.hypot(x - 92, y - 168) / 128) + soft(51) * 0.4, [(16, 48, 44), (30, 78, 70), (58, 112, 98), (134, 172, 152)], 5)
    # A pressure dial: ticks and a needle, no figures.
    face = ramp(0.7 + soft(53) * 0.4, [(170, 164, 148), (204, 198, 182), (226, 221, 207)])
    a = np.arctan2(y - 128, x - 128); ink = np.zeros(s, dtype=np.float32)
    ink[(np.abs(np.sin(a * 10)) < 0.16) & (r > 0.66) & (r < 0.86)] = 0.9
    way = np.radians(118); side = np.abs((x - 128) * np.sin(way) - (y - 128) * np.cos(way)); fore = (x - 128) * np.cos(way) + (y - 128) * np.sin(way)
    ink[(side < 4) & (fore > -22) & (fore < 86)] = 0.9; ink[r < 0.09] = 0.9
    c["dial"] = paint.brush(face * (1 - ink[:, :, None]) + np.array([44, 40, 38]) / 255 * ink[:, :, None], 2)
    c["wood"] = mix(0.5 + 0.16 * streaks(s, 60, 3, 55) + soft(57), [(72, 46, 34), (104, 68, 48), (134, 94, 66), (162, 122, 88)])
    c["handle"] = mix(0.55 + 0.12 * streaks(s, 60, 3, 59) + soft(61), [(112, 86, 58), (146, 116, 80), (176, 146, 106), (200, 174, 136)])
    c["leather"] = mix(0.5 + soft(63), [(48, 36, 31), (70, 52, 43), (94, 72, 58), (122, 98, 80)])
    c["grease"] = mix(0.4 + soft(65) + 0.2 * paint.smooth(0.8, 1.6, streaks(s, 40, 6, 67)), [(20, 20, 22), (34, 33, 35), (54, 52, 52), (88, 84, 80)])
    c["canvas"] = mix(0.5 + soft(69) + weave(70), [(104, 98, 80), (134, 127, 106), (160, 153, 130), (182, 176, 153)])
    c["tin"] = mix(0.5 + soft(71) + 0.05 * streaks(s, 40, 3, 73), [(84, 86, 86), (116, 118, 116), (146, 147, 142), (178, 176, 168)])
    c["reflector"] = mix(0.9 - 0.55 * r + 0.10 * np.sin(a * 12) * (r < 1), [(92, 96, 96), (142, 146, 142), (190, 190, 180), (228, 226, 212)], 5)
    # Riveted plate: a row along the top and the foot, one upright seam.
    edge = np.minimum(y, n - y); studs = np.zeros(s, dtype=np.float32)
    for px in range(8, n, 16):
        for py in (14, n - 14):
            studs += paint.smooth(4.6, 2.4, np.hypot(x - px, y - py)) - 0.7 * paint.smooth(4.4, 2.0, np.hypot(x - px - 2, y - py + 3)) * (np.hypot(x - px, y - py) > 3)
    c["plate"] = mix(0.42 + soft(75) + 0.34 * studs - 0.2 * (np.abs(edge - 25) < 1.6), [(28, 32, 32), (44, 50, 49), (66, 73, 70), (98, 104, 98)], 2)
    c["dark"] = mix(0.35 + soft(77) * 0.6, [(14, 14, 16), (24, 24, 27), (38, 37, 40)])
    c["straw"] = mix(0.5 + 0.15 * streaks(s, 18, 1.4, 79) + soft(80), [(110, 92, 60), (146, 125, 84), (178, 157, 112), (202, 184, 142)], 3)
    c["blanket"] = mix(0.5 + soft(81) + weave(82) - 0.22 * (np.abs(y - 200) < 14), [(62, 66, 66), (86, 91, 88), (112, 115, 109)])
    stripe = paint.smooth(-0.12, 0.12, np.sin(x / n * PI2 * 7))[:, :, None] * 0.35
    c["tick"] = mix(0.55 + soft(83) + weave(84), [(150, 144, 130), (182, 176, 160), (204, 199, 184)]) * (1 - stripe * np.array([1.0, 0.9, 0.8]))
    c["green"] = over(mix(0.5 + soft(85), [(34, 44, 39), (50, 64, 56), (70, 86, 75), (98, 112, 98)]), 87, 2.1, (96, 84, 72))
    c["ash"] = mix(0.5 + soft(89) + 0.1 * paint.noise(s, 50, 91), [(80, 76, 72), (112, 106, 98), (146, 138, 126)])
    c["rope"] = mix(0.5 + soft(93) + 0.16 * np.sin((x + y) * PI2 / 16), [(104, 88, 66), (138, 120, 92), (168, 150, 119), (192, 176, 146)], 3)
    out = np.zeros((n * 4, n * 8, 3), dtype=np.float32)
    for k, name in enumerate(CELLS):
        out[(k // 8) * n:(k // 8 + 1) * n, (k % 8) * n:(k % 8 + 1) * n] = c[name]
    paint.save("T_Rail", out)


def paint_textures(only=None):
    n = 1024
    want = lambda name: not only or name in only
    if want("T_Rail"):
        rail_sheet()
    if want("T_Oxide"):  # Box-car brown: iron oxide in oil, gone dusty and split by sun.
        county.coat_of(401, [(78, 54, 46), (104, 70, 58), (126, 88, 72), (148, 110, 90)], [(82, 72, 63), (117, 104, 90), (146, 132, 115), (172, 158, 139)], 1.7, "T_Oxide")
    if want("T_Livery"):  # The company's blue-black, kept up.
        county.coat_of(441, [(20, 27, 37), (28, 37, 50), (38, 50, 65), (58, 70, 84)], [(56, 56, 58), (82, 80, 78), (108, 102, 94), (132, 124, 112)], 2.5, "T_Livery", 0.3)
    if want("T_EngineGreen"):  # Enamel on iron: broad soft wiping marks, a little rain-streaked dust.
        value = 0.44 + 0.07 * paint.noise((n, n), 5, 461) + 0.05 * paint.noise((n, n), 18, 462) + 0.05 * streaks((n, n), 60, 7, 463).T
        dust = paint.smooth(0.9, 2.4, streaks((n, n), 80, 5, 464).T + 0.6 * paint.noise((n, n), 7, 465))[:, :, None]
        colour = ramp(value, [(34, 46, 41), (51, 68, 59), (72, 92, 80), (100, 118, 103), (130, 143, 126)]) * (1 - 0.35 * dust) + np.array([128, 118, 102]) / 255 * 0.35 * dust
        paint.save("T_EngineGreen", paint.brush(colour, 8))
    if want("T_Jacket"):
        # Round iron, painted once round: v from the belly, over the top, to the belly again. Upper half of the picture is planished
        # iron, which carries the sky; the lower half is black. Two soft lights high on the shoulders, a dark line at the horizon.
        half = n // 2
        t = (np.arange(half) + 0.5)[:, None] / half; from_top = np.abs(t - 0.5) * 2  # 0 at the top, 1 at the belly.
        x = np.arange(n)[None, :]
        lobe = lambda at, wide: np.exp(-((from_top - at) / wide) ** 2)
        form = 0.42 + 0.30 * lobe(0.24, 0.13) + 0.05 * lobe(0.0, 0.10) - 0.20 * lobe(0.52, 0.10) + 0.12 * lobe(0.70, 0.10) - 0.26 * paint.smooth(0.80, 1.0, from_top)
        out = np.zeros((n, n, 3), dtype=np.float32)
        fold = lambda f: np.concatenate([f, f])[:n]
        mottle = 0.045 * paint.noise((n, n), 26, 471) + 0.05 * streaks((n, n), 46, 8, 472).T + 0.04 * paint.noise((n, n), 6, 473)
        seam = paint.smooth(2.2, 0.8, np.abs((x % 512) - 256))
        value = np.zeros((n, n), dtype=np.float32)
        value[half:] = form + mottle[half:] - 0.10 * seam
        value[:half] = 0.10 + 0.62 * form + 0.7 * mottle[:half]
        iron = ramp(value, [(38, 44, 48), (62, 72, 78), (92, 104, 110), (130, 142, 146), (176, 184, 182), (206, 210, 204)])
        black = ramp(value, [(24, 25, 28), (40, 41, 45), (62, 63, 66), (92, 93, 94), (130, 129, 126)])
        rust = paint.smooth(1.5, 2.6, paint.noise((n, n), 10, 474) + 0.6 * paint.noise((n, n), 34, 475))[:, :, None] * 0.45
        black = black * (1 - rust) + np.array([96, 78, 66]) / 255 * rust
        out[half:] = iron[half:]; out[:half] = black[:half]
        soft = paint.brush(out, 7)
        edge = np.minimum(np.arange(n), n - 1 - np.arange(n)); near = (np.minimum(edge, np.abs(np.arange(n) - half)) < 9)[:, None, None]
        paint.save("T_Jacket", np.where(near, out, soft))
    if want("T_Ballast"):  # Broken stone, cinders between.
        r = np.random.default_rng(481); y, x = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
        near = np.full((n, n), 1e9, dtype=np.float32); second = near.copy(); own = np.zeros((n, n), dtype=int)
        pts = r.random((900, 2)) * n
        for k, (px, py) in enumerate(pts):
            reach = 70
            ix = np.arange(int(px) - reach, int(px) + reach) ; iy = np.arange(int(py) - reach, int(py) + reach)
            d = np.hypot((ix - px)[None, :] * 0.9, (iy - py)[:, None]).astype(np.float32); g = np.ix_(iy % n, ix % n)
            a, c, o = near[g], second[g], own[g]
            closer = d < a
            second[g] = np.where(closer, a, np.minimum(c, d)); near[g] = np.where(closer, d, a); own[g] = np.where(closer, k, o)
        gap = second - near; tone = r.normal(0, 0.13, len(pts))[own]; warm = r.random(len(pts))[own]
        dy = (y - pts[own][:, :, 1] + n / 2) % n - n / 2
        value = 0.46 + tone + 0.05 * paint.noise((n, n), 40, 482) + 0.10 * np.clip(dy / 18, -1, 1)
        value = value - 0.42 * paint.smooth(9, 1, gap + 2 * paint.noise((n, n), 60, 483)) - 0.10 * paint.smooth(0.3, 1.6, paint.noise((n, n), 5, 484))
        colour = ramp(value, [(48, 44, 42), (84, 78, 72), (118, 111, 102), (150, 142, 130), (178, 170, 156)]) * (1 + (warm[:, :, None] - 0.5) * np.array([0.14, 0.03, -0.10]))
        paint.save("T_Ballast", paint.brush(colour, 4))


# --- kit ---------------------------------------------------------------------------------------------------------------------

SHEETS = {"T_Rail": (CELLS, 8, 4), "T_Office": (county.CELLS, 8, 4)}  # Pages of small pictures: their names, across, up. rooms.py and others add theirs.


class Yard(county.County):
    """The county's kit, with any number of picture pages. "T_Rail:name" lays cloth from one; "T_Rail!name" shows all of it once."""

    def lay(self, mat, width):
        if ":" in mat or "!" in mat:
            return lambda a, w: (a / REPEAT, w / REPEAT)
        return Kit.lay(self, mat, width)

    def show(self, name, points, normal, shade=0.5, sheet="T_Office"):
        self.face(points, normal, [(0, 0), (1, 0), (1, 1), (0, 1)], f"{sheet}!{name}", shade)

    def settle(self):
        for k, (pts, ns, uv, mat, shades) in enumerate(self.faces):
            whole = "!" in mat
            if ":" not in mat and not whole:
                continue
            sheet, name = mat.replace("!", ":").split(":")
            cells, wide, high = SHEETS[sheet]; cell = cells.index(name)
            if not whole:
                uv = (uv - uv.min(axis=0)) * REPEAT / 60.0
                far = uv.max(axis=0); uv = uv * np.minimum(1.0, 1.0 / np.maximum(far, 1e-6)); far = np.minimum(far, 1.0)
                uv = uv + self.r.random(2) * (1 - far)
            uv = 0.02 + 0.96 * uv
            self.faces[k] = (pts, ns, np.stack([(cell % wide + uv[:, 0]) / wide, (cell // wide + uv[:, 1]) / high], axis=1), sheet, shades)
        return self

    def drum(self, a, axis, profile, sides, black=False, shade=0.5, caps=(None, None), start=0.0):
        """A round body lying down, wearing T_Jacket the right way up: profile is (radius, distance along axis)."""
        a, axis = np.asarray(a, float), unit(axis)
        side = unit(np.cross(axis, Z)); up = np.cross(side, axis)
        turn = [PI2 * k / sides for k in range(sides + 1)]  # From the belly round.
        ways = [-up * np.cos(t) + side * np.sin(t) for t in turn]
        low = 0.0 if black else 0.5
        v = [low + 0.006 + 0.488 * t / PI2 for t in turn]
        slide = self.r.random()
        for (r0, h0), (r1, h1) in zip(profile, profile[1:]):
            slope = unit([h1 - h0, r0 - r1])
            pieces = 1 if self.detail else max(1, int(abs(h1 - h0) / 90))
            for p in range(pieces):
                f0, f1 = p / pieces, (p + 1) / pieces
                ra, rb, ha, hb = r0 + (r1 - r0) * f0, r0 + (r1 - r0) * f1, h0 + (h1 - h0) * f0, h0 + (h1 - h0) * f1
                for k in range(sides):
                    w0, w1 = ways[k], ways[k + 1]
                    self.face([a + w0 * ra + axis * ha, a + w1 * ra + axis * ha, a + w1 * rb + axis * hb, a + w0 * rb + axis * hb],
                              [w0 * slope[0] + axis * slope[1], w1 * slope[0] + axis * slope[1], w1 * slope[0] + axis * slope[1], w0 * slope[0] + axis * slope[1]],
                              [(ha / REPEAT + slide, v[k]), (ha / REPEAT + slide, v[k + 1]), (hb / REPEAT + slide, v[k + 1]), (hb / REPEAT + slide, v[k])], "T_Jacket", shade)
        for which, (r, h) in enumerate((profile[0], profile[-1])):
            if caps[which]:
                self.face([a + w * r + axis * h for w in ways[:-1]], axis * (1 if which else -1), [(0.15 + 0.1 * np.cos(t), 0.15 + 0.1 * np.sin(t)) for t in turn[:-1]], caps[which], shade)

    def slab(self, path, y0, y1, mat, shade=0.5, faces=(True, True)):
        """A flat plate cut to a closed outline path [(x, z)], convex, standing between y0 and y1."""
        p = np.array([(x, 0.0, z) for x, z in path]); middle = p.mean(axis=0)
        for y, n, on in ((y0, -Y, faces[0]), (y1, Y, faces[1])):
            if on:
                self.face([q + Y * y for q in p], n, [(q[0] / REPEAT, q[2] / REPEAT) for q in p], mat, shade)
        for a, c in zip(p, np.roll(p, -1, axis=0)):
            n = unit(np.cross(c - a, Y)); n = n if n @ ((a + c) / 2 - middle) > 0 else -n
            long = np.linalg.norm(c - a) / REPEAT
            self.face([a + Y * y0, c + Y * y0, c + Y * y1, a + Y * y1], n, [(0, 0), (long, 0), (long, (y1 - y0) / REPEAT), (0, (y1 - y0) / REPEAT)], mat, shade - 0.03)


# --- parts every vehicle shares ----------------------------------------------------------------------------------------------

def wheel(kit, x, s, R, spokes=0, crank=None, throw=28.0, centre="T_Rail:oxide"):
    """One wheel on the rail at x, on side s. Its tread stands on TOP; the flange hangs inside the rail."""
    d = kit.detail; n = (28 if R > 60 else 18, 14 if R > 60 else 10, 9 if R > 60 else 7)[d]
    z = TOP + R; o = np.array([x, s * 68.0, z]); axis = Y * s
    if d == 2:
        kit.lathe(o, [(R + 1.5, 0), (R, 4), (R, 14)], n, "T_Rail:steel", 0.5, axis=axis)
        kit.lathe(o, [(R, 14), (R * 0.86, 14.2), (R * 0.8, 10), (0.01, 12)], n, centre, [0.6, 0.55, 0.32, 0.4], axis=axis)
        kit.lathe(o, [(0.01, 0.1), (R + 1.5, 0)], n, centre, 0.3, axis=axis)
        return
    kit.lathe(o, [(R + 1.6, 0), (R + 2.8, 0.8), (R + 2.6, 2.2), (R + 0.2, 4.2), (R, 13.2), (R - 0.8, 14.0)] if d == 0 else [(R + 2.6, 0.5), (R, 4.2), (R, 14)], n, "T_Rail:bright", [0.4, 0.5, 0.6, 0.44, 0.62, 0.7] if d == 0 else 0.55, axis=axis)
    kit.lathe(o, [(R - 0.8, 14.0), (R - 6.0, 13.8), (R - 6.0, 12.8), (R - 6.4, 12.6)] if d == 0 else [(R, 14), (R - 6, 13.4)], n, "T_Rail:steel", [0.72, 0.6, 0.3, 0.3] if d == 0 else 0.62, axis=axis)
    kit.lathe(o, [(R - 6.4, 0.6), (R + 1.6, 0)], n, "T_Rail:steel", 0.35, axis=axis)
    if not spokes:  # A dished iron wheel, as cars have.
        kit.lathe(o, [(R - 6, 12.4), (R - 9, 9.0), (R * 0.42, 6.0), (R * 0.36, 9), (R * 0.30, 13.5)] if d == 0 else [(R - 6, 12.4), (R * 0.42, 6.5), (R * 0.32, 12)], n, centre, [0.6, 0.36, 0.44, 0.5, 0.64] if d == 0 else 0.46, axis=axis)
        kit.lathe(o, [(8, 0), (R * 0.5, 2.0), (R - 6.4, 0.6)], n, centre, 0.3, axis=axis)
        return
    rim = R - 6.2
    kit.lathe(o, [(rim, 12.6), (rim - 5.6, 11.6), (rim - 5.6, 3.0), (rim, 1.4)], n, centre, [0.66, 0.6, 0.34, 0.3], axis=axis)
    hub = 15.0 if R > 60 else 8.5
    kit.lathe(o, [(hub, 1.0), (hub, 14.2), (hub - 1.4, 15.4), (hub * 0.55, 15.6), (hub * 0.5, 18.4), (0.01, 18.6)] if d == 0 else [(hub, 1), (hub, 15), (0.01, 16)], (16, 9)[d], centre, [0.36, 0.55, 0.68, 0.56, 0.7, 0.62] if d == 0 else 0.55, axis=axis)
    kit.lathe(o, [(0.01, 1.0), (hub, 1.0)], (16, 9)[d], centre, 0.3, axis=axis)
    pin = None if crank is None else np.array([np.cos(crank), 0, np.sin(crank)])
    for k in range(spokes):
        t = PI2 * (k + 0.5) / spokes + (crank or 0.0); w = np.array([np.cos(t), 0, np.sin(t)])
        p, q = o + axis * 7.6 + w * (hub - 1), o + axis * 7.2 + w * (rim - 4)
        thick = 5.4 if R > 60 else 3.6
        kit.beam(p, q, 7.4, thick, centre, up=np.cross(w, Y), shade=0.52, edge=1.2 if d == 0 else 0, ends=(False, False))
    if pin is not None:
        # The balance weight, across the wheel from the crank; then the crank's own boss.
        span = np.linspace(-0.92, 0.92, 9 if d == 0 else 5); inner = (rim - 4) * np.cos(0.92)
        outer = [-(pin * np.cos(a) + np.cross(pin, Y) * np.sin(a)) * (rim - 3) for a in span]
        chord = [-(pin * inner + np.cross(pin, Y) * np.sin(a) * (rim - 3)) for a in span]
        for k in range(len(span) - 1):
            quad = [chord[k], chord[k + 1], outer[k + 1], outer[k]]
            for h, m in ((12.2, axis), (2.6, -axis)):
                kit.face([o + axis * h + v for v in quad], m, [(v[0] / 200, v[2] / 200) for v in quad], centre, 0.58 if h > 5 else 0.3)
            kit.face([o + axis * 2.6 + chord[k], o + axis * 2.6 + chord[k + 1], o + axis * 12.2 + chord[k + 1], o + axis * 12.2 + chord[k]], pin, [(0, 0), (0.1, 0), (0.1, 0.05), (0, 0.05)], centre, 0.44)
        side = np.cross(pin, Y); arm = [side * 14, pin * throw + side * 9.5, pin * (throw + 8) + side * 5, pin * (throw + 8) - side * 5, pin * throw - side * 9.5, -side * 14]
        kit.face([o + axis * 15.0 + v for v in arm], axis, [(v[0] / 200, v[2] / 200) for v in arm], centre, 0.64)
        for v, w in zip(arm, arm[1:]):
            n_ = unit(np.cross(w - v, Y)); n_ = n_ if n_ @ (v + w) > 0 else -n_
            kit.face([o + axis * 6 + v, o + axis * 6 + w, o + axis * 15 + w, o + axis * 15 + v], n_, [(0, 0), (0.1, 0), (0.1, 0.05), (0, 0.05)], centre, 0.5)


def axle(kit, x, R):
    kit.rod((x, -69, TOP + R), (x, 69, TOP + R), 6.5 if R > 60 else 5.0, 6.5 if R > 60 else 5.0, (10, 6, 4)[kit.detail], "T_Rail:grease", 0.4, caps=(False, False))


def coupler(kit, x0, x1):
    """A knuckle coupler from the end of the frame at x0 to its pulling face at x1. The lever that lifts its pin is on the car's end."""
    s = np.sign(x1 - x0); z = COUPLER
    body = lambda a, c, y0, y1, z0, z1, mat, sh: kit.block(*sorted((a, c)), y0, y1, z0, z1, mat, sh, edge=0.8)
    body(x0, x1 - s * 15, -6, 6, z - 7, z + 7, "T_Rail:rust", 0.45)
    if kit.detail == 2:
        body(x1 - s * 16, x1, -11, 11, z - 10, z + 10, "T_Rail:rust", 0.5); return
    body(x0, x0 + s * 4, -12, 12, z - 11, z + 11, "T_Rail:black", 0.5)
    body(x1 - s * 17, x1 - s * 10, -13, 13, z - 11, z + 11, "T_Rail:rust", 0.5)
    body(x1 - s * 10, x1 - s * 1.5, s * 7 - 6, s * 7 + 6, z - 10, z + 10, "T_Rail:rust", 0.55)
    kit.lathe((x1 - s * 7.5, -s * 7.5, z - 11.5), [(4.6, 0), (5.6, 1), (5.6, 22), (4.6, 23)], 10 if kit.detail == 0 else 6, "T_Rail:steel", [0.4, 0.5, 0.6, 0.66], caps=(True, True))
    body(x1 - s * 6.5, x1, -s * 7.5 - 4, -s * 7.5 + 7, z - 8, z + 8, "T_Rail:steel", 0.6)
    if kit.detail == 0:
        kit.bend([(x1 - s * 7.5, -s * 7.5, z + 11), (x1 - s * 8, -s * 7.5, z + 17), (x1 - s * 22, -s * 7.5, z + 19)], 0.8, 5, "T_Rail:steel", 0.6)


def air_hose(kit, x, s, y=-30):
    if kit.detail == 0:
        kit.bend([(x, y, COUPLER - 4), (x + s * 8, y, COUPLER - 8), (x + s * 15, y + 2, COUPLER - 30), (x + s * 13, y + 3, COUPLER - 44)], 2.0, 7, "T_Rail:leather", 0.42); kit.rod((x + s * 13, y + 3, COUPLER - 44), (x + s * 14.5, y + 3, COUPLER - 52), 2.4, 2.8, 7, "T_Rail:rust", 0.55)


def truck(kit, x, R=38.0, base=150.0, half=88.0):
    """Four wheels in an arch-bar frame: two bent flats bolted over a pair of coiled springs."""
    d = kit.detail
    z = TOP + R
    for sx in (-1, 1):
        axle(kit, x + sx * base / 2, R)
        for s in (-1, 1):
            wheel(kit, x + sx * base / 2, s, R)
    for s in (-1, 1):
        y = s * half
        if d == 2:
            kit.block(x - base / 2 - 8, x + base / 2 + 8, y - 4, y + 4, z - 10, z + 14, "T_Rail:black", 0.45); continue
        for mid, out, sh in ((31, 11, 0.56), (-19, -9, 0.46)):
            pts = [(x - base / 2 - 9, y, z + out), (x - base / 2 + 9, y, z + out), (x - 26, y, z + mid), (x + 26, y, z + mid), (x + base / 2 - 9, y, z + out), (x + base / 2 + 9, y, z + out)]
            for p, q in zip(pts, pts[1:]):
                kit.beam(p, q, 9, 3.0, "T_Rail:black", shade=sh, edge=0.5 if d == 0 else 0, ends=(d == 0, d == 0))
        for sx in (-1, 1):  # Journal boxes, lids a little sprung.
            ax = x + sx * base / 2
            kit.block(ax - 8, ax + 8, y - 6, y + 6, z - 9, z + 10, "T_Rail:black", 0.5, edge=1.0)
            if d == 0:
                kit.push(0, (ax, y + s * 6, z)); kit.block(-6.5, 6.5, *sorted((0, s * 2.2)), -5, 8, "T_Rail:steel", 0.6, edge=0.6); kit.pop()
                for bx in (-9, 9):
                    kit.rod((ax + bx, y, z - 13), (ax + bx, y, z + 15), 1.2, 1.2, 5, "T_Rail:steel", 0.6)
            kit.block(x + sx * 20 - 3, x + sx * 20 + 3, y - 5, y + 5, z - 18, z + 30, "T_Rail:black", 0.42)
        if d == 0:
            for sx in (-1, 1):
                kit.lathe((x + sx * 9, y, z - 16), [(6.4, k * 2.6 + (0.9 if k % 2 else 0)) if k % 2 else (5.2, k * 2.6) for k in range(10)], 9, "T_Rail:rust", 0.5)
        else:
            kit.block(x - 15, x + 15, y - 5, y + 5, z - 15, z + 10, "T_Rail:rust", 0.4)
        kit.block(x - 17, x + 17, y - 7, y + 7, z + 10, z + 28, "T_Rail:black", 0.5, edge=0.8)
        for sx in (-1, 1) if d == 0 else ():  # Brake shoes on the inner side of each wheel.
            wx = x + sx * (base / 2 - R - 3)
            kit.block(wx - 3, wx + 3, s * 74 - 5, s * 74 + 5, z - 12, z + 9, "T_Rail:rust", 0.5, edge=0.8)
    kit.beam((x, -half, z + 17), (x, half, z + 17), 26, 16, "T_Rail:black", shade=0.4)
    if d == 0:
        for sx in (-1, 1):
            kit.beam((x + sx * (base / 2 - R - 8), -80, z - 4), (x + sx * (base / 2 - R - 8), 80, z - 4), 6, 8, "T_Rail:wood", shade=0.36)


def under_frame(kit, half, truck_x, sill="T_Oxide", rods=True, wide=132.0):
    """What a wooden car stands on: sills, needle beams, truss rods on queen posts, brake gear. The sills' tops are at FLOOR - 4."""
    d = kit.detail; z = FLOOR - 4
    for y in (-wide + 6, wide - 6):
        kit.beam((-half, y, z - 10), (half, y, z - 10), 12, 20, sill, shade=0.42)
    for x in (-half + 7, half - 7):
        kit.beam((x, -wide, z - 11), (x, wide, z - 11), 14, 22, sill, shade=0.5)
    if d == 2:
        kit.block(-half, half, -40, 40, z - 22, z - 1, "T_Rail:dark", 0.3); return
    for y in (-30, 30):
        kit.beam((-half, y, z - 10), (half, y, z - 10), 12, 20, "T_Rail:dark", shade=0.3, ends=(False, False))
    kit.panel((0, 0, z - 0.5), X, Y, -Z, -half, half, -wide, wide, "T_Planks", 0.18)
    for x in (-truck_x, truck_x):
        kit.block(x - 15, x + 15, -wide + 4, wide - 4, z - 20, z - 1, "T_Rail:black", 0.36)
    if not rods:
        return
    inner = truck_x * 0.36
    for x in (-inner, inner):
        kit.beam((x, -wide + 6, z - 26), (x, wide - 6, z - 26), 13, 14, "T_Planks", shade=0.34)
    for y in (-104, -44, 44, 104) if d == 0 else (-104, 104):
        low = z - 52
        kit.bend([(-truck_x - 20, y, z - 20), (-inner, y, low), (inner, y, low), (truck_x + 20, y, z - 20)], 1.5, 6 if d == 0 else 3, "T_Rail:rust", 0.5, caps=(False, False))
        for x in (-inner, inner):
            kit.rod((x, y, low), (x, y, z - 33), 2.6, 3.4, 6 if d == 0 else 4, "T_Rail:black", 0.5)
        if d == 0:  # The turnbuckle.
            kit.lathe((-9, y, low), [(1.5, 0), (3.2, 1.5), (3.2, 16.5), (1.5, 18)], 6, "T_Rail:rust", 0.6, axis=X)
    kit.rod((-34, 62, z - 26), (6, 62, z - 26), 13, 13, (14, 8)[d], "T_Rail:black", 0.45)  # The brake cylinder, and its tank.
    if d == 0:
        kit.rod((40, -66, z - 28), (92, -66, z - 28), 15, 15, 14, "T_Rail:black", 0.42)
        kit.rod((6, 62, z - 26), (52, 40, z - 26), 1.6, 1.6, 5, "T_Rail:rust", 0.5); kit.beam((52, 14, z - 26), (52, 66, z - 26), 1.6, 6, "T_Rail:rust", shade=0.5)


def arched_roof(kit, half, wide, eave, rise, mat="T_TarPaper", walk=True, over=6.0, steps=10, edge="T_Oxide", base=0.0):
    """A low round roof along x, `wide` to each side, with a plank walk along its top."""
    d = kit.detail; n = (steps, 6, 4)[d]
    ys = np.linspace(-wide, wide, n + 1); z = lambda y: eave + rise * (1 - (y / wide) ** 2)
    out = half + over
    for a, c in zip(ys, ys[1:]):
        na, nc = (unit([0, 2 * rise * y / wide ** 2, 1]) for y in (a, c))
        pieces = max(1, round(2 * out / 150)) if d == 0 else 1
        xs = np.linspace(-out, out, pieces + 1)
        for k in range(pieces):
            shade = 0.5 + kit.r.normal(0, 0.035)
            kit.face([(xs[k], a, z(a)), (xs[k + 1], a, z(a)), (xs[k + 1], c, z(c)), (xs[k], c, z(c))], [na, na, nc, nc], [(xs[k] / REPEAT, a / REPEAT), (xs[k + 1] / REPEAT, a / REPEAT), (xs[k + 1] / REPEAT, c / REPEAT), (xs[k] / REPEAT, c / REPEAT)], mat, shade)
        for x, s in ((-out, -1), (out, 1)):  # The boards that close each end.
            kit.face([(x, a, eave - 5 - base), (x, c, eave - 5 - base), (x, c, z(c)), (x, a, z(a))], X * s, [(0.02, a / REPEAT), (0.02, c / REPEAT), (0.11, c / REPEAT), (0.11, a / REPEAT)], edge, 0.52)
            if over > 1:
                kit.face([(x - s * over, a, eave - 5), (x - s * over, c, eave - 5), (x, c, eave - 5), (x, a, eave - 5)], -Z, [(0, 0), (0, 0.05), (0.05, 0.05), (0.05, 0)], edge, 0.3)
    for s in (-1, 1):
        kit.beam((-out, s * (wide - 1.5), eave - 3), (out, s * (wide - 1.5), eave - 3), 4, 8, edge, shade=0.56, edge=0.6 if d == 0 else 0)
        if d == 0:
            for x in np.linspace(-out + 1, out - 1, max(2, round(2 * out / 150)) + 1)[1:-1]:  # A lath over each joint.
                pass
    if walk:
        top = eave + rise
        for y in (-13, 0, 13) if d < 2 else (0,):
            kit.board((0, y, top + 4.5), X, Y, Z, (-6, 6) if d < 2 else (-19, 19), -out - 2, out + 2, 2.6, "T_Planks", 0.56, segs=[0, 0.33, 0.66, 1] if d == 0 else [0, 1], back=True)
        for x in np.linspace(-out + 20, out - 20, 8) if d == 0 else ():
            kit.beam((x, -22, top + 2.5), (x, 22, top + 2.5), 6, 5, "T_Planks", shade=0.44)


def grab(kit, points, r=1.1):
    if kit.detail < 2:
        kit.bend(points, r, 6 if kit.detail == 0 else 3, "T_Rail:rust", 0.58, caps=(False, False))


def ladder(kit, x, y, out, along, z0, z1, wide=38.0, step=36.0):
    """Rungs bolted to a wall. out: the way the wall faces; along: across the ladder."""
    if kit.detail == 2:
        return
    out, along = np.asarray(out, float), np.asarray(along, float); at = np.array([x, y, 0.0])
    for z in np.arange(z0, z1, step):
        p = at + Z * z
        grab(kit, [p - along * wide / 2, p - along * wide / 2 + out * 6, p + along * wide / 2 + out * 6, p + along * wide / 2])


def stirrup_step(kit, x, y, z):
    if kit.detail < 2:
        kit.bend([(x - 17, y, z), (x - 15, y, z - 34), (x + 15, y, z - 34), (x + 17, y, z)], 1.4, 5 if kit.detail == 0 else 3, "T_Rail:rust", 0.5)


def side_of(kit, half, z0, z1, wide, holes, mat, step=14.0):
    """Both long sides and both ends of a car's body, boarded upright. holes: {side: [(a, b, c, e)]} as seen from outside."""
    def wall(name, h):
        kit.fill((0, 2.4, 0), X, Z, -Y, -h, h, z0, z1, mat, step=step, holes=holes.get(name, []), thick=2.4, gap=0.5, tilt=0.12, sides=False, wander=0.07, backing="T_Rail:dark" if kit.detail == 0 else None)
    four_walls(kit, half, wide, z0, z1, wall)


def lining(kit, u0, u1, z0, z1, mat="T_Rail:cream", w=1.1, cut=7.0):
    """A thin painted line round a panel of the wall y = 0, its corners nipped in."""
    if kit.detail == 2:
        return
    pts = [(u0 + cut, z0), (u1 - cut, z0), (u1, z0 + cut), (u1, z1 - cut), (u1 - cut, z1), (u0 + cut, z1), (u0, z1 - cut), (u0, z0 + cut)]
    for (a, c), (e, f) in zip(pts, pts[1:] + pts[:1]):
        p, q = np.array([a, -0.35, c], float), np.array([e, -0.35, f], float); L = unit(q - p); W = np.cross(Y, L)
        kit.face([p - W * w / 2, q - W * w / 2, q + W * w / 2, p + W * w / 2], -Y, [(0, 0), (0.2, 0), (0.2, 0.01), (0, 0.01)], mat, 0.55)


# --- the track ---------------------------------------------------------------------------------------------------------------

def track(d):
    """Ten metres of line along x. Rail tops at z 30, ties on a bed of broken stone; it joins to another at x 1000."""
    kit = Yard(d, 601); r = kit.r
    nx, ys = ((40, [-212, -190, -164, -148, -128, -96, -72, -40, 0, 40, 72, 96, 128, 148, 164, 190, 212]), (10, [-212, -160, -138, -70, 0, 70, 138, 160, 212]), (2, [-212, -148, 0, 148, 212]))[d]
    bed = lambda y: np.interp(abs(y), [0, 138, 160, 190, 214], [15.0, 15.0, 10.5, 2.5, -4.0])
    lump = np.array([[bed(y) + (r.normal(0, 1.0) if d == 0 and abs(y) < 205 else 0) for y in ys] for _ in range(nx)])
    lump = np.concatenate([lump, lump[:1]])
    xs = np.linspace(-500, 500, nx + 1)
    pts = np.array([[(x, y, lump[i, j]) for j, y in enumerate(ys)] for i, x in enumerate(xs)])
    du = np.gradient(pts, axis=0); dv = np.gradient(pts, axis=1); n = np.cross(du, dv); n /= np.linalg.norm(n, axis=2)[:, :, None]
    n[-1] = n[0]
    for i in range(nx):
        for j in range(len(ys) - 1):
            ids = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            worn = 0.5 - 0.10 * (abs(ys[j]) < 80) + r.normal(0, 0.02)
            kit.face([pts[k] for k in ids], [n[k] for k in ids], [(pts[k][0] / REPEAT, pts[k][1] / REPEAT) for k in ids], "T_Ballast", worn)
    if d == 0:  # A few stones that have got loose.
        for _ in range(20):
            x, y = r.uniform(-490, 490), r.choice([-1, 1]) * r.uniform(110, 206); big = r.uniform(5, 10)
            kit.stone((x, y, bed(y) + big * 0.15), (big, big * 0.8, big * 0.7), mat="T_Ballast", sides=(2, 5))
    for k in range(20):
        x = -475 + 50 * k
        if d == 2:
            kit.panel((x, 0, 19), X, Y, Z, -11, 11, -122, 122, "T_Planks", 0.3); continue
        kit.push(r.normal(0, 0.9), (x + r.normal(0, 0.8), r.normal(0, 2.5), r.normal(0, 0.3)))
        kit.beam((0, -122, 14), (0, 122, 14), 22, 10.5, "T_Planks", shade=0.30 + r.normal(0, 0.06), edge=1.2, ends=(d == 0, d == 0))
        for s in (-1, 1) if d == 0 else ():
            kit.block(-8, 8, s * RAIL - 10, s * RAIL + 10, 19.0, 20.0, "T_Rail:rust", 0.5)
            for e, f in ((-1, 1), (1, -1)):
                kit.block(e * 4 - 1.1, e * 4 + 1.1, s * RAIL + f * 7.4 - 1.6, s * RAIL + f * 7.4 + 1.6, 19.6, 22.6, "T_Rail:rust", 0.62)
        kit.pop()
    # The rail's own shape: foot, web, head. Its running face is bright, the rest is rust.
    shape = [(-6.4, 19.6), (-6.4, 20.9), (-1.2, 22.6), (-1.0, 25.4), (-3.3, 26.6), (-3.3, 29.2), (-2.6, 30.0)] if d == 0 else [(-6.4, 19.6), (-1.6, 22), (-3.3, 27), (-3.3, 30)] if d == 1 else [(-3.3, 19), (-3.3, 30)]
    shape = shape + [(-a, c) for a, c in reversed(shape)]
    cuts = np.linspace(-500, 500, (11, 3, 2)[d])
    for s in (-1, 1):
        for (a0, z0), (a1, z1) in zip(shape, shape[1:]):
            top = z0 > 29.5 and z1 > 29.5
            nrm = unit([0, -(z1 - z0), (a1 - a0)])
            nrm = nrm if nrm @ np.array([0, (a0 + a1) / 2, (z0 + z1) / 2 - 25]) > 0 or top else -nrm
            for x0, x1 in zip(cuts, cuts[1:]):
                kit.face([(x0, s * RAIL + a0, z0), (x1, s * RAIL + a0, z0), (x1, s * RAIL + a1, z1), (x0, s * RAIL + a1, z1)], nrm, [(0, 0), (0.29, 0), (0.29, 0.07), (0, 0.07)] if top else [(x0 / 200, z0 / 200), (x1 / 200, z0 / 200), (x1 / 200, z1 / 200 + 0.02), (x0 / 200, z1 / 200 + 0.02)], "T_Rail!railtop" if top else "T_Iron", 0.62 if top else 0.52)
        if d == 0:  # A joint with its plates; the two rails break joint, as they should.
            j = 0 if s < 0 else 250
            for f in (-1, 1):
                kit.block(j - 28, j + 28, s * RAIL + f * 2.6 - 1.4, s * RAIL + f * 2.6 + 1.4, 21.6, 26.6, "T_Rail:rust", 0.56, edge=0.4)
                for bx in (-20, -7, 7, 20):
                    kit.lathe((j + bx, s * RAIL + f * 4.0, 24.0), [(1.6, 0), (1.6, 1.4)], 6, "T_Rail:steel", 0.6, axis=Y * f, caps=(False, True), smooth=False)
            kit.panel((j, s * RAIL, 30.06), X, Y, Z, -0.4, 0.4, -3.2, 3.2, "T_Rail:dark", 0.1)
    return kit.settle()


# --- the engine --------------------------------------------------------------------------------------------------------------

def locomotive(d):
    """900 x 290 x 400, front to +x: four coupled wheels and a four-wheeled leading truck. Green cab and domes, a planished iron
    jacket, black smokebox, brown wheels. The crank on the -y side is low and forward, on the +y side a quarter turn on."""
    kit = Yard(d, 611); r = kit.r
    n = (28, 14, 8)[d]
    R, z_axle, drivers = 78.0, TOP + 78.0, (25.0, -200.0)
    small = 36.0
    mid = 218.0  # The boiler's middle line.
    green, iron = "T_EngineGreen", "T_Rail:black"
    cranks = {-1: np.radians(-38), 1: np.radians(52)}

    # Frames, and the dark under the boiler.
    for s in (-1, 1):
        if d < 2:
            kit.beam((-420, s * 52, 130), (322, s * 52, 130), 9, 13, iron, shade=0.44, ends=(False, False)); kit.beam((-300, s * 52, 92), (120, s * 52, 92), 9, 9, iron, shade=0.38)
            for x in (drivers[0] - 17, drivers[0] + 17, drivers[1] - 17, drivers[1] + 17, -88, 120):
                kit.beam((x, s * 52, 90), (x, s * 52, 128), 9, 9, iron, up=X, shade=0.4, ends=(False, False))
    kit.block(-250, -112, -60, 60, 82, 218, "T_Rail:dark", 0.32); kit.block(-420, 322, -40, 40, 118, 140, "T_Rail:dark", 0.26)
    kit.block(-240, -122, -50, 50, 60, 84, iron, 0.4)  # The ash pan.
    for x in drivers:
        axle(kit, x, R)
        for s in (-1, 1):
            wheel(kit, x, s, R, spokes=(14, 14, 0)[d], crank=cranks[s])
    for x in (165.0, 285.0):
        axle(kit, x, small)
        for s in (-1, 1):
            wheel(kit, x, s, small, spokes=(10, 0, 0)[d])
    if d < 2:
        for s in (-1, 1):  # The truck's frame, between its wheels.
            kit.beam((140, s * 60, 72), (310, s * 60, 72), 6, 10, iron, shade=0.42); kit.block(216, 234, s * 60 - 5, s * 60 + 5, 60, 104, iron, 0.4)
            if d == 0:
                for lift in (0, 3, 6):  # Its springs.
                    kit.beam((175 + lift * 5, s * 60, 86 + lift), (275 - lift * 5, s * 60, 86 + lift), 7, 2.4, "T_Rail:rust", shade=0.5)
        kit.block(200, 250, -60, 60, 84, 104, iron, 0.36)

    # The boiler: smokebox, barrel, the rise to the firebox.
    kit.drum((0, 0, mid), X, [(74, -335), (74, -122), (62, -66), (62, 220)], n, shade=0.52)
    kit.drum((0, 0, mid), X, [(62.2, 216), (64.5, 217), (64.5, 312)], n, black=True, shade=0.5)
    front = [(64.5, 0), (63, 2.4), (47, 3.0), (47, 5.6), (44, 7.4), (28, 10.6), (0.01, 12)] if d == 0 else [(64.5, 0), (46, 4), (30, 10), (0.01, 12)] if d == 1 else [(64.5, 0), (0.01, 8)]
    kit.lathe((312, 0, mid), front, n, iron, [0.5, 0.66, 0.42, 0.66, 0.60, 0.50, 0.5] if d == 0 else 0.52, axis=X)
    kit.lathe((-335, 0, mid), [(74, 0), (70, 4), (0.01, 5)], n, iron, 0.4, axis=-X)
    if d < 2:
        for k in range(14 if d == 0 else 0):  # Dogs round the door.
            t = PI2 * k / 14; w = np.array([0, np.cos(t), np.sin(t)])
            kit.beam(np.array([316, 0, mid]) + w * 43, np.array([316, 0, mid]) + w * 53, 5, 3.4, "T_Rail:steel", up=X, shade=0.56, edge=0.5)
            kit.lathe(np.array([317.6, 0, mid]) + w * 49.5, [(1.7, 0), (1.7, 1.8)], 6, "T_Rail:bright", 0.62, axis=X, caps=(False, True), smooth=False)
        for z in (-17, 17):  # The door hangs on two straps from its -y edge.
            kit.beam((320.5, -50, mid + z), (324, 14, mid + z * 0.8), 7, 2.2, iron, up=X, shade=0.6); kit.rod((320, -50, mid + z - 5), (320, -50, mid + z + 5), 2.6, 2.6, 7, "T_Rail:steel", 0.56)
        kit.lathe((323, 0, mid), [(15, 0), (15, 1.8), (13, 2.4), (12.6, 1.8), (0.01, 2.0)], 18 if d == 0 else 9, "T_Rail:brass", [0.4, 0.62, 0.7, 0.4, 0.5], axis=X)  # A round plate with nothing on it.
        for x in (216, 170, 120, 70, 20, -40) if d == 0 else (216, 70, -40):
            kit.drum((x - 2, 0, mid), X, [(62, 0), (63.0, 0.3), (63.0, 3.7), (62, 4)], n, shade=0.62)
        for x, big in ((-122, 74), (-232, 74)):
            kit.drum((x - 2, 0, mid), X, [(big, 0), (big + 1, 0.3), (big + 1, 3.7), (big, 4)], n, shade=0.62)
        kit.lathe((217, 0, mid), [(64.4, 0), (65.6, 0.5), (65.6, 4.5), (64.4, 5)], n, "T_Rail:brass", 0.5, axis=X)
    if d == 0:  # Rivets, where the smokebox is joined.
        for x in (228, 302):
            for k in range(26):
                t = PI2 * (k + 0.5) / 26; w = np.array([0, np.cos(t), np.sin(t)])
                if w[2] > -0.75:
                    kit.lathe(np.array([x, 0, mid]) + w * 64.3, [(1.5, 0), (1.1, 1.0), (0.01, 1.3)], 5, iron, 0.66, axis=w)
    # The saddle it sits on, between the cylinders.
    kit.block(196, 268, -46, 46, 104, 176, iron, 0.4, edge=1.0)
    if d < 2:
        for s in (-1, 1):
            kit.face([(196, s * 46, 140), (268, s * 46, 140), (268, s * 60, 190), (196, s * 60, 190)], unit([0, s, -0.3]), [(0, 0), (0.3, 0), (0.3, 0.25), (0, 0.25)], iron, 0.42)

    # Cylinders and their steam chests; guides, crosshead, rods.
    for s in (-1, 1):
        cy = s * 109.0
        body = [(31, 0), (31, 4), (28.5, 5), (28.5, 71), (31, 72), (31, 76)] if d < 2 else [(30, 0), (30, 76)]
        kit.drum((187, cy, z_axle), X, body, (20, 12, 7)[d], black=True, shade=0.56, caps=(iron, iron))
        kit.lathe((263, cy, z_axle), [(27, 0), (26, 2), (13, 3.4), (12, 6), (0.01, 7.4)] if d == 0 else [(27, 0), (0.01, 5)], (20, 12, 7)[d], "T_Rail:steel", [0.5, 0.66, 0.56, 0.7, 0.62] if d == 0 else 0.56, axis=X)
        kit.block(192, 258, min(cy - s * 20, cy + s * 17), max(cy - s * 20, cy + s * 17), 136, 166, green, 0.52, edge=1.4)
        if d == 2:
            kit.beam((150, s * 98, z_axle - 4), (25, s * 98, z_axle), 5, 9, "T_Rail:bright", shade=0.55); kit.beam((25, s * 91, z_axle), (-200, s * 91, z_axle), 5, 9, "T_Rail:bright", shade=0.55)
            continue
        kit.block(190, 260, cy - 22, cy + 20, 164, 169, iron, 0.6, edge=0.8)
        for a in range(10 if d == 0 else 0):
            t = PI2 * a / 10; w = np.array([0, np.cos(t), np.sin(t)])
            kit.lathe(np.array([263, cy, z_axle]) + w * 28.8, [(1.5, 0), (1.5, 1.6)], 6, "T_Rail:bright", 0.62, axis=X, caps=(False, True), smooth=False)
        if d == 0:
            for bx in np.linspace(197, 253, 5):
                for by in (-19, 17):
                    kit.lathe((bx, cy + by, 169), [(1.5, 0), (1.5, 1.6), (0.01, 1.8)], 6, "T_Rail:bright", 0.62, smooth=False)
            for bx in (196, 254):  # Drain cocks.
                kit.bend([(bx, cy, z_axle - 28), (bx, cy, z_axle - 38), (bx + 5, cy + s * 3, z_axle - 43)], 1.1, 5, "T_Rail:brass", 0.55)
        # Cranks and rods, posed for this side.
        t = cranks[s]; throw = np.array([np.cos(t), 0, np.sin(t)]) * 28.0
        pins = [np.array([x, 0, z_axle]) + throw for x in drivers]
        reach = 106.0
        cross = np.array([pins[0][0] + np.sqrt(reach ** 2 - (pins[0][2] - z_axle) ** 2), 0, z_axle])
        inner, outer = s * 90.0, s * 99.0
        def bar(p, q, y, wide, tall0, tall1, thick):
            """A fluted rod: bright edges, the sunk part between them darker."""
            L = unit(q - p); W = np.cross(Y, L); long = np.linalg.norm(q - p)
            quad = [p - W * tall0 / 2, q - W * tall1 / 2, q + W * tall1 / 2, p + W * tall0 / 2]
            for yy, m in ((y + s * thick / 2, Y * s), (y - s * thick / 2, -Y * s)):
                kit.face([v + Y * yy for v in quad], m, [(0, 0), (long / 200, 0), (long / 200, 0.05), (0, 0.05)], "T_Rail:bright", 0.62)
            for a_, c_, m in ((quad[0], quad[1], -W), (quad[3], quad[2], W)):
                kit.face([a_ + Y * (y - thick / 2), c_ + Y * (y - thick / 2), c_ + Y * (y + thick / 2), a_ + Y * (y + thick / 2)], m, [(0, 0), (long / 200, 0), (long / 200, 0.03), (0, 0.03)], "T_Rail:bright", 0.55)
            if d == 0:
                f = lambda v, w, k: v + W * w * k
                sunk = [p + L * 15 - W * tall0 * 0.27, q - L * 15 - W * tall1 * 0.27, q - L * 15 + W * tall1 * 0.27, p + L * 15 + W * tall0 * 0.27]
                kit.face([v + Y * (y + s * (thick / 2 + 0.12)) for v in sunk], Y * s, [(0, 0), (0.6, 0), (0.6, 0.03), (0, 0.03)], "T_Rail:steel", 0.36)
        def eye(p, y, big, thick):
            m = (16, 9)[d]
            kit.lathe(p + Y * (y - s * thick / 2), [(big, 0), (big, thick - 0.6), (big - 0.8, thick), (big * 0.56, thick)] if d == 0 else [(big, 0), (big, thick), (0.01, thick)], m, "T_Rail:bright", [0.5, 0.62, 0.72, 0.6] if d == 0 else 0.6, axis=Y * s)
            if d == 0:
                kit.lathe(p + Y * (y + s * thick / 2), [(big * 0.56, 0), (big * 0.5, 0.8), (big * 0.36, 0.8), (big * 0.34, 2.2), (0.01, 2.6)], m, "T_Rail:brass", [0.5, 0.66, 0.5, 0.66, 0.6], axis=Y * s)
                kit.lathe(p + Y * y + Z * (big - 0.6), [(2.4, 0), (2.4, 3.6), (1.2, 4.6), (0.01, 5)], 7, "T_Rail:brass", 0.62)  # Its oil cup.
        bar(pins[1], pins[0], inner, 0, 11, 11, 4.6); eye(pins[1], inner, 10.5, 6.4); eye(pins[0], inner, 10.5, 6.4)
        for p, far in ((pins[0], outer + s * 4), (pins[1], inner + s * 4)):
            kit.rod(p + Y * s * 82, p + Y * far, 4.6, 4.6, 8 if d == 0 else 5, "T_Rail:steel", 0.5)
        bar(pins[0], cross, outer, 0, 13, 9.5, 5.0); eye(pins[0], outer, 12, 7.0); eye(cross, outer, 8, 6.4)
        kit.block(cross[0] - 13, cross[0] + 13, *sorted((s * 101.6, s * 116)), z_axle - 12.5, z_axle + 12.5, "T_Rail:steel", 0.55, edge=1.0)
        for z in (z_axle - 16, z_axle + 16):  # The guides it slides between.
            kit.beam((84, cy, z), (187, cy, z), 9, 5.5, "T_Rail:bright", shade=0.6, edge=0.6)
        kit.rod((cross[0] + 10, cy, z_axle), (188, cy, z_axle), 2.8, 2.8, (10, 6)[d], "T_Rail:bright", 0.7, caps=(False, False))
        kit.lathe((180, cy, z_axle), [(8, 0), (8, 3), (6, 4), (6, 7.4)], (12, 7)[d], "T_Rail:steel", 0.5, axis=X, caps=(True, False))
        kit.block(80, 86, *sorted((s * 48, s * 118)), z_axle - 26, z_axle + 70, iron, 0.46, edge=0.8)  # The plate that carries the guides' back ends.
        # The valve's own rod and its rocking arm.
        kit.rod((104, cy - s * 4, 151), (192, cy - s * 4, 151), 2.0, 2.0, 7 if d == 0 else 4, "T_Rail:bright", 0.62, caps=(False, False)); kit.beam((104, cy - s * 4, 154), (108, cy - s * 12, 118), 4, 7, "T_Rail:steel", up=X, shade=0.5)
        kit.lathe((184, cy - s * 4, 151), [(5, 0), (5, 3), (3.4, 4), (3.4, 9)], (10, 6)[d], "T_Rail:steel", 0.55, axis=X, caps=(True, False))
        if d == 0:  # Brake shoes and hangers, between the coupled wheels.
            for x, f in ((drivers[0] - R - 4, -1), (drivers[1] + R + 4, 1)):
                kit.block(x - 3.4, x + 3.4, s * 76 - 5.5, s * 76 + 5.5, 86, 124, "T_Rail:rust", 0.46, edge=1.0); kit.beam((x, s * 76, 118), (x - f * 3, s * 76, 172), 3, 5, iron, up=X, shade=0.48)
            kit.beam((drivers[0] - R - 6, s * 76, 80), (drivers[1] + R + 6, s * 76, 80), 3, 4, "T_Rail:rust", shade=0.48)

    # Running boards, and the steps down to the front.
    for s in (-1, 1):
        edge = s * 116.0
        kit.push(0, (0, s * 90, 0))
        kit.block(-250, 186, -27, 27, 192, 196, "T_Rail:wood" if d < 2 else iron, 0.5, edge=0.6)
        kit.pop()
        kit.beam((-250, edge + s * 1.5, 192), (186, edge + s * 1.5, 192), 2.4, 9, green, shade=0.55, edge=0.5 if d == 0 else 0)
        if d < 2:
            kit.beam((-250, edge + s * 2.9, 193), (186, edge + s * 2.9, 193), 0.5, 1.3, "T_Rail:cream", shade=0.6, edge=0, ends=(False, False))
            for x in (-160, -60, 60, 160):
                kit.beam((x, s * 58, 176), (x, s * 112, 190), 3, 5, iron, shade=0.42)
            kit.block(184, 188, *sorted((s * 64, s * 116)), 168, 197, green, 0.5)
            # From the smokebox to the front deck, one long brace each side.
            kit.rod((300, s * 50, 256), (332, s * 78, 120), 2.2, 2.2, 8 if d == 0 else 4, "T_Rail:steel", 0.6)
            # Handrail on its stanchions.
            t = 0.70; ring = lambda big: (s * big * np.cos(t), mid + big * np.sin(t))
            y1, z1 = ring(71)
            y2, z2 = ring(83)
            kit.bend([(310, y1, z1), (-60, y1, z1), (-120, y2, z2), (-252, y2, z2)], 1.5, 7 if d == 0 else 4, "T_Rail:bright", 0.66)
            for x in (300, 214, 130, 46, -50, -130, -220) if d == 0 else (300, 46, -130):
                big = 62 if x > -60 else 74
                y0, z0 = ring(big + (2.5 if x > 216 else 0)); y3, z3 = ring(big + 9)
                kit.rod((x, y0, z0), (x, y3, z3), 1.5, 1.2, 6 if d == 0 else 3, "T_Rail:brass", 0.6)
    kit.block(262, 344, -122, 122, 114, 119, iron, 0.56, edge=0.8)
    if d == 0:
        for s in (-1, 1):
            for x in (276, 300, 324):  # Ribs of the front deck, for boots.
                kit.beam((x, s * 24, 119.4), (x, s * 116, 119.4), 2.0, 1.2, "T_Rail:steel", shade=0.6)

    # On top, from the front: lamp, chimney, sand box, bell, steam dome, valves.
    kit.block(296, 344, -20, 20, 286, 290, iron, 0.56, edge=0.8)
    if d < 2:
        for s in (-1, 1):
            kit.bend([(342, s * 15, 286), (338, s * 15, 272), (324, s * 13, 262), (318, s * 12, 246)], 1.8, 6 if d == 0 else 4, iron, 0.55)
    head_lamp(kit, (298, 0, 290))
    kit.lathe((262, 0, 276), [(34, -2), (28, 4), (24, 12), (21, 20), (20, 24), (20, 66), (21.6, 67), (21.6, 71), (20.5, 72), (24, 100), (28, 112), (30, 114.5), (30, 120.5), (28, 123.5), (24, 123.5), (21, 104)] if d == 0 else [(33, -2), (21, 20), (20, 70), (28, 112), (30, 123.5), (24, 123.5), (21, 104)] if d == 1 else [(28, 0), (20, 20), (20, 72), (30, 123.5), (22, 123)], (24, 12, 7)[d], iron,
        [0.4, 0.5, 0.55, 0.52, 0.5, 0.5, 0.66, 0.6, 0.45, 0.52, 0.56, 0.72, 0.6, 0.74, 0.6, 0.05] if d == 0 else [0.45, 0.5, 0.5, 0.55, 0.66, 0.6, 0.05] if d == 1 else 0.5)
    kit.lathe((262, 0, 384), [(23, 0), (0.01, 0.2)], (24, 12, 7)[d], "T_Rail:dark", 0.05)
    dome(kit, 168, 27, 46); dome(kit, -18, 33, 60)
    if d < 2:
        for s in (-1, 1):  # Sand pipes, down to the rail ahead of the first drivers.
            kit.bend([(160, s * 24, 292), (156, s * 50, 276), (150, s * 68, 244), (140, s * 74, 200), (122, s * 76, 130), (108, s * 76, 62), (100, s * 76, 40)], 1.6, 6 if d == 0 else 3, "T_Rail:steel", 0.52)
        bell(kit, 82)
        # Two safety valves and a whistle on a small turret where the boiler rises.
        kit.lathe((-88, 0, 284), [(15, -4), (12, 4), (12, 9), (0.01, 10)], (14, 8)[d], "T_Rail:brass", 0.52)
        for y in (-6, 6):
            kit.lathe((-88, y, 293), [(3.4, 0), (3.4, 9), (4.4, 10), (4.4, 14), (2.0, 17), (2.0, 21)] if d == 0 else [(3.8, 0), (2.5, 20)], (10, 5)[d], "T_Rail:brass", 0.6, caps=(False, True))
        kit.lathe((-104, 0, 288), [(2.2, 0), (2.2, 10), (4.0, 11), (4.0, 12), (3.6, 12.5), (3.6, 13.6), (4.2, 14.4), (4.2, 28), (3.4, 30), (0.9, 31), (0.9, 34)] if d == 0 else [(2.4, 0), (4.1, 12), (4.1, 29), (0.01, 34)], (12, 6)[d], "T_Rail:brass", 0.62)
        # Pipes along the side, to a check valve ahead of the dome.
        for s in (-1, 1):
            kit.bend([(-250, s * 76, 206), (90, s * 72, 206), (112, s * 70, 210), (118, s * 68, 224)], 2.2, 7 if d == 0 else 4, "T_Rail:copper", 0.55); kit.lathe((118, s * 60, 226), [(6, 0), (5, 3), (4, 5), (5, 7), (5, 11), (0.01, 12)], (12, 6)[d], "T_Rail:brass", 0.58, axis=Y * s)
        # The reversing rod, along the +y side.
        kit.beam((-255, 80, 216), (96, 80, 200), 2.4, 6, "T_Rail:steel", shade=0.56)
    # The air pump, on the -y side ahead of the cab.
    if d < 2:
        m = (16, 9)[d]
        kit.lathe((-88, -92, 200), [(12, 0), (13.5, 2), (13.5, 26), (15, 27), (15, 29), (7, 31), (7, 41), (15, 43), (15, 45), (12.4, 46), (12.4, 68), (13.6, 69), (13.6, 71), (8, 74), (0.01, 75)] if d == 0 else [(13, 0), (13, 28), (7, 31), (7, 41), (13, 44), (13, 70), (0.01, 75)], m, green, 0.5)
        for z in (201, 227.5, 243.5, 269.5) if d == 0 else ():
            kit.lathe((-88, -92, z), [(15.4, 0), (15.4, 1.8)], m, "T_Rail:brass", 0.6)
        kit.block(-98, -78, -92, -66, 238, 243, iron, 0.45)
        kit.bend([(-88, -78, 264), (-88, -68, 276), (-96, -40, 292)], 1.8, 6 if d == 0 else 4, "T_Rail:copper", 0.55)
    # The air tank it fills, slung crosswise behind the front drivers.
    kit.drum((-88, -58, 160), Y, [(13, 0), (15, 3), (15, 113), (13, 116)], (14, 8, 5)[d], black=True, shade=0.45, caps=(iron, iron))

    # The front beam and the pilot.
    kit.block(322, 344, -128, 128, 92, 119, "T_Rail:oxide" if d < 2 else "T_Rail:oxide", 0.52, edge=1.2)
    if d < 2:
        kit.push(90, (344.2, 0, 0)); lining(kit, -120, 120, 96.5, 114.5, cut=3); kit.pop()
    pilot(kit)
    coupler(kit, 344, 450)
    if d == 0:
        for y in (-60, 60):  # Flag staffs' sockets, and marker brackets.
            kit.lathe((336, y * 1.9, 119), [(2.6, 0), (2.6, 7), (2.0, 7), (2.0, 2)], 8, "T_Rail:brass", 0.6)
        kit.bend([(346, -58, 112), (349, -58, 104), (349, 58, 104), (346, 58, 112)], 1.1, 5, "T_Rail:steel", 0.6)

    cab(kit, mid)
    # The back: a beam, the bar to the tender, and the plate between the two floors.
    kit.block(-436, -418, -118, 118, 118, 146, "T_Rail:oxide", 0.45, edge=1.0); kit.block(-450, -430, -9, 9, 106, 117, "T_Rail:rust", 0.45)
    kit.push(0, (-436, 0, 150), pitch=3); kit.block(-14, 16, -60, 60, -1, 1, "T_Rail:steel", 0.55); kit.pop()
    return kit.settle()


def dome(kit, x, big, high):
    """A flanged casing, planted on the boiler: brass ring at its foot, a round cap."""
    d = kit.detail; n = (22, 12, 7)[d]; z = 278
    prof = [(big * 1.36, -10), (big * 1.12, -2), (big, 6), (big * 0.98, high * 0.62), (big * 1.05, high * 0.64), (big * 1.05, high * 0.70), (big * 0.96, high * 0.72), (big * 0.86, high * 0.86), (big * 0.56, high * 0.96), (0.01, high)] if d == 0 else [(big * 1.3, -10), (big, 6), (big, high * 0.7), (big * 0.7, high * 0.92), (0.01, high)] if d == 1 else [(big * 1.1, -8), (big, high * 0.7), (0.01, high)]
    kit.lathe((x, 0, z), prof, n, "T_EngineGreen", [0.36, 0.44, 0.52, 0.56, 0.6, 0.7, 0.56, 0.64, 0.7, 0.72] if d == 0 else 0.55)
    if d < 2:
        kit.lathe((x, 0, z), [(big * 1.0, 5), (big * 1.06, 6), (big * 1.06, 9), (big * 1.0, 10)], n, "T_Rail:brass", [0.4, 0.6, 0.66, 0.5])
        kit.lathe((x, 0, z + high - 0.6), [(5, 0), (5, 2), (2.6, 3), (2.6, 5.4), (0.01, 6)], (10, 6)[d], "T_Rail:brass", 0.6)


def bell(kit, x):
    d = kit.detail
    z = 279
    for s in (-1, 1):
        kit.bend([(x, s * 24, z - 5), (x, s * 21, z + 10), (x, s * 19, z + 32)], 2.0, 6 if d == 0 else 4, "T_Rail:black", 0.58)
    kit.rod((x, -21, z + 34), (x, 21, z + 34), 1.8, 1.8, 6 if d == 0 else 4, "T_Rail:steel", 0.6)
    kit.lathe((x, 0, z + 5), [(15.5, 0), (14.6, 1.4), (11.6, 8), (9.4, 17), (8.8, 21), (6.2, 24.6), (2.4, 26), (2.4, 31)] if d == 0 else [(15.5, 0), (10, 13), (8, 23), (0.01, 27)], (18, 9)[d], "T_Rail:brass", [0.72, 0.5, 0.52, 0.56, 0.62, 0.7, 0.6, 0.6] if d == 0 else 0.56)
    kit.lathe((x, 0, z + 5), [(0.01, 6), (15.4, 0)], (18, 9)[d], "T_Rail:dark", 0.1, axis=Z)
    if d == 0:
        kit.rod((x, 0, z + 14), (x, 0, z + 3), 0.8, 0.8, 5, "T_Rail:steel", 0.5); kit.stone((x, 0, z + 3), (5, 5, 5), mat="T_Rail:steel", shade=0.5, sides=(4, 7))
        kit.bend([(x, 19, z + 34), (x - 9, 21, z + 34), (x - 10, 22, z + 27)], 1.0, 5, "T_Rail:steel", 0.6)


def head_lamp(kit, at):
    """An oil lamp in a square box, its glass to +x. Not lit: the game lights it. The glass is at (43, 0, 21) from here."""
    d = kit.detail; n = (24, 12, 7)[d]
    kit.push(0, at)
    kit.block(2, 38, -19.5, 19.5, 1, 40, "T_EngineGreen", 0.55, edge=1.0)
    if d < 2:
        kit.block(0, 40, -21, 21, 0, 2.4, "T_Rail:black", 0.5, edge=0.5); kit.block(0, 40, -21, 21, 39, 41.6, "T_Rail:black", 0.62, edge=0.5)
        for s in (-1, 1):
            kit.push(0 if s < 0 else 180, (20, s * 19.6, 0)); lining(kit, -14, 14, 6, 35, cut=4, w=0.8); kit.pop()
    # A peaked top with a vented chimney.
    for s in (-1, 1):
        nrm = unit([0, s * 9, 20])
        kit.face([(0, s * 21, 41.6), (40, s * 21, 41.6), (40, 0, 50), (0, 0, 50)], nrm, [(0, 0), (0.2, 0), (0.2, 0.1), (0, 0.1)], "T_Rail:black", 0.62)
    for x, m in ((0, -X), (40, X)):
        kit.face([(x, -21, 41.6), (x, 21, 41.6), (x, 0, 50)], m, [(0, 0), (0.2, 0), (0.1, 0.05)], "T_Rail:black", 0.55)
    if d < 2:
        kit.lathe((20, 0, 47), [(6.5, 0), (6.5, 7), (8.4, 8), (8.4, 10), (4, 13), (0.01, 13.6)], (12, 7)[d], "T_Rail:black", 0.58)
    kit.lathe((38, 0, 21), [(18.6, 0), (18.6, 4), (17.4, 5.4), (16, 5.2), (15.6, 3.6)] if d == 0 else [(18.6, 0), (18.6, 5), (15.6, 4)] if d == 1 else [(18.6, 0), (15.6, 5)], n, "T_Rail:brass", [0.4, 0.6, 0.72, 0.62, 0.3] if d == 0 else 0.55, axis=X)
    spin = [PI2 * k / n for k in range(n)]
    for k in range(n):  # The lens, over a silvered bowl.
        a, c = spin[k], spin[(k + 1) % n]
        P = lambda t, big: np.array([42 + (1 - big / 15.6) * 3.0, np.cos(t) * big, 21 + np.sin(t) * big])
        q = lambda t: (0.5 + 0.48 * np.cos(t), 0.5 + 0.48 * np.sin(t))
        kit.face([P(a, 15.6), P(c, 15.6), P(0, 0.0)], X, [q(a), q(c), (0.5, 0.5)], "T_Rail!lens", 0.66)
    kit.pop()


def pilot(kit):
    """Slats from the beam to a frame that comes to a point just over the rail."""
    d = kit.detail
    tip, corner = np.array([436.0, 0, 39]), np.array([352.0, 0, 39]); head = np.array([345.0, 0, 93])
    for s in (-1, 1):
        kit.beam(tip + Y * s * 1.5, corner + Y * s * 112, 9, 8, "T_Rail:oxide", shade=0.54, edge=0.8)
        count = (10, 6, 3)[d]
        for k in range(count):
            t = (k + 0.15) / count
            low = tip + (corner + Y * s * 112 - tip) * t; high = head + Y * s * (5 + 78 * t)
            kit.beam(low - Z * 1, high, 4.6 if d < 2 else 10, 6.5, "T_Rail:oxide", up=unit([0.8, s * 0.6, 0.4]), shade=0.52 + 0.04 * (k % 2), edge=0.8 if d == 0 else 0, ends=(d == 0, False))
        if d < 2:
            kit.beam(corner + Y * s * 110, head + Y * s * 96 - X * 6, 5, 8, "T_Rail:oxide", up=X, shade=0.48)
    kit.beam((350, -108, 46), (350, 108, 46), 8, 7, "T_Rail:black", shade=0.36)
    if d == 0:
        kit.beam((343, 0, 40), (432, 0, 42), 6, 5, "T_Rail:black", shade=0.36)


def cab(kit, mid):
    """270 wide, floor at 150, open at the back. Two openings to a side, a pad to lean on under the rear one."""
    d = kit.detail; green = "T_EngineGreen"
    x0, x1, half, low, eave = -418.0, -250.0, 134.0, 138.0, 346.0
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * half, 0))
        # Along the wall u is x on the -y side and -x on the +y side.
        u = (lambda a, c: (a, c)) if s < 0 else (lambda a, c: (-c, -a))
        wall0, wall1 = u(x0, x1)
        rear, fore = u(-404, -340), u(-326, -264)
        holes = [(*rear, 236, 316), (*fore, 236, 316)]
        kit.fill((0, 0, 0), X, Z, -Y, wall0, wall1, low, eave, green, holes=holes, thick=0, flat=True)
        kit.fill((0, 4, 0), X, Z, Y, wall0, wall1, 150, eave, "T_Rail:wood", holes=holes, thick=0, flat=True, shade=0.42)
        for a, c, z0, z1 in holes:
            if d < 2:
                for e, m in ((a, X), (c, -X)):
                    kit.panel((e, 0, 0), Y, Z, m, 0, 4, z0, z1, "T_Rail:wood", 0.5)
                kit.panel((0, 0, z1), X, Y, -Z, a, c, 0, 4, "T_Rail:wood", 0.4); kit.panel((0, 0, z0), X, Y, Z, a, c, 0, 4, "T_Rail:wood", 0.62)
                for e, f in ((a - 4, a), (c, c + 4)):
                    kit.board((0, 0, 0), Z, X, -Y, (e, f), z0 - 4, z1 + 4, 1.6, "T_Rail:wood", 0.56, segs=[0, 1])
                for e, f in ((z0 - 4, z0), (z1, z1 + 4)):
                    kit.board((0, 0, 0), X, Z, -Y, (e, f), a, c, 1.6, "T_Rail:wood", 0.58, segs=[0, 1])
        if d < 2:
            a, c, z0, z1 = holes[1]  # Glass in the forward one; the other is open.
            kit.face([(a, 2.6, z0), (c, 2.6, z0), (c, 2.6, z1), (a, 2.6, z1)], -Y, [(0.05, 0.05), (0.95, 0.05), (0.95, 0.95), (0.05, 0.95)], "T_Pane", 0.55)  # One-sided: from inside you look out.
            m = (a + c) / 2; kit.board((0, 2.6, 0), Z, X, -Y, (m - 1.2, m + 1.2), z0, z1, 1.4, "T_Rail:wood", 0.55, segs=[0, 1]); kit.board((0, 2.6, 0), X, Z, -Y, (275, 277.4), a, c, 1.4, "T_Rail:wood", 0.55, segs=[0, 1])
            a, c, z0, z1 = holes[0]
            kit.lathe((a + 6, -3.5, z0 + 1), [(0.01, 0), (4.2, 0.6), (4.4, 3), (4.4, c - a - 15), (4.2, c - a - 12.6), (0.01, c - a - 12)], (10, 6)[d], "T_Rail:leather", 0.55, axis=X)
            lining(kit, wall0 + 9, wall1 - 9, 158, 222); kit.board((0, 0, 0), X, Z, -Y, (low, low + 6), wall0, wall1, 1.6, "T_Rail:black", 0.5, segs=[0, 1])
        kit.panel((-418 if s < 0 else 418, 0, 0), Y, Z, -X if s < 0 else X, 0, 4, low, eave, green, 0.56)
        kit.pop()
        if d < 2:
            # Handrails at the back corner, and the steps up.
            kit.bend([(x0 - 1, s * 128, 170), (x0 - 6, s * 128, 174), (x0 - 6, s * 128, 288), (x0 - 1, s * 128, 292)], 1.4, 6 if d == 0 else 3, "T_Rail:bright", 0.66)
            for z in (64, 100):
                kit.block(-432, -398, *sorted((s * 106, s * 134)), z, z + 3, "T_Rail:steel", 0.56, edge=0.6)
            for x in (-431, -400):
                kit.beam((x, s * 107, 66), (x, s * 107, 140), 2.4, 6, "T_Rail:black", up=X, shade=0.48)
    # The front wall, either side of the boiler, with a tall light in each.
    kit.push(90, (x1, 0, 0))  # Its u is y; it faces +x.
    lights = [(-124, -90, 226, 318), (90, 124, 226, 318)]
    kit.fill((0, 0, 0), X, Z, -Y, -half, half, low, lambda u: eave + 36 * (1 - (u / 145) ** 2), green, holes=lights, thick=0, flat=True, breaks=(-70, 0, 70))
    kit.fill((0, 3, 0), X, Z, Y, -half, half, 150, lambda u: eave + 36 * (1 - (u / 145) ** 2), "T_Rail:wood", holes=lights, thick=0, flat=True, breaks=(-70, 0, 70), shade=0.36)
    for a, c, z0, z1 in lights if d < 2 else ():
        kit.face([(a, 1.5, z0), (c, 1.5, z0), (c, 1.5, z1), (a, 1.5, z1)], -Y, [(0.05, 0.05), (0.5, 0.05), (0.5, 0.95), (0.05, 0.95)], "T_Pane", 0.55)
        for e, f in ((a - 3, a), (c, c + 3)):
            kit.board((0, 0, 0), Z, X, -Y, (e, f), z0 - 3, z1 + 3, 1.4, "T_Rail:wood", 0.56, segs=[0, 1])
        for e, f in ((z0 - 3, z0), (z1, z1 + 3), (271, 273.4)):
            kit.board((0, 0, 0), X, Z, -Y, (e, f), a, c, 1.4, "T_Rail:wood", 0.56, segs=[0, 1])
    kit.pop()
    # The roof: a low arch that oversails all round.
    steps = (12, 6, 4)[d]; ys = np.linspace(-145, 145, steps + 1); z = lambda y: eave + 36 * (1 - (y / 145) ** 2)
    rx0, rx1 = x0 - 26, x1 + 18
    for a, c in zip(ys, ys[1:]):
        na, nc = (unit([0, 72 * y / 145 ** 2, 1]) for y in (a, c))
        for up, mat, sh in ((3.0, "T_Rail:black", 0.56), (0.0, "T_Rail:wood", 0.38)):
            m = 1 if up else -1
            kit.face([(rx0, a, z(a) + up), (rx1, a, z(a) + up), (rx1, c, z(c) + up), (rx0, c, z(c) + up)], [na * m, na * m, nc * m, nc * m], [(0, 0), (0.29, 0), (0.29, 0.1), (0, 0.1)], mat, sh)
        for x, m in ((rx0, -X), (rx1, X)):
            kit.face([(x, a, z(a) - 2), (x, c, z(c) - 2), (x, c, z(c) + 3), (x, a, z(a) + 3)], m, [(0, 0), (0.1, 0), (0.1, 0.03), (0, 0.03)], green, 0.66)
        kit.face([(x0, a, max(eave - 26, z(a) - 30)), (x0, c, max(eave - 26, z(c) - 30)), (x0, c, z(c)), (x0, a, z(a))], -X, [(0, 0), (0.1, 0), (0.1, 0.12), (0, 0.12)], green, 0.5); kit.face([(x0 + 1, a, max(eave - 26, z(a) - 30)), (x0 + 1, c, max(eave - 26, z(c) - 30)), (x0 + 1, c, z(c)), (x0 + 1, a, z(a))], X, [(0, 0), (0.1, 0), (0.1, 0.12), (0, 0.12)], "T_Rail:wood", 0.3)
    for s in (-1, 1):
        kit.beam((rx0, s * 145, eave + 0.5), (rx1, s * 145, eave + 0.5), 2.4, 6, green, shade=0.62, edge=0)
    if d < 2:
        kit.block(-366, -322, -24, 24, 382, 391, "T_Rail:black", 0.55, edge=0.8)
    kit.fill((0, 0, 147), Y, X, Z, -half + 1, half - 1, x0 - 18, x1, "T_Planks", step=19, thick=3, tilt=0.1, sides=False, shade=0.42) if d < 2 else kit.panel((0, 0, 150), Y, X, Z, -half, half, x0 - 18, x1, "T_Planks", 0.4)
    kit.panel((0, 0, 140), X, Y, -Z, x0 - 18, x1, -half, half, "T_Rail:dark", 0.2)
    kit.beam((x0 - 17, -half, 145), (x0 - 17, half, 145), 3, 10, "T_Rail:oxide", shade=0.5)
    if d == 2:
        return
    # Inside: the boiler's back head, the fire door shut, gauges, the throttle and the reversing lever, two seats.
    bx = -340.0
    kit.board((bx, 0, 0), Z, Y, -X, (-17, 17), 172, 200, 3.0, "T_Rail:steel", 0.42, segs=[0, 1]); kit.lathe((bx - 3, 10, 186), [(2.2, 0), (1.6, 3), (2.4, 5), (0.01, 6.5)], 7, "T_Rail:bright", 0.62, axis=-X)
    for y, zz, big in ((-20, 268, 9), (0, 276, 10.5), (20, 268, 9)):
        kit.lathe((bx, y, zz), [(big, 0), (big, 4), (big - 1.2, 5), (big - 1.6, 4.2)], (16, 9)[d], "T_Rail:brass", 0.6, axis=-X)
        ring = [PI2 * k / 16 for k in range(16)]
        kit.face([(bx - 4.2, y + np.cos(t) * big * 0.87, zz + np.sin(t) * big * 0.87) for t in ring], -X, [(0.5 - 0.43 * np.cos(t), 0.5 + 0.43 * np.sin(t)) for t in ring], "T_Rail!dial", 0.62)
    if d == 0:
        kit.rod((bx, 30, 252), (bx - 16, 30, 252), 2.0, 2.0, 7, "T_Rail:brass", 0.6); kit.beam((bx - 14, 14, 252), (bx - 18, 62, 256), 2.6, 4.4, "T_Rail:bright", shade=0.62)  # The throttle.
        kit.rod((bx - 5, -30, 214), (bx - 5, -30, 246), 1.6, 1.6, 7, "T_Rail:lens", 0.7)
        for zz in (212, 246):
            kit.block(bx - 8, bx, -33, -27, zz - 2, zz + 3, "T_Rail:brass", 0.6)
        for y, zz in ((-46, 236), (-40, 222), (44, 224), (52, 238), (-8, 246), (10, 246)):
            kit.rod((bx, y, zz), (bx - 8, y, zz), 1.0, 1.0, 5, "T_Rail:brass", 0.6); kit.lathe((bx - 8, y, zz), [(3.6, 0), (3.6, 1.2), (0.01, 1.6)], 8, "T_Rail:oxide", 0.62, axis=-X)
        for y0, z0, y1, z1 in ((-20, 278, -52, 292), (0, 287, 0, 300), (20, 278, 50, 290)):
            kit.bend([(bx - 3, y0, z0), (bx - 6, (y0 + y1) / 2, z1), (bx + 4, y1, z1)], 1.0, 5, "T_Rail:copper", 0.58)
    kit.beam((-352, 84, 150), (-372, 84, 236), 3, 6, "T_Rail:steel", up=X, shade=0.6); kit.block(-392, -330, 80, 82.5, 172, 178, "T_Rail:steel", 0.5)
    for s in (-1, 1):
        kit.block(-412, -330, *sorted((s * 92, s * 130)), 150, 196, "T_Rail:wood", 0.42, edge=0.8); kit.block(-412, -330, *sorted((s * 91, s * 130)), 196, 202, "T_Rail:leather", 0.5, edge=1.6)


# --- the tender --------------------------------------------------------------------------------------------------------------

def tender(d):
    """560 along x, its front (to the engine) at +x: a water tank round a coal space, on two trucks."""
    kit = Yard(d, 612); r = kit.r; green = "T_EngineGreen"
    half, wide, floor_, top = 250.0, 126.0, 134.0, 252.0
    for x in (-158, 158):
        truck(kit, x, base=140)
    for y in (-108, 108):
        kit.beam((-half, y, 121), (half, y, 121), 14, 18, "T_Rail:black", shade=0.46)
    kit.block(-half, half, -40, 40, 108, 130, "T_Rail:dark", 0.3)
    for x in (-half + 8, half - 8):
        kit.block(x - 9, x + 9, -wide - 4, wide + 4, 108, 131, "T_Rail:oxide", 0.5, edge=1.0)
    kit.block(-half - 2, half + 6, -wide - 6, wide + 6, 130, floor_, "T_Planks", 0.45, edge=0.8)
    # The tank's sides, back, and two legs that run forward beside the coal.
    leg = 64.0; mouth = 236.0; bunk = -40.0
    corner = 16.0
    out = [(mouth, -wide), (-half + 18 + corner, -wide), (-half + 18, -wide + corner), (-half + 18, wide - corner), (-half + 18 + corner, wide), (mouth, wide)]
    for (ax, ay), (cx, cy) in zip(out, out[1:]):
        a, c = np.array([ax, ay, 0.0]), np.array([cx, cy, 0.0]); L = unit(c - a); N = np.cross(L, Z); N = N if N @ ((a + c) / 2) > 0 else -N
        long = np.linalg.norm(c - a)
        cuts = np.linspace(0, long, (max(1, int(long / 120)) if d == 0 else 1) + 1)
        for p, q in zip(cuts, cuts[1:]):
            kit.panel(a, L, Z, N, p, q, floor_, top, green, 0.52)
            # A flared coping to hold the last hundredweight.
            kit.face([a + L * p + Z * top, a + L * q + Z * top, a + L * q + N * 9 + Z * (top + 24), a + L * p + N * 9 + Z * (top + 24)], unit(N - Z * 0.35), [(p / 200, 0), (q / 200, 0), (q / 200, 0.12), (p / 200, 0.12)], green, 0.6)
            kit.face([a + L * p + Z * top - N * 1.5, a + L * q + Z * top - N * 1.5, a + L * q + N * 7.5 + Z * (top + 24), a + L * p + N * 7.5 + Z * (top + 24)], unit(-N + Z * 0.35), [(p / 200, 0), (q / 200, 0), (q / 200, 0.12), (p / 200, 0.12)], green, 0.36)
        if d < 2:
            kit.beam(a + N * 9 + Z * (top + 24.6), c + N * 9 + Z * (top + 24.6), 3.4, 2.4, "T_Rail:black", shade=0.62)
            for z in (floor_ + 3, top - 3):
                kit.beam(a + N * 0.6 + Z * z, c + N * 0.6 + Z * z, 1.4, 5, "T_Rail:black", shade=0.52, ends=(False, False))
        if d == 0 and long > 60:
            for z in (floor_ + 3, top - 3):
                for t in np.arange(8, long - 4, 13):
                    kit.lathe(a + L * t + N * 1.3 + Z * z, [(1.3, 0), (0.9, 0.9), (0.01, 1.1)], 5, "T_Rail:black", 0.64, axis=N)
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * (wide + 0.2), 0)); u = (-214, 226) if s < 0 else (-226, 214)
        lining(kit, u[0], u[1], floor_ + 12, top - 12, cut=12, w=1.4); kit.pop()
        kit.panel((mouth, 0, 0), Y, Z, X, *sorted((s * leg, s * wide)), floor_, top + 6, green, 0.5)
        kit.panel((0, s * leg, 0), X, Z, -Y * s, bunk, mouth, floor_, top + 6, "T_Rail:black", 0.32)
        kit.panel((0, 0, top + 4), X, Y, Z, bunk, mouth, *sorted((s * leg, s * wide)), "T_Rail:black", 0.5)
    kit.panel((0, 0, top + 4), X, Y, Z, -half + 20, bunk, -wide + 2, wide - 2, "T_Rail:black", 0.5)
    kit.panel((bunk, 0, 0), Y, Z, X, -leg, leg, floor_, top + 34, "T_Rail:black", 0.4); kit.panel((bunk - 3, 0, 0), Y, Z, -X, -leg - 20, leg + 20, top + 4, top + 34, "T_Rail:black", 0.5); kit.panel((0, 0, top + 34), X, Y, Z, bunk - 3, bunk, -leg - 20, leg + 20, "T_Rail:black", 0.7)
    # The coal: a slope from the back of its space down to the shovelling plate.
    nx, ny = ((13, 8), (5, 4), (2, 2))[d]
    slope = lambda x, y: floor_ + 6 + (top + 18 - floor_) * paint.smooth(210, 10, x) + 10 * (1 - (y / leg) ** 2)
    grid = np.array([[(bunk + 1 + (212 - bunk) * i / nx, -leg + 2 * leg * j / ny, 0) for j in range(ny + 1)] for i in range(nx + 1)], float)
    for i in range(nx + 1):
        for j in range(ny + 1):
            grid[i, j, 2] = max(floor_ + 1, slope(*grid[i, j, :2]) + (r.normal(0, 3.4) if d == 0 else 0))
    for i in range(nx):
        for j in range(ny):
            q = [grid[i, j], grid[i + 1, j], grid[i + 1, j + 1], grid[i, j + 1]]; m = np.cross(q[1] - q[0], q[3] - q[0]); m = unit(m if m[2] > 0 else -m)
            kit.face(q, m, [(v[0] / 200, v[1] / 200) for v in q], "T_Rail:coal", 0.5 + r.normal(0, 0.06))
    if d < 2:
        for _ in range(70 if d == 0 else 14):
            x, y = r.uniform(bunk + 8, 206), r.uniform(-leg + 6, leg - 6); big = r.uniform(7, 15)
            kit.stone((x, y, slope(x, y) + big * 0.1), (big, big * r.uniform(0.7, 1.1), big * 0.8), mat="T_Rail:coal", shade=0.5 + r.normal(0, 0.12), sides=(2, 5) if d == 0 else (2, 4), squash=0.9)
        # The shovel, left standing in it.
        kit.push(8, (200, 20, floor_ + 8), pitch=62)
        kit.block(-2, 30, -12, 12, -1, 1, "T_Rail:steel", 0.55); kit.rod((30, 0, 0), (104, 0, 6), 1.8, 1.6, 7 if d == 0 else 4, "T_Rail:handle", 0.55); kit.rod((104, -7, 6), (104, 7, 6), 1.5, 1.5, 6 if d == 0 else 4, "T_Rail:handle", 0.55)
        kit.pop()
        # The filling hole and its lid; a lamp bracket; steps and rails at the back.
        kit.lathe((-150, 0, top + 4), [(30, 0), (30, 10), (31.5, 10.4), (31.5, 13), (0.01, 15)], (20, 10)[d], "T_Rail:black", [0.4, 0.5, 0.6, 0.72, 0.56])
        kit.block(-124, -112, -5, 5, top + 6, top + 16, "T_Rail:steel", 0.55); kit.bend([(-178, 0, top + 18), (-184, 0, top + 25), (-190, 0, top + 19)], 1.2, 6 if d == 0 else 4, "T_Rail:steel", 0.6)
        kit.push(-90, (-half + 17, 0, 0))
        for z in (150, 180, 210, 240):
            grab(kit, [(-104, 0, z), (-104, -8, z), (-66, -8, z), (-66, 0, z)], 1.2)
        lining(kit, -44, 96, floor_ + 12, top - 12, cut=12, w=1.4)
        kit.pop()
        kit.rod((-half + 4, 88, 128), (-half + 4, 88, 218), 1.6, 1.6, 7 if d == 0 else 4, "T_Rail:steel", 0.56)  # The hand brake.
        kit.lathe((-half + 4, 88, 218), [(13, -1.2), (14.2, 0), (13, 1.2), (12, 0), (13, -1.2)], (16, 9)[d], "T_Rail:oxide", 0.58)
        kit.beam((-half + 4, 75, 218), (-half + 4, 101, 218), 2.4, 1.6, "T_Rail:oxide", shade=0.55); kit.beam((-half - 9, 88, 218), (-half + 17, 88, 218), 2.4, 1.6, "T_Rail:oxide", shade=0.55)
        for s in (-1, 1):
            for x in (half - 8, -half + 10):
                stirrup_step(kit, x, s * (wide - 2), 110)
            kit.bend([(mouth + 3, s * (wide - 5), 150), (mouth + 9, s * (wide - 5), 154), (mouth + 9, s * (wide - 5), 236), (mouth + 3, s * (wide - 5), 240)], 1.4, 6 if d == 0 else 3, "T_Rail:bright", 0.62)
            # A tool box on each leg.
            kit.block(170, 230, *sorted((s * 72, s * 118)), top + 4, top + 28, "T_Rail:green", 0.5, edge=1.0)
        air_hose(kit, -half, -1)
    coupler(kit, -half, -280)
    kit.block(half, 280, -8, 8, 104, 115, "T_Rail:rust", 0.45)  # The bar that meets the engine's.
    return kit.settle()


# --- the cars ----------------------------------------------------------------------------------------------------------------

def sliding_door(kit, wide, z0, z1, mat, at=0.0, slats=None):
    """A boarded door hung from a rail on the wall y = 0, facing -y; its middle is `at` along."""
    d = kit.detail; a, c = at - wide / 2, at + wide / 2
    kit.push(0, (0, -4.2, 0))
    kit.fill((0, 2, 0), X, Z, -Y, a, c, z0, z1, mat, step=14, thick=2.4, gap=0.5, tilt=0.1, sides=False, wander=0.05, backing="T_Rail:dark" if d == 0 else None)
    for u, m in ((a, -X), (c, X)):
        kit.panel((u, 0, 0), Y, Z, m, -0.6, 4, z0, z1, mat, 0.42)
    if d < 2:
        for z in (z0 + 7, (z0 + z1) / 2, z1 - 7):
            kit.board((0, -0.4, z), X, Z, -Y, (-7, 7), a, c, 2.4, mat, 0.55, segs=[0, 1])
        for u in (a + 6, c - 6):
            kit.board((0, -0.4, 0), Z, X, -Y, (u - 6, u + 6), z0, z1, 2.4, mat, 0.53, segs=[0, 1])
        for z, w in (((z0 + z1) / 2 + 4, z1 - 14), (z0 + 14, (z0 + z1) / 2 - 4)):
            p, q = np.array([a + 14, -0.4, z]), np.array([c - 14, -0.4, w]); kit.board(p, q - p, np.cross(-Y, unit(q - p)), -Y, (-5, 5), 0, np.linalg.norm(q - p), 2.2, mat, 0.5, segs=[0, 1])
        kit.block(c - 12, c + 6, -5.4, -2.6, 214, 219, "T_Rail:rust", 0.6, edge=0.5); kit.bend([(a + 20, -3, 212), (a + 20, -8, 210), (a + 20, -8, 196), (a + 20, -3, 194)], 1.1, 6 if d == 0 else 3, "T_Rail:rust", 0.6)
    kit.pop()
    if d < 2:
        kit.block(at - wide * 0.55, at + wide * 1.55 if wide < 200 else at + wide * 0.55, -8.5, -5.2, z1 + 1, z1 + 6, "T_Rail:rust", 0.52)
        for u in (a + 16, c - 16):
            kit.lathe((u, -9.6, z1 + 3), [(5, 0), (5, 1.6), (0.01, 2)], (10, 6)[d], "T_Rail:rust", 0.6, axis=-Y); kit.board((u, -8.4, 0), Z, X, -Y, (-2.4, 2.4), z1 - 20, z1 + 2, 1.0, "T_Rail:rust", 0.58, segs=[0, 1])


def end_brake(kit, x, y, z0, z1):
    """A hand-brake staff up the end of a car, its wheel over the roof."""
    if kit.detail == 2:
        return
    n = (16, 9)[kit.detail]
    kit.rod((x, y, z0), (x, y, z1), 1.5, 1.5, 6 if kit.detail == 0 else 3, "T_Rail:rust", 0.55)
    kit.lathe((x, y, z1), [(14, -1.2), (15.4, 0), (14, 1.2), (13, 0), (14, -1.2)], n, "T_Rail:rust", 0.6)
    for t in (0, np.pi / 3, 2 * np.pi / 3):
        w = np.array([np.cos(t), np.sin(t), 0]) * 14
        kit.beam(np.array([x, y, z1]) - w, np.array([x, y, z1]) + w, 2.2, 1.2, "T_Rail:rust", shade=0.55, edge=0, ends=(False, False))


def box_car(d):
    """1000 x 280 x 370: a plain wooden freight car, doors shut both sides."""
    kit = Yard(d, 613); kit.lean = True
    half, wide = 465.0, 131.0
    for x in (-325, 325):
        truck(kit, x)
    under_frame(kit, half, 325)
    side_of(kit, half, FLOOR - 6, 326, wide, {}, "T_Oxide")
    if d < 2:
        for s in (-1, 1):
            for x in (-half - 0.5, half + 0.5):
                kit.block(x - 3, x + 3, *sorted((s * (wide - 6), s * (wide + 3))), FLOOR - 6, 326, "T_Oxide", 0.56)
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * wide, 0))
        sliding_door(kit, 178, FLOOR - 2, 318, "T_Oxide")
        kit.board((0, 0, 0), X, Z, -Y, (FLOOR - 14, FLOOR - 4), -half, half, 3.4, "T_Oxide", 0.44, segs=[0, 0.33, 0.66, 1])
        if d < 2:
            ladder(kit, half - 26, -1, -Y, X, 150, 320)
            for x in (half - 26, -half + 26):
                stirrup_step(kit, x, 4, 112)
            grab(kit, [(-half + 12, -1, 160), (-half + 12, -7, 160), (-half + 44, -7, 160), (-half + 44, -1, 160)])
            kit.board((-250, -0.2, 236), X, Z, -Y, (-24, 24), -44, 44, 1.0, "T_Rail:cream", 0.40, segs=[0, 1])  # A painted-out panel where a mark once was.
        kit.pop()
    arched_roof(kit, half, wide + 9, 326, 32, over=8)
    for s in (-1, 1):
        kit.push(90 * s, (s * half, 0, 0))
        ladder(kit, -92, -3, -Y, X, 150, 330)
        if d < 2:
            kit.board((0, -0.4, 0), X, Z, -Y, (FLOOR - 26, FLOOR - 4), -wide, wide, 4, "T_Oxide", 0.5, segs=[0, 1])
        kit.pop()
        coupler(kit, s * half, s * 500); air_hose(kit, s * half, s)
    end_brake(kit, half + 12, 52, 118, 368)
    return kit.settle()


def barred_window(kit, u0, u1, z0, z1, frame, bars=5):
    d = kit.detail
    b.pane(kit, u0, u1, z0, z1, back=3, bars=(1, 2), mat=frame, bar=2.4, sash=3.4)
    if d < 2:
        for a, c in ((u0 - 5, u0), (u1, u1 + 5)):
            kit.board((0, 0, 0), Z, X, -Y, (a, c), z0 - 5, z1 + 5, 2.6, frame, 0.56, segs=[0, 1])
        for a, c in ((z0 - 6, z0), (z1, z1 + 6)):
            kit.board((0, 0, 0), X, Z, -Y, (a, c), u0 - 5, u1 + 5, 3.2, frame, 0.58, segs=[0, 1])
        for u in np.linspace(u0, u1, bars + 1)[1:-1]:
            kit.rod((u, -1.6, z0), (u, -1.6, z1), 1.1, 1.1, 6 if d == 0 else 3, "T_Rail:steel", 0.62, caps=(False, False))
        kit.board((0, -2.2, (z0 + z1) / 2), X, Z, -Y, (-1.8, 1.8), u0, u1, 0.9, "T_Rail:steel", 0.58, segs=[0, 1])


def payroll_car(d, open_=False):
    """1100 x 280 x 380: the company's pay car. Blue-black boards, one thin gilt line, iron over every opening. A strong door in the
    middle of each side, 120 wide; its sill is at z 130."""
    kit = Yard(d, 614); kit.lean = True
    half, wide = 505.0, 131.0; mat = "T_Livery"
    for x in (-360, 360):
        truck(kit, x)
    under_frame(kit, half, 360, sill=mat)
    windows = [(-420, -360, 226, 286), (-250, -190, 226, 286), (190, 250, 226, 286), (360, 420, 226, 286)]
    gap = (-60, 60, FLOOR, 318)
    holes = {"front": windows + ([gap] if open_ else []), "back": [(-c, -a, z0, z1) for a, c, z0, z1 in windows], "left": [(-24, 24, 226, 290)], "right": [(-24, 24, 226, 290)]}
    side_of(kit, half, FLOOR - 6, 322, wide, holes, mat, step=11)
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * wide, 0))
        for hole in holes["front" if s < 0 else "back"]:
            if hole is not gap:
                barred_window(kit, *hole, mat)
        kit.board((0, 0, 0), X, Z, -Y, (FLOOR - 16, FLOOR - 4), -half, half, 3.6, mat, 0.46, segs=[0, 0.33, 0.66, 1])
        if d < 2:
            for a, c in ((-half, -72), (72, half)):
                kit.board((0, 0, 0), X, Z, -Y, (206, 213), a, c, 2.6, mat, 0.56, segs=[0, 0.5, 1]); kit.board((0, -2.6, 0), X, Z, -Y, (208.8, 210.2), a, c, 0.3, "T_Rail:gilt", 0.6, segs=[0, 1], edge=0)
                kit.board((0, 0, 0), X, Z, -Y, (300, 306), a, c, 2.4, mat, 0.54, segs=[0, 0.5, 1]); kit.board((0, -2.4, 0), X, Z, -Y, (302.4, 303.6), a, c, 0.3, "T_Rail:gilt", 0.6, segs=[0, 1], edge=0)
                lining(kit, a + 14, c - 14, 140, 198, mat="T_Rail:gilt", cut=9, w=1.0)
        # The door: iron straps, a hasp and a plain lock. Slid back to +x when it stands open.
        slid = 126 if open_ and s < 0 else 0
        sliding_door(kit, 124, FLOOR - 2, 316, mat, at=slid)
        if d < 2:
            for z in (162, 262):
                kit.board((slid, -9.2, z), X, Z, -Y, (-3.2, 3.2), -58, 58, 1.0, "T_Rail:steel", 0.52, segs=[0, 1])
                for u in (-48, -16, 16, 48) if d == 0 else ():
                    kit.lathe((slid + u, -10.2, z), [(1.7, 0), (1.2, 1.0), (0.01, 1.2)], 6, "T_Rail:steel", 0.68, axis=-Y)
            kit.block(slid - 64, slid - 46, -12, -8, 216, 232, "T_Rail:steel", 0.6, edge=0.6); kit.lathe((slid - 55, -12, 222), [(4.6, 0), (4.6, 2.4), (3.4, 3.2), (0.01, 3.4)], (12, 7)[d], "T_Rail:brass", 0.58, axis=-Y)
            for u in (-66, 66):
                kit.block(u - 4, u + 4, -4, 0, FLOOR, 318, mat, 0.55); grab(kit, [(u * 1.12, -3, 160), (u * 1.12, -9, 164), (u * 1.12, -9, 228), (u * 1.12, -3, 232)], 1.3)
            for k, (z, o) in enumerate(((98, 14), (66, 26))):  # Two iron steps under it.
                kit.block(-34, 34, -o - 10, -o + 12, z, z + 3, "T_Rail:steel", 0.56, edge=0.5)
            for u in (-33, 33):
                kit.beam((u, 2, 124), (u, -30, 66), 2.0, 6, "T_Rail:black", up=X, shade=0.46)
        kit.pop()
    # Under-roof letter board left blank, a low raised middle to the roof, and two ventilators.
    arched_roof(kit, half, wide + 9, 322, 26, over=12, edge=mat, walk=False)
    raised(kit, half - 26, 60, 340, 26, mat)
    for s in (-1, 1):
        kit.push(90 * s, (s * half, 0, 0))
        barred_window(kit, *holes["right"][0], mat)
        ladder(kit, -96, -3, -Y, X, 150, 326)
        kit.board((0, -0.4, 0), X, Z, -Y, (FLOOR - 26, FLOOR - 4), -wide, wide, 4, mat, 0.5, segs=[0, 1])
        if d < 2:
            lining(kit, -118, 118, 140, 198, mat="T_Rail:gilt", cut=9, w=1.0)
        kit.pop()
        coupler(kit, s * half, s * 550); air_hose(kit, s * half, s)
    end_brake(kit, half + 13, 58, 118, 352)
    if open_:
        inside_pay(kit, half, wide)
    return kit.settle()


def raised(kit, half, wide, z, high, mat):
    """The raised middle of a roof, with small dark lights along it."""
    d = kit.detail
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * wide, 0))
        kit.panel((0, 0, 0), X, Z, -Y, -half, half, z - 14, z + high - 4, mat, 0.5)
        for u in np.arange(-half + 60, half - 40, 100) if d < 2 else ():
            kit.board((u, 0, 0), X, Z, -Y, (z + 1, z + high - 8), -34, 34, 0.5, "T_Rail:dark", 0.5, segs=[0, 1], edge=0); kit.board((u, 0, 0), X, Z, -Y, (z - 2, z + 1), -37, 37, 1.6, mat, 0.6, segs=[0, 1])
        kit.pop()
        kit.push(90 * s, (s * half, 0, 0)); kit.panel((0, 0, 0), X, Z, -Y, -wide, wide, z - 20, z + high - 4, mat, 0.5); kit.pop()
    arched_roof(kit, half, wide + 7, z + high - 6, 13, over=8, edge=mat, walk=False, steps=6)
    if d < 2:
        for x in (-half * 0.55, half * 0.4):
            kit.lathe((x, 0, z + high + 4), [(8, 0), (8, 5), (12, 6), (12, 8), (4, 11), (0.01, 11.4)], (14, 8)[d], "T_Rail:black", 0.56)


def inside_pay(kit, half, wide):
    """What shows through the open door: a boarded room, a counter with a wire screen, shelves of empty pay trays, and the safe's place."""
    d = kit.detail; hx, hy, top = half - 6, wide - 5, 318
    kit.panel((0, 0, FLOOR), X, Y, Z, -hx, hx, -wide, wide, "T_Planks", 0.42); kit.panel((0, 0, top), X, Y, -Z, -hx, hx, -hy, hy, "T_Rail:cream", 0.36)
    kit.panel((0, hy, 0), X, Z, -Y, -hx, hx, FLOOR, top, "T_Pine", 0.40)
    for a, c in ((-hx, -60), (60, hx)):
        kit.panel((0, -hy, 0), X, Z, Y, a, c, FLOOR, top, "T_Pine", 0.30)
    for s in (-1, 1):
        kit.panel((s * hx, 0, 0), Y, Z, -X * s, -hy, hy, FLOOR, top, "T_Pine", 0.34); kit.panel((s * 60, 0, 0), Y, Z, -X * s, -wide - 1, -hy, FLOOR, top, "T_Livery", 0.5)
    if d == 2:
        return
    kit.block(-190, 40, 40, 62, FLOOR, FLOOR + 96, "T_Rail:wood", 0.45, edge=0.8); kit.block(-194, 44, 34, 66, FLOOR + 96, FLOOR + 100, "T_Rail:wood", 0.6, edge=0.8)
    for x in np.arange(-188, 40, 9 if d == 0 else 20):
        kit.rod((x, 50, FLOOR + 100), (x, 50, FLOOR + 156), 0.7, 0.7, 4 if d == 0 else 3, "T_Rail:brass", 0.55, caps=(False, False))
    kit.beam((-190, 50, FLOOR + 157), (40, 50, FLOOR + 157), 3, 3, "T_Rail:brass", shade=0.6)
    for z in (170, 206, 242, 278):
        kit.block(120, 300, 92, 124, z, z + 3, "T_Rail:wood", 0.5)
        for x in np.arange(128, 292, 34):
            if kit.r.random() < 0.7:
                kit.block(x, x + 26, 94, 120, z + 3, z + 12, "T_Rail:black", 0.5)


def workers_car(d):
    """1200 x 280 x 380: an old box car fitted up to live in. The door on the -y side stands open, 110 wide, its sill at z 130, over a set
    of wooden steps; you see bunks inside. The +y door is shut."""
    kit = Yard(d, 615); kit.lean = True; r = kit.r
    half, wide = 560.0, 131.0; mat = "T_Oxide"
    for x in (-410, 410):
        truck(kit, x)
    under_frame(kit, half, 410)
    windows = [(x - 28, x + 28, 214, 270) for x in (-440, -280, -150, 200, 330, 470)]
    gap = (-55, 55, FLOOR, 316)
    holes = {"front": windows + [gap], "back": [(-c, -a, z0, z1) for a, c, z0, z1 in windows], "left": [], "right": []}
    side_of(kit, half, FLOOR - 6, 322, wide, holes, mat)
    for s in (-1, 1):
        kit.push(0 if s < 0 else 180, (0, s * wide, 0))
        for hole in holes["front" if s < 0 else "back"]:
            if hole is gap:
                continue
            b.pane(kit, *hole, back=3, bars=(2, 2), mat="T_Whitewash", bar=2.2, sash=3.4)
            if d < 2:
                b.frame(kit, *hole, wide=6, proud=2.2, mat="T_Planks", head=2)
        kit.board((0, 0, 0), X, Z, -Y, (FLOOR - 16, FLOOR - 4), -half, half, 3.4, mat, 0.44, segs=[0, 0.25, 0.5, 0.75, 1])
        if s > 0:
            sliding_door(kit, 114, FLOOR - 2, 314, mat)
        else:
            sliding_door(kit, 114, FLOOR - 2, 314, mat, at=78 + 40)
            for u, m in ((-55, X), (55, -X)):
                kit.panel((u, 0, 0), Y, Z, m, 0, 6, FLOOR, 316, "T_Planks", 0.45)
            if d < 2:
                for u0, u1 in ((-62, -55), (55, 62)):
                    kit.board((0, 0, 0), Z, X, -Y, (u0, u1), FLOOR - 2, 318, 2.0, "T_Planks", 0.55, segs=[0, 1])
                kit.board((0, 0, 0), X, Z, -Y, (314, 322), -64, 64, 2.4, "T_Planks", 0.56, segs=[0, 1])
            # Steps: three treads on two strings, standing on the ground beside the ballast.
            for u in (-46, 46):
                p, q = np.array([u, -4, 124.0]), np.array([u, -88, 10.0]); kit.beam(p, q, 4.5, 20, "T_Planks", up=unit([0, 1, 1]), shade=0.46)
            for z, y in ((102, -20), (74, -41), (46, -62), (18, -83)) if d < 2 else ((60, -50),):
                kit.block(-52, 52, y - 14, y + 14, z - 2, z + 2, "T_Planks", 0.58, edge=0.6)
            if d < 2:
                grab(kit, [(-70, -1, 150), (-70, -8, 154), (-70, -8, 226), (-70, -1, 230)], 1.4)
                # Somebody's washing pegged along the side, and a tub hung on a nail.
                kit.bend([(-470, -8, 206), (-372, -9, 201), (-262, -8, 206)], 0.5, 4, "T_Rail:rope", 0.6)
                for x, w, hgh, m in ((-436, 40, 46, "T_Rail:canvas"), (-388, 26, 30, "T_Rail:tick"), (-336, 44, 50, "T_Rail:blanket")):
                    for f in (-1, 1):
                        kit.face([(x - w / 2, -9 + f * 0.3, 202 - hgh), (x + w / 2, -8 + f * 0.3, 203 - hgh), (x + w / 2, -8.6 + f * 0.3, 203), (x - w / 2, -8.6 + f * 0.3, 203)], Y * f, [(0, 0), (w / 200, 0), (w / 200, hgh / 200), (0, hgh / 200)], m, 0.55)
                kit.lathe((266 - 1, -1, 176), [(20, 0), (22, 10), (21, 10), (18, 2), (0.01, 1.8)], (16, 9)[d], "T_Rail:tin", [0.5, 0.66, 0.6, 0.3, 0.36], axis=-Y, caps=(True, False))
        kit.pop()
    arched_roof(kit, half, wide + 9, 322, 30, over=10)
    b.stovepipe(kit, 220, 40, 336, 374, 6.5)
    for s in (-1, 1):
        kit.push(90 * s, (s * half, 0, 0))
        ladder(kit, -92, -3, -Y, X, 150, 326)
        kit.board((0, -0.4, 0), X, Z, -Y, (FLOOR - 26, FLOOR - 4), -wide, wide, 4, mat, 0.5, segs=[0, 1])
        kit.pop()
        coupler(kit, s * half, s * 600); air_hose(kit, s * half, s)
    end_brake(kit, half + 13, 52, 118, 366)
    # Inside, as far as the door shows: rough boards, bunks two high, a table, a lamp's hook.
    hx, hy, top = half - 5, wide - 5, 318
    kit.panel((0, 0, FLOOR), X, Y, Z, -hx, hx, -wide, wide, "T_Planks", 0.36); kit.panel((0, 0, top), X, Y, -Z, -hx, hx, -hy, hy, "T_Planks", 0.26); kit.panel((0, hy, 0), X, Z, -Y, -hx, hx, FLOOR, top, "T_Planks", 0.36)
    for a, c in ((-hx, -55), (55, hx)):
        kit.panel((0, -hy, 0), X, Z, Y, a, c, FLOOR, top, "T_Planks", 0.24)
    for s in (-1, 1):
        kit.panel((s * hx, 0, 0), Y, Z, -X * s, -hy, hy, FLOOR, top, "T_Planks", 0.24)
    if d < 2:
        for x in (-250, 30, 250):
            for y0 in (46,) + ((-124,) if x != 30 else ()):
                for z in (168, 244):
                    kit.block(x - 96, x + 96, y0, y0 + 78, z - 5, z, "T_Pine", 0.45); kit.block(x - 92, x + 92, y0 + 3, y0 + 75, z, z + 8, "T_Rail:tick", 0.42, edge=2.0)
                    kit.block(x - 60, x + 92, y0 + 1, y0 + 76, z + 8, z + 11, "T_Rail:blanket", 0.46, edge=1.0); kit.block(x - 90, x - 66, y0 + 14, y0 + 64, z + 8, z + 16, "T_Rail:tick", 0.55, edge=2.0)
                for u in (x - 98, x + 98):
                    kit.beam((u, y0 if y0 > 0 else y0 + 78, FLOOR), (u, y0 if y0 > 0 else y0 + 78, 306), 7, 7, "T_Pine", up=X, shade=0.45, ends=(False, False))
    return kit.settle()


# --- beside the line ---------------------------------------------------------------------------------------------------------

def switch_stand(d, thrown=False):
    """195 high. The target is a white disc and a red blade, crossed. As it stands the white faces along the line (+x and -x): you're on the
    main. Thrown, the red does, the lever is over, and the lamp has turned with them."""
    kit = Yard(d, 616)
    for x in (-24, 24):  # Two long ties carry it.
        kit.beam((x, -34, 12), (x, 120, 12), 20, 14, "T_Planks", shade=0.36)
    kit.block(-20, 20, -18, 18, 19, 22, "T_Rail:black", 0.5, edge=0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            kit.beam((sx * 17, sy * 15, 21), (sx * 6, sy * 6, 66), 4, 6, "T_Rail:black", shade=0.52, edge=0.6 if d == 0 else 0)
    kit.lathe((0, 0, 62), [(12, 0), (12, 5), (7, 7), (6, 14)] if d < 2 else [(11, 0), (6, 13)], (16, 9, 6)[d], "T_Rail:black", [0.4, 0.62, 0.6, 0.5] if d < 2 else 0.5, caps=(True, True))
    kit.rod((0, 0, 24), (0, 0, 168), 2.3, 2.3, (9, 6, 4)[d], "T_Rail:steel", 0.55)
    turn = 90.0 if thrown else 0.0
    kit.push(turn, (0, 0, 0))
    # The lever, long and weighted, dropped into its notch.
    kit.bend([(0, 7, 68), (0, 22, 66), (0, 60, 44), (0, 74, 38)] if d < 2 else [(0, 7, 68), (0, 74, 38)], 2.0, (7, 5, 3)[d], "T_Rail:steel", 0.6)
    if d < 2:
        kit.stone((0, 60, 44), (13, 13, 13), mat="T_Rail:black", shade=0.55, sides=(5, 9) if d == 0 else (3, 6), squash=1.0)
    # White faces +-x, red faces +-y. Each blade is thin iron with a painted ring.
    n = (24, 12, 8)[d]
    disc = [(0, np.cos(PI2 * k / n) * 24, 142 + np.sin(PI2 * k / n) * 24) for k in range(n)]
    for s in (-1, 1):
        kit.face([(s * 0.8, y, z) for _, y, z in disc], X * s, [(y / 100, z / 100) for _, y, z in disc], "T_Rail:white", 0.62)
        if d == 0:
            for (_, y0, z0), (_, y1, z1) in zip(disc, disc[1:] + disc[:1]):
                f = 0.84; kit.face([(s * 1.0, y0, z0), (s * 1.0, y1, z1), (s * 1.0, y1 * f, 142 + (z1 - 142) * f), (s * 1.0, y0 * f, 142 + (z0 - 142) * f)], X * s, [(0, 0), (0.03, 0), (0.03, 0.02), (0, 0.02)], "T_Rail:black", 0.45)
    kit.lathe((-0.8, 0, 142), [(24, 0), (24, 1.6)], n, "T_Rail:black", 0.5, axis=X)
    blade = [(-30, 100), (-19, 109), (-30, 118), (30, 118), (19, 109), (30, 100)]
    for s in (-1, 1):
        for part in (blade[:3] + [(0, 118), (0, 100)], [(0, 100), (0, 118)] + blade[3:]):
            kit.face([(x, s * 0.8, z) for x, z in part], Y * s, [(x / 100, z / 100) for x, z in part], "T_Rail:red", 0.6)
    lamp_head(kit, 168)
    kit.pop()
    # The rod that goes to the points.
    kit.block(-3, 3, 0, 118, 15, 18, "T_Rail:rust", 0.5) if d < 2 else None
    return kit.settle()


def lamp_head(kit, z):
    """A switch lamp: a tin drum, four lenses, white along x and red along y. Not lit."""
    d = kit.detail; n = (14, 9, 6)[d]
    kit.lathe((0, 0, z), [(4, 0), (9.4, 1), (9.4, 3), (8.6, 3.6), (8.6, 16.4), (9.6, 17), (9.6, 18.4), (5.4, 21.4), (5.4, 24), (6.6, 24.4), (2.6, 27), (0.01, 27.2)] if d == 0 else [(8.6, 0), (8.6, 17), (5, 22), (0.01, 27)], n, "T_Rail:black", [0.3, 0.45, 0.62, 0.5, 0.55, 0.66, 0.7, 0.6, 0.5, 0.7, 0.62, 0.62] if d == 0 else 0.55)
    if d == 2:
        return
    for w, lens in ((X, "lens"), (-X, "lens"), (Y, "lensred"), (-Y, "lensred")):
        o = np.array([0, 0, z + 10]) + w * 7.6; m = (14, 8)[d]; side = np.cross(w, Z)
        kit.lathe(o, [(6.0, 0), (6.0, 3), (5.0, 3.6)], m, "T_Rail:black", [0.4, 0.6, 0.72], axis=w)
        ring = [side * np.cos(PI2 * k / m) * 5.0 + Z * np.sin(PI2 * k / m) * 5.0 for k in range(m)]
        for a, c in zip(ring, ring[1:] + ring[:1]):
            q = lambda v: (0.5 + (v @ side) / 10.4, 0.5 + v[2] / 10.4)
            kit.face([o + w * 3.2 + a, o + w * 3.2 + c, o + w * 5.0], w, [q(a), q(c), (0.5, 0.5)], "T_Rail!" + lens, 0.68)


def signal_post(d):
    """450 high: a timber mast with one arm, held out level (stop), and the lamp behind its two glasses. It is read from -y."""
    kit = Yard(d, 617)
    kit.lathe((0, 0, -20), [(13, 0), (12, 20), (8, 455), (8, 462)], (8, 6, 4)[d], "T_Planks", 0.5, smooth=False)
    kit.lathe((0, 0, 440), [(10, 0), (10, 2), (5.6, 4), (2, 7), (3.4, 9), (0.01, 10)] if d < 2 else [(9, 0), (0.01, 10)], (12, 8, 4)[d], "T_Rail:black", 0.6)
    for a in range(4) if d < 2 else ():  # Set in the ground between four short timbers.
        t = a * np.pi / 2 + 0.4; w = np.array([np.cos(t), np.sin(t), 0]); kit.beam(w * 42 + Z * 2, w * 11 + Z * 44, 9, 9, "T_Planks", shade=0.42)
    # The arm, out to the reader's right (-x), red with one white band; its casting and glasses are on the other side.
    kit.push(0, (0, -13, 400))
    for y, m in ((-1.2, -Y), (1.2, Y)):
        front = y < 0
        for a, c, mat in ((-24, -92, "red"), (-92, -106, "white"), (-106, -132, "red")):
            h0, h1 = (11 + 4 * (-u - 24) / 108 for u in (a, c))
            kit.face([(a, y, -h0), (c, y, -h1), (c, y, h1), (a, y, h0)], m, [(0, 0), (abs(c - a) / 200, 0), (abs(c - a) / 200, 0.1), (0, 0.1)], "T_Rail:" + (mat if front else {"red": "white", "white": "black"}[mat]), 0.6)
    for a, c, m in (((-24, 11), (-132, 15), Z), ((-24, -11), (-132, -15), -Z), ((-132, -15), (-132, 15), -X)):
        kit.face([(a[0], -1.2, a[1]), (a[0], 1.2, a[1]), (c[0], 1.2, c[1]), (c[0], -1.2, c[1])], m, [(0, 0), (0, 0.01), (0.2, 0.01), (0.2, 0)], "T_Rail:red", 0.68)
    if d < 2:
        kit.block(-34, 8, -3.4, -1.2, -6, 6, "T_Rail:black", 0.55, edge=0.5); kit.lathe((0, -5, 0), [(7, 0), (7, 3), (3, 3.6), (3, 12)], (12, 7)[d], "T_Rail:black", 0.58, axis=Y, caps=(True, False))
        for x, z, lens in ((26, 0, "lensred"), (20, 26, "lensgreen")):
            m = (14, 8)[d]
            kit.lathe((x, 0, z), [(11, -1.4), (12.4, 0), (11, 1.4), (10, 0), (11, -1.4)], m, "T_Rail:black", 0.6, axis=Y)
            ring = [np.array([np.cos(PI2 * k / m) * 10.6, 0, np.sin(PI2 * k / m) * 10.6]) for k in range(m)]
            for s in (-1, 1):
                kit.face([np.array([x, s * 0.4, z]) + v for v in ring], Y * s, [(0.5 + v[0] / 22, 0.5 + v[2] / 22) for v in ring], "T_Rail!" + lens, 0.66)
        kit.block(4, 18, -1.6, 1.6, -4, 4, "T_Rail:black", 0.55); kit.beam((4, 0, 5), (12, 0, 20), 3, 4, "T_Rail:black", shade=0.55)
    kit.pop()
    # The lamp stands behind the red glass on a bracket; a ladder, a rod down to a lever at the foot.
    kit.block(18, 34, -10, 8, 388, 410, "T_Rail:black", 0.55, edge=1.0); kit.lathe((26, -1, 410), [(8, 0), (5, 4), (5, 7), (7, 8), (0.01, 11)], (10, 7, 4)[d], "T_Rail:black", 0.6)
    kit.beam((6, -1, 384), (36, -1, 384), 14, 5, "T_Rail:black", shade=0.5)
    if d < 2:
        for x in (-16, 16):
            kit.beam((x, 26, 0), (x * 0.9, 13, 372), 3, 6, "T_Rail:black", up=Y, shade=0.52)
        for k, z in enumerate(np.arange(26, 366, 30)):
            y = 26 - 13 * z / 372; kit.rod((-16, y, z), (16, y, z), 1.1, 1.1, 5 if d == 0 else 3, "T_Rail:rust", 0.56, caps=(False, False))
        kit.rod((-12, -12, 396), (-15, -14, 60), 1.0, 1.0, 5 if d == 0 else 3, "T_Rail:steel", 0.58)
        kit.beam((-15, -14, 62), (-19, -34, 100), 2.4, 5, "T_Rail:steel", shade=0.58); kit.block(-24, -8, -20, -8, 40, 66, "T_Rail:black", 0.5, edge=0.8)
    return kit.settle()


GATE = 420.0


def gate_posts(kit):
    d = kit.detail
    for x in (-GATE / 2 - 1, GATE / 2 + 1):
        s = np.sign(x)
        kit.beam((x + s * 10, 0, -30), (x + s * 10, 0, 224), 20, 20, "T_Planks", up=X, shade=0.48, edge=1.6)
        kit.block(*sorted((x - s * 2, x + s * 22)), -12, 12, 224, 229, "T_Planks", 0.6, edge=1.0)
        if d < 2:
            kit.beam((x + s * 70, 0, 0), (x + s * 18, 0, 150), 12, 12, "T_Planks", up=X, shade=0.42)


def gate_leaf(kit):
    """The leaf alone, hinge edge at x 0, its foot 12 off the ground; 416 long, 190 high; face to -y."""
    d = kit.detail; long = 416.0
    for x in (6, long / 2, long - 6):
        kit.beam((x, 0, 12), (x, 0, 200), 7, 12, "T_Planks", up=X, shade=0.52, edge=1.0)
    for z in (24, 78, 132, 188):
        kit.board((0, -3.5, z), X, Z, -Y, (-8, 8), 0, long, 3.0, "T_Planks", 0.52 + kit.r.normal(0, 0.05), segs=[0, 0.25, 0.5, 0.75, 1] if d == 0 else [0, 1], back=True, ragged=0.8)
    if d < 2:
        for a, c in (((8, 26), (long / 2 - 4, 186)), ((long / 2 + 4, 26), (long - 8, 186))):
            p, q = np.array([a[0], 3.5, a[1]]), np.array([c[0], 3.5, c[1]]); kit.board(p, q - p, np.cross(Y, unit(q - p)), Y, (-6, 6), 0, np.linalg.norm(q - p), 2.6, "T_Planks", 0.48, back=True, segs=[0, 1])
        for z in (46, 166):
            b.strap_hinge(kit, (0, -6.6, z - 22 if z < 100 else z + 22), X, -Y, 110)
        # Wire, close strung between the rails, and the board that says keep out without saying it.
        for z in np.arange(38, 186, 12) if d == 0 else ():
            kit.rod((2, 0, z), (long - 2, 0, z), 0.35, 0.35, 3, "T_Rail:steel", 0.6, caps=(False, False))
        kit.board((long / 2, -6.8, 134), X, Z, -Y, (-17, 17), -46, 46, 1.4, "T_Rail:white", 0.55, segs=[0, 1])
        kit.block(long - 26, long + 6, -9.5, -6.6, 104, 110, "T_Rail:rust", 0.58, edge=0.5); kit.bend([(long - 14, -9, 107), (long - 14, -14, 106), (long - 14, -14, 97)], 1.0, 6 if d == 0 else 3, "T_Rail:rust", 0.6)


def service_gate(d):
    """Shut, between its posts: 420 clear. SM_ServiceGateLeaf and SM_ServiceGatePosts are the same two parts, for one that opens."""
    kit = Yard(d, 618); gate_posts(kit)
    kit.push(0, (-208, 0, 0)); gate_leaf(kit); kit.pop()
    return kit.settle()


def service_gate_posts(d):
    kit = Yard(d, 619); gate_posts(kit)
    return kit.settle()


def service_gate_leaf(d):
    kit = Yard(d, 620); gate_leaf(kit)
    return kit.settle()


def track_shed(d):
    """500 x 400 x 320: the section men's shed. Double doors in front (-y), one small window to -x; a hand car's rails run out of it."""
    kit = Yard(d, 621); kit.lean = True
    hx, hy, top = 236.0, 178.0, 224.0
    b.footing(kit, hx, hy, 40, high=6, proud=3, big=52)
    doors = (-104, 104, 6, 200); window = (-40, 40, 108, 176)
    def wall(name, half):
        own = {"front": [doors], "left": [window]}.get(name, [])
        b.siding(kit, "batten", name, half, 5, top, own, "T_Oxide", "T_Planks", 0.06)
        for hole in own:
            b.frame(kit, *hole, wide=10, proud=3.2, mat="T_Planks", sill=hole is window, depth=8, head=2)
        if name == "front":
            for a, turn in ((-103, 0), (103, 180)):
                kit.push(0, (a, 6, 2))
                if turn:  # The other leaf, hung from its own side.
                    kit.push(0, (-101, 0, 0)); b.leaf(kit, 101, 196, mat="T_Oxide", straps=(40, 162), handle=False); kit.pop()
                else:
                    b.leaf(kit, 101, 196, mat="T_Oxide", straps=(40, 162), handle=True)
                kit.pop()
            if d < 2:
                kit.block(-14, 14, -4.4, 0, 104, 110, "T_Rail:rust", 0.6, edge=0.5)
        if name == "left":
            b.pane(kit, *window, back=8, bars=(3, 2), mat="T_Whitewash")
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 6, top, "T_Planks", at=0.2, thick=3.4)
    kit.push(90)  # The ridge runs back from the doors.
    b.gable_roof(kit, hy, hx, top + 2, 84, over_x=20, over_y=14, cover="T_TarPaper", trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    for x, out in ((-hy, -1), (hy, 1)):
        kit.push(90 * out, (x, 0, 0))
        kit.fill((0, 4.6, 0), X, Z, -Y, -hx, hx, top, lambda u: top + 6 + 84 * (1 - abs(u) / hx), "T_Oxide", step=26, thick=2.4, battens=("T_Oxide", 5.5, 2.0), backing="T_TarPaper", breaks=(0,), sides=False)
        kit.pop()
    kit.pop()
    if d < 2:  # Against the wall: spare rail, ties, a bar, a barrel of spikes.
        for k, y in enumerate((-60, -44)):
            kit.beam((hx + 20 + 8 * k, -150, 14 + 0), (hx + 20 + 8 * k, 150, 14), 5, 11, "T_Iron", shade=0.5)
        for k in range(3):
            kit.beam((hx + 16, -120 + 110 * k, 4), (hx + 34, -120 + 110 * k, 4), 20, 8, "T_Planks", shade=0.36)
        for k, x in enumerate((120, 152, 184)):
            kit.beam((x, -hy - 24, 2), (x + 6, -hy - 8, 196 - 10 * k), 18, 12, "T_Planks", up=Y, shade=0.32 + 0.05 * k, edge=1.0)
        kit.rod((-150, -hy - 26, 0), (-158, -hy - 6, 158), 1.6, 1.6, 7 if d == 0 else 4, "T_Rail:rust", 0.55)
        kit.lathe((-196, -hy - 32, 0), [(17, 0), (20, 22), (17.5, 44), (16, 44), (16, 36)], (14, 8)[d], "T_Planks", [0.36, 0.5, 0.6, 0.6, 0.2], caps=(True, False), smooth=False); kit.lathe((-196, -hy - 32, 37), [(16, 0), (0.01, 4)], (14, 8)[d], "T_Rail:rust", 0.45)
        for z in (9, 35):
            kit.lathe((-196, -hy - 32, z), [(18.8 if z < 20 else 19.0, 0), (19.4, 0.4), (19.4, 3.4), (18.8, 3.8)], (14, 8)[d], "T_Rail:rust", 0.56)
    return kit.settle()


def cash_box(d):
    """42 x 28 x 24: a japanned iron pay box, shut, with a folding handle on its lid and a brass lock to -y."""
    kit = Yard(d, 622); ink = "T_Rail:black"
    kit.block(-20, 20, -13, 13, 0.6, 16, ink, 0.5, edge=0.6); kit.block(-20.8, 20.8, -13.8, 13.8, 15.6, 21, ink, 0.58, edge=1.0)
    if d < 2:
        kit.block(-20.8, 20.8, -13.8, 13.8, 0, 1.6, ink, 0.4, edge=0.4)
        for s in (-1, 1):  # Gilt, a hair's breadth: the company's.
            kit.push(0 if s < 0 else 180, (0, s * 13.2, 0)); lining(kit, -17.5, 17.5, 3.6, 13.6, mat="T_Rail:gilt", cut=1.6, w=0.35); kit.pop()
        kit.board((0, 0, 21.05), X, Y, Z, (-10.4, 10.4), -17.6, 17.6, 0.1, ink, 0.66, segs=[0, 1], edge=0)
        for x in (-19.8, 19.8):
            for y in (-12.8, 12.8):
                kit.block(x - 1.6, x + 1.6, y - 1.6, y + 1.6, 0, 5, "T_Rail:steel", 0.55, edge=0.3); kit.block(x - 1.6, x + 1.6, y - 1.6, y + 1.6, 17, 21.6, "T_Rail:steel", 0.6, edge=0.3)
        kit.block(-3.4, 3.4, -15.0, -13.4, 9.5, 18.5, "T_Rail:brass", 0.6, edge=0.4); kit.block(-0.5, 0.5, -15.2, -14.9, 11, 14, "T_Rail:dark", 0.05)
        for x in (-8, 8):
            kit.lathe((x, 0, 21), [(1.8, 0), (1.8, 0.8), (0.9, 1.4)], (8, 5)[d], "T_Rail:brass", 0.6)
        kit.bend([(-8, 0, 21.8), (-7.4, 2.0, 23.6), (7.4, 2.0, 23.6), (8, 0, 21.8)], 0.7, 7 if d == 0 else 4, "T_Rail:brass", 0.64)
        if d == 0:
            for x in (-12, 12):
                kit.rod((x - 3, 14.2, 15.8), (x + 3, 14.2, 15.8), 0.8, 0.8, 6, "T_Rail:steel", 0.6)
    return kit.settle()


# --- output ------------------------------------------------------------------------------------------------------------------

PIECES = {}


def piece(name, maker, origin, note, size, into=None, **how):
    (PIECES if into is None else into)[name] = (maker, {"origin": origin, "size": size, "replaces": "nothing: new", "note": note}, how)


LINE = "ground, middle of the line; rail tops are at z 30"
STAND = "middle of its foot, ground level"
piece("SM_Track", track, LINE, "runs along x and joins to another every 1000; ties at -475 + 50 k", [1000, 428, 30], reach=60.0)
piece("SM_Locomotive", locomotive, LINE, "front to +x. Coupling faces at x 450 and -450, z 114. Drivers at x 25 and -200, radius 78, axle z 108; leading wheels at x 285 and 165, radius 36. Chimney's mouth (262, 0, 400); lamp glass (341, 0, 311); cab floor z 150, open at the back (x -418), its steps at x -415", [900, 290, 400], dark=0.30)
piece("SM_Tender", tender, LINE, "front to +x, against the engine: put its middle 730 behind the engine's. Coupling faces at x 280 and -280", [560, 280, 300], dark=0.30)
piece("SM_BoxCar", box_car, LINE, "coupling faces at x 500 and -500; doors shut, both sides, at x 0", [1000, 280, 370], dark=0.30)
piece("SM_PayrollCar", payroll_car, LINE, "coupling faces at x 550 and -550; a strong door each side at x 0, 120 wide, sill z 130, steps below it", [1100, 280, 380], dark=0.30)
piece("SM_PayrollCarOpen", lambda d: payroll_car(d, True), LINE, "SM_PayrollCar with its -y door slid back to +x: opening x -60 to 60, z 130 to 316; boarded room inside, floor z 130", [1100, 280, 380], dark=0.30)
piece("SM_WorkersCar", workers_car, LINE, "coupling faces at x 600 and -600; the -y door is open: x -55 to 55, z 130 to 314, wooden steps down to (0, -225, 0)", [1200, 280, 380], dark=0.30)
piece("SM_SwitchStand", switch_stand, "ground, under its shaft; the line is to +y, its middle about 200 away", "white faces along the line (+-x): the main", [70, 155, 195])
piece("SM_SwitchStandThrown", lambda d: switch_stand(d, True), "as SM_SwitchStand", "the same, thrown: red faces along the line: the siding", [90, 155, 195])
piece("SM_SignalPost", signal_post, STAND, "read from -y; the arm is out to -x at z 400, the lamp at (26, -13, 400)", [170, 70, 450])
piece("SM_ServiceGate", service_gate, STAND, "shut; 420 clear between its posts, face to -y", [580, 26, 229])
piece("SM_ServiceGatePosts", service_gate_posts, "as SM_ServiceGate", "the posts alone", [580, 24, 229])
piece("SM_ServiceGateLeaf", service_gate_leaf, "its hinge edge, ground level; place at (-208, 0, 0) from the posts' origin, and turn it about here", "the leaf alone, x along it, face to -y", [422, 20, 200])
piece("SM_TrackShed", track_shed, STAND + "; front is -y", "double doors, shut, x -104 to 104", [500, 400, 320])
piece("SM_CashBox", cash_box, "its foot, middle; the lock is to -y", "42 x 28 x 24", [42, 28, 24], reach=20.0)


def build(pieces, names, topic):
    for name in names:
        maker, entry, how = pieces[name]
        how = dict(how); bright = how.pop("bright", ())
        b.fresh()
        kits = [maker(d) for d in range(3)]
        for kit in kits:  # Two points on one spot make no face.
            for k, (pts, ns, uv, mat, sh) in enumerate(kit.faces):
                keep = [i for i in range(len(pts)) if np.linalg.norm(pts[i] - pts[i - 1]) > 0.02]
                if len(keep) != len(pts):
                    kit.faces[k] = (pts[keep], ns[keep], uv[keep], mat, sh[keep])
            kit.faces = [f for f in kit.faces if len(f[0]) > 2]
        mats = sorted({f[3] for kit in kits for f in kit.faces})
        counts = []
        for d, kit in enumerate(kits):
            lit = b.light(kit, rays=(22, 16, 12)[d], **how)
            for k, (pts, ns, uv, mat, sh) in enumerate(kit.faces):  # A window seen from inside is a light, not a wall: nothing shades it.
                if mat in SHEETS:
                    cells, wide, high = SHEETS[mat]
                    if cells[int(uv[:, 0].mean() * wide) + wide * int(uv[:, 1].mean() * high)].startswith("day"):
                        lit[k] = [1.0] * len(pts); kit.faces[k] = (pts, ns, uv, mat, np.full(len(pts), 1.0))
            middle = np.mean([f[0].mean(axis=0) for f in kit.faces], axis=0)
            for mat in sorted(set(mats) - {f[3] for f in kit.faces}):  # Every level keeps the same surfaces in the same order: a speck, out of sight.
                kit.face([(middle[0], middle[1], 0.2), (middle[0] + 0.5, middle[1], 0.2), (middle[0], middle[1] + 0.5, 0.2)], -Z, [(0, 0), (0.01, 0), (0, 0.01)], mat, 0.3); lit.append([0.3] * 3)
            count, low, high = b.write(name, d, kit, lit, mats)
            counts.append(count)
            if d == 0:
                least, most = low, high
        print("built", name, counts, "triangles", np.round(least, 1), "to", np.round(most, 1), mats, flush=True)
        # Written one by one, so a run that is stopped has lost nothing.
        b.record(topic, [{"mesh": name, "kind": "static", "surface": "tiled", "materials": mats, **entry, "min": [round(float(v), 1) for v in least], "max": [round(float(v), 1) for v in most], "triangles": counts}])


def main(pieces, painter, topic):
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not wanted or "textures" in wanted:
        painter()
    elif [w for w in wanted if w.startswith("T_")]:
        painter([w for w in wanted if w.startswith("T_")])
    build(pieces, [n for n in pieces if not wanted or n in wanted], topic)


if __name__ == "__main__":
    main(PIECES, paint_textures, "rail")
