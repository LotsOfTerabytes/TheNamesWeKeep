"""The rooms of the last chapters: courtroom, cell, receiver's office, clerk's room, print shop. Closed shells, as SM_PikeRoom is.

blender -b --factory-startup -P art/blender/rooms.py -- [textures | T_Name | SM_Name ...]      (nothing named: everything)

Origin: the middle of the floor. The doorway, 100 x 210, is an opening in the middle of the -y wall; its door and what is behind it are the
game's. Windows are painted daylight, so nothing outside has to exist. Furniture that is used is apart (things.py); what is here stands
against the walls. No lettering: papers and clocks carry marks that only suggest it. The look is a proposal, waiting for the owner.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings as b
import county
import props
import rail
from buildings import X, Y, Z, unit, ramp, streaks, four_walls
from county import bookcase, books, bundle, cabinet, file_box, flat, hooks, inner, low_shelf, pigeonholes
from rail import Yard, PI2

for name in ("T_PaintCream", "T_PaintSage", "T_PaintStraw", "T_PaintBlue"):
    b.STRIPS[name] = ("u", [(k / 8, (k + 1) / 8) for k in range(8)])

CELLS = ["day3", "day4", "day5", "daysky", "dusk", "clock", "proof1", "proof2",
         "front", "handbill", "ream", "inktin", "ghost", "felt", "lime", "slate"]
rail.SHEETS["T_Rooms"] = (CELLS, 4, 4)


# --- paints ----------------------------------------------------------------------------------------------------------------

def rooms_sheet():
    from county import marks
    n = 256; s = (n, n)
    y, x = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij")
    soft = lambda k: 0.10 * paint.noise(s, 6, k) + 0.05 * paint.noise(s, 24, k + 1)
    mix = lambda v, stops, size=4: paint.brush(ramp(v, stops), size)
    page = [(166, 154, 130), (196, 185, 160), (214, 205, 182), (228, 220, 200)]
    ink_ = np.array([50, 44, 40]) / 255.0
    c = {}
    up = y / n
    def over(sky, shape_, colour, much=0.7):
        far = paint.smooth(3, -3, y - shape_)[:, :, None] * much
        return sky * (1 - far) + colour * far
    # Winter from the courtroom: flat pale sky, snow on a roof line, a bare tree.
    sky = ramp(0.40 + 0.5 * up + 0.05 * paint.noise(s, 4, 1), [(168, 180, 188), (196, 208, 214), (216, 225, 228), (232, 236, 234)])
    roofs = np.interp(x[0], [0, 70, 71, 150, 200, 256], [44, 44, 66, 66, 40, 40])[None, :]
    sky = over(sky, roofs + 6, np.array([232, 236, 238]) / 255, 0.8); sky = over(sky, roofs, ramp(0.5 + 0.2 * paint.noise(s, 7, 3), [(120, 128, 134), (142, 148, 150), (164, 166, 164)]), 0.7)
    r = np.random.default_rng(5); tree = np.zeros(s, dtype=np.float32)
    def limb(px, py, way, long, thick):
        qx, qy = px + np.cos(way) * long, py + np.sin(way) * long
        t = np.clip(((x - px) * (qx - px) + (y - py) * (qy - py)) / max(long * long, 1), 0, 1)
        d = np.hypot(x - px - t * (qx - px), y - py - t * (qy - py)); np.maximum(tree, paint.smooth(thick + 0.8, thick - 0.4, d), out=tree)
        if long > 12:
            for f in (-1, 1):
                limb(qx, qy, way + f * r.uniform(0.25, 0.55), long * r.uniform(0.62, 0.8), thick * 0.66)
    limb(196, 30, 1.65, 52, 3.4)
    c["day3"] = paint.brush(sky * (1 - 0.34 * tree[:, :, None]) + np.array([92, 92, 94]) / 255 * 0.34 * tree[:, :, None], 3)
    c["day4"] = mix(0.35 + 0.45 * up + 0.10 * paint.noise(s, 4, 11), [(170, 184, 194), (198, 210, 216), (220, 228, 228), (236, 238, 232)], 6)
    # Mercy from the print shop: morning, a far hill, a near one with pines.
    sky = ramp(0.35 + 0.6 * up + 0.04 * paint.noise(s, 4, 13), [(196, 212, 218), (200, 218, 228), (184, 210, 228), (170, 202, 226)])
    hill = 84 + 20 * np.sin(x / 38 + 0.6) + 8 * np.sin(x / 13); near = 50 + 12 * np.sin(x / 50 + 3) + 5 * np.abs(((x / 9) % 2) - 1) * 2.4
    sky = over(sky, hill, np.array([146, 164, 172]) / 255, 0.75); sky = over(sky, near, ramp(0.5 + 0.2 * paint.noise(s, 12, 15), [(96, 112, 88), (122, 134, 100), (158, 158, 118)]), 0.8)
    c["day5"] = paint.brush(sky, 5)
    c["daysky"] = mix(0.5 + 0.16 * paint.noise(s, 3, 17) + 0.05 * paint.noise(s, 12, 18), [(178, 204, 224), (200, 218, 230), (224, 232, 234), (240, 241, 236)], 7)
    c["dusk"] = paint.brush(over(ramp(0.30 + 0.35 * (1 - up) + 0.05 * paint.noise(s, 4, 19), [(18, 24, 34), (28, 38, 52), (44, 58, 74), (66, 82, 96)]), roofs + 30, np.array([14, 17, 22]) / 255, 0.85), 4)
    # A clock without figures: twelve strokes, two hands, at twenty past ten.
    d = np.hypot(x - 128, y - 128); a = np.arctan2(y - 128, x - 128)
    face = ramp(0.68 + soft(21) * 0.5 - 0.2 * paint.smooth(100, 122, d), page); ink = np.zeros(s, dtype=np.float32)
    ink[(np.abs(np.sin(a * 6)) < 0.13) & (d > 84) & (d < 104)] = 0.9; ink[(d > 112) & (d < 116)] = 0.7
    for way, long, thick in ((np.radians(90 - 310), 56, 4.2), (np.radians(90 - 120), 84, 3.0)):
        side = np.abs((x - 128) * np.sin(way) - (y - 128) * np.cos(way)); fore = (x - 128) * np.cos(way) + (y - 128) * np.sin(way)
        ink[(side < thick * (1 - np.clip(fore, 0, long) / long * 0.6)) & (fore > -14) & (fore < long)] = 0.95
    ink[d < 7] = 0.95
    c["clock"] = paint.brush(face * (1 - ink[:, :, None]) + ink_ * ink[:, :, None], 2)
    def sheet(seed, columns, head, picture=False, notes=False, tint=0.0):
        r = np.random.default_rng(seed); ink = np.zeros(s, dtype=np.float32)
        paper = ramp(0.66 + tint + soft(seed) * 0.6, page)
        top = 236
        for k, high in enumerate(head):
            marks(r, ink, 26 + 14 * k, 230 - 14 * k, top - high, high, 0.95, 0.6); top -= high + 8
        ink[top:top + 2, 20:236] = 0.7; top -= 8
        wide = 212 / columns
        for col in range(columns):
            x0 = 22 + wide * col
            for row in range(int((top - 16) / 6.4)):
                yy = top - 6 - row * 6.4
                if picture and col == 1 and 0.3 < row / ((top - 16) / 6.4) < 0.72:
                    continue
                marks(r, ink, x0, x0 + wide - 7 if r.random() > 0.15 else x0 + wide * 0.5, yy, 2.6, 0.6)
            if col:
                ink[16:top, int(x0 - 4)] = 0.4
        if picture:
            q = int(16 + (top - 16) * 0.32), int(16 + (top - 16) * 0.68); ink[q[0]:q[1], int(24 + wide):int(20 + 2 * wide)] = np.clip(0.30 + 0.12 * paint.noise(s, 20, seed + 2)[q[0]:q[1], int(24 + wide):int(20 + 2 * wide)], 0, 1)
        out = paper * (1 - 0.82 * ink[:, :, None]) + ink_ * 0.82 * ink[:, :, None]
        if notes:  # Somebody has gone over it in pencil.
            m = np.zeros(s, dtype=np.float32)
            for yy, x0, x1 in ((168, 30, 92), (120, 128, 190), (76, 40, 120)):
                m = np.maximum(m, paint.smooth(2.2, 0.8, np.abs(y - yy - 2.0 * np.sin(x / 7))) * (x > x0) * (x < x1))
            m = np.maximum(m, paint.smooth(2.4, 1.0, np.abs(np.hypot((x - 170) / 1.6, y - 74) - 18)))
            out = out * (1 - 0.6 * m[:, :, None]) + np.array([96, 98, 108]) / 255 * 0.6 * m[:, :, None]
        return paint.brush(out, 2)
    c["proof1"] = sheet(31, 2, (12,), notes=True); c["proof2"] = sheet(37, 1, (16, 8), notes=False, tint=0.05); c["front"] = sheet(41, 4, (26, 9), picture=True); c["handbill"] = sheet(47, 1, (30, 20, 12), tint=-0.05)
    lines = 0.12 * np.sin(y * 1.9 + 2 * paint.noise(s, 5, 51)) - 0.35 * (np.abs(y % 64 - 2) < 2)
    c["ream"] = mix(0.60 + lines + soft(53) * 0.5, page, 2)
    c["inktin"] = mix(0.45 + soft(55) + 0.10 * paint.smooth(0.3, 0.0, np.abs(x / n - 0.35)), [(38, 38, 40), (60, 59, 60), (88, 86, 84), (128, 124, 116)])
    lab = ((np.abs(y - 128) < 44))[:, :, None]; c["inktin"] = np.where(lab, mix(0.6 + soft(57), page), c["inktin"])
    c["ghost"] = mix(0.74 + soft(59) * 0.7 - 0.25 * paint.smooth(12, 0, np.minimum(np.minimum(x, n - x), np.minimum(y, n - y))), [(142, 138, 125), (172, 168, 153), (196, 191, 176), (216, 211, 196)], 5)
    c["felt"] = mix(0.5 + soft(61), [(44, 56, 62), (62, 76, 82), (84, 98, 102)])
    c["lime"] = mix(0.6 + soft(63), [(150, 150, 144), (180, 180, 172), (204, 203, 194), (222, 220, 210)])
    c["slate"] = mix(0.45 + soft(65), [(36, 42, 38), (47, 54, 50), (62, 70, 65), (92, 100, 94)])
    out = np.zeros((n * 4, n * 4, 3), dtype=np.float32)
    for k, name in enumerate(CELLS):
        out[(k // 4) * n:(k // 4 + 1) * n, (k % 4) * n:(k % 4 + 1) * n] = c[name]
    paint.save("T_Rooms", out)


BARE = [(82, 72, 63), (117, 104, 90), (146, 132, 115), (172, 158, 139)]


def paint_textures(only=None):
    n = 1024
    want = lambda name: not only or name in only
    if want("T_Rooms"):
        rooms_sheet()
    if want("T_PaintCream"):  # Proper oil paint, 1910: a warm white.
        county.coat_of(501, [(166, 158, 138), (198, 190, 168), (218, 211, 190), (232, 227, 209)], BARE, 2.3, "T_PaintCream", 0.5)
    if want("T_PaintSage"):  # Mercy's green: grass at the end of summer.
        county.coat_of(541, [(74, 86, 66), (96, 108, 82), (118, 129, 99), (142, 151, 121)], BARE, 2.1, "T_PaintSage", 0.6)
    if want("T_PaintStraw"):  # Rosa's yellow.
        county.coat_of(581, [(148, 130, 92), (178, 159, 116), (202, 184, 141), (220, 205, 167)], BARE, 2.0, "T_PaintStraw", 0.6)
    if want("T_PaintBlue"):  # Milk paint, a washed blue. Nothing like the company's.
        county.coat_of(621, [(92, 112, 124), (118, 139, 149), (142, 162, 168), (168, 184, 186)], BARE, 1.8, "T_PaintBlue", 0.6)
    if want("T_LimeBrick"):  # The jail: brick limewashed every spring for thirty years.
        brick = paint.load(os.path.join(paint.OUT, "T_Brick.png"))
        coat = paint.palette(brick, [(146, 147, 141), (176, 177, 170), (194, 194, 186), (207, 206, 197), (217, 216, 206)], keep=0.05, contrast=0.9)
        worn = paint.smooth(1.5, 2.3, paint.noise((n, n), 12, 661) + 0.6 * paint.noise((n, n), 44, 662))[:, :, None] * 0.6
        damp = 1 - 0.07 * paint.smooth(0.2, 1.6, paint.noise((n, n), 5, 663))[:, :, None]
        under = paint.palette(brick, [(112, 104, 97), (142, 131, 121), (164, 152, 140), (182, 171, 158)], keep=0.12)  # Where it has flaked: a dusty warm grey. Anything redder reads as blood.
        paint.save("T_LimeBrick", paint.brush((coat * (1 - worn) + under * worn) * damp, 4))
    if want("T_Flags"):  # Stone floor, laid in courses, worn in the middle of each.
        r = np.random.default_rng(671); y, x = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij")
        value = np.zeros((n, n), dtype=np.float32); gap = np.zeros((n, n), dtype=np.float32); warm = np.zeros((n, n), dtype=np.float32)
        for row in range(4):
            cuts = np.array([0, 0.3, 0.62, 1.0]) + np.append(r.uniform(-0.06, 0.06, 3), 0); cuts[0] = 0; shift = r.random()
            u = (x / n + shift) % 1.0; own = (y // 256) == row
            k = np.clip(np.searchsorted(cuts, u.ravel(), side="right").reshape(u.shape) - 1, 0, 2)
            side = np.minimum(u - cuts[k], cuts[k + 1] - u) * n; edge = np.minimum(side, np.minimum(y % 256, 256 - y % 256))
            tone = r.normal(0, 0.08, 3); value = np.where(own, 0.5 + tone[k], value); gap = np.where(own, edge, gap); warm = np.where(own, r.random(3)[k], warm)
        value += 0.07 * paint.noise((n, n), 14, 672) + 0.05 * paint.noise((n, n), 50, 673) + 0.08 * paint.smooth(10, 60, gap)
        colour = ramp(value, [(62, 60, 58), (94, 91, 87), (124, 120, 113), (152, 147, 137)]) * (1 + (warm[:, :, None] - 0.5) * np.array([0.08, 0.02, -0.06]))
        colour = paint.brush(colour, 6) * (0.42 + 0.58 * paint.smooth(1.5, 6, gap + 1.5 * paint.noise((n, n), 40, 674)))[:, :, None]
        paint.save("T_Flags", colour)


# --- the shell ---------------------------------------------------------------------------------------------------------------

OPENING = (-50, 50, 0, 210)


def shell(kit, hx, hy, top, windows=None, lower=None, upper="T_Plaster", dado=96, floor_mat="T_Planks", trim="T_PaintDark", ceiling="T_Plaster",
          thick=16.0, panes="day1", glazing=(2, 2), skylight=None, step=15, upper_step=22, base=15, crown=9, frame=10, door_mat=None, floor_step=17):
    """Floor, ceiling and four walls, inside faces at +-hx and +-hy. windows: {wall: [(a, b, z0, z1)]}, a and b along the wall in the room's
    own axes (x for front and back, y for the sides). skylight: (x0, x1, y0, y1)."""
    d = kit.detail; windows = windows or {}
    stone = floor_mat == "T_Flags"
    if stone:
        kit.panel((0, 0, 0), Y, X, Z, -hy - 2, hy + 2, -hx - 2, hx + 2, floor_mat, 0.5)
    else:
        kit.fill((0, 0, -0.75), Y, X, Z, -hy - 2, hy + 2, -hx - 2, hx + 2, floor_mat, step=floor_step, thick=0.75, joint=300, tilt=0.0, gap=0.7, sides=False, wander=0.07)
    kit.panel((0, 0, -0.8), Y, X, Z, -hy - thick, hy + thick, -hx - thick, hx + thick, "T_Planks", 0.02)
    hole = [(skylight[2], skylight[3], skylight[0], skylight[1])] if skylight else []
    if ceiling == "T_LimeBrick":
        kit.panel((0, 0, top), X, Y, -Z, -hx, hx, -hy, hy, "T_Plaster", 0.40)
    else:
        kit.fill((0, 0, top + 1.5), Y, X, -Z, -hy - 2, hy + 2, -hx - 2, hx + 2, ceiling, step=26, thick=1.5, joint=330, tilt=0.05, gap=0.4, sides=False, wander=0.04, holes=hole)
        kit.fill((0, 0, top + 1.6), Y, X, -Z, -hy, hy, -hx, hx, "T_Planks", thick=0, flat=True, shade=0.05, holes=hole)
    kit.panel((0, 0, top + (46 if skylight else 14)), Y, X, Z, -hy - thick, hy + thick, -hx - thick, hx + thick, "T_TarPaper", 0.4)
    if skylight:
        x0, x1, y0, y1 = skylight; high = 34.0
        for p, U, m, a, c in (((x0, 0, 0), Y, X, y0, y1), ((x1, 0, 0), Y, -X, y0, y1), ((0, y0, 0), X, Y, x0, x1), ((0, y1, 0), X, -Y, x0, x1)):
            kit.panel(p, U, Z, m, a, c, top - 1, top + high, "T_PaintCream", 0.66)
        nx = max(1, round((x1 - x0) / 90))
        for k in range(nx):
            a, c = x0 + (x1 - x0) * k / nx, x0 + (x1 - x0) * (k + 1) / nx
            kit.show("daysky", [(a, y0, top + high), (c, y0, top + high), (c, y1, top + high), (a, y1, top + high)], -Z, 0.9, "T_Rooms")
            if k and d < 2:
                kit.block(a - 2, a + 2, y0, y1, top + high - 7, top + high, "T_PaintCream", 0.5)
        if d < 2:
            m = (y0 + y1) / 2; kit.block(x0, x1, m - 1.6, m + 1.6, top + high - 5, top + high, "T_PaintCream", 0.5)
            for a, c, e, f in ((x0 - 9, x0, y0 - 9, y1 + 9), (x1, x1 + 9, y0 - 9, y1 + 9), (x0, x1, y0 - 9, y0), (x0, x1, y1, y1 + 9)):
                kit.block(a, c, e, f, top - 2.4, top + 1, trim, 0.52)

    flip = {"front": 1, "back": -1, "right": 1, "left": -1}
    def wall(name, half):  # y = 0 is the inside face; the room is at +y.
        s = flip[name]
        lights = [(min(s * a, s * c), max(s * a, s * c), z0, z1) for a, c, z0, z1 in windows.get(name, [])]
        holes = ([OPENING] if name == "front" else []) + lights
        out = half + thick
        kit.push(0, (0, -thick, 0)); kit.fill((0, 0, 0), X, Z, -Y, -out, out, -1, top + (46 if skylight else 14), "T_Planks", holes=holes, thick=0, flat=True, shade=0.42); kit.pop()
        low = dado if lower else 0
        if lower:
            cut = [(a, q, c, min(e, dado)) for a, q, c, e in holes if c < dado]
            kit.fill((0, -2.2, 0), X, Z, Y, -half - 2.4, half + 2.4, 0, dado, lower, step=step, thick=2.2, holes=cut, backing="T_TarPaper" if d == 0 else None, tilt=0.1, gap=0.5, wander=0.05, sides=False)
        cut = [(a, q, max(c, low), e) for a, q, c, e in holes if e > low]
        if upper in ("T_Plaster", "T_LimeBrick"):
            kit.fill((0, 0, 0), X, Z, Y, -half - 2.4, half + 2.4, low, top, upper, holes=cut, thick=0, flat=True, levels=(low + 40, top - 40))
        else:
            kit.fill((0, -2.2, 0), Z, X, Y, low, top, -half - 2.4, half + 2.4, upper, step=upper_step, thick=2.2, joint=320, holes=[(c, e, a, q) for a, q, c, e in cut], backing="T_TarPaper" if d == 0 else None, tilt=0.15, gap=0.5, wander=0.06, sides=False)
        gaps = [(-half, -50 - frame - 2), (50 + frame + 2, half)] if name == "front" else [(-half, half)]
        if base:
            for a, q in gaps:
                kit.board((0, 0, 0), X, Z, Y, (0, base), a, q, 1.8, trim, 0.46, ends=(False, False), segs=[0, 1])
        if lower:  # The cap along the wainscot, broken where an opening comes below it.
            stops = [-half, *[v for a, q, c, e in sorted(holes) if c < dado + 6 for v in (a - frame, q + frame)], half]
            for a, q in zip(stops[::2], stops[1::2]):
                kit.board((0, 0, 0), X, Z, Y, (dado - 2, dado + 5), a, q, 3.0, trim, 0.58, ends=(False, False), segs=[0, 1])
        if crown:
            kit.board((0, 0, 0), X, Z, Y, (top - crown, top), -half, half, 4.0, trim, 0.52, ends=(False, False), segs=[0, 1])
            if crown > 12 and d < 2:
                kit.board((0, 4, 0), X, Z, Y, (top - crown * 0.55, top), -half, half, 5.0, trim, 0.58, ends=(False, False), segs=[0, 1])
        for i, (a, q, c, e) in enumerate(holes):
            is_door = c == 0; m_ = door_mat if is_door and door_mat else trim
            for u, m in ((a, X), (q, -X)):
                kit.panel((u, 0, 0), Y, Z, m, -thick, 0, c, e, m_, 0.44)
            kit.panel((0, 0, e), X, Y, -Z, a, q, -thick, 0, m_, 0.38)
            if frame:
                for u0, u1 in ((a - frame, a), (q, q + frame)):
                    kit.board((0, 0, 0), Z, X, Y, (u0, u1), c, e, 2.8, m_, 0.52, segs=[0, 1])
                kit.board((0, 0, e), X, Z, Y, (0, frame + 3), a - frame - 3, q + frame + 3, 3.6, m_, 0.58, segs=[0, 1])
            if is_door:
                continue
            kit.panel((0, 0, c), X, Y, Z, a, q, -thick, 0, trim, 0.62)
            if frame:
                kit.board((0, 0, c), X, Z, Y, (-5, 0), a - frame - 4, q + frame + 4, 8, trim, 0.62, segs=[0, 1])
            pane = panes if isinstance(panes, str) else panes[(i + len(name)) % len(panes)]
            back = -thick * 0.62
            kit.show(pane, [(a, back, c), (q, back, c), (q, back, e), (a, back, e)], Y, 0.62, "T_Rooms" if pane in CELLS else "T_Office")
            if d < 2 and glazing:
                nx, nz = glazing; bars = [c + (e - c) * k / nz for k in range(1, nz)]; ups = [a + (q - a) * k / nx for k in range(1, nx)]
                for z0, z1 in [(c, c + 5), (e - 5, e)] + [(v - (2.5 if k == nz // 2 - 1 else 1.5), v + (2.5 if k == nz // 2 - 1 else 1.5)) for k, v in enumerate(bars)]:
                    kit.board((0, back, 0), X, Z, Y, (z0, z1), a, q, 3.4, trim, 0.5, segs=[0, 1], edge=0, ends=(False, False))
                for u0, u1 in [(a, a + 5), (q - 5, q)] + [(v - 1.6, v + 1.6) for v in ups]:
                    kit.board((0, back, 0), Z, X, Y, (u0, u1), c, e, 3.0, trim, 0.52, segs=[0, 1], edge=0, ends=(False, False))
    four_walls(kit, hx, hy, 0, top, wall)


def pipe(kit, x, y, low, top, radius=7.0):
    """A stove's pipe, from the collar of SM_StoveSmall up through the ceiling."""
    d = kit.detail; n = (12, 8, 5)[d]; mat = "T_Office:blacked"
    kit.lathe((x, y, low), [(radius, 0), (radius, (top - low) * 0.5), (radius, top - low)] if d == 0 else [(radius, 0), (radius, top - low)], n, mat, 0.48)
    if d < 2:
        for z in np.arange(low + 52, top - 20, 72):
            kit.lathe((x, y, z), [(radius, 0), (radius + 0.8, 0.6), (radius + 0.8, 1.6), (radius, 2.2)], n, mat, 0.6)
        kit.lathe((x, y, top - 3), [(0.01, 0.1), (radius * 2, 0), (radius * 2, 2.5)], n, mat, 0.45)


