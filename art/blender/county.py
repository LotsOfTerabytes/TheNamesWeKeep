"""The county seat's street and its two offices, the Prices' rented cottage, and the paints they need. Same boards as buildings.py.

blender -b --factory-startup -P art/blender/county.py -- [textures | T_Name | SM_Name ...]      (nothing named: everything)

Axes are Unreal's, as in buildings.py; fronts face -y. Street buildings stand on a footing 22 high, so their doors open level with
SM_Boardwalk. No lettering anywhere: signs are blank and papers carry marks that only suggest print.
How it all looks is a proposal, waiting for the owner (docs/ART_OVERHAUL_PLAN.md).
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings as b
from buildings import Kit, X, Y, Z, unit, ramp, streaks, REPEAT, four_walls

WALK = 22.0  # Top of the boardwalk, and every shop's floor.

for name in ("T_PaintGrey", "T_PaintDark"):
    b.STRIPS[name] = ("u", [(k / 8, (k + 1) / 8) for k in range(8)])


# --- paints ----------------------------------------------------------------------------------------------------------------

# T_Office: a page of small pictures, 8 across and 4 up. "T_Office:name" lays cloth from one; "T_Office!name" shows all of it once.
CELLS = ["book1", "book2", "book3", "book4", "book5", "page", "papers", "tape",
         "canvas", "blacked", "steel", "brass", "walnut", "baize", "blind", "blanket",
         "letter1", "letter2", "letter3", "deed", "map", "diploma", "day1", "day2",
         "warrant1", "warrant2", "warrant3", "warrant4", "warrant5", "warrant6", "warrant7", "warrant8"]


def marks(r, ink, x0, x1, y, high, dark, gap=0.35):
    """A line of print from across the room: short dark bars and gaps, no letters."""
    n = ink.shape[0]; at = x0
    while at < x1 - 3:
        wide = min(r.uniform(5, 19), x1 - at)
        ink[int(y):int(y + high), int(at):int(at + wide)] = np.maximum(ink[int(y):int(y + high), int(at):int(at + wide)], dark * r.uniform(0.8, 1.0))
        at += wide + r.uniform(2, 5) * gap / 0.35


def office_sheet():
    n = 256; s = (n, n)
    y, x = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij")
    soft = lambda k: 0.10 * paint.noise(s, 6, k) + 0.05 * paint.noise(s, 24, k + 1)
    weave = lambda k: 0.05 * streaks(s, 16, 1.0, k) + 0.05 * streaks(s, 16, 1.0, k + 1).T
    mix = lambda v, stops, size=4: paint.brush(ramp(v, stops), size)
    cell = {}
    for k, stops in enumerate(([(70, 48, 40), (96, 68, 56), (124, 92, 76)], [(58, 66, 54), (80, 90, 74), (106, 114, 96)], [(112, 90, 62), (146, 121, 86), (176, 150, 112)], [(48, 46, 46), (70, 67, 66), (98, 93, 90)], [(62, 70, 80), (84, 94, 104), (112, 122, 130)]), 1):
        band = 0.16 * (np.abs((y % 64) - 12) < 3) + 0.10 * (np.abs((y % 64) - 20) < 1.5)
        cell[f"book{k}"] = mix(0.5 + soft(k * 7) + weave(k * 11) + band, stops, 3)
    leaf_ = 0.10 * np.sin(y * 1.9 + 2 * paint.noise(s, 5, 90)) + 0.06 * streaks(s, 40, 1.2, 91)
    page = [(166, 154, 130), (196, 185, 160), (214, 205, 182), (228, 220, 200)]
    cell["page"] = mix(0.62 + soft(92), page)
    steps = np.repeat(np.random.default_rng(93).normal(0, 0.10, 64), 4)[:, None]
    cell["papers"] = mix(0.55 + leaf_ + steps + soft(94) * 0.5, page, 2)
    cell["tape"] = cell["papers"]; t = (paint.smooth(9, 6, np.abs(x - 128)))[:, :, None]
    cell["tape"] = cell["tape"] * (1 - t) + np.array([104, 112, 96]) / 255 * t
    stripe = paint.smooth(-0.12, 0.12, np.sin(x / n * 2 * np.pi * 4))[:, :, None]
    cell["canvas"] = paint.brush(ramp(0.55 + soft(95) + weave(96), [(150, 142, 126), (186, 178, 160), (208, 200, 183)]) * (1 - stripe) + ramp(0.5 + soft(97) + weave(98), [(66, 78, 72), (88, 100, 92), (112, 122, 112)]) * stripe, 3)
    cell["blacked"] = mix(0.5 + soft(101), [(50, 49, 52), (72, 70, 72), (98, 94, 93), (130, 124, 119)], 5)
    cell["steel"] = mix(0.5 + soft(103) + 0.06 * streaks(s, 40, 3, 104), [(76, 76, 78), (108, 107, 106), (140, 138, 133), (174, 170, 162)])
    cell["brass"] = mix(0.45 + soft(105), [(72, 58, 40), (110, 92, 62), (142, 122, 86), (170, 150, 112)])
    cell["walnut"] = mix(0.5 + 0.16 * streaks(s, 60, 3, 106) + soft(107), [(52, 38, 32), (80, 58, 46), (108, 80, 62), (138, 106, 82)])
    cell["baize"] = mix(0.5 + soft(109) + weave(110), [(52, 62, 54), (70, 82, 70), (90, 102, 88)])
    slat = y % 16
    cell["blind"] = paint.brush(ramp(0.62 + soft(111) - 0.55 * paint.smooth(3.5, 1, slat) + 0.16 * paint.smooth(11, 15, slat), [(74, 70, 62), (140, 132, 115), (184, 175, 154), (212, 204, 184)]), 2)
    cell["blanket"] = mix(0.5 + soft(113) + weave(114) - 0.22 * (np.abs(y - 200) < 14), [(70, 70, 68), (94, 94, 90), (120, 119, 112)])

    ink_ = np.array([54, 47, 42]) / 255.0
    border = np.minimum(np.minimum(x, n - x), np.minimum(y, n - y))

    def printed(seed, tint=0.0):
        paper = ramp(0.62 + soft(seed) + tint - 0.22 * paint.smooth(16, 0, border + 5 * paint.noise(s, 7, seed + 2)), page)
        return paper, np.zeros(s, dtype=np.float32), np.random.default_rng(seed)
    done = lambda paper, ink, much=0.8: paint.brush(paper * (1 - much * ink[:, :, None]) + ink_ * much * ink[:, :, None], 2)
    for k in (1, 2, 3):  # Letters and briefs, seen from a chair.
        paper, ink, r = printed(120 + 7 * k)
        marks(r, ink, 30 if k == 1 else 90, 160 if k == 1 else 170, 222, 6, 0.8)
        for row in range(20 - 3 * k):
            marks(r, ink, 26, 226 if row % 6 != 5 else 120, 200 - row * 9.4, 3.2, 0.55)
        cell[f"letter{k}"] = done(paper, ink)
    paper, ink, r = printed(150)
    ink[(border > 12) & (border < 15)] = 0.7; ink[(border > 18) & (border < 19.5)] = 0.5
    marks(r, ink, 62, 194, 206, 11, 0.9)
    for row in range(13):
        marks(r, ink, 32, 224, 186 - row * 9, 3, 0.5)
    seal = np.hypot(x - 196, y - 48); ink[(seal < 21)] = 0.35 + 0.25 * (np.sin(np.arctan2(y - 48, x - 196) * 24) > 0)[seal < 21]
    cell["deed"] = done(paper, ink)
    paper, ink, r = printed(160, -0.05)  # A survey: contour, creek, a few ruled lots. No real place.
    hill = paint.noise(s, 3, 161) + 0.3 * paint.noise(s, 8, 162)
    ink += 0.34 * paint.smooth(0.10, 0.03, np.abs(np.mod(hill * 2.4, 1.0) - 0.5))
    creek = np.abs(y - 120 - 34 * np.sin(x / 44) - 0.2 * x); ink = np.maximum(ink, 0.7 * paint.smooth(3.6, 2.2, creek))
    for a in range(4):
        ink[150:214, 60 + a * 26:62 + a * 26] = 0.7
    for a in range(3):
        ink[150 + a * 32 - (a == 2):152 + a * 32, 60:140] = 0.7
    ink[(border > 9) & (border < 11.5)] = 0.8
    cell["map"] = done(paper, ink)
    paper, ink, r = printed(170, 0.06)
    marks(r, ink, 70, 186, 190, 13, 0.9); marks(r, ink, 90, 166, 168, 5, 0.7)
    for row in range(6):
        marks(r, ink, 50, 206, 146 - row * 11, 3.4, 0.5)
    ink[(border > 14) & (border < 17)] = 0.55
    seal = np.hypot(x - 128, y - 46); ink[seal < 18] = 0.5
    cell["diploma"] = done(paper, ink)
    for k in (1, 2):  # A window by day: pale sky, the soft roofs across the street, old glass.
        up = y / n
        value = 0.35 + 0.60 * paint.smooth(0.18, 0.75, up) + 0.05 * paint.noise(s, 4, 180 + k)
        sky = ramp(value, [(150, 162, 170), (186, 200, 208), (212, 223, 228), (232, 238, 236)])
        roofs = np.interp(x[0], [0, 50, 51, 120, 121, 190, 191, 256] if k == 1 else [0, 80, 81, 150, 200, 201, 256], [58, 58, 84, 84, 66, 66, 98, 98] if k == 1 else [72, 72, 52, 96, 52, 80, 80])[None, :]
        far = paint.smooth(3, -3, y - roofs)[:, :, None] * 0.62
        sky = sky * (1 - far) + ramp(0.5 + 0.2 * paint.noise(s, 7, 185 + k), [(128, 134, 138), (152, 155, 154), (172, 170, 164)]) * far
        sky = sky + 0.05 * paint.smooth(0.10, 0.0, np.abs(x / n * 0.7 + up - 0.95 + 0.02 * paint.noise(s, 5, 188)))[:, :, None]
        cell[f"day{k}"] = paint.brush(sky, 5)
    for k in range(1, 9):  # Notices: a block of heavy bars, sometimes a likeness that is nobody, then small print and a figure at the foot.
        paper, ink, r = printed(200 + 9 * k, (-0.10, 0.02, 0.06, -0.04, 0.0, -0.14, 0.05, -0.02)[k - 1])
        ink[(border > 10) & (border < (14 if k % 3 else 12))] = 0.7
        marks(r, ink, 34, 222, 212, 24, 0.95, 0.6)
        low = 200
        if k in (1, 3, 4, 7):
            head = np.hypot((x - 128) / 25, (y - 150) / 32); body = np.hypot((x - 128) / 48, (y - 92) / 34)
            shape_ = np.maximum(head < 1, (body < 1) & (y > 92)).astype(np.float32)
            ink = np.maximum(ink, 0.45 * paint.blur(shape_, 1.5)); ink = np.maximum(ink, 0.8 * ((np.hypot((x - 128) / 30, (y - 178) / 13) < 1) & (k != 3)))
            ink[(np.abs(x - 128) > 54) & (np.abs(x - 128) < 56.5) & (y > 88) & (y < 200)] = 0.6; ink[(np.abs(x - 128) < 56) & ((np.abs(y - 89) < 1.5) | (np.abs(y - 200) < 1.5))] = 0.6
            low = 80
        else:
            marks(r, ink, 60, 196, 182, 12, 0.85, 0.5); low = 168
        for row in range(int((low - 48) / 10)):
            marks(r, ink, 32, 224, low - 8 - row * 10, 4, 0.6)
        marks(r, ink, 74, 182, 24, 15, 0.9, 0.5)
        cell[f"warrant{k}"] = done(paper, ink, 0.78)
    out = np.zeros((n * 4, n * 8, 3), dtype=np.float32)
    for k, name in enumerate(CELLS):
        out[(k // 8) * n:(k // 8 + 1) * n, (k % 8) * n:(k % 8 + 1) * n] = cell[name]
    paint.save("T_Office", out)


def coat_of(seed, lime, bare_stops, wear, name, drift=0.6):
    """Painted boards: as the whitewash is made, with another colour and less of it gone."""
    n = 1024
    bare, value, edge = b.wood(seed, bare_stops, [0, 0.04, -0.04, 0.02, -0.03, 0.04, 0, -0.02], 0.9)
    over = ramp(0.52 + 0.09 * streaks((n, n), 90, 9, seed + 31) + 0.05 * streaks((n, n), 26, 3, seed + 32) + np.repeat([0.04, -0.05, 0.0, 0.05, -0.03, 0.03, -0.06, 0.04], n // 8)[:, None], lime)
    worn = 0.9 * streaks((n, n), 95, 6, seed + 33) + 0.7 * streaks((n, n), 34, 3, seed + 34) + 0.8 * paint.smooth(9, 1, edge) - (value - 0.5) * 2.0
    worn = paint.smooth(wear, wear + 0.7, worn)[:, :, None]
    colour = paint.brush(over * (1 - worn) + bare * worn, 4)
    colour *= (0.46 + 0.54 * paint.smooth(0.5, 2.6, edge + 0.5 * streaks((n, n), 40, 2, seed + 35)))[:, :, None]
    paint.save(name, colour + b.drift((n, n), seed + 36, drift))


def paint_textures(only=None):
    n = 1024
    want = lambda name: not only or name in only
    if want("T_PaintGrey"):  # Lead paint on a respectable front, gone a little chalky.
        coat_of(301, [(104, 114, 116), (134, 144, 144), (158, 166, 163), (180, 186, 180)], [(82, 72, 63), (117, 104, 90), (146, 132, 115), (172, 158, 139)], 1.75, "T_PaintGrey")
    if want("T_PaintDark"):  # Trim, doors and sign boards: a brown-green near black. Not the company's blue-black.
        coat_of(341, [(40, 44, 38), (56, 60, 51), (74, 78, 66), (98, 100, 86)], [(72, 60, 50), (100, 86, 72), (130, 114, 96), (156, 140, 120)], 1.95, "T_PaintDark")
    if want("T_Plaster"):  # Office walls, a tired cream, brushed on in broad arcs.
        value = 0.56 + 0.07 * paint.noise((n, n), 4, 381) + 0.05 * paint.noise((n, n), 13, 382) + 0.05 * streaks((n, n), 40, 6, 383).T
        colour = paint.brush(ramp(value, [(142, 138, 125), (172, 168, 153), (193, 188, 172), (211, 206, 190)]), 8)
        paint.save("T_Plaster", colour + b.drift((n, n), 384, 0.8))
    if want("T_Office"):
        office_sheet()


# --- kit ---------------------------------------------------------------------------------------------------------------------

class County(Kit):
    def lay(self, mat, width):
        if mat.startswith("T_Office"):
            return lambda a, w: (a / REPEAT, w / REPEAT)
        return super().lay(mat, width)

    def show(self, name, points, normal, shade=0.5):
        """All of one small picture on a four-cornered face: low left, low right, high right, high left."""
        self.face(points, normal, [(0, 0), (1, 0), (1, 1), (0, 1)], "T_Office!" + name, shade)

    def take(self, other, wear):
        """Another thing's pieces, wearing this one's materials."""
        for pts, ns, uv, mat, shades in other.faces:
            self.faces.append((pts @ self.turn.T + self.shift, ns @ self.turn.T, uv, wear.get(mat, mat), shades))

    def block(self, x0, x1, y0, y1, z0, z1, mat, shade=None, edge=0.0):
        """A plain box between two corners."""
        self.beam((x0, (y0 + y1) / 2, (z0 + z1) / 2), (x1, (y0 + y1) / 2, (z0 + z1) / 2), y1 - y0, z1 - z0, mat, shade=0.5 + self.r.normal(0, 0.05) if shade is None else shade, edge=edge)

    def settle(self):
        """Puts every small-picture face in its place on T_Office."""
        for k, (pts, ns, uv, mat, shades) in enumerate(self.faces):
            if ":" not in mat and "!" not in mat:
                continue
            whole = "!" in mat
            cell = CELLS.index(mat.replace("!", ":").split(":")[1])
            if not whole:
                uv = (uv - uv.min(axis=0)) * REPEAT / 60.0  # Sixty centimetres of cloth to a picture.
                far = uv.max(axis=0); uv = uv * np.minimum(1.0, 1.0 / np.maximum(far, 1e-6)); far = np.minimum(far, 1.0)
                uv = uv + self.r.random(2) * (1 - far)
            uv = 0.02 + 0.96 * uv
            self.faces[k] = (pts, ns, np.stack([(cell % 8 + uv[:, 0]) / 8, (cell // 8 + uv[:, 1]) / 4], axis=1), "T_Office", shades)
        return self


def inner(kit, hx, hy, name):
    """Turns the kit so that y = 0 is the inside face of a wall and -y comes into the room. pop() after."""
    yaw, at = {"back": (0, (0, hy, 0)), "right": (-90, (hx, 0, 0)), "left": (90, (-hx, 0, 0)), "front": (180, (0, -hy, 0))}[name]
    return kit.push(yaw, at)


# --- parts of a street front -------------------------------------------------------------------------------------------------

def panel_door(kit, wide, high, mat="T_PaintDark", glass="T_Pane"):
    """A town door seen from -y, hinge edge at x 0: glass above, two panels below, a brass knob."""
    d = kit.detail
    kit.panel((0, 0, 0), X, Z, -Y, 0, wide, 0, high, mat, 0.36)
    for a, c in ((0, 13), (wide - 13, wide)):
        kit.board((0, 0, 0), Z, X, -Y, (a, c), 0, high, 3, mat, 0.52, segs=[0, 1], ends=(False, False))
    for a, c in ((0, 24), (84, 98), (high - 14, high)):
        kit.board((0, 0, 0), X, Z, -Y, (a, c), 13, wide - 13, 3, mat, 0.54, segs=[0, 1], ends=(False, False))
    kit.face([(13, -0.8, 98), (wide - 13, -0.8, 98), (wide - 13, -0.8, high - 14), (13, -0.8, high - 14)], -Y, [(0.1, 0.1), (0.6, 0.1), (0.6, 0.95), (0.1, 0.95)], glass, 0.5)
    if d == 2:
        return
    kit.board((0, 0, 0), Z, X, -Y, (wide / 2 - 5, wide / 2 + 5), 24, 84, 3, mat, 0.5, segs=[0, 1], ends=(False, False))
    if d == 0:
        for u0, u1 in ((17, wide / 2 - 9), (wide / 2 + 9, wide - 17)):
            kit.board((0, 0, 0), Z, X, -Y, (u0, u1), 28, 80, 1.6, mat, 0.58, segs=[0, 1])
    kit.lathe((wide - 7, -3, 94), [(3.0, 0), (3.0, 0.6), (1.1, 1.0), (1.1, 3.4), (2.6, 4.6), (2.4, 6.4), (0.01, 7)], 8 if d == 0 else 5, "T_Office:brass", 0.6, axis=-Y)


def shop_window(kit, u0, u1, z0, z1, back=9, bars=(2, 1), mat="T_PaintDark", bar=4.0, sash=6.0, riser=None):
    """Plate glass in a heavy frame, over a panelled riser that starts at `riser`."""
    b.pane(kit, u0, u1, z0, z1, back=back, bars=bars, mat=mat, bar=bar, sash=sash)
    b.frame(kit, u0, u1, z0, z1, wide=9, proud=4.0, mat=mat, sill=True, depth=back, head=2)
    if riser is not None and kit.detail < 2:
        n = max(1, round((u1 - u0) / 62)); wide = (u1 - u0) / n
        kit.board((0, 0, 0), X, Z, -Y, (riser, z0 - 5), u0 - 9, u1 + 9, 1.4, mat, 0.46, segs=[0, 1], ends=(False, False))
        for k in range(n):
            kit.board((0, -1.4, 0), X, Z, -Y, (riser + 9, z0 - 14), u0 + wide * k + 6, u0 + wide * (k + 1) - 6, 1.6, mat, 0.56, segs=[0, 1])


def cornice(kit, half, z, high, out, mat, brackets=0, side=0.0):
    """A stepped cornice along the top of a front (the wall is y = 0, facing -y). It returns `side` cm along each flank."""
    d = kit.detail
    layers = [(0, 0.22, 0.25), (0.22, 0.62, 0.55), (0.62, 1.0, 1.0)] if d < 2 else [(0, 0.5, 0.45), (0.5, 1.0, 1.0)]
    for a, c, o in layers:
        kit.block(-half - out * o, half + out * o, -out * o, side, z + high * a, z + high * c, mat, 0.46 + 0.10 * o, edge=0.8)
    if brackets and d < 2:
        for x in np.linspace(-half + 12, half - 12, brackets):
            kit.block(x - 5, x + 5, -out * 0.72, 0, z - high * 0.55, z + high * 0.62, mat, 0.52, edge=0.8)
            if d == 0:
                kit.block(x - 5, x + 5, -out * 0.36, 0, z - high * 1.05, z - high * 0.55, mat, 0.46, edge=0.8)


def sign(kit, x, z, wide, high, field="T_PaintDark", trim="T_Pine"):
    """A painted board, left blank. The game may letter it; nothing here does."""
    kit.fill((x, 0, z), Z, X, -Y, -high / 2, high / 2, -wide / 2, wide / 2, field, step=high / 3 if kit.detail == 0 else high, thick=2.4, gap=0.15, tilt=0.05, sides=False, wander=0.03, shade=0.52)
    if kit.detail < 2:
        for s in (-1, 1):
            kit.board((x, 0, z), X, Z, -Y, (s * high / 2 - 2.5, s * high / 2 + 2.5), -wide / 2 - 2.5, wide / 2 + 2.5, 4.4, trim, 0.52, segs=[0, 1])
            kit.board((x, 0, z), Z, X, -Y, (s * wide / 2 - 2.5, s * wide / 2 + 2.5), -high / 2, high / 2, 4.4, trim, 0.50, segs=[0, 1])


def false_front(kit, hx, hy, z0, outline, mat, style, holes=()):
    """The part of a front that stands above the roof: outline is [(x0, x1, top)], left to right. Boards before and behind, a cap on each step."""
    for x0, x1, top in outline:
        if style == "clap":
            kit.push(0, ((x0 + x1) / 2, -hy, 0)); b.siding(kit, "clap", "front", (x1 - x0) / 2, z0, top, [], mat); kit.pop()
        else:
            kit.push(0, ((x0 + x1) / 2, -hy, 0)); b.siding(kit, "brick", "front", (x1 - x0) / 2, z0, top, [], mat); kit.pop()
        kit.panel((0, -hy + 14, 0), X, Z, Y, x0, x1, z0 - 30, top, "T_Planks", 0.45)
        kit.block(x0 - 3, x1 + 3, -hy - 5, -hy + 18, top, top + 5, "T_PaintDark" if style == "clap" else "T_Rock", 0.6)
    lows = [z0] + [o[2] for o in outline] + [z0]
    edges = [o[0] for o in outline] + [outline[-1][1]]
    for x, a, c in zip(edges, lows, lows[1:]):  # The upright ends of each step.
        if a != c:
            kit.panel((x, -hy, 0), Y, Z, X if a > c else -X, 0, 14, min(a, c), max(a, c), mat, 0.5)


def shed_back(kit, hx, hy, eave, rise, over=16):
    """A low roof with its ridge running back from the false front."""
    kit.push(90, (0, 6, 0))
    b.gable_roof(kit, hy - 6, hx, eave, rise, over_x=4, over_y=over, cover="T_Shingles", trim="T_Planks", under="T_Planks", rafters=False, soffit=False)
    kit.pop()
    kit.push(180, (0, hy, 0))
    kit.fill((0, 3, 0), X, Z, -Y, -hx, hx, eave - 4, lambda u: eave + 4 + rise * (1 - abs(u) / hx), "T_Planks", step=26, thick=2.4, breaks=(0,), sides=False)
    kit.pop()


def skirt_stones(kit, hx, hy, high=WALK):
    b.footing(kit, hx, hy, 40, high=high - 4, proud=3, big=58)


def upstairs(kit, holes, mat="T_PaintDark", bars=(1, 2)):
    for hole in holes:
        b.frame(kit, *hole, wide=9, proud=3.6, mat=mat, sill=True, depth=8, head=3)
        b.pane(kit, *hole, back=8, bars=bars, mat=mat, bar=3.4)


# --- the street --------------------------------------------------------------------------------------------------------------

def law_office(d):
    """Two storeys of painted clapboard behind a false front; glass either side of the door, a blank sign over it."""
    kit = County(d, 401); kit.lean = True
    hx, hy, wall_top = 372, 306, 610
    skirt_stones(kit, hx, hy)
    door = (-50, 50, WALK, 236); transom = (-50, 50, 246, 282)
    shops = [(-318, -96, 84, 262), (96, 318, 84, 262)]
    above = [(x - 44, x + 44, 408, 566) for x in (-236, 0, 236)]

    def wall(name, half):
        own = {"front": [door, transom, *shops, *above], "back": [(-46, 46, WALK, 226), (-240, -150, 110, 200), (150, 240, 110, 200), (-240, -160, 420, 550), (160, 240, 420, 550)],
               "left": [(-160, -76, 420, 552), (76, 160, 420, 552), (90, 170, 110, 220)], "right": [(-160, -76, 420, 552), (76, 160, 420, 552), (-170, -90, 110, 220)]}[name]
        b.siding(kit, "clap", name, half, WALK - 4, wall_top, own, "T_PaintGrey")
        for hole in own:
            if hole is door or (name == "back" and hole[2] == WALK):
                b.frame(kit, *hole, wide=12, proud=5, mat="T_PaintDark", sill=False, depth=10, head=0)
                kit.push(0, (hole[0], 9, WALK)); panel_door(kit, hole[1] - hole[0], hole[3] - WALK); kit.pop()
                if d < 2:
                    kit.block(hole[0] - 6, hole[1] + 6, -9, 9, WALK - 6, WALK + 1.5, "T_Planks", 0.58)
            elif hole is transom:
                b.pane(kit, *hole, back=9, bars=(2, 1), mat="T_PaintDark"); b.frame(kit, *hole, wide=12, proud=5, mat="T_PaintDark", sill=False, depth=9, head=2)
            elif hole in shops:
                shop_window(kit, *hole, riser=WALK, bars=(2, 1))
                if d < 2:  # Blinds drawn a third of the way.
                    a, c, _, e = hole
                    for u0, u1 in ((a + 6, (a + c) / 2 - 2), ((a + c) / 2 + 2, c - 6)):
                        kit.show("blind", [(u0, 8.0, e - 66), (u1, 8.0, e - 66), (u1, 8.0, e - 6), (u0, 8.0, e - 6)], -Y, 0.5)
            else:
                upstairs(kit, [hole])
    four_walls(kit, hx, hy, 0, wall_top, wall)
    b.corner_boards(kit, hx, hy, WALK, wall_top, "T_Whitewash", at=0.4, thick=4.5, wide=17)
    false_front(kit, hx, hy, wall_top, [(-hx, hx, 716)], "T_PaintGrey", "clap")
    kit.push(0, (0, -hy, 0))
    # A string course over the shop front, carrying the blank sign, and the cornice.
    kit.block(-hx - 7, hx + 7, -8, 0, 302, 314, "T_Whitewash", 0.55, edge=0.8)
    kit.block(-hx - 9, hx + 9, -13, 0, 374, 383, "T_Whitewash", 0.6, edge=0.8)
    kit.push(0, (0, -3.4, 0)); sign(kit, 0, 344, 470, 48); kit.pop()
    if d < 2:
        for x in (-hx + 4, hx - 4):
            kit.block(x - 9, x + 9, -4.6, 0, wall_top - 4, 700, "T_Whitewash", 0.52)
    cornice(kit, hx, 718, 42, 26, "T_Whitewash", brackets=9 if d == 0 else 5, side=10)
    kit.pop()
    shed_back(kit, hx, hy, 612, 92)
    b.brick_stack(kit, 210, 120, 52, 52, 600, 746)
    return kit.settle()


def barred(kit, u0, u1, z0, z1, out=-3.0):
    """Iron bars let into the brick, a flat strap across them."""
    d = kit.detail
    for u in np.linspace(u0, u1, (9, 6, 5)[d] + 1)[1:-1]:
        kit.rod((u, out, z0 + 1), (u, out, z1 - 1), 1.3, 1.3, (6, 4, 3)[d], "T_Iron", 0.6, caps=(False, False))
    if d < 2:
        for z in (z0 + (z1 - z0) * 0.3, z0 + (z1 - z0) * 0.7):
            kit.board((0, out - 1.0, z), X, Z, -Y, (-2.2, 2.2), u0, u1, 0.9, "T_Iron", 0.56, segs=[0, 1])


def brick_opening(kit, hole, deep=16, sill=True, arch=False):
    a, c, z0, z1 = hole
    if kit.detail == 2:
        kit.board((0, 0, z1), X, Z, -Y, (0, 20), a - 12, c + 12, 2.4, "T_Rock", 0.70, segs=[0, 1])
        return
    for u, n in ((a, X), (c, -X)):
        kit.panel((u, 0, 0), Y, Z, n, 0, deep, z0, z1, "T_Brick", 0.45)
    kit.panel((0, 0, z1), X, Y, -Z, a, c, 0, deep, "T_Brick", 0.35)
    kit.board((0, 0, z1), X, Z, -Y, (0, 22), a - 14, c + 14, 3.4, "T_Rock", 0.70, segs=[0, 1])
    if arch and kit.detail == 0:
        kit.board((0, -3.4, z1), Z, X, -Y, ((a + c) / 2 - 8, (a + c) / 2 + 8), -1, 26, 2.6, "T_Rock", 0.78, segs=[0, 1])
    if sill:
        kit.board((0, 0, z0), X, Z, -Y, (-13, 0), a - 9, c + 9, 8, "T_Rock", 0.74, segs=[0, 1])


def coping(kit, hx, hy, tops, inside):
    """Stone along the tops of the walls, and the brick you see behind them from the roof (at `inside`)."""
    def wall(name, half):
        top = tops[name]
        kit.block(-half - 6, half + 6, -7, 24, top, top + 9, "T_Rock", 0.62)
        kit.panel((0, 19, 0), X, Z, Y, -half + 19, half - 19, inside, top, "T_Brick", 0.4)
    four_walls(kit, hx, hy, 0, 0, wall)


def corbel(kit, half, z, steps=((0, 6), (13, 11), (26, 16)), high=13):
    for k, (up, out) in enumerate(steps):
        if kit.detail == 2 and k < len(steps) - 1:
            continue
        kit.board((0, 0, z + up), X, Z, -Y, (0, high), -half - out, half + out, out, "T_Brick", 0.54, segs=[0, 1], edge=0)
    if kit.detail == 0:  # Dentils under the lowest course.
        for x in np.arange(-half + 14, half - 10, 34):
            kit.board((x, 0, z - 13), X, Z, -Y, (0, 13), -8, 8, 5, "T_Brick", 0.58, segs=[0, 1], edge=0)


def sheriff_office(d):
    """One storey of county brick, plain and square; iron on the side windows."""
    kit = County(d, 402); kit.lean = True
    hx, hy = 372, 302
    tops = {"front": 462, "left": 424, "right": 424, "back": 400}
    skirt_stones(kit, hx, hy)
    door = (-50, 50, WALK, 236)
    front = [(-286, -166, 112, 262), (166, 286, 112, 262)]

    def wall(name, half):
        own = {"front": [door, *front], "back": [(-46, 46, WALK, 226)], "left": [(-190, -100, 160, 262), (-15, 75, 160, 262), (150, 240, 160, 262)], "right": [(-240, -150, 160, 262), (-75, 15, 160, 262), (100, 190, 160, 262)]}[name]
        b.siding(kit, "brick", name, half, WALK - 4, tops[name], own, "T_Brick")
        for hole in own:
            is_door = hole[2] == WALK
            brick_opening(kit, hole, sill=not is_door, arch=name == "front")
            if is_door:
                b.frame(kit, *hole, wide=0.1, proud=0.1, mat="T_PaintDark", sill=False, depth=16, head=0) if d == 0 else None
                kit.push(0, (hole[0], 13, WALK)); panel_door(kit, hole[1] - hole[0], hole[3] - WALK, glass="T_Pane" if name == "front" else "T_PaintDark"); kit.pop()
                if d < 2:
                    kit.block(hole[0] - 14, hole[1] + 14, -12, 14, WALK - 10, WALK + 1, "T_Rock", 0.66)
            else:
                b.pane(kit, *hole, back=14, bars=(2, 2), mat="T_PaintDark", bar=3.4)
                if name in ("left", "right"):
                    barred(kit, *hole)
        for u in (-half + 24, half - 24) + ((-112, 112) if name == "front" else ()):  # Shallow piers.
            kit.board((0, 0, 0), Z, X, -Y, (u - 21, u + 21), WALK - 4, tops[name] - 56 if name == "front" else tops[name] - 20, 7, "T_Brick", 0.53, segs=[0, 1], edge=0)
        if name == "front":
            corbel(kit, half, tops[name] - 58)
            kit.push(0, (0, -7.5, 0)); sign(kit, 0, 326, 250, 40, field="T_Whitewash", trim="T_PaintDark"); kit.pop()
        elif d < 2:
            corbel(kit, half, tops[name] - 20, steps=((0, 6),))
    four_walls(kit, hx, hy, 0, 0, wall)
    coping(kit, hx, hy, tops, 340)
    # A shallow roof falling to the back, below the parapets.
    kit.panel((0, -hy + 10, 402), X, unit([0, 2 * hy - 20, -48]), unit([0, 48, 2 * hy]), -hx + 10, hx - 10, 0, 2 * hy - 18, "T_TarPaper", 0.5)
    b.brick_stack(kit, 230, 90, 56, 56, 350, 476)
    if d < 2:  # An iron arm for a lamp beside the door.
        kit.bend([(-84, -hy, 262), (-84, -hy - 34, 268), (-84, -hy - 40, 262), (-84, -hy - 40, 254)], 1.0, 6 if d == 0 else 4, "T_Iron", 0.58)
    return kit.settle()


def seat_shop_a(d):
    """A dry-goods sort of front: whitewashed boards, a stepped false front, a striped canvas awning."""
    kit = County(d, 403); kit.lean = True
    hx, hy, wall_top = 344, 296, 392
    skirt_stones(kit, hx, hy)
    door = (-52, 52, WALK, 232)
    shops = [(-300, -92, 78, 250), (92, 300, 78, 250)]

    def wall(name, half):
        own = {"front": [door, *shops], "back": [(-46, 46, WALK, 226), (120, 210, 110, 200)], "left": [(60, 150, 120, 220)], "right": [(-150, -60, 120, 220)]}[name]
        b.siding(kit, "clap", name, half, WALK - 4, wall_top, own, "T_Whitewash" if name != "back" else "T_Planks", "T_Planks", 0.03)
        for hole in own:
            if hole[2] == WALK:
                b.frame(kit, *hole, wide=11, proud=4.6, mat="T_PaintDark", sill=False, depth=10, head=2)
                kit.push(0, (hole[0], 9, WALK)); panel_door(kit, hole[1] - hole[0], hole[3] - WALK); kit.pop()
                if d < 2:
                    kit.block(hole[0] - 6, hole[1] + 6, -9, 9, WALK - 6, WALK + 1.5, "T_Planks", 0.58)
            elif hole in shops:
                shop_window(kit, *hole, riser=WALK, bars=(3, 2))
            else:
                upstairs(kit, [hole], bars=(2, 2))
    four_walls(kit, hx, hy, 0, wall_top, wall)
    b.corner_boards(kit, hx, hy, WALK, wall_top, "T_PaintDark", at=0.4, thick=4.0, wide=14)
    false_front(kit, hx, hy, wall_top, [(-hx, -218, 470), (-218, 218, 536), (218, hx, 470)], "T_Whitewash", "clap")
    kit.push(0, (0, -hy - 3.4, 0)); sign(kit, 0, 452, 380, 62, field="T_PaintGrey", trim="T_PaintDark"); kit.pop()
    kit.push(0, (0, -hy, 0))
    kit.push(0, (0, 0, 0)); cornice(kit, 218, 538, 24, 16, "T_PaintDark", side=8); kit.pop()
    for x in (-281, 281):
        kit.push(0, (x, 0, 0)); cornice(kit, 58, 472, 18, 12, "T_PaintDark", side=8); kit.pop()
    # Canvas on an iron frame, sagging a little, with a cut edge hanging.
    n = (16, 8, 4)[d]; lines = np.linspace(-316, 316, n + 1); foot, head, out = 268, 338, 132
    slope = unit([0, -out, foot - head]); face = unit([0, -(head - foot), out])
    for k, (p, q) in enumerate(zip(lines, lines[1:])):
        sag = lambda u: 3.0 * np.sin((u + 316) / 632 * np.pi * 4) ** 2 if d == 0 else 0.0
        pts = [np.array([p, -out, foot]), np.array([q, -out, foot]), np.array([q, 0, head]), np.array([p, 0, head])]
        mid = [np.array([p, -out / 2, (foot + head) / 2 - sag(p)]), np.array([q, -out / 2, (foot + head) / 2 - sag(q)])]
        u0, u1 = (k % 4) / 4, (k % 4) / 4 + 0.25
        if d == 2:
            u0, u1 = 0, 1
        for quad, v0, v1 in (([pts[0], pts[1], mid[1], mid[0]], 0, 0.5), ([mid[0], mid[1], pts[2], pts[3]], 0.5, 1)):
            kit.face(quad, face, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], "T_Office!canvas", 0.55)
            kit.face([v - face * 0.6 for v in quad], -face, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], "T_Office!canvas", 0.18)
        drop = [np.array([p, -out, foot - 17]), np.array([(p + q) / 2, -out, foot - 23]), np.array([q, -out, foot - 17])]
        for quad, w0, w1 in (([drop[0], drop[1], (pts[0] + pts[1]) / 2, pts[0]], u0, (u0 + u1) / 2), ([drop[1], drop[2], pts[1], (pts[0] + pts[1]) / 2], (u0 + u1) / 2, u1)):
            for s in (1, -1):
                kit.face([v - Y * 0.3 * s for v in quad], -Y * s, [(w0, 0), (w1, 0), (w1, 0.3), (w0, 0.3)], "T_Office!canvas", 0.5)
    if d < 2:
        for x in (-314, 0, 314):
            kit.rod((x, 0, head - 6), (x, -out, foot - 1), 1.1, 1.1, 5, "T_Iron", 0.5, caps=(False, False)); kit.rod((x, 0, foot - 30), (x, -out, foot - 2), 1.0, 1.0, 5, "T_Iron", 0.5, caps=(False, False))
        kit.rod((-316, -out + 1, foot - 1), (316, -out + 1, foot - 1), 1.1, 1.1, 5, "T_Iron", 0.5)
    kit.pop()
    shed_back(kit, hx, hy, 394, 70)
    b.stovepipe(kit, -160, 90, 420, 560, 9)
    return kit.settle()


def seat_shop_b(d):
    """Two storeys of brick with an iron cornice, the door to one side and tall glass beside it."""
    kit = County(d, 404); kit.lean = True
    hx, hy = 344, 296
    tops = {"front": 640, "left": 610, "right": 610, "back": 590}
    skirt_stones(kit, hx, hy)
    door = (170, 276, WALK, 244)
    shop = (-296, 118, 82, 270)
    above = [(x - 42, x + 42, 392, 548) for x in (-240, -80, 80, 240)]

    def wall(name, half):
        own = {"front": [door, shop, *above], "back": [(-46, 46, WALK, 226), (-230, -150, 400, 540), (150, 230, 400, 540)], "left": [(-45, 45, 400, 540)], "right": [(-45, 45, 400, 540)]}[name]
        b.siding(kit, "brick", name, half, WALK - 4, tops[name], own, "T_Brick")
        for hole in own:
            is_door = hole[2] == WALK
            if hole is shop:
                shop_window(kit, *hole, back=12, bars=(4, 1), riser=WALK, bar=5)
                continue
            if hole is not door:
                brick_opening(kit, hole, sill=not is_door, arch=name == "front")
            else:
                b.frame(kit, *hole, wide=12, proud=4.0, mat="T_PaintDark", sill=False, depth=14, head=0)
            if is_door:
                kit.push(0, (hole[0], 12, WALK)); panel_door(kit, hole[1] - hole[0], hole[3] - WALK, glass="T_Pane" if name == "front" else "T_PaintDark"); kit.pop()
                if d < 2:
                    kit.block(hole[0] - 8, hole[1] + 8, -10, 12, WALK - 8, WALK + 1, "T_Rock", 0.66)
            else:
                b.pane(kit, *hole, back=14, bars=(1, 2), mat="T_Whitewash", bar=3.4)
        if name == "front":  # The iron beam that carries the brick over the glass, and a blank fascia on it.
            kit.block(-half - 4, half + 4, -9, 0, 288, 336, "T_PaintDark", 0.5, edge=0.8)
            kit.block(-half - 9, half + 9, -17, 0, 336, 345, "T_PaintDark", 0.6, edge=0.8)
            if d < 2:
                for x in (-326, 144, 312):
                    kit.block(x - 13, x + 13, -7, 0, WALK, 288, "T_PaintDark", 0.52, edge=0.8); kit.block(x - 16, x + 16, -11, 0, WALK, WALK + 26, "T_PaintDark", 0.5, edge=0.8); kit.block(x - 16, x + 16, -11, 0, 272, 288, "T_PaintDark", 0.56, edge=0.8)
            for z, out in ((374, 5), (566, 5)) if d < 2 else ():
                kit.board((0, 0, z), X, Z, -Y, (0, 10), -half, half, out, "T_Brick", 0.6, segs=[0, 1], edge=0)
        elif d < 2:
            corbel(kit, half, tops[name] - 18, steps=((0, 6),))
    four_walls(kit, hx, hy, 0, 0, wall)
    coping(kit, hx, hy, tops, 540)
    kit.push(0, (0, -hy, 0)); cornice(kit, hx, 640, 46, 28, "T_PaintDark", brackets=8 if d == 0 else 5, side=24); kit.pop()
    kit.panel((0, -hy + 10, 590), X, unit([0, 2 * hy - 20, -40]), unit([0, 40, 2 * hy]), -hx + 10, hx - 10, 0, 2 * hy - 18, "T_TarPaper", 0.5)
    b.brick_stack(kit, -220, 60, 56, 56, 540, 672)
    return kit.settle()


def courthouse(d):
    """The county's own building: brick on a stone base, a columned porch, a small cupola. Meant for the end of the street."""
    kit = County(d, 405); kit.lean = True
    hx, hy, cy, base, top = 780, 390, 100, 84, 640
    kit.push(0, (0, cy, 0))

    def wall(name, half):
        xs = {"front": (-660, -500, -340, 340, 500, 660), "back": (-600, -360, -120, 120, 360, 600), "left": (-240, 0, 240), "right": (-240, 0, 240)}[name]
        own = [(x - 48, x + 48, z0, z1) for x in xs for z0, z1 in ((150, 320), (410, 556))]
        if name == "front":
            own += [(-64, 64, base, 330)] + [(x - 48, x + 48, 410, 556) for x in (-150, 0, 150)] + [(x - 42, x + 42, 150, 320) for x in (-166, 166)]
        kit.push(0, (0, -8, 0)); b.siding(kit, "brick", name, half + 8, -40, base, [h for h in own if h[2] == base], "T_Rock"); kit.pop()
        kit.panel((0, -8, base), X, Y, Z, -half - 8, half + 8, 0, 8, "T_Rock", 0.62)
        b.siding(kit, "brick", name, half, base, top, own, "T_Brick")
        for hole in own:
            if hole[2] == base:
                kit.push(0, (hole[0], 14, base)); panel_door(kit, 64, 196); kit.pop(); kit.push(0, (hole[0] + 64, 14, base)); panel_door(kit, 64, 196); kit.pop()
                b.pane(kit, hole[0], hole[1], base + 200, hole[3], back=14, bars=(4, 1), mat="T_Whitewash")
                b.frame(kit, *hole, wide=16, proud=6, mat="T_Whitewash", sill=False, depth=14, head=4)
            else:
                brick_opening(kit, hole, arch=True)
                b.pane(kit, *hole, back=14, bars=(2, 3) if d == 0 else (2, 2), mat="T_Whitewash", bar=3.4)
        for u in {"front": (-half + 26, -420, -262, 262, 420, half - 26), "back": (-half + 26, -240, 0, 240, half - 26)}.get(name, (-half + 26, -120, 120, half - 26)):
            kit.board((0, 0, 0), Z, X, -Y, (u - 24, u + 24), base, top - 44, 10, "T_Brick", 0.54, segs=[0, 1], edge=0)
        kit.board((0, 0, 364), X, Z, -Y, (0, 16), -half, half, 5, "T_Rock", 0.66, segs=[0, 1], edge=0)
        cornice(kit, half, top - 44, 46, 26, "T_Plaster", brackets=(0 if d else 15 if half > 500 else 8), side=0.5)
    four_walls(kit, hx, hy, 0, top, wall)
    b.gable_roof(kit, hx, hy, top + 4, 210, over_x=26, over_y=30, trim="T_Whitewash", under="T_Whitewash", rafters=False, soffit=False)
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        kit.fill((0, 0, 0), X, Z, -Y, -hy, hy, top, lambda u: top + 6 + 210 * (1 - abs(u) / hy), "T_Brick", thick=0, flat=True, breaks=(0,))
        if d < 2:
            kit.lathe((0, 0, top + 88), [(44, 0), (44, 4), (34, 4.4)], 16 if d == 0 else 8, "T_Whitewash", 0.6, axis=-Y); kit.lathe((0, -1.0, top + 88), [(34, 0), (0.01, 0.1)], 16 if d == 0 else 8, "T_Pane", 0.4, axis=-Y)
        kit.pop()
    for x in (-560, 560):
        b.brick_stack(kit, x, 150, 74, 74, 700, 890)
    # The cupola: a boarded box, a louvred lantern, a shingled cap, a plain ball.
    def box_(half, z0, z1, louvres):
        def side(name, h):
            hole = [(-h + 22, h - 22, z0 + 14, z1 - 14)] if louvres else []
            b.siding(kit, "clap", name, h, z0, z1, hole, "T_Whitewash")
            if louvres:
                u0, u1, a, c = hole[0]
                kit.panel((0, 9, 0), X, Z, -Y, u0, u1, a, c, "T_PaintDark", 0.1)
                for z in np.linspace(a, c, (9, 5, 1)[d] + 1)[:-1] if d < 2 else ():
                    kit.board((0, 8, z), X, unit([0, -0.7, -0.7]) * -1, unit([0, -0.7, 0.7]), (0, 12), u0, u1, 1.4, "T_Whitewash", 0.5, segs=[0, 1])
        four_walls(kit, half, half, z0, z1, side)
        b.corner_boards(kit, half, half, z0, z1, "T_Whitewash", at=0.4, thick=4, wide=14)
        four_walls(kit, half, half, z0, z1, lambda n, h: cornice(kit, h, z1 - 4, 12, 9, "T_Whitewash"))
        kit.panel((0, 0, z1 + 7.8), X, Y, Z, -half, half, -half, half, "T_Whitewash", 0.55)
    box_(92, 770, 884, False); box_(70, 892, 1000, True)
    b.cone_roof(kit, 96, 1006, 1080, n=8)
    kit.lathe((0, 0, 1076), [(5, 0), (3, 6), (8, 12), (8, 18), (0.01, 26)], (10, 6, 4)[d], "T_Office:brass", 0.55)
    kit.pop()
    # The porch.
    front, low = -500, cy - hy
    for k in range(6 if d < 2 else 1):  # Stone steps, down to the street.
        deep = 26 * (5 - k) if d < 2 else 70
        kit.block(-250 + 4 * k, 250 - 4 * k, front - deep, front + 30, 0 if k == 0 else 14 * k, 14 * (k + 1) if d < 2 else 50, "T_Rock", 0.60 + 0.02 * k)
    kit.block(-290, 290, front, low + 4, 0, base, "T_Rock", 0.62)
    for x in (-236, -84, 84, 236):
        n = (18, 10, 6)[d]
        kit.lathe((x, front + 36, base), [(30, 0), (30, 8), (25, 12), (24, 20), (22, 200), (19.5, 476), (24, 482), (29, 490), (29, 500)] if d < 2 else [(24, 0), (20, 500)], n, "T_Plaster", [0.42, 0.5, 0.6, 0.52, 0.54, 0.5, 0.62, 0.66, 0.6] if d < 2 else 0.54, repeat=0.6)
    kit.block(-284, 284, front + 2, low, base + 500, base + 540, "T_Plaster", 0.6, edge=0.8)
    kit.push(0, (0, front + 2, 0)); cornice(kit, 284, base + 540, 22, 18, "T_Plaster", side=108); kit.pop()
    kit.push(90, (0, (front + low) / 2 + 60, 0))
    b.gable_roof(kit, 120, 292, base + 562, 118, over_x=10, over_y=14, trim="T_Plaster", under="T_Whitewash", rafters=False, soffit=False)
    kit.pop()
    kit.fill((0, front + 10, 0), X, Z, -Y, -290, 290, base + 560, lambda u: base + 562 + 118 * (1 - abs(u) / 290), "T_Plaster", step=24, thick=2, breaks=(0,), sides=False)
    return kit.settle()


