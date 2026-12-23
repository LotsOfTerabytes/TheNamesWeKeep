"""What people handle in the later chapters: court and cell furniture, freight, food in a cloth, papers; and lumber for Mercy's yard.

blender -b --factory-startup -P art/blender/things.py -- [E | F | G | SM_Name ...]      (nothing named: everything)

E is furniture, F freight and house things, G what lies on a table; naming one thing repaints its whole sheet. The yard's three and the
washing wear tiling paints. Axes are Unreal's, as in buildings.py; fronts face -y. No lettering: papers carry marks that only suggest it.
The look is a proposal, waiting for the owner.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings
import homes
import press
import props
import rail
from buildings import Kit, X, Y, Z, unit, ramp, streaks
from press import box_, desk_top, drawer
from props import PI2, ring_handle, sheet_of
from rail import Yard


def paints():
    out = press.paints()
    s = (512, 512); n = 512
    soft = lambda seed: 0.10 * paint.noise(s, 9, seed) + 0.05 * paint.noise(s, 34, seed + 1)
    weave = lambda seed: 0.05 * streaks(s, 26, 1.0, seed) + 0.05 * streaks(s, 26, 1.0, seed + 1).T
    mix = lambda value, stops, size=5: paint.brush(ramp(value, stops), size)
    y, x = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
    out["linen"] = mix(0.58 + soft(701) + weave(703), [(164, 158, 142), (194, 188, 170), (214, 208, 191), (228, 223, 208)], 4)
    lines = np.maximum(paint.smooth(5, 3, np.abs(x % 128 - 20)), paint.smooth(5, 3, np.abs(y % 128 - 20)))[:, :, None] * 0.45
    out["check"] = out["linen"] * (1 - lines * np.array([0.62, 0.45, 0.30]))  # A blue-grey check: somebody's good cloth.
    out["duck"] = mix(0.5 + soft(705) + weave(707), [(84, 72, 52), (112, 97, 70), (138, 121, 90), (162, 146, 112)], 4)  # Amos's coat.
    out["ducklining"] = mix(0.5 + soft(709) + weave(711), [(62, 58, 54), (84, 79, 73), (106, 100, 92)], 4)
    out["crust"] = mix(0.5 + soft(713) + 0.12 * paint.noise(s, 26, 715), [(92, 58, 34), (134, 90, 54), (172, 124, 78), (204, 164, 114)])
    out["crumb"] = mix(0.6 + soft(717) + 0.08 * paint.noise(s, 70, 719), [(170, 148, 112), (204, 184, 146), (224, 208, 174), (236, 224, 196)])
    out["cheese"] = mix(0.55 + soft(721), [(168, 138, 78), (196, 168, 102), (216, 192, 130)])
    out["apple"] = mix(0.5 + 0.2 * streaks(s, 40, 4, 723) + soft(725), [(104, 46, 38), (138, 66, 48), (164, 104, 62), (186, 154, 92)])
    out["wicker"] = paint.brush(ramp(0.52 + 0.22 * np.sin(x * PI2 / 32) * np.sign(np.sin(y * PI2 / 32)) + 0.10 * np.sin(y * PI2 / 16) + soft(727), [(78, 58, 38), (118, 92, 62), (156, 128, 90), (190, 164, 122)]), 3)
    out["stone"] = mix(0.55 + soft(729) + 0.05 * paint.noise(s, 60, 731), [(112, 112, 108), (144, 143, 137), (170, 168, 160), (192, 190, 180)], 7)
    out["lichen"] = mix(0.5 + 0.2 * paint.noise(s, 14, 733) + soft(735), [(104, 108, 88), (138, 140, 112), (166, 164, 134), (182, 178, 158)], 6)
    out["jar"] = mix(0.45 + soft(737) + 0.25 * paint.smooth(24, 8, np.abs(x % 512 - 150)), [(74, 96, 92), (104, 128, 122), (140, 162, 154), (190, 204, 194)])
    out["coins"] = mix(0.5 + 0.24 * paint.noise(s, 40, 739), [(84, 72, 52), (124, 108, 78), (160, 146, 114), (194, 184, 156)], 3)
    out["steelblue"] = mix(0.5 + soft(741), [(66, 72, 76), (92, 98, 101), (122, 127, 127), (156, 158, 154)])
    out["baize"] = mix(0.5 + soft(743) + weave(745), [(48, 60, 52), (66, 80, 68), (88, 101, 87)])
    out["card"] = mix(0.68 + soft(747) * 0.5, [(180, 172, 152), (208, 200, 180), (228, 221, 203), (238, 232, 216)], 3)
    back = np.abs(np.sin((x + y) * PI2 / 64)) * np.abs(np.sin((x - y) * PI2 / 64)); out["cardback"] = paint.brush(ramp(0.3 + 0.5 * back + soft(749), [(56, 70, 86), (84, 98, 112), (134, 144, 150), (198, 198, 188)]), 2)
    from county import marks
    def printed(seed, rows, heads, columns=1, red=False):
        r = np.random.default_rng(seed); ink = np.zeros(s, dtype=np.float32); paper = ramp(0.64 + 0.06 * paint.noise(s, 6, seed) + 0.03 * paint.noise(s, 60, seed + 1), [(178, 168, 144), (204, 195, 171), (222, 214, 193), (233, 226, 208)])
        top = 480
        for k, high in enumerate(heads):
            marks(r, ink, 44 + 26 * k, 468 - 26 * k, top - high, high, 0.92, 0.7); top -= high + 14
        wide = 440 / columns
        for c in range(columns):
            for row in range(rows):
                yy = top - 10 - row * (top - 40) / rows
                marks(r, ink, 36 + wide * c, 36 + wide * (c + 1) - 14 if row % 6 != 5 else 36 + wide * (c + 0.55), yy, 5, 0.6)
        return paper * (1 - 0.8 * ink[:, :, None]) + np.array([50, 44, 40]) / 255 * 0.8 * ink[:, :, None]
    out["news"] = printed(761, 40, (46, 14), 4); out["legal"] = printed(763, 22, (20,)); out["brief"] = printed(765, 26, (12,))
    # Two pages of accounts: ruled across, columns of short figures that are only strokes.
    r = np.random.default_rng(767); ink = np.zeros(s, dtype=np.float32); rule = np.zeros(s, dtype=np.float32)
    for row in range(26):
        yy = 34 + row * 17.4; rule[int(yy):int(yy) + 1, 14:498] = 0.5
        for page in (0, 256):
            if row < 22 + (page == 0) * 4:
                marks(r, ink, page + 22, page + r.uniform(90, 150), yy + 3, 6, 0.7, 0.5); marks(r, ink, page + 190, page + r.uniform(212, 232), yy + 3, 6, 0.75, 0.4)
    for c in (180, 240, 256 + 180, 256 + 240):
        rule[20:492, c:c + 2] = 0.7
    paper = ramp(0.66 + 0.05 * paint.noise(s, 6, 769), [(184, 176, 152), (210, 202, 180), (226, 219, 200), (236, 230, 213)]); gutter = paint.smooth(36, 0, np.abs(x - 256))[:, :, None] * 0.35
    out["ledger"] = (paper * (1 - 0.35 * rule[:, :, None] * np.array([1.0, 0.7, 0.5])) * (1 - 0.8 * ink[:, :, None]) + np.array([48, 44, 50]) / 255 * 0.8 * ink[:, :, None]) * (1 - gutter)
    return out


props.WHOLE |= {"news", "legal", "brief", "ledger"}
OAK, WAL = "T_Oak", "T_Walnut"


def show(kit, name, points, normal, shade=0.55):
    """A whole picture on four corners: low left, low right, high right, high left, as the reader sees them."""
    kit.face(points, normal, [(0, 0), (1, 0), (1, 1), (0, 1)], name, shade)


def flat_page(kit, name, x, y, z, wide, deep, turn=0.0, shade=0.55):
    """A page lying face up, read from -y (whose right hand is -x)."""
    kit.push(turn, (x, y, z)); show(kit, name, [(wide / 2, -deep / 2, 0), (-wide / 2, -deep / 2, 0), (-wide / 2, deep / 2, 0), (wide / 2, deep / 2, 0)], Z, shade); kit.pop()


def ball(kit, at, size, mat, shade=0.55, squash=1.0):
    kit.stone(at, size, mat=mat, shade=shade, squash=squash, sides=((7, 12), (4, 8), (3, 5))[kit.detail])


# --- E: furniture ------------------------------------------------------------------------------------------------------------

def bench(d):
    """180 x 40 x 45: a plank seat on two board legs, a rail between. People sit facing either way."""
    kit = Kit(d, 901)
    for a, c in ((-20, -0.3), (0.3, 20)) if d < 2 else ((-20, 20),):
        kit.board((0, 0, 41), X, Y, Z, (a, c), -90, 90, 4, OAK, 0.56, back=True, edge=0.9, segs=[0, 0.5, 1] if d == 0 else [0, 1])
    for x in (-70, 70):
        box_(kit, x - 2, x + 2, -16, 16, 0, 41, OAK, 0.46, 0.6)
        if d < 2:
            kit.beam((x - np.sign(x) * 2, 0, 24), (x - np.sign(x) * 24, 0, 40), 4, 4, OAK, shade=0.44, ends=(False, False))
    kit.beam((-68, 0, 34), (68, 0, 34), 3, 9, OAK, shade=0.44, ends=(False, False))
    return kit


def witness_stand(d):
    """118 wide: a panelled box, open behind (+y) and to -x. Its front ledge, 34 deep, is at z 97.6; the side ledge, for the book, at 99.6;
    a seat inside at 49."""
    kit = Kit(d, 902)
    box_(kit, -59, 59, -56, -50, 0, 94, OAK, 0.48, 0.6); box_(kit, 50, 56, -50, 46, 0, 96, OAK, 0.48, 0.6)
    box_(kit, -62, 62, -63, -27, 94.4, 97.6, WAL, 0.62, 1.0); box_(kit, 29, 59, -27, 48, 96.4, 99.6, WAL, 0.62, 1.0)
    box_(kit, -61, 61, -58, -48, 0, 9, WAL, 0.44, 0.8); box_(kit, 48, 58, -50, 47, 0, 9, WAL, 0.44, 0.8)
    for x, y in ((-57, -53), (55, -53), (53, 44)):
        box_(kit, x - 5, x + 5, y - 5, y + 5, 0, 94, WAL, 0.52, 1.0)
    if d < 2:
        for a, c in ((-50, -18), (-15, 15), (18, 48)):
            kit.board((0, -56, 0), Z, X, -Y, (a, c), 18, 84, 1.6, OAK, 0.60, segs=[0, 1], edge=1.0)
        for a, c in ((-46, -4), (-1, 38)):
            kit.board((56, 0, 0), Z, Y, X, (a, c), 18, 84, 1.6, OAK, 0.60, segs=[0, 1], edge=1.0)
        for x in (-50, 48):  # Brackets under the ledge.
            kit.beam((x, -50, 80), (x, -30, 94), 3, 6, WAL, shade=0.46)
    # The seat.
    box_(kit, -21, 21, 3, 40, 46, 49, OAK, 0.58, 0.9)
    for x in (-18, 18):
        for y in (7, 37):
            kit.beam((x, y, 0), (x, y, 46), 4, 4, OAK, up=X, shade=0.44, ends=(False, False))
    box_(kit, -21, 21, 38, 41, 72, 88, OAK, 0.56, 0.9)
    for x in (-18, 0, 18) if d < 2 else (0,):
        kit.beam((x, 39.5, 48), (x, 39.5, 74), 3, 2.4, OAK, up=X, shade=0.5, ends=(False, False))
    return kit


def judge_bench(d):
    """320 x 90 x 150, front to -y. The judge sits behind it at y 62, seat at 92, in the chair that is part of this; two short wings hide the step."""
    kit = Kit(d, 903)
    box_(kit, -154, 154, -40, -34, 0, 134, OAK, 0.48, 0.6)
    for s in (-1, 1):
        x0, x1 = sorted((s * 154, s * 148)); box_(kit, x0, x1, -34, 104, 0, 118, OAK, 0.46, 0.6); x0, x1 = sorted((s * 158, s * 144)); box_(kit, x0, x1, -34, 107, 118, 122, WAL, 0.6, 0.8)
    box_(kit, -160, 160, -45, -28, 134, 139, WAL, 0.62, 1.2); box_(kit, -152, 152, -36, -30, 139, 147, WAL, 0.50, 0.8); box_(kit, -156, 156, -40, -27, 147, 150, WAL, 0.66, 0.9)
    box_(kit, -148, 148, -34, 32, 118, 122, WAL, 0.58, 0.8)  # What he writes on.
    box_(kit, -158, 158, -45, -38, 0, 15, WAL, 0.44, 1.0)
    for x in (-150, -52, 52, 150):
        box_(kit, x - 8, x + 8, -45, -38, 12, 134, WAL, 0.54, 1.2)
    if d < 2:
        for a, c in ((-140, -62), (-42, 42), (62, 140)):
            kit.board((0, -40, 0), Z, X, -Y, (a, c), 24, 122, 2.0, OAK, 0.60, segs=[0, 1], edge=1.6)
            kit.board((0, -42, 0), Z, X, -Y, (a + 9, c - 9), 34, 112, 1.6, WAL, 0.50, segs=[0, 1], edge=1.6)
        for s in (-1, 1):
            kit.board((s * 154, 0, 0), Z, Y, X * s, (-26, 34), 20, 108, 1.8, OAK, 0.58, segs=[0, 1], edge=1.4); kit.board((s * 154, 0, 0), Z, Y, X * s, (44, 96), 20, 108, 1.8, OAK, 0.58, segs=[0, 1], edge=1.4)
    # The step the chair stands on, and the chair: high, buttoned, plain.
    box_(kit, -146, 146, 20, 106, 0, 44, OAK, 0.40, 0.6)
    box_(kit, -27, 27, 38, 88, 84, 92, "leather", 0.52, 1.6); box_(kit, -29, 29, 36, 90, 78, 84, WAL, 0.46, 0.8); box_(kit, -27, 27, 84, 92, 92, 176, "leather", 0.50, 1.6)
    box_(kit, -31, 31, 83, 94, 176, 184, WAL, 0.6, 1.2)
    for s in (-1, 1):
        x0, x1 = sorted((s * 27, s * 32)); box_(kit, x0, x1, 84, 93, 44, 178, WAL, 0.52, 0.8); box_(kit, x0, x1, 38, 86, 110, 114, WAL, 0.6, 1.0); box_(kit, x0, x1, 38, 43, 44, 110, WAL, 0.5, 0.8)
    if d == 0:
        for x in (-14, 0, 14):
            for z in (112, 130, 148, 164):
                kit.lathe((x + 7 * ((z // 18) % 2), 84, z), [(1.1, 0), (0.7, 0.6), (0.01, 0.7)], 6, "brass", 0.62, axis=-Y)
    if d < 2:  # An ink stand, a gavel's block with nothing on it, two books.
        box_(kit, 40, 66, -22, -8, 122, 124, WAL, 0.6, 0.4)
        for x in (47, 59):
            kit.lathe((x, -15, 124), [(3.2, 0), (3.2, 3.4), (1.8, 4.4), (1.8, 5.6)], (10, 6)[d], "glass" if x < 50 else "ink", 0.55, caps=(False, True))
        box_(kit, -110, -84, -20, 14, 122, 127, "cloth3", 0.5, 0.4); box_(kit, -108, -85, -18, 12, 127, 131, "cloth1", 0.54, 0.4)
    return kit


def cot(d):
    """190 x 80 x 50 along x, its head to +x: crossed ash legs, a canvas bed, a thin tick, a blanket folded down, a pillow. You lie at z 48."""
    kit = Kit(d, 904)
    for y in (-37, 37):
        kit.beam((-95, y, 41), (95, y, 41), 5, 5, OAK, shade=0.55, edge=0.8)
    for x in (-74, 0, 74):
        for s in (-1, 1):
            kit.beam((x + s * 2.2, s * 37, 41), (x + s * 2.2, -s * 33, 0), 4.4, 5, OAK, up=X, shade=0.48, edge=0.6 if d == 0 else 0)
        if d == 0:
            kit.rod((x - 5, 2, 20.5), (x + 5, 2, 20.5), 1.0, 1.0, 6, "T_Iron", 0.6)
    n = ((14, 8), (7, 4), (3, 2))[d]
    sheet_of(kit, *n, lambda s, t: np.array([-93 + 186 * s, -38 + 76 * t, 43.6 - 3.0 * np.sin(np.pi * t)]), "canvas", 0.45)
    def pad(x0, x1, half, high, k):
        def place(s, t):
            u = t * 2 - 1; side = np.clip((1 - abs(u)) * 5, 0, 1) ** 0.5; end = np.clip(min(s, 1 - s) * 16, 0, 1) ** 0.5
            x, y = x0 + (x1 - x0) * s, u * half
            return np.array([x, y, 42 + (high + 0.7 * np.sin(x * 0.08 + k) * np.cos(y * 0.1 + k)) * side * end])
        return place
    m = ((18, 10), (8, 6), (3, 3))[d]
    sheet_of(kit, *m, pad(-91, 91, 35, 5.4, 1), "ticking", 0.52)
    sheet_of(kit, *m, pad(-92, 34, 37.5, 7.6, 2), "wool", 0.50)
    if d < 2:
        sheet_of(kit, 5 if d == 0 else 2, m[1], pad(14, 40, 37.2, 9.4, 3), "linen", 0.56)
        for s in (-1, 1):  # The blanket hangs a little either side.
            kit.face([(-90, s * 37.4, 43), (34, s * 37.4, 43), (34, s * 38.6, 28), (-90, s * 39.0, 30)], Y * s, [(0, 0.07), (0.62, 0.07), (0.62, 0), (0, 0)], "wool", 0.46)
    ball(kit, (72, 0, 50), (34, 54, 12), "linen", 0.58, 0.55)
    return kit


def office_table(d):
    """120 x 65 x 76, the table Amos measured for: four square legs, a drawer to +y. It has nothing on it."""
    kit = Kit(d, 905)
    desk_top(kit, 120, 65, 76, OAK, 3.2, 4)
    for y in (-26, 26):
        box_(kit, -53, 53, y - 1.2, y + 1.2, 62, 72.8, OAK, 0.46)
    for x in (-54, 54):
        box_(kit, x - 1.2, x + 1.2, -26, 26, 62, 72.8, OAK, 0.46)
        for y in (-27, 27):
            kit.lathe((x, y, 0), [(3.0, 0), (3.4, 4), (4.5, 60), (4.5, 72.8)] if d < 2 else [(3.4, 0), (4.4, 72.8)], 4, OAK, 0.5, smooth=False, caps=(d < 2, False), start=np.pi / 4)
    drawer(kit, -24, 24, 27.2, 63, 72, OAK, "T_Iron")
    if d < 2:
        kit.beam((-54, 0, 14), (54, 0, 14), 3, 5, OAK, shade=0.44, ends=(False, False))
        for x in (-54, 54):
            kit.beam((x, -27, 14), (x, 27, 14), 3, 5, OAK, shade=0.44, ends=(False, False))
    return kit


def stove_small(d):
    """A round heater, 48 across at the base, its collar in the middle at z 95: a pipe stands straight on it. Its door faces -y. Cold."""
    kit = Kit(d, 906); n = (22, 12, 7)[d]; m = "blacked"
    prof = [(21, 14), (23.5, 16), (23.5, 20), (19, 23), (18, 30), (20.5, 44), (20.5, 56), (18, 68), (17, 73), (21, 75), (21, 78.5), (17, 81), (12, 86), (8.4, 88), (8.4, 95), (7.6, 95)] if d == 0 else [(21, 14), (23.5, 18), (18, 26), (20.5, 50), (17, 72), (21, 77), (9, 88), (8, 95)] if d == 1 else [(22, 14), (20, 50), (20, 77), (8, 95)]
    kit.lathe((0, 0, 0), prof, n, m, 0.5, caps=(True, True))
    for k in range(4):
        t = np.pi / 4 + k * np.pi / 2; w = np.array([np.cos(t), np.sin(t), 0])
        kit.bend([w * 19 + Z * 17, w * 25 + Z * 11, w * 23 + Z * 4, w * 27 + Z * 0.4] if d == 0 else [w * 19 + Z * 16, w * 26 + Z * 0.4], 2.2, (6, 4, 3)[d], m, 0.5, caps=(False, True))
    if d < 2:
        box_(kit, -10, 10, -23, -18, 38, 60, m, 0.58, 0.8); box_(kit, -7, 7, -24, -22.6, 42, 56, m, 0.44, 0.4); box_(kit, -9, 9, -25, -18, 24, 32, m, 0.54, 0.6)
        kit.lathe((7, -23, 49), [(1.2, 0), (1.0, 2), (2.0, 3), (1.8, 5), (0.01, 5.5)], 8 if d == 0 else 5, "tin", 0.62, axis=-Y)
        for z in (41, 57):
            kit.rod((-11, -21.5, z - 2.6), (-11, -21.5, z + 2.6), 1.2, 1.2, 6, m, 0.62)
        for z in (21.4, 76.8):
            kit.lathe((0, 0, z), [(23.7 if z < 50 else 21.2, -0.9), (24.5 if z < 50 else 22, 0), (23.7 if z < 50 else 21.2, 0.9)], n, "tin", 0.58)
        kit.lathe((0, 0, 95), [(7.6, 0), (0.01, -2)], n, "char", 0.1)
    return kit


def bedstead(d):
    """An iron bedstead knocked down to travel: two ends and the side rails tied together, 164 long, standing on z 0, along x."""
    kit = Kit(d, 907); n = (8, 5, 3)[d]; m = "steelblue"
    for y, high, half in ((-3.2, 92, 80), (3.2, 70, 80)):
        arch = [np.array([half * -np.cos(t), y, high - 16 + 16 * np.sin(t) ** 0.7]) for t in np.linspace(0, np.pi, (13, 7, 4)[d])]
        kit.bend(arch, 1.6, n, m, 0.56, caps=(False, False))
        for x in (-half, half):
            kit.rod((x, y, 0), (x, y, high - 16), 1.8, 1.8, n, m, 0.54)
            if d < 2:
                ball(kit, (x, y, high - 14), (6.5, 6.5, 6.5), "brass", 0.6)
        kit.rod((-half, y, 24), (half, y, 24), 1.4, 1.4, n, m, 0.5, caps=(False, False)); kit.rod((-half, y, high - 22), (half, y, high - 22), 1.2, 1.2, n, m, 0.55, caps=(False, False))
        for x in np.linspace(-half, half, (12, 8, 5)[d])[1:-1]:
            kit.rod((x, y, 24), (x, y, high - 16 + 16 * max(0.0, 1 - (x / half) ** 2) ** 0.4), 0.8, 0.8, (6, 4, 3)[d], m, 0.55, caps=(False, False))
    for z in (32, 38):
        kit.beam((-76, 0, z), (80, 0, z), 2.6, 4.4, "T_Iron", shade=0.5)
    if d < 2:
        for x in (-52, 48):
            kit.lathe((x, 0, 35), [(8.6, -1.6), (9.2, 0), (8.6, 1.6)], 10, "rope", 0.6, axis=X)
    return kit


def ledger_shelf(d):
    """90 x 40 x 120, its back to +y: three shelves of ledgers and boxes, a top to lay them on."""
    kit = Kit(d, 908); r = kit.r
    for x in (-43.5, 43.5):
        box_(kit, x - 1.5, x + 1.5, -19, 19, 0, 117, OAK, 0.48, 0.5)
    box_(kit, -46.5, 46.5, -20, 20, 117, 120, OAK, 0.62, 0.8); box_(kit, -42, 42, 17, 19, 4, 117, OAK, 0.3, 0)
    for k, z in enumerate((6, 43, 80)):
        box_(kit, -42, 42, -18, 18, z, z + 2.6, OAK, 0.55, 0.4)
        if d == 2:
            box_(kit, -40, 38, -14, 14, z + 2.6, z + 29, "cloth2", 0.45, 0); continue
        x = -40.0
        if k == 0:
            for w, h in ((38, 26), (36, 24)):
                box_(kit, x, x + w, -16, 14, z + 2.6, z + 2.6 + h, "cloth3", 0.5, 0.5); box_(kit, x + w / 2 - 5, x + w / 2 + 5, -16.6, -15.8, z + 12, z + 19, "page", 0.6, 0); x += w + 3
            continue
        while x < 32:
            w = r.uniform(3.5, 7); h = r.uniform(23, 30)
            if r.random() < 0.9:
                box_(kit, x, x + w, -15, 9, z + 2.6, z + 2.6 + h, f"cloth{r.integers(1, 5)}", 0.5 + r.normal(0, 0.08), 0.4)
                if d == 0:
                    box_(kit, x + 0.4, x + w - 0.4, -14, 8.6, z + 2.7 + h, z + 2.8 + h, "page", 0.55, 0)
            x += w + 0.2
    if d < 2:
        box_(kit, -34, -6, -14, 10, 120, 125, "cloth1", 0.5, 0.4); box_(kit, -33, -7, -13, 9, 125, 129, "cloth4", 0.54, 0.4)
    return kit


def copy_press(d):
    """34 x 28 x 34: an iron letter-copying press. Two plates, an arch, a screw with a wheel."""
    kit = Kit(d, 909); m = "japan"; n = (12, 8, 5)[d]
    box_(kit, -17, 17, -14, 14, 0, 3, m, 0.5, 0.6); box_(kit, -14, 14, -11.5, 11.5, 3.2, 5.4, "page", 0.5, 0); box_(kit, -14.5, 14.5, -12, 12, 5.6, 8.4, m, 0.55, 0.6)
    kit.bend([(-15, 0, 3), (-15, 0, 16), (-10, 0, 21), (0, 0, 22.5), (10, 0, 21), (15, 0, 16), (15, 0, 3)] if d < 2 else [(-15, 0, 3), (-13, 0, 20), (13, 0, 20), (15, 0, 3)], 2.2, (8, 5, 3)[d], m, 0.55)
    kit.rod((0, 0, 8), (0, 0, 30), 1.8, 1.8, n, "bright", 0.58)
    ring = [np.array([np.cos(t) * 13, np.sin(t) * 13, 29.5]) for t in np.linspace(0, PI2, (19, 11, 7)[d])]
    kit.bend(ring, 1.1, (6, 4, 3)[d], m, 0.62, caps=(False, False))
    for t in (0.4, 0.4 + np.pi / 2):
        w = np.array([np.cos(t), np.sin(t), 0]) * 13; kit.beam(-w + Z * 29.5, w + Z * 29.5, 2, 1.6, m, shade=0.6, edge=0, ends=(False, False))
    if d < 2:
        ball(kit, (13, 0, 31.5), (3.6, 3.6, 4.4), "brass", 0.62)
    return kit


# --- F: freight, yard and house things ---------------------------------------------------------------------------------------

def crate_open(kit, x0, x1, y0, y1, high, mat="T_Pine", slats=3):
    for k in range(slats):
        z0, z1 = high * k / slats + 0.6, high * (k + 1) / slats - 0.8
        for y in (y0, y1):
            box_(kit, x0, x1, y - 0.9, y + 0.9, z0, z1, mat, 0.5 + kit.r.normal(0, 0.05), 0.3)
        for x in (x0, x1):
            box_(kit, x - 0.9, x + 0.9, y0, y1, z0, z1, mat, 0.48 + kit.r.normal(0, 0.05), 0.3)
    for x in (x0 + 2.4, x1 - 2.4):
        for y in (y0 + 1.8, y1 - 1.8):
            box_(kit, x - 2, x + 2, y - 1.4, y + 1.4, 0, high, "T_Planks", 0.46, 0.2)
    kit.panel((0, 0, 1.4), X, Y, Z, x0, x1, y0, y1, mat, 0.2)


def cargo_tools(d):
    """110 x 80 x 70: a long open box of tools: saw, axes, spade, a coil of rope, an anvil's worth of small iron."""
    kit = Kit(d, 911); r = kit.r
    crate_open(kit, -52, 52, -36, 36, 34)
    for y, a, c, z in ((-22, (-54, 40), (54, 58), 0), (-10, (-48, 34), (52, 62), 0), (4, (-54, 44), (50, 48), 0)):
        kit.rod((a[0], y, a[1]), (c[0], y + 3, c[1]), 1.8, 1.6, (8, 5, 3)[d], "T_Oak", 0.56)
    # An axe head, a spade's blade, a mattock.
    kit.push(8, (46, -20, 57)); box_(kit, -3, 3, -3, 3, -4, 4, "steelblue", 0.5, 0.6); kit.face([(-3, 1.4, -4), (3, 1.4, -4), (6, 0, -17), (-6, 0, -17)], Y, [(0, 0), (0.03, 0), (0.05, 0.07), (0, 0.07)], "steelblue", 0.62); kit.face([(-3, -1.4, -4), (3, -1.4, -4), (6, 0, -17), (-6, 0, -17)], -Y, [(0, 0), (0.03, 0), (0.05, 0.07), (0, 0.07)], "steelblue", 0.62); kit.pop()
    kit.push(0, (-48, 4, 44), pitch=-6); box_(kit, -14, 12, -11, 11, -1, 1, "steelblue", 0.56, 0.6); kit.pop()
    kit.push(14, (44, -6, 61)); box_(kit, -4, 4, -15, 15, -2.4, 2.4, "steelblue", 0.52, 1.0); kit.pop()
    # A two-man saw across the top, its teeth down; a coil of rope; a toolbag.
    kit.push(-12, (0, 20, 42), roll=62)
    pts = [np.array([x, 0, 9 - 5 * (x / 50) ** 2]) for x in np.linspace(-50, 50, 9 if d < 2 else 3)]
    for a, c in zip(pts, pts[1:]):
        for s in (-1, 1):
            kit.face([(a[0], 0.2 * s, 0), (c[0], 0.2 * s, 0), (c[0], 0.2 * s, c[2]), (a[0], 0.2 * s, a[2])], Y * s, [(a[0] / 200, 0), (c[0] / 200, 0), (c[0] / 200, 0.05), (a[0] / 200, 0.05)], "bright", 0.55)
    if d == 0:
        for x in np.arange(-48, 48, 4):
            for s in (-1, 1):
                kit.face([(x, 0.2 * s, 0), (x + 4, 0.2 * s, 0), (x + 2, 0.2 * s, -2.6)], Y * s, [(0, 0), (0.02, 0), (0.01, 0.01)], "bright", 0.6)
    for x in (-52, 52):
        kit.rod((x, 0, 0), (x, 0, 14), 1.5, 1.5, (7, 5, 3)[d], "T_Oak", 0.6)
    kit.pop()
    for k in range((4, 3, 1)[d]):
        kit.bend([np.array([-24 + np.cos(t) * (15 - k), 14 + np.sin(t) * (14 - k), 36 + 2.8 * k]) for t in np.linspace(0, PI2, (15, 9, 6)[d])], 1.5 if d < 2 else 4, (5, 4, 3)[d], "rope", 0.5 + 0.03 * k, caps=(False, False))
    ball(kit, (24, 6, 32), (40, 34, 28), "leather", 0.5, 0.7)
    if d < 2:
        kit.bend([(12, 6, 44), (18, 6, 52), (30, 6, 52), (36, 6, 44)], 1.1, 6 if d == 0 else 4, "leather", 0.6); kit.rod((30, -6, 40), (44, -16, 52), 1.4, 1.2, 6 if d == 0 else 4, "T_Oak", 0.6); box_(kit, 40, 48, -20, -13, 50, 55, "steelblue", 0.55, 0.5)
    return kit