def hung_lamp(kit, x, y, top):
    d = kit.detail
    kit.push(0, (x, y, top - 86)); wear = {"brass": "T_Office:brass", "tin": "T_Office:steel", "cream": "T_Office:page", "glass": "T_Office:page"}
    kit.take(props.hanging_lamp(d), wear); kit.take(props.hanging_lamp_glass(d), wear); kit.pop()


def clock(kit, x, z, big=19):
    """A round wall clock on y = 0."""
    n = (24, 12, 8)[kit.detail]
    kit.lathe((x, 0, z), [(big + 5, 0), (big + 5, 5), (big + 3.4, 7), (big, 6.4), (big, 4.6)] if kit.detail < 2 else [(big + 4, 0), (big, 6)], n, "T_Office:walnut", [0.4, 0.55, 0.68, 0.5, 0.3] if kit.detail < 2 else 0.5, axis=-Y)
    ring = [PI2 * k / n for k in range(n)]
    kit.face([(x + np.cos(t) * big, -4.8, z + np.sin(t) * big) for t in ring], -Y, [(0.5 + 0.47 * np.cos(t), 0.5 + 0.47 * np.sin(t)) for t in ring], "T_Rooms!clock", 0.6)


def picture(kit, x, z, wide, high, name, mat="T_Office:walnut", sheet="T_Office"):
    kit.show(name, [(x - wide / 2, -1.6, z - high / 2), (x + wide / 2, -1.6, z - high / 2), (x + wide / 2, -1.6, z + high / 2), (x - wide / 2, -1.6, z + high / 2)], -Y, 0.55, sheet)
    if kit.detail < 2 and mat:
        for s in (-1, 1):
            kit.board((x, -0.2, z), X, Z, -Y, (s * high / 2 - 2, s * high / 2 + 2), -wide / 2 - 2, wide / 2 + 2, 2.8, mat, 0.56, segs=[0, 1], edge=0)
            kit.board((x, -0.2, z), Z, X, -Y, (s * wide / 2 - 2, s * wide / 2 + 2), -high / 2, high / 2, 2.8, mat, 0.52, segs=[0, 1], edge=0)