def boardwalk(d):
    """800 x 220, top at 22, planks laid across. It repeats along x with no gap; its skirt faces the street (-y)."""
    kit = County(d, 406)
    kit.fill((0, 0, 17.5), X, Y, Z, -400, 400, -110, 110, lambda u, v: "T_Pine" if kit.r.random() < 0.10 else "T_Planks", step=21, thick=4, tilt=0.22, gap=0.9, ragged=0.0, sides=False, wander=0.09)
    kit.panel((0, 0, 17), X, Y, Z, -400, 400, -108, 108, "T_Planks", 0.0)
    if d == 2:
        kit.panel((0, 0, 21.6), X, Y, Z, 60, 84, -110, 110, "T_Pine", 0.5)
    for k, (z0, z1) in enumerate(((0, 8.6), (9, 17.6)) if d == 0 else ((0, 17.6),)):
        for s in (-1, 1):
            for x0, x1 in ((-400, -130), (-130, 150), (150, 400)) if d == 0 else ((-400, 400),):
                kit.board((0, s * 105, 0), X * -s, Z, Y * s, (z0, z1), min(-x0 * s, -x1 * s), max(-x0 * s, -x1 * s), 2.6, "T_Planks", 0.44 + kit.r.normal(0, 0.05), segs=[0, 1], ends=(False, False))
    for s in (-1, 1):  # Closed at the ends, for the last of a row.
        kit.panel((s * 400, 0, 0), Y, Z, X * s, -108, 108, 0, 21, "T_Planks", 0.35)
    return kit.settle()