def cargo_goods(d):
    """110 x 80 x 70: a household tied up to go: a trunk, a rolled mattress, a chair upside down, a clock wrapped in a quilt."""
    kit = Kit(d, 912)
    box_(kit, -50, 26, -34, 12, 1, 36, "canvas", 0.48, 0.6)
    if d < 2:
        for x in (-49, -12, 25):
            for y in (-34, 12):
                box_(kit, x - 2, x + 2, y - 0.9, y + 0.9, 1, 37, "T_Oak", 0.55, 0.3)
            box_(kit, x - 2, x + 2, -34, 12, 35.6, 37.4, "T_Oak", 0.6, 0.3)
        box_(kit, -16, -8, -36, -33.6, 24, 32, "brass", 0.6, 0.4)
    kit.lathe((-52, 24, 17), [(0.01, 0), (13, 1), (16, 6), (16.4, 50), (16, 96), (13, 102), (0.01, 103)] if d == 0 else [(0.01, 0), (16, 4), (16, 99), (0.01, 103)], (14, 9, 6)[d], "ticking", 0.52, axis=X)
    for x in (-34, 0, 34) if d < 2 else ():
        kit.lathe((x, 24, 17), [(16.4, -1), (17.4, 0), (16.4, 1)], (14, 9)[d], "rope", 0.58, axis=X)
    ball(kit, (-26, -10, 48), (44, 38, 26), "check", 0.54, 0.6)
    box_(kit, 30, 53, -36, 2, 1, 26, "T_Pine", 0.52, 0.5); ball(kit, (41, -16, 31), (22, 32, 16), "cloth4", 0.54, 0.6)
    # The chair, on its head.
    box_(kit, -4, 34, -16, 18, 41, 44, "T_Oak", 0.55, 0.8)
    for x, y in ((-1, -13), (31, -13), (-1, 15), (31, 15)):
        kit.rod((x, y, 44), (x + (x - 15) * 0.1, y + (y - 1) * 0.1, 69), 1.8, 1.3, (7, 5, 3)[d], "T_Oak", 0.56)
    if d < 2:
        for z, y in ((56, -13.6), (60, 15.6)):
            kit.rod((-2, y, z), (32, y, z), 1.0, 1.0, 5, "T_Oak", 0.55, caps=(False, False))
        kit.bend([(-54, -4, 2), (-52, -5, 40), (-26, -6, 63), (10, -4, 46), (30, -4, 45), (55, -4, 24), (54, -4, 2)], 0.9, 5 if d == 0 else 3, "rope", 0.6)
    return kit