def pinned(kit, x, z, wide, high, name, sheet="T_Rooms", turn=0.0, off=0.3):
    """A sheet held by a pin at its head."""
    kit.push(0, (x, -off, z), pitch=turn)
    kit.show(name, [(-wide / 2, 0, -high / 2), (wide / 2, 0, -high / 2), (wide / 2, 0, high / 2), (-wide / 2, 0, high / 2)], -Y, 0.54 + kit.r.normal(0, 0.04), sheet)
    if kit.detail == 0:
        kit.lathe((0, 0, high / 2 - 2), [(0.7, 0), (0.5, 0.5), (0.01, 0.6)], 5, "T_Office:steel", 0.6, axis=-Y)
    kit.pop()


def door_shut(kit, x, wide=92, high=208, mat="T_Office:walnut", trim="T_Office:walnut"):
    """Another door, shut, in the wall y = 0 seen from -y: to chambers, to the back."""
    d = kit.detail
    kit.block(x - wide / 2 - 12, x - wide / 2, -4.4, 0, 0, high, trim, 0.54); kit.block(x + wide / 2, x + wide / 2 + 12, -4.4, 0, 0, high, trim, 0.54); kit.block(x - wide / 2 - 15, x + wide / 2 + 15, -5.4, 0, high, high + 14, trim, 0.6)
    kit.panel((0, -0.6, 0), X, Z, -Y, x - wide / 2, x + wide / 2, 0, high, mat, 0.34)
    if d == 2:
        return
    for a, c in ((0, 13), (wide / 2 - 6, wide / 2 + 6), (wide - 13, wide)):
        kit.board((x - wide / 2, -0.6, 0), Z, X, -Y, (a, c), 1, high - 1, 2, mat, 0.52, segs=[0, 1], ends=(False, False))
    for a, c in ((1, 24), (92, 108), (high - 14, high - 1)):
        kit.board((x - wide / 2, -0.6, 0), X, Z, -Y, (a, c), 13, wide - 13, 2.1, mat, 0.54, segs=[0, 1], ends=(False, False))
    kit.lathe((x + wide / 2 - 7, -2.6, 100), [(3.0, 0), (3.0, 0.6), (1.1, 1.0), (1.1, 3.4), (2.6, 4.6), (2.4, 6.4), (0.01, 7)], 8 if d == 0 else 5, "T_Office:brass", 0.6, axis=-Y)