def rented_cottage(d):
    """Two rooms and a porch by the line: limed boards, a sound roof, one brick stack. The door is in the middle of the front, floor at 20."""
    kit = County(d, 407); kit.lean = True
    hx, front, back, wall_top, floor_ = 322, -120, 264, 246, 20
    cy, hy = (front + back) / 2, (back - front) / 2
    kit.push(0, (0, cy, 0))
    b.footing(kit, hx, hy, 40, high=14, proud=3, big=50)
    door = (-46, 46, floor_, 224)
    front_ = [(-236, -146, 104, 204), (146, 236, 104, 204)]

    def wall(name, half):
        own = {"front": [door, *front_], "back": [(-44, 44, floor_, 220), (-230, -150, 110, 200), (150, 230, 110, 200)], "left": [(-45, 45, 104, 204)], "right": [(-45, 45, 104, 204)]}[name]
        b.siding(kit, "clap", name, half, 14, wall_top, own, "T_Whitewash", "T_Planks", 0.02)
        for hole in own:
            is_door = hole[2] == floor_
            b.frame(kit, *hole, wide=9, proud=3.6, mat="T_Planks", sill=not is_door, depth=8)
            if is_door:
                kit.push(0, (hole[0] + 1, 6, floor_ - 1)); b.leaf(kit, hole[1] - hole[0] - 2, hole[3] - floor_, mat="T_Pine", ledges=False); kit.pop()
            else:
                b.pane(kit, *hole, back=8, bars=(2, 2))
    four_walls(kit, hx, hy, 0, wall_top, wall)
    b.corner_boards(kit, hx, hy, 14, wall_top, "T_Planks", at=0.4, thick=3.4, wide=12)
    rise = 128
    b.gable_roof(kit, hx, hy, wall_top + 1, rise, over_x=26, over_y=22, trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        half = lambda z: hy * (1 - (z - wall_top) / rise)
        for p, q in ((-hy, 0), (0, hy)) if d < 2 else ():
            kit.panel((0, 3.4, 0), X, Z, -Y, p, q, wall_top - 2, lambda u: wall_top + 6 + rise * (1 - abs(u) / hy), "T_TarPaper", 0.15)
        kit.fill((0, 3.2, 0), Z, X, -Y, wall_top, wall_top + rise - 5, lambda z: -half(z), half, "T_Whitewash", step=17, thick=1.6, lap=1.5, tilt=0.1, gap=0.3, sides=False, wander=0.06) if d < 2 else kit.fill((0, 3.2, 0), X, Z, -Y, -hy, hy, wall_top, lambda u: wall_top + rise * (1 - abs(u) / hy), "T_Whitewash", breaks=(0,), thick=1.6)
        kit.pop()
    b.brick_stack(kit, 60, 40, 50, 50, wall_top + 60, 418)
    kit.pop()
    # The porch: a floor, four plain posts, a low roof, a rail each side of the step.
    deep = 142
    kit.push(0, (0, front, 0))
    kit.fill((0, 0, floor_ - 4), X, Y, Z, -hx + 4, hx - 4, -deep, 0, "T_Planks", step=19, thick=4, tilt=0.15, gap=0.7, sides=False, ragged=0.8)
    for s in (-1, 1):
        kit.panel((s * (hx - 4), 0, 0), Y, Z, X * s, -deep + 2, 0, 0, floor_, "T_Planks", 0.36)
    kit.board((0, -deep + 2, 0), X, Z, -Y, (0, floor_ - 4), -hx + 4, hx - 4, 2.6, "T_Planks", 0.44, segs=[0, 1])
    b.roof_slope(kit, hx + 14, -deep - 18, 204, 0, 243, "T_Shingles", thick=3)
    way = unit([0, deep + 18, 39])
    kit.panel((0, -deep - 18, 203.6), X, way, -np.cross(X, way), -hx - 14, hx + 14, 0, np.hypot(deep + 18, 39), "T_Planks", 0.40)
    if d < 2:
        kit.board((0, -deep - 18, 204), X, Z, -Y, (-10, 3.4), -hx - 15, hx + 15, 2.4, "T_Planks", 0.55, segs=[0, 1], back=True)
        for s in (-1, 1):
            kit.board((s * (hx + 14), -deep - 18, 204), way, unit(np.cross(X, way)), X * s, (-10, 3.4), 0, np.hypot(deep + 18, 39), 2.4, "T_Planks", 0.52, segs=[0, 1], back=True)
    kit.beam((-hx + 6, -deep + 10, 202), (hx - 6, -deep + 10, 202), 9, 13, "T_Planks", shade=0.5)
    posts = (-hx + 12, -96, 96, hx - 12)
    for x in posts:
        kit.beam((x, -deep + 10, floor_), (x, -deep + 10, 196), 10, 10, "T_Whitewash", up=X, edge=1.2, ends=(False, False))
        if d == 0:
            for s in (-1, 1):
                if abs(x + s * 30) < hx - 12:
                    kit.beam((x + s * 4, -deep + 10, 168), (x + s * 30, -deep + 10, 194), 5, 6, "T_Whitewash", ends=(False, False), edge=0)
    if d < 2:
        for a, c in ((posts[0], posts[1]), (posts[2], posts[3])):
            kit.beam((a, -deep + 10, 96), (c, -deep + 10, 96), 7, 6, "T_Whitewash", ends=(False, False)); kit.beam((a, -deep + 10, 36), (c, -deep + 10, 36), 5, 6, "T_Whitewash", ends=(False, False))
            for x in np.linspace(a, c, 12 if d == 0 else 7)[1:-1]:
                kit.beam((x, -deep + 10, 38), (x, -deep + 10, 94), 3.2, 3.2, "T_Whitewash", up=X, ends=(False, False), edge=0)
        kit.block(-70, 70, -deep - 32, -deep + 2, 0, 10, "T_Planks", 0.56, edge=0.8)
    kit.pop()
    return kit.settle()


# --- rooms -------------------------------------------------------------------------------------------------------------------

ROOM_X, ROOM_Y, ROOM_Z, THICK = 310.0, 260.0, 290.0, 16.0
OPENING = (-50, 50, 0, 210)


def shell(kit, windows, lower, upper, rail=96, floor_mat="T_Planks", trim="T_PaintDark", level=False, upper_step=22):
    """Floor, ceiling, four lined walls with the doorway and the windows cut in them, and a plain outside to keep the light out."""
    d = kit.detail
    hx, hy, top = ROOM_X, ROOM_Y, ROOM_Z
    kit.fill((0, 0, -0.75), Y, X, Z, -hy - 2, hy + 2, -hx - 2, hx + 2, floor_mat, step=17, thick=0.75, joint=300, tilt=0.0, gap=0.7, sides=False, wander=0.07)
    kit.panel((0, 0, -0.8), Y, X, Z, -hy - THICK, hy + THICK, -hx - THICK, hx + THICK, "T_Planks", 0.02)
    kit.fill((0, 0, top + 1.5), Y, X, -Z, -hy - 2, hy + 2, -hx - 2, hx + 2, "T_Plaster", step=26, thick=1.5, joint=330, tilt=0.05, gap=0.4, sides=False, wander=0.04)
    kit.panel((0, 0, top + 1.6), Y, X, -Z, -hy, hy, -hx, hx, "T_Planks", 0.05)
    kit.panel((0, 0, top + 14), Y, X, Z, -hy - THICK, hy + THICK, -hx - THICK, hx + THICK, "T_TarPaper", 0.4)

    def wall(name, half):  # y = 0 is the inside face; the room is at +y.
        holes = {"front": [OPENING], "right": windows}.get(name, [])
        turned = [(c, e, a, q) for a, q, c, e in holes]
        out = half + THICK
        kit.push(0, (0, -THICK, 0))
        kit.fill((0, 0, 0), X, Z, -Y, -out, out, -1, top + 14, "T_Planks", holes=holes, thick=0, flat=True, shade=0.42)
        kit.pop()
        if lower:
            kit.fill((0, -2.2, 0), X, Z, Y, -half - 2.4, half + 2.4, 0, rail, lower, step=15, thick=2.2, holes=holes, backing="T_TarPaper" if d == 0 else None, tilt=0.1, gap=0.5, wander=0.05, sides=False)
        low = rail if lower else 0
        cut_ = [(a, q, max(c, low), e) for a, q, c, e in holes if e > low]
        if upper == "T_Plaster":
            kit.fill((0, -1.6, 0), X, Z, Y, -half - 2.4, half + 2.4, low, top, "T_Plaster", holes=cut_, thick=0, flat=True)
        else:
            kit.fill((0, -2.2, 0), Z, X, Y, low, top, -half - 2.4, half + 2.4, upper, step=upper_step, thick=2.2, joint=320, holes=[(c, e, a, q) for a, q, c, e in cut_], backing="T_TarPaper" if d == 0 else None, tilt=0.15, gap=0.5, wander=0.06, sides=False)
        gaps = [(-half, -62), (62, half)] if name == "front" else [(-half, half)]
        for a, q in gaps:
            kit.board((0, 0, 0), X, Z, Y, (0, 15), a, q, 1.8, trim, 0.46, ends=(False, False), segs=[0, 1])
            if lower and name != "right":
                kit.board((0, 0, 0), X, Z, Y, (rail - 2, rail + 5), a, q, 3.0, trim, 0.58, ends=(False, False), segs=[0, 1])
        if lower and name == "right":
            edges = [-half] + [v for h in sorted(windows) for v in (h[0] - 10, h[1] + 10)] + [half]
            for a, q in zip(edges[::2], edges[1::2]):
                kit.board((0, 0, 0), X, Z, Y, (rail - 2, rail + 5), a, q, 3.0, trim, 0.58, ends=(False, False), segs=[0, 1])
        kit.board((0, 0, 0), X, Z, Y, (top - 9, top), -half, half, 4.0, trim, 0.52, ends=(False, False), segs=[0, 1])
        for a, q, c, e in holes:
            for u, n in ((a, X), (q, -X)):
                kit.panel((u, 0, 0), Y, Z, n, -THICK, 0, c, e, trim, 0.44)
            kit.panel((0, 0, e), X, Y, -Z, a, q, -THICK, 0, trim, 0.38)
            for u0, u1 in ((a - 10, a), (q, q + 10)):
                kit.board((0, 0, 0), Z, X, Y, (u0, u1), c, e, 2.8, trim, 0.52, segs=[0, 1])
            kit.board((0, 0, e), X, Z, Y, (0, 13), a - 13, q + 13, 3.6, trim, 0.58, segs=[0, 1])
            if name == "right":
                kit.panel((0, 0, c), X, Y, Z, a, q, -THICK, 0, trim, 0.62)
                kit.board((0, 0, c), X, Z, Y, (-5, 0), a - 14, q + 14, 8, trim, 0.62, segs=[0, 1])
                kit.show("day1" if a < 0 else "day2", [(a, -10, c), (q, -10, c), (q, -10, e), (a, -10, e)], Y, 0.62)
                if d < 2:
                    m, w = (c + e) / 2, (a + q) / 2
                    for z0, z1 in ((c, c + 5), (m - 2.5, m + 2.5), (e - 5, e)):
                        kit.board((0, -10, 0), X, Z, Y, (z0, z1), a, q, 3.4, trim, 0.5, segs=[0, 1], edge=0, ends=(False, False))
                    for u0, u1 in ((a, a + 5), (w - 1.6, w + 1.6), (q - 5, q)):
                        kit.board((0, -10, 0), Z, X, Y, (u0, u1), c, e, 3.0, trim, 0.52, segs=[0, 1], edge=0, ends=(False, False))
    four_walls(kit, hx, hy, 0, top, wall)


def ledger(kit, x, y, z, thick, high, deep, cloth, lean=0.0):
    """One book standing with its back to -y."""
    d = kit.detail
    kit.push(0, (x, y, z), pitch=lean)
    kit.beam((0, 0, high / 2), (thick, 0, high / 2), deep, high, "T_Office:" + cloth, edge=0, shade=0.5 + kit.r.normal(0, 0.10), ends=(d == 0, d == 0))
    if d == 0:
        kit.panel((0, 0, high + 0.06), X, Y, Z, 0.4, thick - 0.4, -deep / 2 + 1, deep / 2 - 0.6, "T_Office:papers", 0.5)
    kit.pop()


def books(kit, x0, x1, y, z, room_, deep=22, tall=1.0, fill_=0.9):
    """A run of ledgers along a shelf, with a gap or a few laid flat, as shelves really are."""
    r, d = kit.r, kit.detail
    if d == 2:
        kit.block(x0, x0 + (x1 - x0) * fill_, y - deep / 2, y + deep / 2, z, z + room_ * 0.78, "T_Office:book1", 0.45); return
    at = x0 + r.uniform(0.3, 3)
    step = 1.0 if d == 0 else 2.6
    while at < x1 - 6:
        if r.random() > fill_:
            if r.random() < 0.6 and at < x1 - 34:
                flat(kit, at + 15, y, z, 26, deep, r.integers(2, 4), turn=r.uniform(-6, 6))
                at += 32
            else:
                at += r.uniform(5, 16)
            continue
        thick = r.uniform(2.6, 6.2) * step; high = min(room_ - 3, r.uniform(0.66, 0.94) * room_ * tall)
        if at + thick > x1:
            break
        lean = -10.0 if r.random() < 0.07 else 0.0
        ledger(kit, at + (high * 0.17 if lean else 0), y + r.uniform(-1.0, 1.0), z + (0.3 if lean else 0), thick, high, deep - r.uniform(0, 3), f"book{r.choice([1, 2, 3, 3, 4, 5, 1])}", lean)
        at += thick + (high * 0.19 if lean else 0.12)


def flat(kit, x, y, z, wide, deep, count, turn=0.0):
    """Ledgers lying one on another. Returns the height reached."""
    for k in range(count):
        high = kit.r.uniform(3, 5.5)
        kit.push(turn + kit.r.uniform(-7, 7), (x, y, z))
        s = kit.r.uniform(0.85, 1.0)
        kit.block(-wide / 2 * s, wide / 2 * s, -deep / 2 * s, deep / 2 * s, 0, high, f"T_Office:book{kit.r.integers(1, 6)}", 0.5)
        if kit.detail == 0:
            kit.panel((0, -deep / 2 * s - 0.05, 0), X, Z, -Y, -wide / 2 * s + 0.6, wide / 2 * s, 0.7, high - 0.7, "T_Office:papers", 0.55)
        kit.pop(); z += high
    return z


def bundle(kit, x, y, z, high, turn=0.0, wide=23, deep=31, top="letter1", tied=True):
    """A stack of papers, tied with legal tape."""
    d, r = kit.detail, kit.r
    parts = max(1, int(high / 4)) if d == 0 else 1
    for k in range(parts):
        kit.push(turn + r.uniform(-4, 4) * (d == 0), (x + r.uniform(-0.8, 0.8) * (d == 0), y + r.uniform(-0.8, 0.8) * (d == 0), z + high * k / parts))
        kit.block(-wide / 2, wide / 2, -deep / 2, deep / 2, 0, high / parts, "T_Office:papers", 0.52)
        if k == parts - 1:
            kit.show(top, [(-wide / 2, -deep / 2, high / parts + 0.15), (wide / 2, -deep / 2, high / parts + 0.15), (wide / 2, deep / 2, high / parts + 0.15), (-wide / 2, deep / 2, high / parts + 0.15)], Z, 0.55)
        kit.pop()
    if tied and d == 0:
        kit.push(turn, (x, y, z))
        kit.block(-0.9, 0.9, -deep / 2 - 0.9, deep / 2 + 0.9, -0.05, high + 0.5, "T_Office:book2", 0.6); kit.block(-wide / 2 - 0.9, wide / 2 + 0.9, -0.9, 0.9, -0.05, high + 0.45, "T_Office:book2", 0.6)
        kit.pop()


def bookcase(kit, x, wide, high, deep=32, shelves=6, fill_=0.9, base=0.0, mat="T_Office:walnut"):
    """Against the wall y = 0, standing out to -y."""
    d = kit.detail
    for s in (-1, 1):
        kit.block(x + s * wide / 2 - 1.8, x + s * wide / 2 + 1.8, -deep, 0, base, high, mat, 0.5)
    kit.panel((0, -0.6, 0), X, Z, -Y, x - wide / 2, x + wide / 2, base, high, mat, 0.22)
    kit.block(x - wide / 2 - 4, x + wide / 2 + 4, -deep - 3, 0, high, high + 5, mat, 0.6)
    if d == 0:
        kit.block(x - wide / 2 - 2, x + wide / 2 + 2, -deep - 1.5, 0, high - 6, high, mat, 0.5)
    kit.block(x - wide / 2, x + wide / 2, -deep - 1.5, 0, base, base + 9, mat, 0.42)
    lines = np.linspace(base + 9, high - 6, shelves + 1)
    for k, (z0, z1) in enumerate(zip(lines, lines[1:])):
        if k and d < 2:
            kit.block(x - wide / 2 + 1.8, x + wide / 2 - 1.8, -deep + 1, -0.8, z0 - 2.4, z0, mat, 0.55)
        books(kit, x - wide / 2 + 2.4, x + wide / 2 - 2.4, -deep / 2 - 1, z0, z1 - z0 - 3, deep=min(24, deep - 6), fill_=fill_)


def framed(kit, x, z, wide, high, picture, mat="T_Office:walnut"):
    """A picture on the wall y = 0."""
    kit.show(picture, [(x - wide / 2, -1.6, z - high / 2), (x + wide / 2, -1.6, z - high / 2), (x + wide / 2, -1.6, z + high / 2), (x - wide / 2, -1.6, z + high / 2)], -Y, 0.55)
    if kit.detail < 2:
        for s in (-1, 1):
            kit.board((x, -0.2, z), X, Z, -Y, (s * high / 2 - 2, s * high / 2 + 2), -wide / 2 - 2, wide / 2 + 2, 2.8, mat, 0.56, segs=[0, 1], edge=0)
            kit.board((x, -0.2, z), Z, X, -Y, (s * wide / 2 - 2, s * wide / 2 + 2), -high / 2, high / 2, 2.8, mat, 0.52, segs=[0, 1], edge=0)


def pike_room(d):
    """A working law office: more paper than room, all of it in order. The middle 400 x 360 is clear."""
    kit = County(d, 411); r = kit.r
    windows = [(-168, -58, 92, 226), (58, 168, 92, 226)]
    shell(kit, windows, "T_Pine", "T_Plaster", floor_mat="T_Pine")
    # The long wall facing the door: two cases of ledgers, and a low cabinet of files between them under a survey map.
    inner(kit, ROOM_X, ROOM_Y, "back")
    for x in (-222, 222):
        bookcase(kit, x, 156, 232, deep=34, shelves=6)
        flat(kit, x - 40, -17, 237, 30, 24, 3 if d < 2 else 1, 4); bundle(kit, x + 28, -17, 237, 13, 7, top="letter2")
    cabinet(kit, 0, 250, 92, 44)
    bundle(kit, -96, -23, 92, 17, 3, top="letter1"); bundle(kit, -64, -22, 92, 9, -8, top="letter3"); flat(kit, -18, -22, 92, 32, 25, 4 if d < 2 else 1, 5)
    file_box(kit, 38, -23, 92); bundle(kit, 88, -22, 92, 22, -4, top="deed")
    framed(kit, -48, 184, 112, 92, "map"); framed(kit, 72, 192, 56, 44, "diploma"); framed(kit, 72, 143, 34, 26, "deed")
    kit.pop()
    # Left wall: drawers for papers to the height of a hand, stacks on top, pigeonholes over them.
    inner(kit, ROOM_X, ROOM_Y, "left")
    cabinet(kit, -36, 270, 88, 48, drawers=True)
    for k, x in enumerate((-150, -118, -84, -50, 20, 56)):
        bundle(kit, x, -25 + r.uniform(-2, 2), 88, (14, 24, 8, 18, 11, 27)[k], r.uniform(-7, 7), top=f"letter{k % 3 + 1}")
    flat(kit, -14, -25, 88, 30, 24, 5 if d < 2 else 1); flat(kit, 86, -25, 88, 30, 24, 3 if d < 2 else 1, -5)
    pigeonholes(kit, -36, 150, 250, 70)
    bookcase(kit, 176, 118, 232, deep=32, shelves=6, fill_=0.94)
    kit.pop()
    # Right wall: windows with their blinds half down, a low shelf beneath, a narrow case between.
    inner(kit, ROOM_X, ROOM_Y, "right")
    for x in (-113, 113):
        blind(kit, x, 226, 116, 46 if x < 0 else 66)
        low_shelf(kit, x, 126, 70, 30)
    bookcase(kit, 0, 88, 214, deep=28, shelves=6)
    for x in (-216, 216):
        bookcase(kit, x, 66, 214, deep=28, shelves=6)
    kit.pop()
    # The doorway's wall: hooks, a clerk's stool-height stack, ledgers waiting on the floor.
    inner(kit, ROOM_X, ROOM_Y, "front")
    for s, x in ((1, 178), (-1, -178)):
        if s > 0:
            cabinet(kit, x, 150, 92, 40, drawers=True); bundle(kit, x - 44, -21, 92, 20, 5, top="letter2"); bundle(kit, x + 4, -21, 92, 12, -6, top="letter3"); flat(kit, x + 46, -21, 92, 30, 24, 4 if d < 2 else 1)
            framed(kit, x, 178, 78, 58, "deed")
        else:
            hooks(kit, x, 168, 92)
            z = flat(kit, x - 46, -24, 0, 38, 30, 6 if d < 2 else 1, 5); bundle(kit, x - 46, -24, z, 10, 8, top="letter1")
            flat(kit, x + 6, -24, 0, 38, 30, 4 if d < 2 else 1, -8); bundle(kit, x + 54, -23, 0, 30, 3, top="letter2")
    kit.pop()
    return kit.settle()


def cabinet(kit, x, wide, high, deep, drawers=False, mat="T_Office:walnut"):
    """A low oak-and-walnut cabinet against y = 0: doors, or rows of file drawers with brass pulls."""
    d = kit.detail
    kit.block(x - wide / 2, x + wide / 2, -deep + 2, 0, 6, high - 4, mat, 0.44)
    kit.block(x - wide / 2 + 3, x + wide / 2 - 3, -deep + 5, 0, 0, 6, mat, 0.2)
    kit.block(x - wide / 2 - 3, x + wide / 2 + 3, -deep - 1, 0, high - 4, high, mat, 0.6, edge=0.6)
    if d == 2:
        return
    kit.push(0, (x, -deep + 2, 0))
    n = max(2, round(wide / (44 if drawers else 60))); w = wide / n
    rows = 3 if drawers else 1
    tall = (high - 14) / rows
    for k in range(n):
        for j in range(rows):
            u0, z0 = -wide / 2 + w * k + 2.2, 9 + tall * j + 1.2
            kit.board((0, 0, 0), X, Z, -Y, (z0, z0 + tall - 2.4), u0, u0 + w - 4.4, 1.8, mat, 0.54 + kit.r.normal(0, 0.05), segs=[0, 1], edge=0.4 if d == 0 else 0)
            if drawers or d == 0:
                m, z = u0 + w / 2 - 2.2, z0 + tall * 0.5
                if drawers:
                    kit.board((m, -1.8, z), X, Z, -Y, (-1.0, 1.4), -4.5, 4.5, 1.8, "T_Office:brass", 0.62, segs=[0, 1], edge=0)
                    if d == 0:
                        kit.board((m, -1.8, z + tall * 0.24), X, Z, -Y, (-1.8, 1.8), -4.6, 4.6, 0.3, "T_Office:page", 0.6, segs=[0, 1], edge=0)
                else:
                    kit.lathe((u0 + (w - 9 if k % 2 == 0 else 5), -1.8, z + 14), [(1.0, 0), (1.6, 1.4), (0.01, 2.2)], 6, "T_Office:brass", 0.6, axis=-Y)
    kit.pop()


def pigeonholes(kit, x, z0, wide, high, deep=26, mat="T_Office:walnut"):
    d = kit.detail
    kit.panel((0, -0.8, 0), X, Z, -Y, x - wide / 2, x + wide / 2, z0, z0 + high, mat, 0.12)
    n, rows = max(2, int(wide / 25)), 3
    for z in np.linspace(z0, z0 + high, rows + 1):
        kit.block(x - wide / 2, x + wide / 2, -deep, 0, z - 1, z + 1, mat, 0.55)
    for u in np.linspace(x - wide / 2, x + wide / 2, n + 1) if d < 2 else (x - wide / 2, x + wide / 2):
        kit.block(u - 1, u + 1, -deep, 0, z0 - 1, z0 + high + 1, mat, 0.5)
    if d == 2:
        kit.panel((0, -deep + 5, 0), X, Z, -Y, x - wide / 2, x + wide / 2, z0, z0 + high, "T_Office:papers", 0.3); return
    w, t = wide / n, high / rows
    for k in range(n):
        for j in range(rows):
            if kit.r.random() < 0.18:
                continue
            u, z = x - wide / 2 + w * k + 2, z0 + t * j + 1
            tall = kit.r.uniform(0.25, 0.86) * (t - 2)
            kit.block(u, u + w - kit.r.uniform(4, 8), -deep + kit.r.uniform(1, 6), -2, z, z + tall, "T_Office:" + kit.r.choice(["papers", "papers", "papers", "book3", "book2"]), 0.48)


def file_box(kit, x, y, z):
    """Pike's own box for this matter: dull green board, a brass pull, papers standing in it."""
    kit.block(x - 15, x + 15, y - 19, y + 19, z, z + 25, "T_Office:book2", 0.55, edge=0.5)
    if kit.detail < 2:
        kit.block(x - 16, x + 16, y - 20, y + 20, z + 25, z + 28, "T_Office:book2", 0.62, edge=0.4)
        kit.board((x, y - 19.4, z + 13), X, Z, -Y, (-1.2, 1.2), -4, 4, 1.4, "T_Office:brass", 0.62, segs=[0, 1], edge=0)
        kit.board((x, y - 19.4, z + 19.5), X, Z, -Y, (-2.6, 2.6), -7, 7, 0.3, "T_Office:page", 0.6, segs=[0, 1], edge=0)


def blind(kit, x, top, wide, drop):
    """A slatted blind on the wall y = 0, let down `drop` cm. Its cord and its foot rail."""
    kit.block(x - wide / 2 - 2, x + wide / 2 + 2, -7, 0, top + 6, top + 13, "T_Office:walnut", 0.55)
    if kit.detail == 2:
        kit.show("blind", [(x - wide / 2, -4, top + 6 - drop), (x + wide / 2, -4, top + 6 - drop), (x + wide / 2, -4, top + 6), (x - wide / 2, -4, top + 6)], -Y, 0.55); return
    n = int(drop / (4.4 if kit.detail == 0 else 9))
    for k in range(n):
        z = top + 4 - drop * k / n
        kit.board((x, -4, z), X, unit([0, -0.62, -0.78]), unit([0, -0.78, 0.62]), (-2.6, 2.6) if kit.detail == 0 else (-4.6, 4.6), -wide / 2, wide / 2, 0.3, "T_Office:page", 0.52, sides=False, ends=(False, False), segs=[0, 1], edge=0, back=True)
    kit.block(x - wide / 2, x + wide / 2, -5.4, -2.6, top + 1.5 - drop - 1, top + 3.5 - drop - 1, "T_Office:walnut", 0.55)
    if kit.detail == 0:
        for s in (-0.62, 0.62):
            kit.board((x + s * wide / 2, -7.0, 0), Z, X, -Y, (-0.9, 0.9), top + 2 - drop, top + 6, 0.2, "T_Office:book3", 0.55, sides=False, ends=(False, False), segs=[0, 1], edge=0)
        kit.rod((x + wide / 2 - 6, -6, top - drop - 34), (x + wide / 2 - 6, -6, top + 6), 0.25, 0.25, 3, "T_Office:page", 0.6, caps=(False, False))


def low_shelf(kit, x, wide, high, deep, mat="T_Office:walnut"):
    kit.block(x - wide / 2, x + wide / 2, -deep, 0, high - 3, high, mat, 0.6)
    for s in (-1, 1):
        kit.block(x + s * wide / 2 - 1.5, x + s * wide / 2 + 1.5, -deep, 0, 0, high - 3, mat, 0.48)
    if kit.detail < 2:
        kit.block(x - wide / 2, x + wide / 2, -deep + 1, 0, 34, 36.5, mat, 0.55)
    books(kit, x - wide / 2 + 3, x + wide / 2 - 3, -deep / 2, 2, 30, deep=22, fill_=0.86); books(kit, x - wide / 2 + 3, x + wide / 2 - 3, -deep / 2, 36.5, 28, deep=22, fill_=0.82)
    if high < 88:
        bundle(kit, x - wide * 0.24, -deep / 2, high, 9, 6, top="letter3", wide=22, deep=28)


def hooks(kit, x, z, wide, count=4):
    kit.board((x, 0, z), X, Z, -Y, (-5, 5), -wide / 2, wide / 2, 2.2, "T_Office:walnut", 0.55, segs=[0, 1])
    for u in np.linspace(-wide / 2 + 10, wide / 2 - 10, count) if kit.detail < 2 else ():
        kit.bend([(x + u, -2, z + 1), (x + u, -8, z - 1), (x + u, -10, z + 4)], 0.7, 5 if kit.detail == 0 else 3, "T_Office:brass", 0.6)


def dane_room(d):
    """The sheriff's office: limed boards, a wall of notices, long guns in a rack, a stove, and a cell behind bars on the left."""
    kit = County(d, 412); r = kit.r
    windows = [(-34, 70, 104, 218)]
    shell(kit, windows, "T_Planks", "T_Whitewash", floor_mat="T_Planks", trim="T_PaintDark")
    hx, hy = ROOM_X, ROOM_Y
    # The notices, on a boarded panel: three uneven rows, a few pinned over others, some lost.
    inner(kit, hx, hy, "back")
    kit.fill((60, -0.4, 0), Z, X, -Y, 112, 262, -204, 204, "T_Pine", step=21, thick=2.2, tilt=0.1, gap=0.5, sides=False, wander=0.05)
    if d < 2:
        for z in (110, 264):
            kit.board((60, 0, z), X, Z, -Y, (-4, 4), -210, 210, 4, "T_PaintDark", 0.54, segs=[0, 1])
        for x in (-206, 206):
            kit.board((60 + x, 0, 0), Z, X, -Y, (-4, 4), 106, 268, 4, "T_PaintDark", 0.52, segs=[0, 1])
    k = 0
    for row, z in enumerate((238, 187, 137)):
        x = -130 + r.uniform(0, 8)
        while x < 244:
            wide, high = r.uniform(27, 36), r.uniform(39, 47)
            if x + wide > 256:
                break
            if r.random() < 0.90 or d == 2:
                kit.push(0, (x + wide / 2, -2.9 - 0.25 * (k % 3), z + r.uniform(-4, 4)), pitch=r.uniform(-3.5, 3.5))
                curl = r.uniform(0.6, 2.4) if d == 0 else 0
                name = f"warrant{k * 3 % 8 + 1}"
                shade = 0.52 + r.normal(0, 0.09)
                if d == 0:  # The foot lifts from the wall.
                    kit.face([(-wide / 2, -curl, -high / 2), (wide / 2, -curl * 0.4, -high / 2), (wide / 2, -0.1, -high / 5), (-wide / 2, -0.1, -high / 5)], -Y, [(0, 0), (1, 0), (1, 0.3), (0, 0.3)], "T_Office!" + name, shade)
                    kit.face([(-wide / 2, -0.1, -high / 5), (wide / 2, -0.1, -high / 5), (wide / 2, -0.1, high / 2), (-wide / 2, -0.1, high / 2)], -Y, [(0, 0.3), (1, 0.3), (1, 1), (0, 1)], "T_Office!" + name, shade)
                    for s in (-1, 1):
                        kit.lathe((s * (wide / 2 - 2.2), -0.1, high / 2 - 2.2), [(0.7, 0), (0.5, 0.5), (0.01, 0.6)], 5, "T_Iron", 0.6, axis=-Y)
                else:
                    kit.show(name, [(-wide / 2, 0, -high / 2), (wide / 2, 0, -high / 2), (wide / 2, 0, high / 2), (-wide / 2, 0, high / 2)], -Y, shade)
                kit.pop()
            k += 1; x += wide + r.uniform(1.5, 6)
    cabinet(kit, 40, 200, 88, 44, drawers=True, mat="T_Planks")
    flat(kit, -26, -22, 88, 32, 26, 3 if d < 2 else 1, 6); bundle(kit, 22, -22, 88, 13, -5, top="warrant2", tied=True); bundle(kit, 92, -22, 88, 7, 8, top="letter2", tied=False)
    if d < 2:
        kit.block(156, 246, -34, 0, 42, 46, "T_Planks", 0.6, edge=0.6)  # A bench under the end of the notices.
        for x in (164, 238):
            kit.block(x - 2.5, x + 2.5, -30, -4, 0, 42, "T_Planks", 0.46)
    kit.pop()
    # The gun rack on the window wall, a chain through the guards.
    inner(kit, hx, hy, "right")
    gun_rack(kit, -152)
    if d < 2:
        for u in np.linspace(-70, 34, 8)[1:-1]:  # Its own window is barred as well.
            kit.rod((u, 6.5, 105), (u, 6.5, 217), 1.2, 1.2, (6, 4, 3)[d], "T_Iron", 0.5, caps=(False, False))
    kit.pop()
    # The stove, clear of the wall in the corner by the door, its pipe straight up through the ceiling.
    import props
    kit.push(90, (252, -196, 0)); kit.take(props.stove(d), {"blacked": "T_Office:blacked", "tin": "T_Office:steel"}); kit.pop()
    kit.lathe((252, -181, 90), [(7, 0), (7, 100), (7, ROOM_Z - 90)] if d == 0 else [(7, 0), (7, ROOM_Z - 90)], (12, 8, 5)[d], "T_Office:blacked", 0.48)
    if d < 2:
        kit.lathe((252, -181, ROOM_Z - 3), [(14, 0), (14, 2.5)], (12, 8)[d], "T_Office:blacked", 0.5); kit.lathe((252, -181, ROOM_Z - 3), [(0.01, 0), (14, 0.1)], (12, 8)[d], "T_Office:blacked", 0.4)
        kit.block(208, 300, -244, -148, 0, 2.2, "T_Office:steel", 0.4)  # A tin sheet under it.
    inner(kit, hx, hy, "front")
    hooks(kit, 176, 172, 110)
    kit.pop()
    cell_front(kit, -212)
    return kit.settle()


def gun_rack(kit, x):
    """Four long guns upright in a plank rack against y = 0."""
    d = kit.detail
    kit.block(x - 62, x + 62, -26, 0, 26, 38, "T_Planks", 0.5, edge=0.6)
    kit.board((x, 0, 0), X, Z, -Y, (38, 176), -60, 60, 2.4, "T_Office:walnut", 0.34, segs=[0, 1])
    kit.block(x - 62, x + 62, -11, 0, 140, 147, "T_Planks", 0.58, edge=0.6)
    for k, u in enumerate((-42, -14, 14, 42)):
        kit.push(90, (x + u - 3, -13, 38), roll=-2.0)  # Side on, so each reads as what it is.
        butt = "T_Office:walnut"
        n = (8, 5, 3)[d]
        if d < 2:
            kit.beam((0, -1.5, 0), (0, 0.6, 24), 3.6, 12, butt, up=Y, shade=0.55, edge=0.8); kit.beam((0, 0.6, 23), (0, 2.4, 40), 3.2, 5.5, butt, up=Y, shade=0.55, edge=0.6)
            kit.beam((0, 2.4, 38), (0, 2.4, 56), 3.4, 5.8, "T_Office:steel", up=Y, shade=0.44, edge=0.5)
            kit.beam((0, 1.6, 55), (0, 1.6, 82), 3.4, 4.2, butt, up=Y, shade=0.55, edge=0.6)
            kit.bend([(0, -0.6, 40), (0, -5.4, 43), (0, -5.0, 49), (0, -0.4, 51)], 0.45, 5 if d == 0 else 3, "T_Office:steel", 0.5)
        else:
            kit.beam((0, 0, 0), (0, 2, 60), 3.5, 8, butt, up=Y, shade=0.5)
        kit.rod((0, 3.0, 54), (0, 3.0, 130 - 6 * (k % 2)), 1.25, 1.1, n, "T_Office:steel", 0.5, caps=(False, True))
        kit.pop()
    if d == 0:  # Chained.
        for a in np.linspace(-58, 58, 21):
            s = 1.8 * np.sin(a * 0.11)
            kit.lathe((x + a, -20.5, 82 + s), [(1.5, -0.5), (2.0, 0), (1.5, 0.5)], 6, "T_Office:steel", 0.6, axis=Y if int(a) % 2 else Z)
        kit.block(x + 57, x + 63, -24, -19, 74, 82, "T_Office:brass", 0.6)
    elif d == 1:
        kit.rod((x - 60, -20.5, 82), (x + 60, -20.5, 82), 1.0, 1.0, 4, "T_Office:steel", 0.55)


def cell_front(kit, x):
    """Iron bars from floor to ceiling at x, with a gate in the middle; behind them a cot and a bucket."""
    d = kit.detail
    n = (6, 4, 3)[d]
    hy, top = ROOM_Y, ROOM_Z
    for z in (4, 104, 212, top - 6):
        kit.beam((x, -hy, z), (x, hy, z), 5, 5 if z in (4, top - 6) else 3.4, "T_Iron", shade=0.55, ends=(False, False), edge=0.5)
    step = 12 if d == 0 else 17 if d == 1 else 32
    for y in np.arange(-hy + step / 2, hy, step):
        if abs(y) > 48:
            kit.rod((x, y, 4), (x, y, top - 6), 1.45, 1.45, n, "T_Iron", 0.56, caps=(False, False))
    for y in (-46, 46):
        kit.block(x - 3, x + 3, y - 3, y + 3, 0, top - 4, "T_Iron", 0.58, edge=0.5)
    # The gate stands shut, a hand's width proud.
    g = x + 3.6
    for z in (10, 104, 206):
        kit.beam((g, -42, z), (g, 42, z), 2.2, 5, "T_Iron", shade=0.62, edge=0.4)
    for y in np.linspace(-41, 41, (8, 6, 4)[d]):
        kit.rod((g, y, 8), (g, y, 208), 1.45, 1.45, n, "T_Iron", 0.62, caps=(False, False))
    if d < 2:
        kit.block(g - 1, g + 3.4, 26, 48, 94, 116, "T_Iron", 0.66, edge=0.6)
        kit.lathe((g + 3.4, 34, 105), [(3.4, 0), (3.4, 0.5), (2.6, 0.7)], 10, "T_Office:brass", 0.6, axis=X); kit.block(g + 4.0, g + 4.3, 33.2, 34.8, 101, 107, "T_TarPaper", 0.0)
        for z in (40, 176):
            kit.rod((g, -45, z - 5), (g, -45, z + 5), 2.0, 2.0, 7, "T_Iron", 0.66)
        # The cot, chained up from the wall, with a grey blanket.
        kit.block(-ROOM_X + 1, -ROOM_X + 66, 62, 252, 40, 45, "T_Planks", 0.5, edge=0.6)
        kit.block(-ROOM_X + 3, -ROOM_X + 64, 66, 250, 45, 51, "T_Office:canvas", 0.34, edge=1.0)
        kit.block(-ROOM_X + 2, -ROOM_X + 66, 64, 178, 51, 54, "T_Office:blanket", 0.5, edge=1.0); kit.block(-ROOM_X + 64.5, -ROOM_X + 67.5, 64, 178, 30, 54, "T_Office:blanket", 0.46, edge=0.5)
        kit.lathe((-ROOM_X + 32, 214, 56), [(0.01, -20), (7, -18), (8, 0), (7, 18), (0.01, 20)], 8 if d == 0 else 5, "T_Office:blanket", 0.6, axis=X)
        for y in (72, 242):
            kit.rod((-ROOM_X + 64, y, 44), (-ROOM_X + 1, y, 110), 0.7, 0.7, 4, "T_Iron", 0.6, caps=(False, False)); kit.block(-ROOM_X + 58, -ROOM_X + 63, y - 2.5, y + 2.5, 0, 40, "T_Planks", 0.4)
        kit.lathe((-ROOM_X + 34, -212, 0), [(12, 0), (15, 28), (13.8, 28), (11.6, 3)], 14 if d == 0 else 8, "T_Office:steel", [0.4, 0.6, 0.56, 0.2], caps=(True, True))


# --- output ------------------------------------------------------------------------------------------------------------------

PIECES = {}


def piece(name, maker, origin, note, size, **how):
    PIECES[name] = (maker, {"origin": origin, "size": size, "replaces": "nothing: new", "note": note}, how)


GROUND = "middle of the footprint, ground level; front is -y"
STREET = "door opening's foot is at z 22, level with SM_Boardwalk"
piece("SM_LawOffice", law_office, GROUND, STREET + "; the sign board is blank, 470 x 48, middle at (0, -311, 344)", [760, 620, 760])
piece("SM_SheriffOffice", sheriff_office, GROUND, STREET + "; the board over the door is blank", [760, 620, 480])
piece("SM_SeatShopA", seat_shop_a, GROUND, STREET + "; its canvas awning comes 132 out over the walk, lowest edge at 245", [700, 600, 562])
piece("SM_SeatShopB", seat_shop_b, GROUND, STREET + "; its door is at x 223", [700, 600, 686])
piece("SM_Courthouse", courthouse, GROUND, "porch floor and doors at z 84; steps run out to y -630", [1600, 1000, 1100])
piece("SM_Boardwalk", boardwalk, "middle, ground level; tiles along x every 800", "top at 22", [800, 220, 22], reach=90.0)
piece("SM_RentedCottage", rented_cottage, GROUND, "porch floor and door at z 20, the door in the middle at y -120; the porch is 142 deep", [680, 560, 420])
ROOM = "middle of the room, floor level; the doorway is in the -y wall"
piece("SM_PikeRoom", pike_room, ROOM, "inside 620 x 520 x 290; walls 16 thick; doorway 100 x 210; windows in the +x wall at y -113 and 113, z 92 to 226", [652, 552, 304], ground=False, reach=150.0, dark=0.30)
piece("SM_DaneRoom", dane_room, ROOM, "inside 620 x 520 x 290; walls 16 thick; doorway 100 x 210; window in the +x wall at y 18, z 104 to 218; bars at x -212", [652, 552, 304], ground=False, reach=150.0, dark=0.30)


def build(names):
    entries = []
    for name in names:
        maker, entry, how = PIECES[name]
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
            # A window seen from inside is a light, not a wall: nothing shades it.
            for k, (pts, ns, uv, mat, sh) in enumerate(kit.faces):
                if mat == "T_Office" and any(CELLS.index(c) == int(uv[:, 0].mean() * 8) + 8 * int(uv[:, 1].mean() * 4) for c in ("day1", "day2")):
                    lit[k] = [1.0] * len(pts); kit.faces[k] = (pts, ns, uv, mat, np.full(len(pts), 1.0))
            missing = set(mats) - {f[3] for f in kit.faces}
            middle = np.mean([f[0].mean(axis=0) for f in kit.faces], axis=0)
            for mat in missing:  # Every level keeps the same surfaces in the same order: a speck, out of sight under the floor.
                kit.face([(middle[0], middle[1], 0.2), (middle[0] + 0.5, middle[1], 0.2), (middle[0], middle[1] + 0.5, 0.2)], -Z, [(0, 0), (0.01, 0), (0, 0.01)], mat, 0.3); lit.append([0.3] * 3)
            count, low, high = b.write(name, d, kit, lit, mats)
            counts.append(count)
            if d == 0:
                least, most = low, high
        print("built", name, counts, "triangles", np.round(least, 1), "to", np.round(most, 1), mats, flush=True)
        entries.append({"mesh": name, "kind": "static", "surface": "tiled", "materials": mats, **entry, "min": [round(float(v), 1) for v in least], "max": [round(float(v), 1) for v in most], "triangles": counts})
    b.record("county", entries)


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not wanted or "textures" in wanted:
        paint_textures()
    elif [w for w in wanted if w.startswith("T_")]:
        paint_textures([w for w in wanted if w.startswith("T_")])
    build([n for n in PIECES if not wanted or n in wanted])