def cargo_food(d):
    """110 x 80 x 70: flour and beans in sacks, a small keg, a crate of jars, onions on a string."""
    kit = Kit(d, 913); r = kit.r
    for x, y, z, w, dp, h, turn, m in ((-30, -14, 14, 50, 38, 30, 6, "linen"), (-32, 20, 14, 48, 36, 28, -8, "canvas"), (-30, 2, 38, 48, 38, 26, 14, "linen")):
        kit.push(turn, (x, y, z)); ball(kit, (0, 0, 0), (w, dp, h), m, 0.54 + r.normal(0, 0.03), 0.6)
        if d < 2:
            ball(kit, (w * 0.5, 0, 3), (9, 13, 9), m, 0.6, 0.8); kit.lathe((w * 0.45, 0, 2.5), [(4.4, -0.8), (5.2, 0), (4.4, 0.8)], 8, "rope", 0.6, axis=X)
        kit.pop()
    crate_open(kit, 2, 53, -38, -2, 26)
    if d < 2:
        for x in (11, 22, 33, 44):
            for y in (-30, -20, -10):
                kit.lathe((x, y, 6), [(4.6, 0), (4.8, 1), (4.8, 15), (3.8, 17), (3.8, 18.4)], (10, 6)[d], ("jar", "cheese", "apple")[int(x + y) % 3], 0.55); kit.lathe((x, y, 24), [(4.4, 0), (4.4, 1.6), (0.01, 1.8)], (10, 6)[d], "tin", 0.62)
    else:
        box_(kit, 5, 50, -35, -5, 6, 24, "jar", 0.5, 0)
    kit.lathe((30, 20, 0), [(14, 0), (17, 17), (14, 36), (13, 36), (13, 34), (0.01, 34)], (16, 10, 6)[d], "T_Planks", [0.36, 0.52, 0.6, 0.66, 0.4, 0.5], smooth=False)
    for z in (6, 28) if d < 2 else ():
        kit.lathe((30, 20, z), [(15.4, 0), (15.9, 0.4), (16.2, 3), (15.6, 3.4)], (16, 10)[d], "T_Iron", 0.55)
    if d < 2:
        for k in range(7):
            ball(kit, (-6 + 3.4 * (k % 2) + k * 1.4, 8 + k * 3.4, 42 - k * 3.2 + (k % 2)), (8, 8, 7), "crust", 0.6)
        box_(kit, 12, 46, -30, -8, 26.4, 40, "linen", 0.55, 2.0); ball(kit, (28, -18, 40), (30, 20, 9), "linen", 0.58, 0.6)
    return kit


def bier(d):
    """206 x 62: boards along x, and somebody under a grey blanket, head to +x. Nothing of them shows."""
    kit = Kit(d, 914)
    for a, c in ((-31, -10.4), (-10, 10), (10.4, 31)) if d < 2 else ((-31, 31),):
        kit.board((0, 0, 4), X, Y, Z, (a, c), -103, 103, 3.6, "T_Pine", 0.52 + kit.r.normal(0, 0.04), back=True, edge=0.6, segs=[0, 1])
    for x in (-78, 0, 78):
        box_(kit, x - 4, x + 4, -30, 30, 0, 4, "T_Planks", 0.42, 0.4)
    # The cloth lies over a head, a chest with the hands on it, knees, and the feet.
    body = [(-100, 0.5, 8), (-94, 16, 11), (-86, 22, 13), (-76, 15, 13), (-50, 13, 14), (-34, 16, 15), (-14, 17, 18), (8, 19, 21), (26, 23, 22), (46, 22, 23), (58, 15, 19), (68, 18, 11), (78, 21, 10.5), (88, 17, 9.5), (97, 0.5, 8)]
    xs = np.array([p[0] for p in body]); hs = np.array([p[1] for p in body]); ws = np.array([p[2] for p in body])
    def place(s, t):
        x = -101 + 200 * s; u = (t * 2 - 1); high = np.interp(x, xs, hs); wide = np.interp(x, xs, ws)
        y = u * 34.0; lie = high * np.exp(-np.maximum(0, np.abs(y) - wide * 0.35) ** 2 / (2 * (wide * 0.42) ** 2))
        fold = 0.8 * np.sin(x * 0.16 + 3 * u) * np.clip(1 - abs(u), 0, 1) * (abs(u) > 0.35) + 0.5 * np.sin(x * 0.07 + 1.3)
        drop = -6.0 * np.clip((abs(u) - 0.9) / 0.1, 0, 1)
        return np.array([x, y, 7.9 + max(0.2, lie + fold * 0.7) + drop])
    sheet_of(kit, *((34, 18), (16, 10), (7, 5))[d], place, "wool", 0.50)
    return kit