# --- the rooms ---------------------------------------------------------------------------------------------------------------

def court_room(d):
    """1100 x 900 x 420. The rail runs across at y -128, open 144 wide in the middle; the public sits this side of it. Tall windows both
    sides. Behind the bench's place (y 330) a panelled back, a clock over it, a door to chambers and a case of law."""
    kit = Yard(d, 701); r = kit.r
    hx, hy, top = 550.0, 450.0, 420.0
    lights = [(y - 56, y + 56, 122, 352) for y in (-290, -20, 250)]
    shell(kit, hx, hy, top, {"right": lights, "left": lights}, lower="T_Oak", upper="T_Plaster", dado=108, floor_mat="T_Pine", trim="T_Walnut", panes="day3", glazing=(2, 4), step=26, base=18, crown=20, frame=12, floor_step=21)
    wood = "T_Walnut"
    # Raised panels round the wainscot, so it reads as joinery.
    for name, half in (("back", hx), ("left", hy), ("right", hy), ("front", hx)):
        inner(kit, hx, hy, name)
        for u in np.arange(-half + 40, half - 20, 78) if d == 0 else ():
            if (name == "front" and abs(u) < 100) or (name == "back" and abs(u) < 480):
                continue
            kit.board((0, 0, 0), Z, X, -Y, (u - 27, u + 27), 30, 94, 1.2, "T_Oak", 0.60, segs=[0, 1], edge=0.8)
        kit.pop()
    inner(kit, hx, hy, "back")
    # The back of the bench: four pilasters, three tall panels, a plain cornice.
    kit.block(-208, 208, -5, 0, 0, 300, "T_Oak", 0.46)
    for x in (-196, -66, 66, 196):
        kit.block(x - 13, x + 13, -11, -4, 16, 286, wood, 0.55, edge=1.0); kit.block(x - 16, x + 16, -13, -4, 0, 24, wood, 0.5, edge=1.0); kit.block(x - 16, x + 16, -13, -4, 276, 290, wood, 0.6, edge=1.0)
    for z0, z1, out in ((288, 300, 13), (300, 308, 18), (308, 316, 24)):
        kit.block(-212 - out * 0.6, 212 + out * 0.6, -out, 0, z0, z1, wood, 0.5 + (z0 - 288) * 0.006, edge=0.8)
    if d < 2:
        for a, c in ((-178, -84), (-48, 48), (84, 178)):
            for z0, z1 in ((40, 118), (134, 264)):
                kit.board((0, -5, 0), Z, X, -Y, (a, c), z0, z1, 2.4, "T_Oak", 0.60, segs=[0, 1], edge=1.4)
    clock(kit, 0, 352, 22)
    door_shut(kit, 330, mat=wood, trim=wood)  # To chambers. This wall is seen from -y, so +x is the room's own +x.
    bookcase(kit, -372, 168, 250, deep=34, shelves=6, fill_=0.96, mat=wood)
    flat(kit, -420, -17, 256, 32, 24, 3 if d < 2 else 1, 5); bundle(kit, -340, -17, 256, 12, -6, top="letter2")
    kit.pop()
    # Portraits nobody looks at, between the windows; a map of the county by the door.
    for name in ("left", "right"):
        inner(kit, hx, hy, name)
        for u in (-155, 115):
            s = 1 if name == "right" else -1
            picture(kit, s * u, 232, 62, 78, "diploma" if u < 0 else "deed", mat=wood)
        kit.pop()
    inner(kit, hx, hy, "front")
    picture(kit, 260, 222, 150, 118, "map", mat=wood); hooks(kit, -270, 178, 190, 7)
    if d < 2:
        for u in (-420, 420):  # Settles against the wall for whoever comes late.
            kit.block(u - 80, u + 80, -42, -2, 42, 46, "T_Oak", 0.58, edge=0.8)
            for x in (u - 72, u + 72):
                kit.block(x - 2.5, x + 2.5, -38, -4, 0, 42, "T_Oak", 0.46)
    kit.pop()
    # The rail: panelled, a broad cap to lean on, a turned post each side of the opening.
    y = -128.0
    for s in (-1, 1):
        x0, x1 = sorted((s * 74, s * 550))
        kit.block(x0, x1, y - 7, y + 7, 0, 94, "T_Oak", 0.48); kit.block(x0 - 1, x1 + 1, y - 12, y + 12, 94, 100, wood, 0.62, edge=1.4); kit.block(x0, x1, y - 9, y + 9, 0, 14, wood, 0.46, edge=0.8)
        for face in (-1, 1) if d < 2 else ():
            for u in np.linspace(x0, x1, 7)[:-1]:
                w = (x1 - x0) / 6
                kit.board((u, y + face * 7, 0), Z, X, Y * face, (8, w - 8), 24, 84, 1.6, "T_Oak", 0.60, segs=[0, 1], edge=1.0)
        kit.lathe((s * 74, y, 0), [(11, 0), (11, 16), (8, 18), (8, 90), (11, 92), (11, 104), (5, 107), (7.5, 112), (8.5, 117), (6, 123), (0.01, 126)] if d < 2 else [(10, 0), (9, 104), (0.01, 124)], (14, 8, 5)[d], wood, 0.55)
    for x in (-250, 250):
        for yy in (-190, 130):
            hung_lamp(kit, x, yy, top)
    pipe(kit, 480, 40, 96, top)
    if d < 2:
        kit.block(425, 545, -20, 100, 0, 1.6, "T_Office:steel", 0.4)
    return kit.settle()


def jail_cell(d):
    """420 x 360 x 280: limewashed brick on a stone floor. One window, barred, high in the +x wall."""
    kit = Yard(d, 702)
    hx, hy, top = 210.0, 180.0, 280.0; iron = "T_Rail:black"
    window = (-18, 78, 158, 236)
    shell(kit, hx, hy, top, {"right": [window]}, lower=None, upper="T_LimeBrick", floor_mat="T_Flags", trim="T_Rooms:lime", ceiling="T_LimeBrick", thick=20, panes="day4", glazing=(2, 2), base=0, crown=0, frame=0)
    inner(kit, hx, hy, "right")  # u is -y here.
    a, c = -78, 18
    for u in np.linspace(a, c, 7)[1:-1]:
        kit.rod((u, 4.0, 158), (u, 4.0, 236), 1.4, 1.4, (8, 5, 3)[d], iron, 0.55, caps=(False, False))
    if d < 2:
        kit.board((0, 3.0, 197), X, Z, -Y, (-2.4, 2.4), a, c, 1.0, iron, 0.55, segs=[0, 1])
    kit.pop()
    # A band of institutional green to the height of a shoulder, and the line that ends it.
    def dado(name, half):
        for p, q in ([(-half, -56), (56, half)] if name == "front" else [(-half, half)]):
            kit.panel((0, 0.25, 0), X, Z, Y, p, q, 0, 116, "T_Rail:ash" if False else "T_LimeBrick", 0.18); kit.board((0, 0.2, 0), X, Z, Y, (116, 119.5), p, q, 0.25, "T_Rail:green", 0.62, sides=False, ends=(False, False), segs=[0, 1], edge=0)
    four_walls(kit, hx, hy, 0, top, dado)
    # The doorway's iron.
    inner(kit, hx, hy, "front")
    for x0, x1, z0, z1 in ((-57, -50, 0, 217), (50, 57, 0, 217), (-57, 57, 210, 217)):
        kit.block(x0, x1, -2.2, 8, z0, z1, iron, 0.52, edge=0.5)
    if d < 2:
        for z in (40, 170):
            kit.rod((-53.5, -3.6, z - 8), (-53.5, -3.6, z + 8), 2.4, 2.4, 8, iron, 0.62)
        kit.block(50, 58, -4, 0, 96, 116, iron, 0.64, edge=0.5)
    kit.pop()
    inner(kit, hx, hy, "back")
    # A shelf with what he is allowed, and pegs.
    kit.block(22, 128, -22, 0, 132, 135, "T_Pine", 0.55, edge=0.6)
    if d < 2:
        for x in (36, 114):
            kit.beam((x, -1, 112), (x, -18, 131), 2.6, 4, iron, shade=0.5); kit.block(x - 1.4, x + 1.4, -1.4, 0, 108, 132, iron, 0.5)
        ledger_stack(kit, 50, -11, 135); kit.lathe((88, -11, 135), [(3.4, 0), (3.6, 8.4), (3.9, 9), (3.5, 9), (3.3, 2)], (12, 7)[d], "T_Rail:tin", [0.4, 0.55, 0.7, 0.6, 0.2])
        kit.block(100, 124, -19, -4, 135, 141, "T_Rail:blanket", 0.5, edge=1.4)
        kit.block(-150, -70, -1.6, 0, 168, 176, "T_Pine", 0.55, edge=0.5)
        for x in (-138, -110, -82):
            kit.rod((x, -1, 172), (x, -9, 174), 1.1, 1.0, 6, "T_Pine", 0.6)
    kit.pop()
    if d < 2:  # The bucket and its lid, in the corner behind the door.
        kit.lathe((178, -146, 0), [(12, 0), (15, 28), (15.8, 28.4), (15.8, 30), (4, 31.4), (2, 34), (0.01, 34.4)], (16, 9)[d], "T_Rail:tin", [0.36, 0.52, 0.66, 0.7, 0.6, 0.7, 0.7]); kit.lathe((166, 150, 0), [(17, 0), (19, 24), (18, 24), (15.6, 2), (0.01, 1.8)], (16, 9)[d], "T_Rail:tin", [0.36, 0.6, 0.66, 0.3, 0.3])
    return kit.settle()