def headstone(d):
    """56 x 14 x 82: a plain board-shaped stone with a round head, nothing cut on it yet. Its face is to -y; 25 of it is under the ground."""
    kit = Kit(d, 915); n = (14, 8, 5)[d]
    out = [(-27, -25), (27, -25), (27, 58)] + [(np.cos(t) * 27, 58 + np.sin(t) * 24) for t in np.linspace(0, np.pi, n + 2)[1:-1]] + [(-27, 58)]
    inset = [(x * 0.95, min(z, z - 1.2 if z > 50 else z)) for x, z in out]
    for s in (-1, 1):
        kit.face([(x, s * 6.4, z) for x, z in inset], Y * s, [(x / 200 + 0.3, z / 200 + 0.3) for x, z in inset], "stone", 0.56)
        for (a, c, p, q) in zip(out, out[1:] + out[:1], inset, inset[1:] + inset[:1]):
            m = unit(np.array([c[1] - a[1], 0, -(c[0] - a[0])]))
            kit.face([(a[0], s * 5.4, a[1]), (c[0], s * 5.4, c[1]), (q[0], s * 6.4, q[1]), (p[0], s * 6.4, p[1])], unit(m + Y * s), [(0, 0), (0.05, 0), (0.05, 0.01), (0, 0.01)], "stone", 0.74)
    for a, c in zip(out, out[1:] + out[:1]):
        m = unit(np.array([c[1] - a[1], 0, -(c[0] - a[0])])); kit.face([(a[0], -5.4, a[1]), (c[0], -5.4, c[1]), (c[0], 5.4, c[1]), (a[0], 5.4, a[1])], m, [(a[0] / 200, 0), (c[0] / 200 + 0.03, 0), (c[0] / 200 + 0.03, 0.05), (a[0] / 200, 0.05)], "lichen" if a[1] > 55 else "stone", 0.55)
    if d == 0:
        for x, z, w in ((-17, 6, 13), (15, 3, 17), (20, 70, 9)):
            kit.board((x, -6.4, z), X, Z, -Y, (-w * 0.3, w * 0.3), -w / 2, w / 2, 0.15, "lichen", 0.5, segs=[0, 1], edge=0)
        for _ in range(12):
            a = kit.r.uniform(0, PI2); kit.stone((np.cos(a) * 32, np.sin(a) * 12, 0), (9, 7, 5), mat="T_Rock", shade=0.45, sides=(2, 5))
    return kit


def door_step(d):
    """150 x 42 x 26: one good step, new boards on a box."""
    kit = Kit(d, 916)
    for a, c in ((-21, -0.3), (0.3, 21)) if d < 2 else ((-21, 21),):
        kit.board((0, 0, 22), X, Y, Z, (a, c), -75, 75, 4, "T_Pine", 0.58, back=True, edge=0.9, segs=[0, 0.5, 1] if d == 0 else [0, 1])
    box_(kit, -72, 72, -18, -15.4, 0, 22, "T_Pine", 0.50, 0.4)
    for x in (-70.6, 0, 70.6):
        box_(kit, x - 1.4, x + 1.4, -15, 19, 0, 22, "T_Pine", 0.44, 0.3)
    if d == 0:
        for x in (-70, 0, 70):
            for y in (-14, 14):
                kit.lathe((x, y, 26), [(0.7, 0), (0.5, 0.1), (0.01, 0.15)], 5, "T_Iron", 0.55)
    return kit


def plough(d):
    """A walking plough, along x: two bent handles back to -x, a beam, a steel share turned to one side, a small wheel in front."""
    kit = Kit(d, 917); n = (8, 5, 3)[d]
    kit.beam((-62, 0, 34), (6, 0, 37), 8, 10, "T_Oak", shade=0.52, edge=1.0); kit.beam((6, 0, 37), (80, 0, 33), 7.5, 9, "T_Oak", shade=0.54, edge=1.0)
    for s in (-1, 1):
        pts = [np.array([-10, s * 4, 14]), np.array([-52, s * 9, 40]), np.array([-104, s * 21, 70]), np.array([-126, s * 24, 81]), np.array([-142, s * 25, 84])]
        for a, c in zip(pts, pts[1:]):
            kit.beam(a, c, 4, 5.4, "T_Oak", shade=0.55, edge=0.8 if d == 0 else 0, ends=(False, True))
    kit.rod((-92, -18, 63), (-92, 18, 63), 1.5, 1.5, n, "T_Oak", 0.5); kit.rod((-50, -9, 39), (-50, 9, 39), 1.4, 1.4, n, "T_Oak", 0.5)
    box_(kit, -16, 20, -2, 2, 4, 36, "T_Iron", 0.48, 0.6); box_(kit, -34, 24, -3, 2.4, 0, 4.4, "steelblue", 0.5, 0.6)
    # The mouldboard: a sheet that starts flat with the ground and turns over as it goes back.
    def place(s, t):
        x = 44 - 66 * s; lean = 0.10 + 1.0 * s
        return np.array([x, 2 + 30 * s * (0.35 + 0.65 * t) * (0.4 + s * 0.5) + t * 8 * np.sin(lean) * s, 0.6 + 30 * t * np.cos(lean * 0.55) * (0.22 + 0.78 * min(1, s * 1.8))])
    grid = ((10, 6), (5, 4), (3, 2))[d]
    sheet_of(kit, *grid, place, "bright", 0.56)
    first = len(kit.faces) - grid[0] * grid[1]
    for k in range(first, len(kit.faces)):  # And its back.
        p, m, uv, mat, sh = kit.faces[k]; kit.faces.append((p[::-1] - m[::-1] * 0.5, -m[::-1], uv[::-1], "T_Iron", sh[::-1] - 0.1))
    kit.lathe((78, -2.5, 14), [(10.5, 0), (13.6, 0), (14, 1), (14, 4), (13.6, 5), (10.5, 5), (10.5, 0)], (18, 10, 7)[d], "T_Iron", 0.55, axis=Y); kit.lathe((78, -3.4, 14), [(3, 0), (3, 6.8)], n, "T_Iron", 0.55, axis=Y, caps=(True, True))
    for k in range(5 if d < 2 else 3):
        t = PI2 * k / (5 if d < 2 else 3); kit.rod((78, 0, 14), (78 + np.cos(t) * 11, 0, 14 + np.sin(t) * 11), 1.0, 1.0, 5 if d == 0 else 3, "T_Iron", 0.55, caps=(False, False))
    kit.beam((78, -4.6, 14), (78, -4.6, 40), 1.4, 3.6, "T_Iron", up=X, shade=0.5); kit.beam((78, 4.6, 14), (78, 4.6, 40), 1.4, 3.6, "T_Iron", up=X, shade=0.5)
    kit.beam((36, 0, 33), (30, 0, 8), 1.6, 5, "steelblue", up=X, shade=0.55)
    if d < 2:
        kit.bend([(80, 0, 33), (86, -4, 33), (90, 0, 33), (86, 4, 33), (80, 0, 33)], 1.0, 5, "T_Iron", 0.6)
    return kit


def window_sash(d):
    """100 x 100 x 5, standing on z 0: four lights, clear, two strokes of sky on the glass."""
    kit = Kit(d, 918); f = 7
    for a, c in ((-50, -50 + f), (50 - f, 50)):
        box_(kit, a, c, -2.4, 2.4, 0, 100, "T_Pine", 0.54, 0.6)
    for a, c in ((0, f + 1), (100 - f, 100)):
        box_(kit, -50 + f, 50 - f, -2.4, 2.4, a, c, "T_Pine", 0.52, 0.6)
    box_(kit, -1.5, 1.5, -1.6, 1.6, f, 100 - f, "T_Pine", 0.56, 0.4); box_(kit, -50 + f, 50 - f, -1.6, 1.6, 48.5, 51.5, "T_Pine", 0.56, 0.4)
    if d < 2:
        for x0, x1, z0, z1 in ((-43, -1.5, 51.5, 93), (1.5, 43, 8, 48.5)):
            w = x1 - x0
            for a, c in ((0.16, 0.28), (0.36, 0.41)):
                for s in (-1, 1):
                    kit.face([(x0 + w * a, 0.1 * s, z0 + 0.5), (x0 + w * c, 0.1 * s, z0 + 0.5), (x0 + w * (c + 0.42), 0.1 * s, z1 - 0.5), (x0 + w * (a + 0.42), 0.1 * s, z1 - 0.5)], Y * s, [(0, 0), (0.05, 0), (0.05, 0.2), (0, 0.2)], "glass", 0.75)
    return kit


def coat_hung(d):
    """Amos's coat on a hook: 46 x 12 x 104, hanging from z 104, its back to +y. Flat, long, mended at the pockets."""
    kit = Kit(d, 919); m = "duck"
    rows = [(103, 5, 3.0), (99, 9, 5.0), (94, 17, 7.5), (86, 20, 8.5), (66, 19, 8.0), (44, 20, 8.5), (20, 22, 9.5), (1, 23, 10.0)] if d < 2 else [(103, 5, 3), (92, 18, 8), (1, 23, 10)]
    n = (14, 8, 5)[d]
    ring = lambda w, dp, k: [np.array([np.cos(t) * w * (1 + 0.05 * np.sin(5 * t + k)), 4.5 - dp * (0.5 - 0.5 * np.sin(t)) + (0.7 * np.sin(6 * t + k) if d == 0 else 0), 0]) for t in np.linspace(0, PI2, n + 1)]
    for (z0, w0, d0), (z1, w1, d1) in zip(rows, rows[1:]):
        a, c = ring(w0, d0, z0 * 0.02), ring(w1, d1, z1 * 0.02)
        for k in range(n):
            quad = [a[k] + Z * z0, a[k + 1] + Z * z0, c[k + 1] + Z * z1, c[k] + Z * z1]; mid = np.array([0, 1.0, 0])
            na, nc = (unit((p - mid) * np.array([0.4, 1.2, 0])) for p in (a[k], a[k + 1]))
            kit.face(quad, [na, nc, nc, na], [(k / n * 0.5, z0 / 200), ((k + 1) / n * 0.5, z0 / 200), ((k + 1) / n * 0.5, z1 / 200), (k / n * 0.5, z1 / 200)], m, 0.54)
    for s in (-1, 1):  # Sleeves, straight down.
        pts = [np.array([s * 17, 0, 93]), np.array([s * 21.5, -1.5, 76]), np.array([s * 22, -2.5, 54]), np.array([s * 21, -3, 34])]
        for p, q, r0, r1 in zip(pts, pts[1:], (6, 5.6, 5.0), (5.6, 5.0, 4.6)):
            kit.rod(p, q, r0, r1, (9, 6, 4)[d], m, 0.56, caps=(False, q is pts[-1]), cap_mat="ducklining")
    if d < 2:
        kit.face([(-1.4, -4.9, 2), (1.0, -4.9, 2), (0.6, -4.3, 90), (-1.0, -4.3, 90)], -Y, [(0, 0), (0.01, 0), (0.01, 0.45), (0, 0.45)], "ducklining", 0.3)
        for s in (-1, 1):  # Pockets sewn on again, not quite square; the collar.
            kit.push(0, (s * 11, -5.6, 36), pitch=s * 3); box_(kit, -7.5, 7.5, -0.5, 0.4, -9, 8, m, 0.62, 0.2); box_(kit, -7.8, 7.8, -0.9, 0.4, 5, 9, m, 0.68, 0.2); kit.pop()
            kit.face([(s * 0.8, -4.6, 84), (s * 11, -3.6, 97), (s * 6, -1, 103), (s * 1, -3.4, 99)], unit([s * 0.2, -1, 0.3]), [(0, 0), (0.05, 0.06), (0.03, 0.1), (0, 0.08)], "ducklining", 0.6)
    kit.bend([(0, 5, 100), (0, 1, 101), (0, 0.5, 105)], 0.7, 5 if d == 0 else 3, "T_Iron", 0.6)
    return kit


# --- G: on a table -----------------------------------------------------------------------------------------------------------

def record_box(d):
    """45 x 35 x 30: a pine box for papers, lid on, a strap round it, a blank tag to -y."""
    kit = Kit(d, 921)
    box_(kit, -21.6, 21.6, -16.6, 16.6, 0, 25, "T_Pine", 0.5, 0.5); box_(kit, -22.5, 22.5, -17.5, 17.5, 24.4, 29.4, "T_Pine", 0.6, 0.7)
    if d < 2:
        for x in (-14, 14):
            box_(kit, x - 1.4, x + 1.4, -18.0, 18.0, -0.1, 30, "leather", 0.52, 0.2)
        box_(kit, 12.4, 15.6, -18.6, -17.6, 19, 23, "brass", 0.62, 0.2); box_(kit, -5, 5, -17.1, -16.5, 10, 17, "page", 0.62, 0)
        for s in (-1, 1):
            kit.bend([(s * 21.6, -5, 16), (s * 23.4, -4.4, 13.5), (s * 23.4, 4.4, 13.5), (s * 21.6, 5, 16)], 0.6, 5, "rope", 0.6)
    return kit


def paper_bundle(d):
    """24 x 32 x 6, flat, tied once each way; its top page is read from -y."""
    kit = Kit(d, 922); r = kit.r
    parts = 5 if d == 0 else 1
    for k in range(parts):
        kit.push(r.uniform(-2.4, 2.4) * (d == 0), (r.uniform(-0.5, 0.5), r.uniform(-0.5, 0.5), 5.6 * k / parts)); box_(kit, -11.6, 11.6, -15.5, 15.5, 0, 5.6 / parts, "page", 0.5 + r.normal(0, 0.05), 0.1); kit.pop()
    flat_page(kit, "legal", 0, 0, 5.72, 23, 31, 1.0)
    if d < 2:
        box_(kit, -0.7, 0.7, -16.1, 16.1, -0.05, 6.0, "cloth1", 0.6, 0); box_(kit, -12.2, 12.2, -1.7, -0.3, -0.05, 6.05, "cloth1", 0.6, 0)
        for s in (-1, 1):
            kit.bend([(0, -1, 6), (s * 2.6, -2.4, 7.0), (s * 4.0, -0.8, 6.4), (0, -1, 6.1)], 0.3, 4, "cloth1", 0.62)
    return kit


def newspaper_stack(d):
    """44 x 32 x 46, as they come off the press: folded once, tied in two bundles, the front page up."""
    kit = Kit(d, 923); r = kit.r; z = 0.0
    for b_ in range(2):
        parts = 6 if d == 0 else 2 if d == 1 else 1
        for k in range(parts):
            kit.push(r.uniform(-2, 2) * (d < 2), (r.uniform(-0.8, 0.8), r.uniform(-0.6, 0.6), z + 22 * k / parts)); box_(kit, -20.5, 20.5, -15, 15, 0, 22 / parts, "page", 0.5 + r.normal(0, 0.05), 0.2); kit.pop()
        if d < 2:
            for x in (-9, 9):
                box_(kit, x - 0.5, x + 0.5, -16, 16, z, z + 22.6, "rope", 0.58, 0)
        z += 22.8
    flat_page(kit, "news", 0, 0, z - 0.6, 41, 30, -1.2)
    return kit


def ledger_open(d):
    """44 x 30 x 4.6, open near its middle, read from -y."""
    kit = Kit(d, 924); n = (8, 4, 2)[d]
    box_(kit, -22.4, 22.4, -15.4, 15.4, 0, 0.7, "cloth3", 0.5, 0.2); box_(kit, -1.6, 1.6, -15.4, 15.4, 0, 1.4, "cloth3", 0.5, 0.2)
    for s in (-1, 1):
        rise = lambda u: 0.7 + (3.5 if s < 0 else 2.6) * (1 - (1 - min(1, u * 3.2)) ** 2) * (1 - 0.12 * u)
        us = np.linspace(0, 1, n + 1)
        for a, c in zip(us, us[1:]):
            za, zc = rise(a), rise(c); x0, x1 = s * 21.6 * a, s * 21.6 * c
            m = unit(np.array([-(zc - za) * s, 0, abs(x1 - x0)]))
            t = lambda x: 0.5 - x / 43.2  # The reader's left is +x.
            kit.face([(x0, -15, za), (x1, -15, zc), (x1, 15, zc), (x0, 15, za)], m, [(t(x0), 0), (t(x1), 0), (t(x1), 1), (t(x0), 1)], "ledger", 0.56)
            for y, w in ((-15, -Y), (15, Y)):
                kit.face([(x0, y, 0.7), (x1, y, 0.7), (x1, y, zc), (x0, y, za)], w, [(x0 / 200, 0), (x1 / 200, 0), (x1 / 200, zc / 200), (x0 / 200, za / 200)], "page", 0.44)
        kit.face([(s * 21.6, -15, 0.7), (s * 21.6, 15, 0.7), (s * 21.6, 15, rise(1)), (s * 21.6, -15, rise(1))], X * s, [(0, 0), (0.15, 0), (0.15, 0.01), (0, 0.01)], "page", 0.46)
    if d < 2:
        kit.face([(-2, 15.2, 2.8), (-0.6, 15.2, 2.8), (-0.6, -19, 0.4), (-2, -19, 0.4)], Z, [(0, 0), (0.01, 0), (0.01, 0.17), (0, 0.17)], "cloth1", 0.6)
    return kit


def court_book(d):
    """24 x 17 x 6: a black book, shut, its edges worn pale."""
    kit = Kit(d, 925)
    box_(kit, -11.4, 11.2, -8, 8, 0.6, 5.4, "page", 0.5, 0); box_(kit, -12, 12, -8.5, 8.5, 0, 0.8, "leather", 0.42, 0.2); box_(kit, -12, 12, -8.5, 8.5, 5.2, 6, "leather", 0.5, 0.3); box_(kit, -12.4, -11, -8.5, 8.5, 0, 6, "leather", 0.46, 0.4)
    if d == 0:
        for x in (-11.5, 11):
            for y in (-7.6, 7.6):
                box_(kit, x - 0.8, x + 0.8, y - 0.9, y + 0.9, 5.4, 6.12, "brass", 0.6, 0)
    return kit


def cloth_place(size, rise, k):
    def place(s, t):
        x, y = (s - 0.5) * size, (t - 0.5) * size; e = max(abs(x), abs(y)) / (size / 2)
        return np.array([x * (1 + 0.02 * np.sin(y * 0.3 + k)), y * (1 + 0.02 * np.sin(x * 0.27)), 0.25 + max(0, rise * (0.5 * np.sin(x * 0.21 + k) * np.cos(y * 0.17 + 1) + 0.35 * np.sin((x + y) * 0.33)) * (0.3 + e)) + rise * 0.8 * max(0, e - 0.8) * abs(np.sin(6 * np.arctan2(y, x)))])
    return place


def food_cloth(d):
    """56 x 56, open: half a loaf, a slice cut, cheese and an apple round the edge. A bowl fits in the middle, a little to -x."""
    kit = Kit(d, 926)
    sheet_of(kit, *((16, 16), (8, 8), (3, 3))[d], cloth_place(56, 1.4, 1), "check", 0.56)
    kit.push(28, (12, 15, 0.6))
    ball(kit, (0, 0, 5.2), (21, 13, 11.5), "crust", 0.56, 0.75)
    kit.pop()
    if d < 2:
        kit.push(28, (12, 15, 0.6)); kit.lathe((-9.6, 0, 5.0), [(0.01, 0.9), (4.6, 0.8), (5.2, 0)], (12, 8)[d], "crumb", 0.62, axis=-X); kit.pop()
        kit.push(-14, (17, -3, 0.9)); box_(kit, -4.8, 4.8, -5.2, 5.2, 0, 1.5, "crumb", 0.62, 0.3); box_(kit, -5.1, 5.1, -5.5, 5.5, 0.1, 1.3, "crust", 0.55, 0); kit.pop()
        kit.push(20, (16, -17, 0.8)); box_(kit, -5, 5, -3.2, 3.2, 0, 4.4, "cheese", 0.58, 0.5); kit.pop()
        ball(kit, (-2, -20, 4.2), (7.4, 7.4, 6.8), "apple", 0.58); kit.rod((-2, -20, 7), (-1.4, -20, 9.4), 0.25, 0.2, 4, "T_Bark", 0.5)
    return kit


def food_folded(d):
    """20 x 20 x 5.5: the same cloth, folded square and small."""
    kit = Kit(d, 927)
    for k in range(4 if d < 2 else 1):
        h = 5.4 / (4 if d < 2 else 1); s = 0.18 * k
        box_(kit, -10 + s, 10 - s * 0.6, -10 + s * 0.5, 10 - s, h * k, h * (k + 1) - 0.12, "check", 0.52 + 0.03 * k, 0.6)
        if d == 0:  # A round fold on one side, edges on the other.
            kit.rod((-9.6 + s, 10 - s, h * (k + 0.5)), (9.6 - s, 10 - s, h * (k + 0.5)), h * 0.48, h * 0.48, 6, "check", 0.56)
    return kit


def food_bundle(d):
    """27 across, 25 high: the cloth, gathered and knotted over what's in it."""
    kit = Kit(d, 928); n = (16, 10, 6)[d]
    kit.lathe((0, 0, 0), [(8, 0), (12.6, 3), (13.6, 8), (11.4, 14), (6, 18), (2.6, 19.6), (2.4, 20.6)] if d < 2 else [(9, 0), (13.4, 7), (2.6, 20)], n, "check", [0.36, 0.46, 0.56, 0.6, 0.5, 0.42, 0.5] if d < 2 else 0.52, caps=(True, True))
    ball(kit, (0, 0, 20.6), (6.4, 6.0, 4.6), "check", 0.62, 0.8)
    for k in range(4):
        t = 0.35 + k * np.pi / 2 + 0.2 * (k % 2); w = np.array([np.cos(t), np.sin(t), 0]); side = np.array([-w[1], w[0], 0])
        a, c, e = w * 2 + Z * 21, w * 7 + Z * 24.5, w * 11 + Z * 22
        for f in (1, -1):
            m = unit(np.cross(side, c - a)) * f; o = m * 0.15
            kit.face([a - side * 1.4 + o, a + side * 1.4 + o, c + side * 3.0 + o, c - side * 3.0 + o], m, [(0, 0), (0.02, 0), (0.03, 0.03), (0, 0.03)], "check", 0.6); kit.face([c - side * 3.0 + o, c + side * 3.0 + o, e + o], m, [(0, 0), (0.03, 0), (0.015, 0.03)], "check", 0.58)
    return kit


def work_coat(d):
    """46 x 34 x 10: the canvas coat, folded, its collar uppermost to +y, a mended pocket showing."""
    kit = Kit(d, 929); m = "duck"
    for k, (hx, hy, z0, z1) in enumerate(((23, 17, 0, 3.4), (22.2, 16.4, 3.2, 6.6), (21.4, 15.6, 6.4, 9.2)) if d < 2 else ((23, 17, 0, 9.2),)):
        box_(kit, -hx, hx, -hy, hy, z0, z1, m, 0.48 + 0.05 * k, 1.4)
        if d == 0:
            kit.rod((-hx + 0.6, -hy, (z0 + z1) / 2), (hx - 0.6, -hy, (z0 + z1) / 2), 1.7, 1.7, 7, m, 0.54)
    if d < 2:
        box_(kit, -3, 13, -10, 2, 9.1, 9.8, m, 0.62, 0.2); box_(kit, -3.4, 13.4, -1, 3, 9.5, 10.2, m, 0.68, 0.2)
        for s in (-1, 1):
            kit.face([(s * 0.6, 7, 9.7), (s * 15, 11, 9.7), (s * 13, 16, 10.2), (s * 1.5, 15.4, 10.4)], Z, [(0, 0), (0.07, 0.02), (0.06, 0.05), (0, 0.05)], "ducklining", 0.6)
        for y in (-12, -5, 2):
            kit.lathe((-9, y, 9.2), [(1.0, 0), (1.0, 0.4), (0.01, 0.5)], 8 if d == 0 else 5, "T_Bark", 0.5)
        kit.push(6, (-15, -4, 9.0)); box_(kit, -5, 5, -12, 9, 0, 1.6, m, 0.58, 0.7); kit.pop()
    return kit


def cards(d):
    """A hand being played, seen from the middle of the table: five cards in a fan to +x, three played, the rest of the pack."""
    kit = Kit(d, 930)
    def card(x, y, z, turn, up=True, k=0):
        kit.push(turn, (x, y, z)); hx, hy = 4.4, 3.1
        kit.face([(-hx, -hy, 0.12), (hx, -hy, 0.12), (hx, hy, 0.12), (-hx, hy, 0.12)], Z, [(0, 0), (0.17, 0), (0.17, 0.12), (0, 0.12)], "card" if up else "cardback", 0.62)
        if up and d == 0:  # A few plain spots; dark or red, and no figures.
            mat = "apple" if k % 2 else "ink"
            for a in range(1 + k % 4):
                px, py = ((0, 0), (-2.2, 0), (2.2, 0), (0, 1.4))[a]; kit.lathe((px, py, 0.13), [(0.62, 0), (0.01, 0.02)], 6, mat, 0.55)
        for (ax, ay), (cx, cy), m in (((-hx, -hy), (hx, -hy), -Y), ((hx, hy), (-hx, hy), Y), ((hx, -hy), (hx, hy), X), ((-hx, hy), (-hx, -hy), -X)) if d == 0 else ():
            kit.face([(ax, ay, 0), (cx, cy, 0), (cx, cy, 0.12), (ax, ay, 0.12)], m, [(0, 0), (0.1, 0), (0.1, 0.001), (0, 0.001)], "card", 0.5)
        kit.pop()
    for k in range(5):
        card(24 - 1.5 * k, -13 + 7 * k, 0.1 + 0.13 * k, -14 + 7 * k, True, k)
    for k, (x, y, t) in enumerate(((2, -3, 20), (4, 1, -8), (1, 4, 41))):
        card(x, y, 0.1 + 0.13 * k, t, True, k + 1)
    kit.push(12, (-6, -16, 0)); box_(kit, -4.4, 4.4, -3.1, 3.1, 0, 1.4, "card", 0.5, 0); kit.pop(); card(-6, -16, 1.4, 12, False)
    return kit