def ledger_stack(kit, x, y, z):
    for k, (w, h, m) in enumerate(((16, 4.4, "T_Office:book4"), (14, 3.0, "T_Office:book1"))):
        kit.push(8 * k - 4, (x, y, z)); kit.block(-w / 2, w / 2, -7 + k, 7 - k, 0, h, m, 0.52); kit.panel((0, -7 + k - 0.05, 0), X, Z, -Y, -w / 2 + 0.5, w / 2, 0.6, h - 0.6, "T_Office:papers", 0.55); kit.pop(); z += h


def receiver_room(d):
    """620 x 520 x 290: the company's old office with its pictures gone, and boxes where its people sat. Middle and left wall are clear."""
    kit = Yard(d, 703); r = kit.r
    hx, hy, top = 310.0, 260.0, 290.0; w = "T_Office:walnut"
    lights = [(-168, -58, 92, 226), (58, 168, 92, 226)]
    shell(kit, hx, hy, top, {"right": lights}, lower="T_Walnut", upper="T_Plaster", floor_mat="T_Oak", trim="T_Walnut", panes=("day2", "day1"), step=26, crown=14)
    inner(kit, hx, hy, "back")
    # Cabinets of drawers either side, half of them already gone through; between them, the paler wall where a portrait hung.
    for x in (-228, 228):
        cabinet(kit, x, 128, 138, 46, drawers=True); flat(kit, x - 30, -23, 138, 32, 25, 4 if d < 2 else 1, 5); bundle(kit, x + 26, -23, 138, 16, -6, top="letter2")
    kit.show("ghost", [(-52, -0.3, 134), (52, -0.3, 134), (52, -0.3, 262), (-52, -0.3, 262)], -Y, 0.62, "T_Rooms")
    if d == 0:
        kit.lathe((0, -0.2, 268), [(1.0, 0), (0.7, 1.6), (0.01, 1.8)], 6, "T_Office:steel", 0.6, axis=-Y)
    cabinet(kit, 0, 210, 84, 40); file_box(kit, -76, -20, 84); file_box(kit, -40, -21, 84); bundle(kit, 6, -20, 84, 14, 4, top="deed"); bundle(kit, 40, -20, 84, 22, -5, top="letter1"); bundle(kit, 78, -20, 84, 9, 7, top="letter3")
    picture(kit, -128, 204, 74, 60, "map"); picture(kit, 128, 210, 56, 44, "deed")
    kit.pop()
    inner(kit, hx, hy, "right")
    for x in (-113, 113):
        county.blind(kit, x, 226, 116, 40 if x < 0 else 62); low_shelf(kit, x, 126, 70, 30)
    bookcase(kit, 0, 84, 214, deep=28, shelves=6, fill_=0.55)
    for x in (-216, 216):
        bookcase(kit, x, 66, 214, deep=28, shelves=6, fill_=0.7)
    kit.pop()
    # Record boxes on the floor, tagged and stacked, in the corners nobody walks through.
    for x, y, turn, count in ((262, -214, 5, 3), (210, -224, -7, 2), (-268, -222, 3, 3)):
        z = 0.0
        for k in range(count):
            kit.push(turn + r.uniform(-5, 5), (x + r.uniform(-2, 2), y + r.uniform(-2, 2), z)); record_box(kit); kit.pop(); z += 30.2
    inner(kit, hx, hy, "left")
    picture(kit, -60, 190, 118, 92, "map"); picture(kit, 52, 196, 44, 58, "diploma")
    kit.pop()
    inner(kit, hx, hy, "front")
    hooks(kit, 150, 172, 92); clock(kit, 0, 246, 15)
    kit.pop()
    hung_lamp(kit, 0, 62, top)  # Over the desk, where nobody walks into it.
    return kit.settle()


def record_box(kit):
    """45 x 35 x 30, as SM_RecordBox is, in the room's own materials."""
    kit.block(-22, 22, -17, 17, 0, 25, "T_Pine", 0.5, edge=0.4); kit.block(-22.6, 22.6, -17.6, 17.6, 24, 29.6, "T_Pine", 0.6, edge=0.5)
    if kit.detail < 2:
        kit.board((0, -17, 13), X, Z, -Y, (-4.5, 4.5), -8, 8, 0.3, "T_Office:page", 0.6, segs=[0, 1], edge=0)
        for x in (-15, 15):
            kit.block(x - 1.3, x + 1.3, -18.0, 18.0, -0.1, 29.9, "T_Rail:leather", 0.5, edge=0.2)


def clerk_room(d):
    """460 x 400 x 260: one man's room at the back of a shop, by lamplight. A window to a dark street at y 60 in the +x wall."""
    kit = Yard(d, 704)
    hx, hy, top = 230.0, 200.0, 260.0
    shell(kit, hx, hy, top, {"right": [(10, 110, 96, 196)]}, lower=None, upper="T_Planks", floor_mat="T_Planks", trim="T_Pine", ceiling="T_Planks", panes="dusk", crown=7, base=12, upper_step=21)
    inner(kit, hx, hy, "back")
    pigeonholes(kit, 18, 128, 116, 76, deep=18, mat="T_Pine")
    kit.pop()
    inner(kit, hx, hy, "left")
    picture(kit, -20, 176, 60, 48, "map", mat="T_Pine"); pinned(kit, 34, 172, 26, 34, "letter2", "T_Office", 3); pinned(kit, 44, 138, 22, 28, "letter3", "T_Office", -4)
    kit.pop()
    inner(kit, hx, hy, "right")  # u is -y.
    pigeonholes(kit, 128, 122, 100, 74, deep=20, mat="T_Pine")
    kit.pop()
    inner(kit, hx, hy, "front")
    hooks(kit, -140, 170, 88, 3); cabinet(kit, 158, 104, 96, 34, drawers=True, mat="T_Pine"); flat(kit, 128, -17, 96, 28, 22, 4 if d < 2 else 1, 5); bundle(kit, 176, -17, 96, 18, -5, top="letter1", deep=26)
    pinned(kit, 150, 176, 30, 40, "warrant2", "T_Office", -2); pinned(kit, 188, 170, 24, 30, "letter1", "T_Office", 4)
    if d < 2:  # The coat somebody wears to the station every day.
        for k, (w, z0, z1) in enumerate(((26, 92, 168),)):
            for s in (-1, 1):
                kit.face([(-140 - w / 2 - 4, -5 - 5 * (s > 0), z0), (-140 + w / 2 + 4, -5 - 5 * (s > 0), z0), (-140 + w / 2 - 6, -4 - 4 * (s > 0), z1), (-140 - w / 2 + 6, -4 - 4 * (s > 0), z1)], -Y if s > 0 else Y, [(0, 0), (0.17, 0), (0.14, 0.38), (0.03, 0.38)], "T_Office:book4", 0.55)
            for u, m in ((-140 - w / 2, -X), (-140 + w / 2, X)):
                g = np.sign(m[0]); kit.face([(u + 4 * g, -5, z0), (u + 4 * g, -10, z0), (u - 6 * g, -8, z1), (u - 6 * g, -4, z1)], m, [(0, 0), (0.03, 0), (0.03, 0.38), (0, 0.38)], "T_Office:book4", 0.42)
    kit.pop()
    return kit.settle()