def pencil(kit, a, b):
    kit.rod(a, a + (b - a) * 0.88, 0.42, 0.42, (6, 4, 3)[kit.detail], "cheese", 0.55); kit.rod(a + (b - a) * 0.88, b, 0.42, 0.06, (6, 4, 3)[kit.detail], "T_Pine", 0.62)


def one_pencil(d):
    """14 along x, lying on z 0, its point to +x."""
    kit = Kit(d, 931); pencil(kit, np.array([-7, 0, 0.45]), np.array([7, 0, 0.45]))
    return kit


def pencil_cup(d):
    """Amos's cup, chipped, holding pencils: 8 across, its rim at 9, its handle to +x."""
    kit = Kit(d, 932); n = (14, 8, 5)[d]
    kit.lathe((0, 0, 0), [(3.2, 0), (3.4, 0.5), (3.6, 8.6), (3.85, 9.0), (3.5, 9.0), (3.3, 1.0), (0.01, 0.9)] if d == 0 else [(3.4, 0), (3.8, 9), (3.4, 9), (3.2, 1), (0.01, 0.9)] if d == 1 else [(3.4, 0), (3.8, 9), (0.01, 8)], n, "enamel", [0.36, 0.5, 0.56, 0.75, 0.66, 0.2, 0.2] if d == 0 else 0.5, caps=(True, False), repeat=0.3)
    if d < 2:
        ring_handle(kit, (3.5, 0, 4.7), X, 2.7, 5.6, 0.38, "enamel", 5 if d == 0 else 3, 7 if d == 0 else 4)
        box_(kit, -3.9, -3.3, -1.0, 0.8, 7.9, 9.05, "T_Iron", 0.35, 0)  # The chip.
    for k in range((6, 4, 2)[d]):
        t = 1.1 * k + 0.4; w = np.array([np.cos(t), np.sin(t), 0]); pencil(kit, w * -1.4 + Z * 1.3, w * 2.9 + Z * (13.5 + 1.1 * (k % 3)))
    return kit


def letter_folded(d):
    """13 x 20 x 1.2: a sheet folded in three, sprung a little open."""
    kit = Kit(d, 933)
    for k, (z0, z1, sh) in enumerate(((0.05, 0.12, 0.46), (0.3, 0.55, 0.52), (0.62, 1.15, 0.60))):
        for s in (1, -1):
            kit.face([(-6.5, -10, z0 + 0.03 * s), (6.5, -10, z1 + 0.03 * s), (6.5, 10, z1 + 0.03 * s), (-6.5, 10, z0 + 0.03 * s)], unit([-(z1 - z0) / 13, 0, 1]) * s, [(0.1, 0.1), (0.4, 0.1), (0.4, 0.55), (0.1, 0.55)], "linen" if False else "page", sh)
    if d == 0:
        for z0, z1, x in ((0.12, 0.55, 6.5), (0.3, 0.62, -6.5)):
            kit.face([(x, -10, z0), (x, 10, z0), (x, 10, z1), (x, -10, z1)], X * np.sign(x), [(0, 0), (0.1, 0), (0.1, 0.002), (0, 0.002)], "page", 0.5)
    return kit


def folding_rule(d):
    """24 x 4 x 1.6: a boxwood two-foot rule, folded; brass at its joints. Ticks, no figures."""
    kit = Kit(d, 934)
    for y in (-1.05, 1.05):
        for z in (0, 0.8):
            box_(kit, -11.6, 11.6, y - 0.95, y + 0.95, z, z + 0.76, "cheese", 0.52 + 0.1 * z, 0.12)
    if d < 2:
        for x in (-11.4, 11.4):
            box_(kit, x - 0.7, x + 0.7, -2.0, 2.0, 0, 1.62, "brass", 0.6, 0.15)
        kit.lathe((-11.2, 0, 1.56), [(1.5, 0), (1.5, 0.2), (0.01, 0.24)], 12 if d == 0 else 7, "brass", 0.66)
    if d == 0:
        for k in range(1, 23):
            for y in (-1.05, 1.05):
                w = 0.8 if k % 4 == 0 else 0.4; box_(kit, -11.4 + k - 0.05, -11.4 + k + 0.05, y - 0.9, y - 0.9 + w, 1.55, 1.575, "T_TarPaper", 0.2, 0)
    return kit


def sewing_box(d):
    """32 x 22 x 18: a workbox with its lid open against its strap: thread, a pin cushion, a heel of wool. Front to -y."""
    kit = Kit(d, 935)
    for a, c, e, f in ((-16, 16, -11, -10), (-16, 16, 10, 11), (-16, -15, -10, 10), (15, 16, -10, 10)):
        box_(kit, a, c, e, f, 0, 11, WAL, 0.52, 0.3)
    kit.panel((0, 0, 0.8), X, Y, Z, -15, 15, -10, 10, "baize", 0.35); box_(kit, -15, 15, -0.4, 0.4, 0, 9, WAL, 0.5, 0) if d < 2 else None
    kit.push(0, (0, 11, 11), roll=72); box_(kit, -16, 16, 0, 20, -1.0, 0.4, WAL, 0.56, 0.3); kit.panel((0, 0, 0.45), X, Y, Z, -15, 15, 1, 19, "baize", 0.5); kit.pop()
    if d < 2:
        for k, (x, y, m) in enumerate(((-11, -5, "linen"), (-6, -5.5, "apple"), (-1, -5, "steelblue"), (4, -5.5, "cloth1"), (9, -5, "cheese"))):
            kit.lathe((x, y, 3), [(2.2, 0), (2.2, 0.6), (1.7, 0.7), (1.8, 4.8), (2.2, 5), (2.2, 5.6), (0.01, 5.7)] if d == 0 else [(2.1, 0), (2.1, 5.6), (0.01, 5.7)], (10, 6)[d], m, 0.58)
        ball(kit, (-8, 5, 6), (9, 8, 7), "apple", 0.58); ball(kit, (5, 5, 6), (11, 9, 8), "wool", 0.58)
        kit.rod((8, 1, 9), (15, 8, 13.5), 0.22, 0.22, 4, "bright", 0.7)
        box_(kit, -2.4, 2.4, -11.6, -11, 6, 9.6, "brass", 0.62, 0.2)
        # Scissors, on the edge.
        for s in (-1, 1):
            kit.beam((-14, -9.5, 11.5), (-5, -9.5 + s * 1.2, 11.5), 1.0, 0.3, "bright", shade=0.66, edge=0)
    return kit


def fund_jar(d):
    """18 across, 28 high: green glass, a tin lid with a slot, coins and a few notes to a third of its height."""
    kit = Kit(d, 936); n = (18, 10, 6)[d]
    kit.lathe((0, 0, 0), [(7.6, 0), (8.6, 1), (8.8, 9.6)], n, "coins", [0.4, 0.5, 0.56], caps=(True, False))
    kit.lathe((0, 0, 0), [(8.8, 9.6), (8.9, 18), (8.2, 21), (6.6, 23.4), (6.6, 25.4)] if d < 2 else [(8.8, 9.6), (8.8, 19), (6.6, 25)], n, "jar", [0.44, 0.6, 0.66, 0.55, 0.6] if d < 2 else 0.55, repeat=1)
    kit.lathe((0, 0, 25), [(7.2, 0), (7.4, 0.4), (7.4, 2.4), (6.9, 3), (0.01, 3.1)], n, "tin", [0.4, 0.5, 0.62, 0.72, 0.6])
    if d < 2:
        box_(kit, -2.2, 2.2, -0.3, 0.3, 28.0, 28.2, "T_TarPaper", 0.05, 0); kit.lathe((0, 0, 22.6), [(8.0, 0), (8.5, 0.4), (8.0, 0.8)], n, "jar", 0.7)
    return kit


def water_jug(d):
    """14 across, 22 high: enamel, its handle to +x, its lip to -x."""
    kit = Kit(d, 937); n = (18, 10, 6)[d]
    kit.lathe((0, 0, 0), [(5.6, 0), (6.6, 1), (7.0, 7), (6.2, 13), (4.9, 17), (5.4, 21), (5.8, 21.8), (5.3, 21.6), (4.6, 17)] if d == 0 else [(5.8, 0), (7, 7), (4.9, 17), (5.8, 21.8), (4.6, 17)] if d == 1 else [(6, 0), (7, 7), (5, 21)], n, "enamel", 0.54, caps=(True, d == 2), repeat=0.6)
    if d < 2:
        kit.lathe((0, 0, 17.4), [(4.7, 0), (0.01, 0.1)], n, "steelblue", 0.4)
        ring_handle(kit, (5.4, 0, 12.5), X, 5.4, 13, 0.75, "enamel", 6 if d == 0 else 4, 8 if d == 0 else 5)
        kit.face([(-4.8, -2.4, 21), (-4.8, 2.4, 21), (-7.8, 0, 22.4)], unit([-0.4, 0, 1]), [(0, 0), (0.02, 0), (0.01, 0.02)], "enamel", 0.6); kit.face([(-5.2, -2.4, 19), (-5.2, 2.4, 19), (-7.8, 0, 22.4)], unit([-1, 0, -0.4]), [(0, 0), (0.02, 0), (0.01, 0.02)], "enamel", 0.5)
    return kit


def frying_pan(d):
    """34 across, 6 high, its handle to +x."""
    kit = Kit(d, 938); n = (22, 12, 7)[d]
    kit.lathe((0, 0, 0), [(13, 0), (16.4, 5), (17, 5.6), (16, 5.6), (12.4, 1.2), (0.01, 1.0)] if d < 2 else [(13, 0), (17, 5.6), (12.4, 1.2), (0.01, 1)], n, "blacked", [0.34, 0.5, 0.7, 0.62, 0.36, 0.42] if d < 2 else 0.46, caps=(True, False))
    kit.beam((15.6, 0, 4.4), (37, 0, 7.6), 3.0, 1.2, "blacked", shade=0.58, edge=0.3)
    if d < 2:
        kit.lathe((37.6, 0, 7.1), [(2.4, 0), (2.4, 1.2), (1.1, 1.2), (1.1, 0), (2.4, 0)], (10, 6)[d], "blacked", 0.6)
    return kit


def creel(d):
    """38 x 26 x 26: a wicker fishing basket, bellied, its lid strapped, a hole in the lid for the fish. Its flat back is to +y."""
    kit = Kit(d, 939); n = (16, 10, 6)[d]
    def ring(hx, hy, z):
        return [np.array([np.cos(t) * hx, (np.sin(t) * hy) if np.sin(t) < 0 else np.sin(t) * hy * 0.25, z]) + Y * 4 for t in np.linspace(0, PI2, n + 1)]
    rows = [(16, 14, 0), (18, 16, 5), (18.6, 16.6, 13), (17, 15, 21)] if d < 2 else [(16, 14, 0), (18.4, 16, 12), (17, 15, 21)]
    for (a, c, z0), (e, f, z1) in zip(rows, rows[1:]):
        p, q = ring(a, c, z0), ring(e, f, z1)
        for k in range(n):
            quad = [p[k], p[k + 1], q[k + 1], q[k]]; m = [unit((v - np.array([0, 4, v[2]])) + Z * 0.01) for v in quad]
            kit.face(quad, m, [(k / n * 0.5, z0 / 200), ((k + 1) / n * 0.5, z0 / 200), ((k + 1) / n * 0.5, z1 / 200), (k / n * 0.5, z1 / 200)], "wicker", 0.54)
    top = ring(18, 16, 22.4); base = ring(18, 16, 20.6)
    kit.face([p for p in top[:-1]], Z, [(p[0] / 200 + 0.2, p[1] / 200 + 0.2) for p in top[:-1]], "wicker", 0.62)
    for k in range(n):
        kit.face([base[k], base[k + 1], top[k + 1], top[k]], [unit(v - np.array([0, 4, v[2]])) for v in (base[k], base[k + 1], top[k + 1], top[k])], [(0, 0), (0.05, 0), (0.05, 0.01), (0, 0.01)], "wicker", 0.68)
    if d < 2:
        box_(kit, -4.5, 4.5, -4, 2, 22.3, 22.6, "T_TarPaper", 0.05, 0)
        for x in (-10, 10):
            box_(kit, x - 1.2, x + 1.2, -13.4, 8.4, 22.4, 23.0, "leather", 0.56, 0.15); kit.beam((x, -13, 22.6), (x, -13.6, 12), 2.4, 0.6, "leather", up=Y, shade=0.55, edge=0)
        box_(kit, 8.6, 11.4, -14.6, -13.4, 13, 16, "brass", 0.6, 0.2)
        kit.bend([(-18, 4, 18), (-15, 9, 25), (0, 10, 25.6), (15, 9, 25), (18, 4, 18)], 0.8, 5 if d == 0 else 3, "leather", 0.55)
    return kit


def fishing_rod(d):
    """275 long, along +x from the hand: a cork grip about the origin, a reel under it, brass at the joints, a fine tip that droops a little."""
    kit = Kit(d, 940); n = (8, 5, 3)[d]
    kit.rod((-20, 0, 0), (14, 0, 0), 1.5, 1.3, n, "crumb", 0.5); kit.rod((-22, 0, 0), (-20, 0, 0), 1.7, 1.7, n, "brass", 0.6)
    pts = [np.array([x, 0, -7.0 * max(0, (x - 60) / 195) ** 2]) for x in ((14, 60, 110, 160, 210, 255) if d < 2 else (14, 130, 255))]
    for k, (a, c) in enumerate(zip(pts, pts[1:])):
        f = lambda x: 0.95 - 0.72 * (x - 14) / 241; kit.rod(a, c, f(a[0]), f(c[0]), n, "T_Oak", 0.55, caps=(False, k == len(pts) - 2))
    if d < 2:
        for p in (np.array([15, 0, 0]), pts[2], pts[3]):
            kit.rod(p - X * 2, p + X * 2, 1.05, 1.0, n, "brass", 0.62)
        for p in pts[1:]:
            kit.lathe(p - Z * 1.4, [(0.55, -0.12), (0.75, 0), (0.55, 0.12)], 6 if d == 0 else 4, "bright", 0.62, axis=X)
        kit.lathe((-6, -1.6, -4), [(3.5, 0), (3.5, 0.4), (1.6, 0.5), (1.6, 2.7), (3.5, 2.8), (3.5, 3.2)], (14, 8)[d], "brass", 0.58, axis=Y, caps=(True, True)); kit.beam((-6, 0, -1), (-6, 0, -3.4), 1.2, 1.0, "brass", up=X, shade=0.55)
        kit.lathe((-6, 0, -4), [(2.6, -0.9), (2.7, 0), (2.6, 0.9)], (12, 7)[d], "linen", 0.55, axis=Y); kit.rod((-4, -1.6, -4), (-4, -3.6, -4), 0.4, 0.5, 5, "T_Oak", 0.6)
        kit.bend([(-6, 0, -1.4)] + [p - Z * 1.6 for p in pts[1:]], 0.10, 3, "linen", 0.7, caps=(False, False))
    return kit


FLOOR, FOOT = "floor, middle", "its foot, middle"
props.SHEETS["E"] = {
    "SM_Bench": (bench, 0.8, 1.0, FLOOR + "; lies along x; seat at 45, no back", [180, 40, 45], "nothing: new"),
    "SM_WitnessStand": (witness_stand, 0.8, 1.0, FLOOR + " of where the witness is; faces -y; front ledge at 97.6, side ledge (+x) at 99.6, seat at 49", [124, 111, 100], "nothing: new"),
    "SM_JudgeBench": (judge_bench, 0.62, 1.0, "floor, middle of the bench itself; front is -y; the chair's seat is at (0, 62, 92)", [320, 152, 184], "nothing: new"),
    "SM_Cot": (cot, 0.75, 1.4, FLOOR + "; along x, head to +x; you lie at z 48", [190, 80, 56], "nothing: new"),
    "SM_OfficeTable": (office_table, 0.85, 1.0, FLOOR + "; drawer to +y", [120, 65, 76], "nothing: new"),
    "SM_StoveSmall": (stove_small, 1.0, 1.3, FLOOR + "; door to -y; collar for a pipe in the middle at z 95", [54, 54, 95], "nothing: new"),
    "SM_Bedstead": (bedstead, 0.7, 1.4, FLOOR + "; along x", [167, 13, 92], "nothing: new"),
    "SM_LedgerShelf": (ledger_shelf, 0.8, 1.2, FLOOR + "; its back is to +y", [93, 40, 129], "nothing: new"),
    "SM_CopyPress": (copy_press, 1.6, 1.6, FOOT, [34, 28, 34], "nothing: new"),
}
props.SHEETS["F"] = {
    "SM_CargoTools": (cargo_tools, 0.95, 1.2, FLOOR, [110, 80, 70], "nothing: new"),
    "SM_CargoGoods": (cargo_goods, 0.95, 1.2, FLOOR, [110, 80, 70], "nothing: new"),
    "SM_CargoFood": (cargo_food, 0.95, 1.2, FLOOR, [110, 80, 60], "nothing: new"),
    "SM_Bier": (bier, 0.8, 1.6, FLOOR + "; along x, head to +x", [206, 68, 31], "nothing: new"),
    "SM_Headstone": (headstone, 1.0, 1.4, "ground, middle; face to -y; 25 of it goes under the ground", [64, 24, 107], "nothing: new"),
    "SM_DoorStep": (door_step, 0.8, 1.0, FLOOR + "; front is -y", [150, 42, 26], "nothing: new"),
    "SM_Plough": (plough, 0.9, 1.3, FLOOR + "; along x, handles to -x", [233, 54, 86], "nothing: new"),
    "SM_WindowSash": (window_sash, 1.0, 1.0, "its foot, middle; along x", [100, 5, 100], "nothing: new"),
    "SM_WorkCoatHung": (coat_hung, 1.2, 1.6, "under it, z 0 at its hem; its back is to +y", [46, 12, 105], "nothing: new"),
}
props.SHEETS["G"] = {
    "SM_RecordBox": (record_box, 1.2, 1.0, FOOT + "; its tag is to -y", [45, 35, 30], "nothing: new"),
    "SM_PaperBundle": (paper_bundle, 2.0, 1.6, FOOT + "; read from -y", [24, 32, 7], "nothing: new"),
    "SM_NewspaperStack": (newspaper_stack, 1.3, 1.6, FOOT + "; read from -y", [44, 33, 45], "nothing: new"),
    "SM_LedgerOpen": (ledger_open, 2.0, 1.6, FOOT + "; read from -y", [45, 34, 4], "nothing: new"),
    "SM_CourtBook": (court_book, 2.0, 1.8, FOOT, [24, 17, 6], "nothing: new"),
    "SM_FoodCloth": (food_cloth, 1.7, 1.8, FOOT + "; room for SM_Bowl at (-4, -3)", [57, 57, 12], "nothing: new"),
    "SM_FoodClothFolded": (food_folded, 2.0, 1.8, FOOT, [20, 21, 5], "nothing: new"),
    "SM_FoodBundle": (food_bundle, 1.8, 1.8, FOOT, [27, 27, 25], "nothing: new"),
    "SM_WorkCoat": (work_coat, 1.7, 1.8, FOOT + "; collar to +y", [46, 37, 10], "nothing: new"),
    "SM_Cards": (cards, 2.6, 2.0, "table top, middle", [40, 40, 2], "nothing: new"),
    "SM_Pencil": (one_pencil, 3.0, 2.0, "middle, lying along x", [14, 1, 1], "nothing: new"),
    "SM_PencilCup": (pencil_cup, 2.6, 3.0, FOOT + "; handle to +x", [11, 8, 16], "nothing: new"),
    "SM_LetterFolded": (letter_folded, 2.4, 2.0, FOOT, [13, 20, 1], "nothing: new"),
    "SM_FoldingRule": (folding_rule, 2.6, 2.0, FOOT + "; along x", [24, 4, 2], "nothing: new"),
    "SM_SewingBox": (sewing_box, 1.9, 1.8, FOOT + "; front is -y, its lid stands open", [32, 32, 31], "nothing: new"),
    "SM_FundJar": (fund_jar, 2.0, 1.8, FOOT, [18, 18, 28], "nothing: new"),
    "SM_WaterJug": (water_jug, 2.0, 2.0, FOOT + "; handle to +x", [19, 14, 22], "nothing: new"),
    "SM_FryingPan": (frying_pan, 1.6, 1.8, FOOT + "; handle to +x", [57, 34, 9], "nothing: new"),
    "SM_Creel": (creel, 1.6, 1.8, FOOT + "; its back is to +y", [38, 22, 26], "nothing: new"),
    "SM_FishingRod": (fishing_rod, 1.0, 2.0, "the grip; the rod runs to +x", [277, 7, 9], "nothing: new"),
}
props.HUNG |= {"SM_FishingRod", "SM_WorkCoatHung"}


# --- the yard, the washing, the wagon's cover, the signal's two parts ----------------------------------------------------------

def lumber_stack(d):
    """300 x 90 x 60: sawn boards stacked with laths between."""
    kit = Yard(d, 951); top = homes.stack(kit, 150, 88, 8 if d < 2 else 1) if d < 2 else (kit.block(-150, 150, -44, 44, 8, 60, "T_Pine", 0.5), 60)[1]
    if d < 2:
        kit.push(3, (12, -14, top)); kit.board((0, 0, 0), X, Y, Z, (-11, 11), -140, 128, 3.0, "T_Pine", 0.58, back=True, segs=[0, 1]); kit.pop()
    else:
        kit.panel((0, 0, 60.2), X, Y, Z, 0, 1, 0, 1, "T_Planks", 0.4)
    return kit.settle()


def sawhorse(d):
    """100 x 50 x 75."""
    kit = Yard(d, 952)
    kit.beam((-50, 0, 69), (50, 0, 69), 9, 12, "T_Pine", shade=0.55, edge=1.0)
    for x in (-38, 38):
        for s in (-1, 1):
            kit.beam((x, s * 3, 71), (x + np.sign(x) * 4, s * 23, 0), 4, 9, "T_Pine", up=X, shade=0.5, edge=0.6 if d == 0 else 0)
        if d < 2:
            kit.board((x + np.sign(x) * 3.4, 0, 40), Y, Z, X * np.sign(x), (-6, 6), -15, 15, 2.2, "T_Planks", 0.5, segs=[0, 1], back=True)
    if d == 0:
        for x in (-20, -4, 13, 30):  # Where the saw has gone too far.
            kit.block(x, x + 0.5, -4.6, 4.6, 74.2, 75.1, "T_Rail:dark", 0.1)
        for x in (-38, 38):
            for s in (-1, 1):
                kit.lathe((x - 2, s * 5.2, 68), [(0.7, 0), (0.5, 0.3), (0.01, 0.4)], 5, "T_Rail:steel", 0.6, axis=Y * s)
    else:
        kit.block(-20, -19.5, -4.6, 4.6, 74.2, 75.1, "T_Rail:dark", 0.1)
    if d == 2:
        kit.panel((-41.4, 0, 40), Y, Z, -X, -15, 15, -6, 6, "T_Planks", 0.5)
    return kit.settle()


def rafter_pile(d):
    """400 x 60 x 40: roof timbers, squared and laid on two blocks."""
    kit = Yard(d, 953); r = kit.r
    for x in (-130, 120):
        kit.beam((x, -32, 5), (x, 32, 5), 14, 10, "T_Planks", shade=0.38)
    for row, count in enumerate((5, 4, 2)):
        for k in range(count):
            y = (k - (count - 1) / 2) * 11.6 + r.uniform(-0.6, 0.6); z = 10 + 5 + row * 10.0; slip, turn = r.uniform(-12, 12), r.uniform(-0.6, 0.6)
            kit.push(turn, (slip if d < 2 else 0, y, z)); half = 186 + r.uniform(-6, 2)
            kit.beam((-half, 0, 0), (half, 0, 0), 9, 9.6, "T_Pine", shade=0.5 + r.normal(0, 0.07), edge=0.8)
            kit.pop()
    return kit.settle()


def hung_cloth(kit, x0, x1, top, high, mat, sway=2.5, k=0.0, peg=True, y=0.0):
    """Something pegged on a line along x: it falls straight and bellies a little."""
    d = kit.detail; nx, nz = ((8, 7), (4, 4), (2, 2))[d]
    P = lambda s, t: np.array([x0 + (x1 - x0) * s, y + (sway * np.sin(np.pi * s * 2 + k) + 1.2 * np.sin(s * 11 + k)) * t ** 0.8 * (0.4 if d == 2 else 1), top - 1.6 * np.sin(np.pi * s) * (1 - t) - high * t])
    for i in range(nx):
        for j in range(nz):
            c = [(i / nx, j / nz), ((i + 1) / nx, j / nz), ((i + 1) / nx, (j + 1) / nz), (i / nx, (j + 1) / nz)]
            pts = np.array([P(*q) for q in c]); uv = [(a * (x1 - x0) / 200, -b_ * high / 200) for a, b_ in c]
            m = unit(np.cross(pts[1] - pts[0], pts[3] - pts[0])); m = m if m[1] < 0 else -m
            for s in (1, -1):
                kit.face(pts + m * 0.12 * s, m * s, uv, mat, 0.58 - 0.05 * (j == nz - 1))
    if peg and d == 0:
        for x in (x0 + 5, (x0 + x1) / 2, x1 - 5):
            kit.block(x - 0.7, x + 0.7, y - 1.2, y + 1.2, top - 5, top + 3, "T_Pine", 0.6)