def print_shop(d):
    """700 x 560 x 300, Mercy, 1910: painted boards, a skylight over the cases, pages drying along the back, a board of proofs."""
    kit = Yard(d, 705); r = kit.r
    hx, hy, top = 350.0, 280.0, 300.0
    front = [(-262, -132, 92, 216), (132, 262, 92, 216)]
    shell(kit, hx, hy, top, {"front": front, "right": [(88, 208, 104, 220)]}, lower="T_PaintSage", upper="T_PaintCream", floor_mat="T_Pine", trim="T_PaintSage", ceiling="T_PaintCream", panes="day5", glazing=(3, 2), skylight=(-300, -40, 70, 220), dado=92, crown=10, floor_step=20)
    inner(kit, hx, hy, "back")
    # Over the type cases: a long shelf of ink, furniture and paper.
    kit.block(-338, -70, -30, 0, 176, 179, "T_Pine", 0.56, edge=0.6)
    if d < 2:
        for x in (-322, -204, -86):
            kit.beam((x, -1, 150), (x, -25, 175), 3, 5, "T_Pine", shade=0.5); kit.block(x - 2, x + 2, -2, 0, 144, 176, "T_Pine", 0.5)
        x = -328.0
        while x < -210:  # Ink, in tins with blank labels.
            big = r.uniform(5.5, 8.5); kit.lathe((x + big, -14, 179), [(big, 0), (big, big * 1.9), (big * 1.06, big * 1.9 + 0.3), (big * 1.06, big * 1.9 + 2), (0.01, big * 1.9 + 2.2)], (12, 7)[d], "T_Rooms:inktin", 0.55); x += big * 2 + r.uniform(1, 4)
        for x, h in ((-186, 16), (-146, 24), (-106, 10)):
            kit.block(x - 17, x + 17, -27, -3, 179, 179 + h, "T_Rooms:ream", 0.55)
    # The line of pages, drying.
    kit.bend([(-40, -8, 238), (130, -9, 230), (338, -8, 238)], 0.4, 4 if d < 2 else 3, "T_Rail:rope", 0.6, caps=(False, False))
    for k, x in enumerate(np.arange(-20, 330, 44)):
        name = ("proof1", "front", "proof2", "front")[k % 4]; z = 232 - 5 * (1 - ((x - 150) / 185) ** 2); h = 46; w = 33
        for s, m in ((-1, -Y), (1, Y)):
            kit.show(name if s < 0 else "proof2", [(x - w / 2, -9.4 + 0.2 * s - 1.5, z - h), (x + w / 2, -9.4 + 0.2 * s - 0.5, z - h), (x + w / 2, -9.4 + 0.2 * s, z), (x - w / 2, -9.4 + 0.2 * s, z)], m, 0.56, "T_Rooms")
        if d == 0:
            for u in (x - 12, x + 12):
                kit.block(u - 0.8, u + 0.8, -10.8, -8.2, z - 3.5, z + 2.5, "T_Pine", 0.6)
    kit.pop()
    inner(kit, hx, hy, "left")  # u is y here.
    kit.fill((-70, -0.4, 0), X, Z, -Y, -88, 88, 116, 218, "T_Pine", step=22, thick=2.0, sides=False, tilt=0.1)
    if d < 2:
        for z in (114, 220):
            kit.board((-70, 0, z), X, Z, -Y, (-3, 3), -91, 91, 3.6, "T_PaintSage", 0.56, segs=[0, 1])
        for x in (-89, 89):
            kit.board((-70 + x, 0, 0), Z, X, -Y, (-3, 3), 114, 220, 3.6, "T_PaintSage", 0.54, segs=[0, 1])
    for k, (x, z, w, h, name, sheet) in enumerate(((-132, 184, 36, 50, "front", "T_Rooms"), (-94, 180, 30, 42, "proof1", "T_Rooms"), (-60, 188, 27, 36, "letter1", "T_Office"), (-26, 182, 34, 46, "handbill", "T_Rooms"), (-120, 138, 24, 30, "letter3", "T_Office"), (-82, 138, 27, 32, "proof2", "T_Rooms"), (-42, 138, 24, 30, "letter2", "T_Office"), (-10, 140, 20, 26, "deed", "T_Office"))):
        pinned(kit, x, z, w, h, name, sheet, r.uniform(-3, 3), 2.6 + 0.2 * (k % 3))
    kit.pop()
    inner(kit, hx, hy, "right")  # u is -y here.
    # Stock on open shelves, between the window and the stove.
    for z in (18, 66, 114, 162):
        kit.block(-60, 84, -34, 0, z, z + 3, "T_Pine", 0.56, edge=0.5)
        if d < 2:
            x = -56.0
            while x < 46:
                w = r.uniform(26, 36); h = r.uniform(9, 34)
                if r.random() < 0.85:
                    kit.block(x, x + w, -31, -3, z + 3, z + 3 + h, "T_Rooms:ream", 0.52)
                x += w + 3
    for x in (-60, 12, 84):
        kit.block(x - 2, x + 2, -34, 0, 0, 178, "T_Pine", 0.5)
    kit.pop()
    inner(kit, hx, hy, "front")
    hooks(kit, -94, 172, 50, 2); pinned(kit, 96, 168, 34, 46, "front", "T_Rooms", 1)
    kit.pop()
    pipe(kit, 300, -215, 94, top)
    if d < 2:
        kit.block(250, 346, -270, -165, 0, 1.6, "T_Office:steel", 0.4)
    hung_lamp(kit, -292, -70, top); hung_lamp(kit, 235, 150, top)
    return kit.settle()


# --- output ------------------------------------------------------------------------------------------------------------------

PIECES = {}
ROOM = "middle of the room, floor level; the doorway, 100 x 210, is an opening in the middle of the -y wall"
INSIDE = dict(ground=False, reach=150.0, dark=0.30)
rail.piece("SM_CourtRoom", court_room, ROOM, "inside 1100 x 900 x 420; rail at y -128, 100 high, open from x -74 to 74; stove pipe from (480, 40, 96); windows at y -290, -20, 250 in both side walls", [1132, 932, 434], PIECES, **INSIDE)
rail.piece("SM_JailCell", jail_cell, ROOM, "inside 420 x 360 x 280; walls 20 thick; barred window in the +x wall, y -18 to 78, z 158 to 236", [460, 400, 294], PIECES, **INSIDE)
rail.piece("SM_ReceiverRoom", receiver_room, ROOM, "inside 620 x 520 x 290; windows in the +x wall at y -113 and 113; the -x wall is clear", [652, 552, 304], PIECES, **INSIDE)
rail.piece("SM_ClerkRoom", clerk_room, ROOM, "inside 460 x 400 x 260; night window in the +x wall, y 10 to 110, z 96 to 196", [492, 432, 274], PIECES, **INSIDE)
rail.piece("SM_PrintShop", print_shop, ROOM, "inside 700 x 560 x 300; skylight over x -300 to -40, y 70 to 220; stove pipe from (300, -215, 94)", [732, 592, 346], PIECES, **INSIDE)


def wood_textures():
    """The press's two darker woods, as tiling textures, so rooms can wear them."""
    pine = paint.load(os.path.join(paint.OUT, "T_Pine.png"))
    for name, stops in (("T_Walnut", [(46, 33, 28), (76, 54, 42), (106, 78, 58), (138, 106, 80)]), ("T_Oak", [(66, 50, 36), (104, 80, 56), (138, 110, 78), (170, 142, 106)])):
        paint.save(name, paint.palette(pine, stops, keep=0.2, contrast=1.15))


for name in ("T_Walnut", "T_Oak"):
    b.STRIPS[name] = b.STRIPS["T_Pine"]


def painter(only=None):
    paint_textures(only)
    if not only or "T_Walnut" in only or "T_Oak" in only:
        wood_textures()


if __name__ == "__main__":
    rail.main(PIECES, painter, "rooms")