def wash_line(d):
    """400 between its two posts, the line at 182; a sheet, a shirt, a blanket and a towel, moving very little."""
    kit = Yard(d, 954); n = (8, 5, 3)[d]
    for s in (-1, 1):
        kit.beam((s * 200, 0, -20), (s * 200, 0, 196), 9, 9, "T_Planks", up=X, shade=0.48, edge=1.0); kit.beam((s * 200, -26, 186), (s * 200, 26, 186), 7, 7, "T_Planks", shade=0.52, edge=0.8)
        if d < 2:
            kit.beam((s * 198, 0, 150), (s * 162, 0, 0), 5, 6, "T_Planks", up=X, shade=0.44)
    kit.bend([(-200, 0, 188), (-100, 0, 183), (0, 0, 181.4), (100, 0, 183), (200, 0, 188)] if d < 2 else [(-200, 0, 187), (0, 0, 182), (200, 0, 187)], 0.6, (5, 3, 3)[d], "T_Rail:rope", 0.6, caps=(False, False))
    hung_cloth(kit, -178, -104, 183, 118, "T_Rail:tick", 3.0, 0.3); hung_cloth(kit, 74, 150, 183, 96, "T_Rail:blanket", 2.2, 2.0)
    hung_cloth(kit, 8, 46, 181.6, 58, "T_Rail:canvas", 2.0, 4.0)
    # The shirt, by its tails.
    hung_cloth(kit, -78, -34, 182, 74, "T_Rail:canvas", 2.0, 1.0)
    if d < 2:
        for s, x in ((-1, -76), (1, -36)):
            kit.face([(x, -0.4, 118), (x - s * 8, -0.4, 108), (x + s * 13, -2.4, 72), (x + s * 23, -2.4, 78)], -Y, [(0, 0), (0.05, 0), (0.05, 0.25), (0, 0.25)], "T_Rail:canvas", 0.6); kit.face([(x, 0.4, 118), (x - s * 8, 0.4, 108), (x + s * 13, -1.6, 72), (x + s * 23, -1.6, 78)], Y, [(0, 0), (0.05, 0), (0.05, 0.25), (0, 0.25)], "T_Rail:canvas", 0.5)
    return kit.settle()


def sheet_hung(d):
    """168 x 128, its hem at z 0: one sheet as it hangs on a line, with its pegs. Both sides show."""
    kit = Yard(d, 955); hung_cloth(kit, -84, 84, 128, 127, "T_Rail:tick" if False else "T_Rooms:lime", 3.0, 0.6)
    if d:
        kit.block(-1, 1, -1, 1, 124, 130, "T_Pine", 0.6)
    return kit.settle()


def wagon_canvas(d):
    """The cover for SM_WagonBody, same origin: canvas over four hoops, x -138 to 58, 128 wide, its crown at 190, drawn in at both ends."""
    kit = Yard(d, 956); m = "T_Rail:canvas"; low, high, half = 98.0, 190.0, 64.0
    n = (14, 9, 6)[d]
    def rib(x, f=1.0, sag=0.0):
        """From one side over to the other: straight for a hand's breadth, then round."""
        return [np.array([x, -np.cos(t) * half * f, low + (high - low) * (np.sin(t) ** 0.62) * (0.5 + 0.5 * f) - sag]) for t in np.linspace(0, np.pi, n + 1)]
    hoops = (-132, -70, -8, 52)
    rows = [rib(-141, 0.80), rib(-138, 0.94)]
    for a, c in zip(hoops, hoops[1:]):
        rows += [rib(a)] + ([rib((a + c) / 2, 0.985, 2.4)] if d < 2 else [])
    rows += [rib(hoops[-1]), rib(58, 0.94), rib(61, 0.80)]
    across = np.linspace(0, 1.0, n + 1)
    for p, q in zip(rows, rows[1:]):
        for k in range(n):
            quad = np.array([p[k], q[k], q[k + 1], p[k + 1]]); mid = np.array([quad[:, 0].mean(), 0, low + 20])
            g = np.cross(quad[2] - quad[0], quad[3] - quad[1]); g = unit(g if g @ (quad.mean(axis=0) - mid) > 0 else -g)
            uv = [(v[0] / 200, across[j]) for v, j in zip(quad, (k, k, k + 1, k + 1))]
            kit.face(quad, g, uv, m, 0.58); kit.face(quad - g * 0.5, -g, uv, m, 0.24)
    for x in hoops:
        kit.bend([v * np.array([1, 0.975, 1]) - Z * 1.6 for v in rib(x)], 1.5, (6, 4, 3)[d], "T_Oak", 0.5, caps=(False, False))
        if d < 2:
            kit.bend([v + (v - np.array([x, 0, low])) / max(np.linalg.norm(v - np.array([x, 0, low])), 1) * 0.6 for v in rib(x)], 0.5, 4 if d == 0 else 3, "T_Rail:rope", 0.55, caps=(False, False))
            for s in (-1, 1):
                kit.rod((x, s * half, low + 2), (x + 2, s * (half + 1), low - 16), 0.5, 0.5, 4, "T_Rail:rope", 0.55)
    for x, s in ((-140, -1), (60, 1)):  # Drawn nearly shut: what is inside is nobody's business yet.
        f = rib(x, 0.80); eye = np.array([x + s * 5, 0, low + 46.0])
        for k in range(n):
            g = X * s
            inner = [eye + (v - eye) * 0.22 for v in (f[k], f[k + 1])]
            kit.face([f[k], f[k + 1], inner[1], inner[0]], unit(g + 0.35 * unit(f[k] - eye)), [(across[k], 0), (across[k + 1], 0), (across[k + 1], 0.2), (across[k], 0.2)], m, 0.50 + 0.10 * (k % 2))
        kit.face([eye + (v - eye) * 0.23 - X * s * 1.0 for v in f[:-1]], X * s, [(0.1, 0.1)] * n, "T_Rail:dark", 0.05)
        kit.face([v for v in f], -X * s, [(v[1] / 200, v[2] / 200) for v in f], m, 0.2)
    return kit.settle()


def signal_arm(d):
    """The arm alone, for one that moves. Origin: its pivot. It lies out to +x, its painted face to +y. Turned down by 58 it is clear, and the green glass comes where the red was."""
    kit = Yard(d, 957)
    for y, m, front in ((1.2, Y, True), (-1.2, -Y, False)):
        for a, c, mat in ((14, 104, "red"), (104, 120, "white"), (120, 148, "red")):
            h0, h1 = (11 + 4 * (u - 14) / 134 for u in (a, c))
            kit.face([(a, y, -h0), (c, y, -h1), (c, y, h1), (a, y, h0)], m, [(0, 0), ((c - a) / 200, 0), ((c - a) / 200, 0.1), (0, 0.1)], "T_Rail:" + (mat if front else {"red": "white", "white": "black"}[mat]), 0.6)
    for a, c, m in (((14, 11), (148, 15), Z), ((14, -11), (148, -15), -Z), ((148, -15), (148, 15), X)):
        kit.face([(a[0], -1.2, a[1]), (a[0], 1.2, a[1]), (c[0], 1.2, c[1]), (c[0], -1.2, c[1])], m, [(0, 0), (0, 0.01), (0.2, 0.01), (0.2, 0)], "T_Rail:red", 0.68)
    kit.block(-14, 28, 1.2, 3.4, -6, 6, "T_Rail:black", 0.55, edge=0.5); kit.lathe((0, 5, 0), [(7, 0), (7, 3), (3, 3.6), (3, 8)] if d < 2 else [(7, 0), (3, 9)], (12, 7, 5)[d], "T_Rail:black", 0.58, axis=-Y, caps=(True, False))
    for x, z, lens in ((-26, 0, "lensred"), (-13.8, -22, "lensgreen")):
        n = (14, 8, 6)[d]
        kit.lathe((x, 0, z), [(11, -1.4), (12.4, 0), (11, 1.4), (10, 0), (11, -1.4)], n, "T_Rail:black", 0.6, axis=Y)
        ring = [np.array([np.cos(PI2 * k / n) * 10.6, 0, np.sin(PI2 * k / n) * 10.6]) for k in range(n)]
        for s in (-1, 1):
            kit.face([np.array([x, s * 0.4, z]) + v for v in ring], Y * s, [(0.5 + v[0] / 22, 0.5 + v[2] / 22) for v in ring], "T_Rail!" + lens, 0.66)
    if d < 2:
        kit.beam((-6, 0, -4), (-8, 0, -13), 3, 4, "T_Rail:black", up=X, shade=0.55)
    return kit.settle()


def signal_post_bare(d):
    """SM_SignalPost without its arm: SM_SignalArm goes at (0, -16, 418) turned 180, or, with the post turned 180, at (0, 16, 418) as it is."""
    kit = Yard(d, 958)
    kit.lathe((0, 0, -20), [(13, 0), (12, 20), (8, 455), (8, 462)], (8, 6, 4)[d], "T_Planks", 0.5, smooth=False)
    kit.lathe((0, 0, 440), [(10, 0), (10, 2), (5.6, 4), (2, 7), (3.4, 9), (0.01, 10)] if d < 2 else [(9, 0), (0.01, 10)], (12, 8, 4)[d], "T_Rail:black", 0.6)
    for a in range(4) if d < 2 else ():
        t = a * np.pi / 2 + 0.4; w = np.array([np.cos(t), np.sin(t), 0]); kit.beam(w * 42 + Z * 2, w * 11 + Z * 44, 9, 9, "T_Planks", shade=0.42)
    kit.rod((0, -6, 418), (0, -13, 418), 3, 3, (9, 6, 4)[d], "T_Rail:black", 0.55)
    kit.block(18, 34, -10, 8, 406, 428, "T_Rail:black", 0.55, edge=1.0); kit.lathe((26, -1, 428), [(8, 0), (5, 4), (5, 7), (7, 8), (0.01, 11)], (10, 7, 4)[d], "T_Rail:black", 0.6); kit.beam((6, -1, 402), (36, -1, 402), 14, 5, "T_Rail:black", shade=0.5)
    if d < 2:
        kit.lathe((26, -10, 418), [(6.4, 0), (6.4, 1.6), (0.01, 2.4)], (12, 7)[d], "T_Rail:lens", 0.7, axis=-Y)
        for x in (-16, 16):
            kit.beam((x, 26, 0), (x * 0.9, 13, 372), 3, 6, "T_Rail:black", up=Y, shade=0.52)
        for z in np.arange(26, 366, 30):
            y = 26 - 13 * z / 372; kit.rod((-16, y, z), (16, y, z), 1.1, 1.1, 5 if d == 0 else 3, "T_Rail:rust", 0.56, caps=(False, False))
        kit.rod((-12, -9, 414), (-15, -14, 60), 1.0, 1.0, 5 if d == 0 else 3, "T_Rail:steel", 0.58)
        kit.beam((-15, -14, 62), (-19, -34, 100), 2.4, 5, "T_Rail:steel", shade=0.58); kit.block(-24, -8, -20, -8, 40, 66, "T_Rail:black", 0.5, edge=0.8)
    return kit.settle()


PIECES = {}
rail.piece("SM_LumberStack", lumber_stack, FLOOR + "; boards along x", "300 x 90 x 60", [300, 90, 62], PIECES, reach=60.0)
rail.piece("SM_Sawhorse", sawhorse, FLOOR + "; its beam is along x", "100 x 50 x 75", [100, 50, 75], PIECES, reach=60.0)
rail.piece("SM_RafterPile", rafter_pile, FLOOR + "; timbers along x", "400 x 60 x 40", [400, 64, 40], PIECES, reach=50.0)
rail.piece("SM_WashLine", wash_line, "ground, middle; the line is along x", "posts at x -200 and 200; the line's middle is at z 181", [409, 52, 196], PIECES, reach=80.0)
rail.piece("SM_SheetHung", sheet_hung, "under it, z 0 at its hem; along x", "one sheet with its pegs, no line", [168, 8, 131], PIECES, ground=False, reach=60.0)
rail.piece("SM_WagonCanvas", wagon_canvas, "the same as SM_WagonBody: ground, under the middle of the bed", "covers x -141 to 65; crown at z 190", [206, 132, 192], PIECES, ground=False, reach=90.0)
rail.piece("SM_SignalArm", signal_arm, "its pivot", "arm to +x, painted face to +y; pitch 0 is stop, pitch -58 is clear", [187, 9, 45], PIECES, ground=False, reach=40.0)
rail.piece("SM_SignalPostBare", signal_post_bare, "middle of its foot, ground level; read from -y", "pivot at (0, -16, 418); lamp's glass (26, -12, 418), behind the red glass", [86, 86, 450], PIECES)


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    letters = [k for k in "EFG" if not wanted or k in wanted or set(props.SHEETS[k]) & set(wanted)]
    if letters:
        mixed = paints()
        for letter in letters:
            props.paint_sheet(letter, mixed, "things")
    rail.build(PIECES, [n for n in PIECES if not wanted or n in wanted], "things")
