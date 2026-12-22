"""The iron hand press, whole and in parts, and the desks, chair and other things of the two offices, the cottage and the press room.

blender -b --factory-startup -P art/blender/press.py -- [C | D | SM_Name ...]      (nothing named: everything)

C is the furniture's sheet, D the press's; naming one thing repaints its whole sheet. Axes are Unreal's, as in buildings.py.
The press is our own design, of a kind any small town had by 1900: an iron arch, a bed on rails, a platen pulled down by a bar.
Its parts and their places from the frame's origin are PARTS below, and go into the manifest. The look waits for the owner.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings
import props
from buildings import Kit, X, Y, Z, unit, ramp, streaks
from props import PI2, ring_handle

# Where each loose part sits on SM_PressFrame, in Unreal's axes, no turn. The links are only on the whole press.
PARTS = {"SM_PressFrame": (0, 0, 0), "SM_PressPlaten": (0, 16, 92), "SM_PressRollers": (0, -34, 74.5), "SM_PressInkDisc": (-41, -22, 86), "SM_WagonSpring": (0, 16, 141.8), "_PressLinks": (0, 0, 0)}


def paints():
    out = props.paints()
    s = (512, 512); n = 512
    soft = lambda seed: 0.10 * paint.noise(s, 9, seed) + 0.05 * paint.noise(s, 34, seed + 1)
    mix = lambda value, stops, size=6: paint.brush(ramp(value, stops), size)
    y, x = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
    # Darker woods, cut from the same boards.
    for name, stops in (("T_Walnut", [(46, 33, 28), (76, 54, 42), (106, 78, 58), (138, 106, 80)]), ("T_Oak", [(66, 50, 36), (104, 80, 56), (138, 110, 78), (170, 142, 106)])):
        out[name] = paint.palette(out["T_Pine"], stops, keep=0.2, contrast=1.15); buildings.STRIPS[name] = buildings.STRIPS["T_Pine"]
    # The press is black enamel worn to grey iron, and bright steel where hands and work rub it.
    worn = paint.smooth(1.1, 1.9, paint.noise(s, 10, 301) + 0.5 * paint.noise(s, 40, 302))[:, :, None]
    out["japan"] = mix(0.46 + soft(303), [(44, 46, 48), (64, 66, 67), (88, 89, 88), (120, 119, 114)], 7) * (1 - 0.6 * worn) + mix(0.5 + soft(305), [(88, 82, 76), (118, 110, 101), (146, 138, 126)]) * 0.6 * worn
    out["bright"] = mix(0.56 + soft(307) + 0.06 * streaks(s, 50, 2, 309), [(98, 98, 98), (132, 132, 129), (166, 164, 157), (200, 196, 186)])
    out["rust"] = mix(0.5 + soft(311) + 0.08 * paint.noise(s, 60, 313), [(66, 52, 46), (94, 74, 62), (122, 98, 80), (146, 124, 102)])
    sheen = paint.smooth(0.4, 1.6, streaks(s, 70, 6, 315))
    out["ink"] = mix(0.34 + soft(317) + 0.28 * sheen, [(22, 22, 25), (34, 35, 40), (56, 58, 64), (96, 100, 106)])
    out["roller"] = mix(0.42 + soft(319) + 0.10 * streaks(s, 60, 2, 321), [(34, 28, 26), (54, 44, 39), (78, 64, 55), (108, 90, 76)])
    # Type standing in a forme or lying in its case: small squares of dull metal, no letters.
    r = np.random.default_rng(323)
    cell = r.random((64, 64))[(y // 8) % 64, (x // 8) % 64]
    gap = np.minimum(np.minimum(x % 8, 7 - x % 8), np.minimum(y % 8, 7 - y % 8))
    out["type"] = paint.brush(ramp(0.30 + 0.45 * cell + 0.08 * paint.noise(s, 12, 325), [(52, 51, 52), (86, 85, 84), (120, 118, 113), (156, 152, 143)]), 2) * (0.55 + 0.45 * paint.smooth(-0.5, 1.5, gap))[:, :, None]
    out["zinc"] = mix(0.55 + soft(327) + 0.10 * paint.noise(s, 26, 329), [(98, 104, 106), (130, 136, 136), (160, 165, 162), (190, 192, 186)], 8)
    out["butcher"] = mix(0.55 + soft(331) + 0.05 * streaks(s, 60, 2, 333), [(130, 104, 74), (162, 133, 97), (188, 159, 120), (208, 182, 146)], 5)
    out["canvas"] = mix(0.5 + soft(335) + 0.05 * streaks(s, 26, 1.0, 337) + 0.05 * streaks(s, 26, 1.0, 338).T, [(84, 82, 66), (110, 107, 87), (136, 132, 110)], 4)
    out["leather"] = mix(0.5 + soft(339), [(60, 42, 32), (88, 62, 46), (116, 86, 64)])
    out["sheet"] = printed()
    plan = np.zeros((512, 512), dtype=np.float32)
    for a, c, e, f in ((60, 60, 450, 63), (60, 60, 63, 400), (447, 60, 450, 400), (60, 397, 450, 400), (230, 60, 233, 260), (60, 257, 340, 260), (340, 257, 343, 400), (120, 330, 220, 332)):
        plan[c:f + 1, a:e + 1] = 0.7
    out["plan"] = out["butcher"] * (1 - 0.55 * paint.blur(plan, 0.8)[:, :, None])
    return out


def printed():
    """Mercy's first notice, before anybody writes it: bars for headings, broken lines for type, one rule in card red."""
    from county import marks
    n = 512; s = (n, n)
    r = np.random.default_rng(1903); ink = np.zeros(s, dtype=np.float32)
    paper = ramp(0.66 + 0.06 * paint.noise(s, 6, 351) + 0.03 * paint.noise(s, 60, 352), [(186, 176, 152), (208, 199, 176), (224, 217, 197), (234, 228, 211)])
    marks(r, ink, 70, 442, 436, 40, 0.95, 0.7); marks(r, ink, 130, 382, 396, 20, 0.9, 0.6)
    for row in range(17):
        marks(r, ink, 56, 456 if row % 6 != 5 else 270, 340 - row * 16, 7, 0.72)
    marks(r, ink, 150, 362, 36, 14, 0.85, 0.5)
    ink = ink * (0.86 + 0.10 * paint.noise(s, 26, 353))  # Where the first pull was light.
    red = np.zeros(s, dtype=np.float32); red[371:379, 56:456] = 1
    out = paper * (1 - 0.88 * ink[:, :, None]) + np.array([38, 35, 34]) / 255 * 0.88 * ink[:, :, None]
    red = (red * (0.93 + 0.05 * paint.noise(s, 30, 354)))[:, :, None]
    return out * (1 - red) + np.array([179, 25, 43]) / 255 * red


props.WHOLE |= {"sheet", "plan"}


# --- furniture ---------------------------------------------------------------------------------------------------------------

def box_(kit, x0, x1, y0, y1, z0, z1, mat, shade=0.5, edge=0.6):
    kit.beam((x0, (y0 + y1) / 2, (z0 + z1) / 2), (x1, (y0 + y1) / 2, (z0 + z1) / 2), y1 - y0, z1 - z0, mat, shade=shade, edge=edge)


def drawer(kit, x0, x1, y, z0, z1, mat, pull="brass"):
    """A drawer front on the +y side of a desk, with a cup pull."""
    d = kit.detail
    kit.board((0, y, 0), X, Z, Y, (z0 + 0.8, z1 - 0.8), x0 + 0.8, x1 - 0.8, 1.6, mat, 0.55 + kit.r.normal(0, 0.03), segs=[0, 1], edge=0.5)
    if d < 2:
        m, z = (x0 + x1) / 2, (z0 + z1) / 2
        kit.beam((m - 5, y + 2.8, z + 0.6), (m + 5, y + 2.8, z + 0.6), 2.6, 2.4, pull, shade=0.6, edge=0.5)


def desk_top(kit, wide, deep, z, mat, thick=3.4, boards=4):
    lines = np.linspace(-deep / 2, deep / 2, boards + 1)
    for a, c in zip(lines, lines[1:]) if kit.detail < 2 else ((-deep / 2, deep / 2),):
        kit.board((0, 0, z - thick), X, Y, Z, (a + 0.1, c - 0.1), -wide / 2, wide / 2, thick, mat, 0.55 + kit.r.normal(0, 0.03), back=True, edge=0.7, segs=[0, 1])


def law_desk(d):
    """160 x 80 x 76: two pedestals of drawers to the lawyer's side (+y), panels to the client (-y), a green blotter let into the top."""
    kit = Kit(d, 501); w = "T_Walnut"
    desk_top(kit, 160, 80, 76, w)
    if d < 2:
        kit.board((0, 0, 76.02), X, Y, Z, (-4, 32), -34, 34, 0.25, "cloth1", 0.46, segs=[0, 1], edge=0)
        box_(kit, -78, 78, -38, 38, 70.4, 72.6, w, 0.42)
    for s in (-1, 1):
        x0, x1 = sorted((s * 77, s * 33))
        box_(kit, x0, x1, -36, 34, 5, 70.6, w, 0.46)
        box_(kit, x0 + 1.5, x1 - 1.5, -34, 32, 0, 5, w, 0.30)
        for z0, z1 in ((7, 30), (31, 49), (50, 69)) if d < 2 else ():
            drawer(kit, x0 + 1.5, x1 - 1.5, 34, z0, z1, w)
        if d < 2:  # Raised panels on the outer sides.
            kit.board((s * 77, 0, 0), Z, Y, X * s, (-28, 27), 13, 63, 1.0, w, 0.56, segs=[0, 1], edge=0.6)
            kit.board((0, -36, 0), Z, X, -Y, (x0 + 5, x1 - 5), 13, 63, 1.0, w, 0.56, segs=[0, 1], edge=0.6)
    box_(kit, -33, 33, -34, -31, 18, 70.6, w, 0.44)
    if d < 2:
        kit.board((0, -34, 0), Z, X, -Y, (-27, 27), 25, 64, 1.0, w, 0.55, segs=[0, 1], edge=0.6)
        drawer(kit, -32, 32, 34, 62, 70, w); box_(kit, -33, 33, -31, 34, 62, 70.4, w, 0.4)
        # An ink stand in the corner, out of the way of the papers.
        box_(kit, 48, 68, -33, -21, 76, 78, w, 0.6)
        for x in (53, 63):
            kit.lathe((x, -27, 78), [(2.9, 0), (2.9, 3.2), (1.6, 4.2), (1.6, 5.4)], (10, 6)[d], "glass" if x < 60 else "ink", 0.5, caps=(False, True))
        kit.rod((49, -22, 78.4), (67, -20, 78.4), 0.45, 0.3, 5, "T_Oak", 0.6)
    return kit


def sheriff_desk(d):
    """150 x 78 x 76: a plain oak table-desk with one stack of drawers, scarred, a warrant book closed on the corner."""
    kit = Kit(d, 502); w = "T_Oak"
    desk_top(kit, 150, 78, 76, w, 3.8, 4)
    box_(kit, -69, 69, -33, -30.4, 58, 72.4, w, 0.46); box_(kit, -69, 24, 30.4, 33, 60, 72.4, w, 0.46)
    for x in (-68, 68):
        box_(kit, x - 1.3, x + 1.3, -32, 32, 58, 72.4, w, 0.44)
        for y in (-32, 32):
            if x < 0 or y < 0 or d == 2:
                kit.beam((x, y, 0), (x, y, 72), 6.4, 6.4, w, up=X, shade=0.5, edge=0.8)
    box_(kit, 26, 70, -30, 33, 8, 72.4, w, 0.44)
    for z0, z1 in ((10, 30), (31, 51), (52, 71)) if d < 2 else ():
        drawer(kit, 27, 69, 33, z0, z1, w, "T_Iron")
    if d < 2:
        for x in (31, 65):
            for y in (-25, 28):
                kit.beam((x, y, 0), (x, y, 8), 5, 5, w, up=X, shade=0.4, ends=(False, False))
        drawer(kit, -40, 8, 33, 61, 71.5, w, "T_Iron")
        kit.board((-67, 0, 0), Y, Z, -X, (12, 17), -30, 30, 2.4, w, 0.46, segs=[0, 1], back=True)
        kit.push(-14, (-52, -18, 76))  # The book.
        box_(kit, -12, 12, -16, 16, 0, 0.7, "cloth3", 0.5, 0); box_(kit, -11.4, 11.6, -15.3, 15.3, 0.7, 3.5, "page", 0.5, 0); box_(kit, -12, 12, -16, 16, 3.5, 4.3, "cloth3", 0.58, 0.3); box_(kit, -12.7, -11.2, -16, 16, 0, 4.3, "cloth3", 0.5, 0.3)
        kit.pop()
    return kit


def chair(d):
    """45 x 45 x 92, seat at 46; the sitter faces -y. Four turned legs, a dished seat, spindles under a bent rail."""
    kit = Kit(d, 503); w = "T_Oak"; n = (9, 6, 4)[d]
    if d < 2:
        for a, c in ((-21.5, -7), (-7, 7.5), (7.5, 21.5)):
            kit.board((0, 0, 43), Y, X, Z, (a + 0.1, c - 0.1), -22 + 0.8 * abs(a + c) / 14, 20, 3.2, w, 0.58, back=True, edge=0.9, segs=[0, 1])
    else:
        box_(kit, -21.5, 21.5, -22, 20, 43, 46.2, w, 0.56)
    turned = [(1.5, 0), (1.9, 7), (2.5, 14), (1.7, 17), (2.3, 19), (2.5, 30), (1.6, 43.5)] if d == 0 else [(1.6, 0), (2.3, 16), (1.8, 43.5)] if d == 1 else [(2, 0), (2, 43.5)]
    for sx in (-1, 1):
        for y0, y1 in ((-20.5, -16.5), (21, 15)):
            foot, top = np.array([sx * 21, y0, 0.0]), np.array([sx * 16.5, y1, 43.5])
            kit.lathe(foot, [(r, z / 43.5 * np.linalg.norm(top - foot)) for r, z in turned], n, w, 0.5, axis=top - foot, caps=(d < 2, False))
    if d < 2:
        for a, c in (((-19.2, -19, 15), (19.2, -19, 15)), ((-19.6, 19.3, 12), (19.6, 19.3, 12)), ((-19, -18.6, 19), (-19, 18.2, 19)), ((19, -18.6, 19), (19, 18.2, 19))):
            kit.rod(a, c, 1.2, 1.2, 7 if d == 0 else 4, w, 0.52, caps=(False, False))
    # The back leans; its rail bends round the sitter.
    bow = [np.array([x, 21.0 - 0.0083 * x * x, 86.5]) for x in np.linspace(-21, 21, (9, 6, 3)[d])]
    for p, q in zip(bow, bow[1:]):
        kit.beam(p, q, 2.4, 10.5, w, shade=0.60, edge=0.8, ends=(False, False))
    for x in (-21, 21):
        kit.panel((x, 18.0, 0), Y, Z, X * np.sign(x), -1.3, 1.3, 81.3, 91.7, w, 0.5)
    for x in np.linspace(-17, 17, (7, 5, 3)[d]):
        kit.rod((x * 0.94, 17.5, 45), (x, 21.0 - 0.0083 * x * x, 82.5), 1.0 if abs(x) < 16 else 1.5, 0.9 if abs(x) < 16 else 1.3, (7, 4, 3)[d], w, 0.52, caps=(False, False))
    return kit


def type_case(d):
    """90 x 60 x 110: a case of type, sloped to the hand, on a stand with more cases slid in below it. The compositor stands at -y."""
    kit = Kit(d, 504); w = "T_Oak"
    for x in (-41, 41):
        for y, top in ((-26, 84), (26, 100)):
            kit.beam((x, y, 0), (x, y, top), 6, 6, w, up=X, shade=0.48, edge=0.8, ends=(d < 2, False))
        for z in (14, 66) if d < 2 else (40,):
            kit.beam((x, -26, z), (x, 26, z), 3, 7, w, shade=0.46, ends=(False, False))
    kit.beam((-41, 27, 30), (41, 27, 30), 2.4, 9, w, shade=0.44, ends=(False, False))
    for k, z in enumerate((28, 40, 52, 64)):  # Cases waiting in their runners.
        out = -29 - (5 if k == 2 else 0)
        box_(kit, -37.6, 37.6, out, 26, z, z + 6, w, 0.44 + 0.04 * k)
        if d < 2:
            for x in (-20, 20):
                kit.beam((x - 4, out - 1.0, z + 3), (x + 4, out - 1.0, z + 3), 2.2, 2.0, "brass", shade=0.6, edge=0.4)
            kit.board((0, out, z + 3), X, Z, -Y, (-1.8, 1.8), -6, 6, 0.2, "page", 0.55, segs=[0, 1], edge=0)
    tilt = np.degrees(np.arctan2(20.0, 58.0))
    kit.push(0, (0, 0, 95.5), roll=tilt)  # +y tips up.
    box_(kit, -45, 45, -30.5, 30.5, -3.4, -2.2, w, 0.4, 0)
    kit.panel((0, 0, -2.0), X, Y, Z, -44, 44, -30, 30, "T_Walnut", 0.2)
    for y in (-30, 30):
        kit.beam((-45, y, -0.2), (45, y, -0.2), 1.6, 6.4 if y < 0 else 7.4, w, shade=0.6, edge=0.5)
    for x in (-44.4, 44.4):
        kit.beam((x, -30, -0.2), (x, 30, -0.2), 1.4, 6.4, w, shade=0.58, edge=0.5)
    r = np.random.default_rng(9)
    cols, rows = (13, 6) if d == 0 else (8, 4) if d == 1 else (2, 2)
    xs, ys = np.linspace(-43.6, 43.6, cols + 1), np.linspace(-29, 29, rows + 1)
    if d < 2:
        for x in xs[1:-1]:
            wide = 1.4 if d == 0 and abs(x) < 4 else 0.7
            kit.beam((x, -29.4, -0.2), (x, 29.4, -0.2), wide, 3.6, w, shade=0.62, edge=0, ends=(False, False))
        for y in ys[1:-1]:
            kit.beam((-43.8, y, -0.3), (43.8, y, -0.3), 0.7, 3.3, w, shade=0.60, edge=0, ends=(False, False))
    for i in range(cols):  # Some boxes full, some near empty.
        for j in range(rows):
            deep = r.uniform(-1.7, 0.5)
            kit.panel((0, 0, deep), X, Y, Z, xs[i] + 0.3, xs[i + 1] - 0.3, ys[j] + 0.3, ys[j + 1] - 0.3, "type", 0.50 + r.normal(0, 0.10), loose=True)
    if d < 2:  # A composing stick left across the corner, three lines set in it.
        kit.push(24, (22, -16, 3.4))
        box_(kit, -13, 13, -3, 3, 0, 0.5, "bright", 0.6, 0); box_(kit, -13, 13, 2.6, 3.2, 0, 2.4, "bright", 0.66, 0); box_(kit, -13, -12.4, -3, 3, 0, 2.4, "bright", 0.6, 0); box_(kit, 5, 5.8, -3, 3, 0, 2.4, "brass", 0.6, 0)
        box_(kit, -12.2, 4.6, -0.6, 2.4, 0.5, 2.6, "type", 0.55, 0)
        kit.pop()
    kit.pop()
    return kit


def printed_sheet(d):
    """30 x 42, lying at z 0; its head is at +y. One corner has not settled."""
    kit = Kit(d, 505)
    nx, ny = ((6, 8), (3, 4), (1, 1))[d]
    lift = lambda u, v: (0.12 + 0.9 * max(0.0, u + v - 1.35) ** 2 * 5 + 0.25 * np.sin(u * 4 + 1) * np.sin(v * 5) ** 2 * (d == 0)) if d < 2 else 0.1
    P = lambda u, v: np.array([15 - 30 * u, -21 + 42 * v, max(0.05, lift(u, v))])  # Read from -y, with its left at +x.
    for i in range(nx):
        for j in range(ny):
            c = [(i / nx, j / ny), ((i + 1) / nx, j / ny), ((i + 1) / nx, (j + 1) / ny), (i / nx, (j + 1) / ny)]
            kit.face([P(*q) for q in c], Z, c, "sheet", 0.55)
            kit.face([P(*q) - Z * 0.04 for q in c], -Z, [(a * 0.2, b * 0.2) for a, b in c], "page", 0.4)
    return kit


def washtub(d):
    """60 across, 30 high: galvanised, ribbed, two drop handles."""
    kit = Kit(d, 506); n = (28, 14, 8)[d]
    kit.lathe((0, 0, 0), [(24, 0), (24.6, 0.8), (26.0, 9), (26.9, 10), (26.4, 11), (27.6, 20), (28.5, 21), (28.0, 22), (29.0, 28.4), (30, 29), (30, 30), (28.8, 30), (28.4, 28.5), (24.0, 2.0), (0.01, 1.8)] if d == 0 else [(24, 0), (29, 28.6), (30, 30), (28.6, 30), (23.8, 2), (0.01, 1.8)] if d == 1 else [(24, 0), (30, 30), (24, 2), (0.01, 1.8)],
        n, "zinc", [0.32, 0.42, 0.50, 0.68, 0.46, 0.54, 0.70, 0.50, 0.56, 0.74, 0.78, 0.68, 0.5, 0.26, 0.36] if d == 0 else 0.5, caps=(True, False), repeat=1.6)
    for s in (-1, 1) if d < 2 else ():
        kit.beam((s * 28.6, -6, 23), (s * 28.6, 6, 23), 1.6, 5, "zinc", shade=0.6, edge=0.4)
        kit.bend([(s * 29.6, -5.5, 23.5), (s * 32.0, -5.2, 19), (s * 32.0, 5.2, 19), (s * 29.6, 5.5, 23.5)], 0.7, 6 if d == 0 else 4, "T_Iron", 0.6, caps=(False, False))
    return kit


def trunk(d):
    """80 x 45 x 50: canvas over boards, oak slats, iron corners, two straps. Its front is -y."""
    kit = Kit(d, 507)
    hx, hy = 39, 21.4
    box_(kit, -hx, hx, -hy, hy, 1.5, 34, "canvas", 0.48, 0)
    curve = [(-hy, 34.6), (-hy + 1.2, 42), (-hy * 0.58, 46.6), (0, 48.2), (hy * 0.58, 46.6), (hy - 1.2, 42), (hy, 34.6)] if d < 2 else [(-hy, 34.6), (-hy * 0.6, 47), (hy * 0.6, 47), (hy, 34.6)]
    run = 0.0
    for (y0, z0), (y1, z1) in zip(curve, curve[1:]):
        n = unit(np.array([0, z0 - z1, y1 - y0]) * (1 if y1 > y0 else 1)); long = np.hypot(y1 - y0, z1 - z0)
        kit.face([(-hx, y0, z0), (hx, y0, z0), (hx, y1, z1), (-hx, y1, z1)], n if n @ np.array([0, (y0 + y1) / 2, 14]) > 0 else -n, [(0, run / 200), (0.39, run / 200), (0.39, (run + long) / 200), (0, (run + long) / 200)], "canvas", 0.54); run += long
    for x, s in ((-hx, -1), (hx, 1)):
        mid = np.array([x, 0, 38.0])
        for (y0, z0), (y1, z1) in zip(curve, curve[1:]):
            kit.face([mid, (x, y0, z0), (x, y1, z1)], X * s, [(0.1, 0.19), (0.1 + y0 / 200, z0 / 200), (0.1 + y1 / 200, z1 / 200)], "canvas", 0.46)
        kit.face([mid, (x, curve[0][0], curve[0][1]), (x, curve[-1][0], curve[-1][1])], X * s, [(0.1, 0.19), (0, 0.17), (0.2, 0.17)], "canvas", 0.46)
    if d == 2:
        box_(kit, -hx - 0.6, hx + 0.6, -hy - 0.6, hy + 0.6, 31.5, 35, "T_Oak", 0.5, 0)
        return kit
    for z in (2.6, 32.0, 36.6):
        for s in (-1, 1):
            kit.board((0, s * hy, z), X, Z, Y * s, (-1.9, 1.9), -hx - 0.8, hx + 0.8, 1.2, "T_Oak", 0.56, segs=[0, 1], edge=0.4)
            kit.board((s * hx, 0, z), Y, Z, X * s, (-1.9, 1.9), -hy - 0.8, hy + 0.8, 1.2, "T_Oak", 0.52, segs=[0, 1], edge=0.4)
    for y in (-hy * 0.56, 0, hy * 0.56):  # Slats along the lid.
        z = 48.2 if y == 0 else 46.8
        kit.board((0, y, z - 0.2), X, Y, unit([0, y * 0.018, 1]), (-2, 2), -hx - 0.6, hx + 0.6, 1.2, "T_Oak", 0.60, segs=[0, 1], edge=0.4)
    for x in (-38.4, 38.4):
        for s in (-1, 1):
            kit.board((x, s * hy, 0), Z, X, Y * s, (-1.9, 1.9), 1, 34, 1.3, "T_Oak", 0.52, segs=[0, 1], edge=0.4)
            for z in (4, 31):  # Iron on every corner.
                box_(kit, x - 2.8, x + 2.8, s * (hy + 0.2) - 1.7, s * (hy + 0.2) + 1.7, z - 3.2, z + 3.2, "T_Iron", 0.6, 0.5)
    for x in (-19, 19):  # Straps, buckled in front.
        kit.board((x, -hy - 1.2, 0), Z, X, -Y, (-2, 2), 1, 35, 0.6, "leather", 0.5, segs=[0, 1], edge=0.2); kit.board((x, hy + 1.2, 0), Z, X, Y, (-2, 2), 1, 35, 0.6, "leather", 0.45, segs=[0, 1], edge=0.2)
        path = [(-hy - 1.4, 35), (-hy - 0.2, 43), (-hy * 0.58, 48.6), (0, 50.0), (hy * 0.58, 48.6), (hy + 0.2, 43), (hy + 1.4, 35)]
        for (y0, z0), (y1, z1) in zip(path, path[1:]):
            kit.beam((x, y0, z0), (x, y1, z1), 4, 0.7, "leather", up=unit([0, z0 - z1, y1 - y0]), shade=0.54, edge=0, ends=(False, False))
        box_(kit, x - 2.8, x + 2.8, -hy - 2.8, -hy - 1.9, 25, 30, "brass", 0.62, 0.3)
    box_(kit, -4.5, 4.5, -hy - 1.8, -hy, 26, 35.5, "brass", 0.6, 0.4); box_(kit, -0.7, 0.7, -hy - 1.95, -hy - 1.7, 29, 32, "T_Iron", 0.1, 0)
    for s in (-1, 1):
        kit.bend([(s * (hx + 0.4), -8, 21), (s * (hx + 2.4), -6, 19.5), (s * (hx + 2.4), 6, 19.5), (s * (hx + 0.4), 8, 21)], 1.1, 6 if d == 0 else 4, "leather", 0.55)
        for y in (-8, 8):
            box_(kit, s * (hx + 0.4) - 0.8, s * (hx + 0.4) + 0.8, y - 2.2, y + 2.2, 18.6, 23.4, "T_Iron", 0.55, 0.3)
    return kit


def rolled_plan(d):
    """Nathan's house on butcher paper: 60 long, lying along x, tied once with string; the outer turn has sprung a little."""
    kit = Kit(d, 508); r0 = 4.6
    steps = (44, 18, 8)[d]; turns = (2.6, 1.4, 1.0)[d]
    curl = lambda t: (4.6 - 1.5 * t + (1.6 * max(0, 0.16 - t) / 0.16) ** 1.0) if d < 2 else 4.6
    path = []
    for k in range(steps + 1):
        t = k / steps; a = -0.9 - t * turns * PI2
        path.append(np.array([0, np.cos(a) * curl(t), r0 + np.sin(a) * curl(t)]))
    low = min(p[2] for p in path)
    path = [p - Z * low for p in path]
    middle = np.array([0, 0, r0 - low])
    out = [unit(p - middle) for p in path]
    for k in range(steps):
        a, c, na, nc = path[k], path[k + 1], out[k], out[k + 1]
        skew = lambda s, k: s * (30 - (0.9 * k / steps if d == 0 else 0))
        quad = [a + X * skew(-1, k), a + X * skew(1, k), c + X * skew(1, k + 1), c + X * skew(-1, k + 1)]
        v0, v1 = k / steps * 1.2, (k + 1) / steps * 1.2
        kit.face(quad, [na, na, nc, nc], [(0, v0), (0.3, v0), (0.3, v1), (0, v1)], "butcher", 0.55 - 0.1 * k / steps)
        kit.face([p - n * 0.12 for p, n in zip(quad, (na, na, nc, nc))], [-na, -na, -nc, -nc], [(0.1, v0 * 0.7 % 1), (0.9, v0 * 0.7 % 1), (0.9, v0 * 0.7 % 1 + (v1 - v0) * 0.7), (0.1, v0 * 0.7 % 1 + (v1 - v0) * 0.7)], "plan", 0.42)
    if d < 2:
        n = 14 if d == 0 else 8
        kit.lathe(middle + X * 2, [(4.75, -0.35), (5.1, 0), (4.75, 0.35)], n, "rope", 0.55, axis=X)
        kit.bend([middle + np.array([2, 0.4, 4.9]), middle + np.array([5, 2.0, 6.0]), middle + np.array([7, 3.6, 4.0])], 0.28, 4, "rope", 0.6); kit.bend([middle + np.array([2, 0.4, 4.9]), middle + np.array([-1, 2.0, 5.8]), middle + np.array([-2, 4.2, 3.4])], 0.28, 4, "rope", 0.6)
    return kit


# --- the press -----------------------------------------------------------------------------------------------------------------

def cast(kit, path, y0, y1, mat, shade=0.5, close=(True, True), rim=0.0):
    """Cast iron: a flat shape between y0 and y1 that follows path [(x, z, half its width)]. rim: a raised edge on both faces."""
    p = np.array([[x, 0, z] for x, z, _ in path], float); h = np.array([w for *_, w in path])
    along = np.gradient(p, axis=0); along /= np.linalg.norm(along, axis=1)[:, None]
    side = np.stack([-along[:, 2], np.zeros(len(p)), along[:, 0]], axis=1)
    left, right = p + side * h[:, None], p - side * h[:, None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]) / buildings.REPEAT
    for k in range(len(p) - 1):
        for y, n in ((y0, -Y), (y1, Y)):
            quad = [left[k], right[k], right[k + 1], left[k + 1]]
            kit.face([q + Y * y for q in quad], n, [(run[k], 0.1), (run[k], 0.1 + 2 * h[k] / 200), (run[k + 1], 0.1 + 2 * h[k + 1] / 200), (run[k + 1], 0.1)], mat, shade)
        for edge, way in ((left, side), (right, -side)):
            kit.face([edge[k] + Y * y0, edge[k] + Y * y1, edge[k + 1] + Y * y1, edge[k + 1] + Y * y0], [way[k], way[k], way[k + 1], way[k + 1]], [(run[k], 0.4), (run[k], 0.4 + (y1 - y0) / 200), (run[k + 1], 0.4 + (y1 - y0) / 200), (run[k + 1], 0.4)], mat, shade + 0.04)
        if rim and kit.detail == 0:
            for y, n in ((y0, -Y), (y1, Y)):
                for edge, way in ((left, -side), (right, side)):
                    a, c = edge[k] + Y * y, edge[k + 1] + Y * y
                    kit.beam(a + way[k] * 0.7, c + way[k + 1] * 0.7, 1.3, rim * 2, mat, up=n, shade=shade + 0.12, edge=0, ends=(False, False))
    for on, k, n in ((close[0], 0, -along[0]), (close[1], len(p) - 1, along[-1])):
        if on:
            kit.face([left[k] + Y * y0, right[k] + Y * y0, right[k] + Y * y1, left[k] + Y * y1], n, [(0, 0), (0.05, 0), (0.05, 0.07), (0, 0.07)], mat, shade - 0.1)


def thin_path(path, d):
    return path if d == 0 else path[::2] + ([] if len(path) % 2 else [path[-1]]) if d == 1 else [path[0], path[len(path) // 3], path[len(path) // 2], path[-len(path) // 3], path[-1]]


def press_frame(d):
    """110 x 95 x 165, origin at the middle of its foot. The printer stands at the bar, +x side of the front (-y)."""
    kit = Kit(d, 521); j = "japan"; n = (14, 8, 5)[d]
    # The arch: two feet, two cheeks, the crown, cast in one.
    half = [(-46, 2.5, 2.4), (-43, 5.5, 4.4), (-38.5, 12, 5.4), (-35.5, 24, 4.6), (-34, 42, 4.0), (-33.5, 66, 4.0), (-33.5, 92, 4.0), (-33.5, 114, 4.2), (-32, 126, 4.8), (-27, 137, 5.6), (-18, 144.6, 6.0), (-8, 148.4, 6.2)]
    path = half + [(0, 149, 6.2)] + [(-x, z, w) for x, z, w in reversed(half)]
    cast(kit, thin_path(path, d) if d else path, 9.5, 22.5, j, 0.50, rim=0.7)
    for s in (-1, 1):  # Feet that spread front to back.
        kit.push(90, (s * 40, 16, 0))
        cast(kit, [(-31, 2.0, 2.0), (-20, 5.0, 3.6), (-8, 9.0, 5.0), (0, 10.5, 5.6), (8, 9.0, 5.0), (20, 5.0, 3.6), (31, 2.0, 2.0)] if d < 2 else [(-31, 3, 3), (31, 3, 3)], -3.6, 3.6, j, 0.46)
        kit.pop()
    # The girt between the cheeks, and the rails for the bed.
    kit.beam((-31, 16, 60), (31, 16, 60), 9, 11, j, shade=0.46, edge=0.8, ends=(False, False))
    for x in (-15, 15):
        kit.beam((x, -47.5, 72), (x, 47.5, 72), 4.4, 5, j, shade=0.52, edge=0.6)
        if d < 2:
            kit.beam((x, -46.5, 74.4), (x, 46.5, 74.4), 1.8, 0.8, "bright", shade=0.62, edge=0, ends=(False, False))
    kit.beam((-15, -45, 71), (15, -45, 71), 3.4, 6, j, shade=0.5, ends=(False, False)); kit.beam((-15, 45, 71), (15, 45, 71), 3.4, 6, j, shade=0.5, ends=(False, False))
    # The leg under the front of the rails.
    kit.push(0, (0, -41, 0))
    leg = [(-24, 2.0, 2.0), (-20, 5.0, 2.8), (-14.5, 20, 2.6), (-11, 42, 2.4), (-10.5, 58, 2.8), (-13, 69, 3.2)]
    for s in (-1, 1):
        cast(kit, [(s * x, z, w) for x, z, w in (leg if d == 0 else leg[::2] + [leg[-1]] if d == 1 else [leg[0], leg[-1]])], -2.4, 2.4, j, 0.48)
    kit.beam((-13, 0, 34), (13, 0, 34), 3, 4, j, shade=0.5, ends=(False, False))
    kit.pop()
    # The bed, under the platen, with a forme of type locked up in an iron chase.
    box_(kit, -23.5, 23.5, -8.5, 40.5, 74.8, 80, "bright", 0.5, 0.6)
    if d < 2:
        for x0, x1, y0, y1 in ((-21, 21, -6, -3.4), (-21, 21, 35.4, 38), (-21, -18.4, -3.4, 35.4), (18.4, 21, -3.4, 35.4)):
            box_(kit, x0, x1, y0, y1, 80, 82.2, "T_Iron", 0.55, 0.3)
        box_(kit, -18.4, 18.4, -3.4, 0.6, 80, 81.8, "T_Oak", 0.5, 0.3); box_(kit, 14.6, 18.4, 0.6, 35.4, 80, 81.8, "T_Oak", 0.52, 0.3)
        box_(kit, -18.4, 14.6, 0.6, 35.4, 80, 82.3, "type", 0.52, 0)
    else:
        box_(kit, -20, 20, -5, 37, 80, 82, "type", 0.45, 0)
    # The windlass that runs the bed in and out: a drum, two girths, a crank to the +x side.
    kit.rod((-19, -28, 64), (40, -28, 64), 1.6, 1.6, (8, 5, 4)[d], "bright", 0.5)
    kit.rod((-9, -28, 64), (9, -28, 64), 5.4, 5.4, n, "T_Oak", 0.5)
    if d < 2:
        for x in (-5, 5):
            kit.beam((x, -28, 69.4), (x, -8, 74), 3.4, 0.5, "leather", shade=0.5, edge=0, ends=(False, False)); kit.lathe((x, -28, 64), [(5.9, -1.7), (5.9, 1.7)], n, "leather", 0.52, axis=X)
        for x in (-17, 17):
            kit.beam((x, -28, 62), (x, -28, 70), 3.4, 4.6, j, up=X, shade=0.5, ends=(True, False))
    kit.beam((40, -28, 65.5), (40, -36, 51), 2.0, 3.0, "bright", up=X, shade=0.55, edge=0.4)
    kit.lathe((40, -36, 51), [(1.0, 0), (1.9, 1.2), (2.2, 5), (1.7, 9), (1.9, 10), (0.01, 10.8)] if d == 0 else [(1.6, 0), (2.1, 5), (1.7, 10.5)], (9, 6, 4)[d], "T_Oak", [0.4, 0.55, 0.64, 0.6, 0.6, 0.6] if d == 0 else 0.58, axis=X, caps=(False, d > 0))
    # The screw and the bar. Bright where it has been pulled ten thousand times.
    kit.lathe((0, 16, 112), [(3.4, 0), (3.4, 9), (5.6, 10), (6.4, 12), (6.4, 17), (5.4, 18.6), (4.2, 19.4), (4.2, 26), (6.5, 28), (6.5, 32)] if d < 2 else [(4, 0), (6, 14), (5, 31)], n, "bright", [0.46, 0.5, 0.6, 0.66, 0.52, 0.62, 0.45, 0.42, 0.5, 0.4] if d < 2 else 0.5, caps=(True, False))
    bar = [np.array([3, 13, 126.4]), np.array([14, 2, 126.4]), np.array([28, -5.6, 126.4]), np.array([40, -10, 127])]
    kit.bend(bar if d < 2 else [bar[0], bar[-1]], 1.5, (9, 6, 4)[d], "bright", 0.6)
    way = unit(np.array([15.0, -6.5, 0.6]))
    kit.lathe(bar[-1], [(1.5, 0), (2.2, 1.0), (2.5, 6), (2.0, 11.5), (2.4, 14), (0.01, 15.4)] if d == 0 else [(1.8, 0), (2.4, 6), (2.0, 15)], (10, 6, 4)[d], "T_Oak", [0.45, 0.56, 0.68, 0.62, 0.66, 0.6] if d == 0 else 0.6, axis=way, caps=(False, d > 0))
    # On the crown: two studs and their nuts, waiting for a spring to bolt down; the one that came with it is gone.
    for y in (11.4, 20.6):
        kit.rod((0, y, 153), (0, y, 165), 0.9, 0.9, (7, 5, 3)[d], "bright", 0.55)
    if d < 2:
        box_(kit, -7, 7, 9.4, 22.6, 153.6, 155, j, 0.58, 0.4)
        for x in (-33.5, 33.5):  # Bolt heads on the cheeks.
            for z in (60, 100, 118) if d == 0 else (60,):
                kit.lathe((x, 9.5, z), [(2.0, 0), (1.8, 1.2), (0.01, 1.4)], 6, "bright", 0.52, axis=-Y, smooth=False)
        # A bracket off the left cheek for the ink disc.
        kit.beam((-35, 10, 83), (-41, -22, 83), 3.4, 3.0, j, shade=0.52, edge=0.5); kit.rod((-41, -22, 81), (-41, -22, 86), 2.6, 2.6, n, "bright", 0.5)
        kit.lathe((0, 9.4, 146.5), [(4.6, 0), (4.6, 0.8), (3.8, 1.2), (3.4, 0.9), (0.01, 1.0)], 16 if d == 0 else 8, "brass", [0.4, 0.62, 0.68, 0.5, 0.52], axis=-Y)  # A plain boss, nothing on it.
    else:
        kit.beam((-35, 10, 83), (-41, -22, 83), 3.4, 3.0, j, shade=0.5)
    return kit


def press_platen(d):
    """Origin: the middle of its lower face. A flat iron plate, ribbed above, a boss for the screw, and an arm out to each side for the spring."""
    kit = Kit(d, 522)
    box_(kit, -24, 24, -23, 23, 0, 4.2, "japan", 0.50, 0.7)
    kit.panel((0, 0, -0.02), X, Y, -Z, -23.3, 23.3, -22.3, 22.3, "bright", 0.56)
    n = (14, 8, 5)[d]
    if d < 2:
        for a in range(8 if d == 0 else 4):  # Ribs from the corners and sides to the boss.
            t = a * np.pi / (4 if d == 0 else 2) + (0 if d == 0 else np.pi / 4); w = np.array([np.cos(t), np.sin(t), 0]); far = 20.5 / max(abs(w[0]), abs(w[1]))
            side = np.cross(Z, w)
            for s in (-1, 1):
                kit.face([w * 4 + side * s + Z * 4.2, w * far + side * s + Z * 4.2, w * far + side * s + Z * 5.6, w * 4 + side * s + Z * 13], side * s, [(0, 0), (0.1, 0), (0.1, 0.01), (0, 0.05)], "japan", 0.46)
            kit.face([w * 4 + side + Z * 13, w * 4 - side + Z * 13, w * far - side + Z * 5.6, w * far + side + Z * 5.6], unit(w * 0.4 + Z), [(0, 0), (0, 0.01), (0.1, 0.01), (0.1, 0)], "japan", 0.66)
            kit.face([w * far + side + Z * 4.2, w * far - side + Z * 4.2, w * far - side + Z * 5.6, w * far + side + Z * 5.6], w, [(0, 0), (0, 0.01), (0.01, 0.01), (0.01, 0)], "japan", 0.6)
    kit.lathe((0, 0, 4), [(8, 0), (7, 3), (5.4, 9), (5.4, 13), (6.2, 14), (6.2, 16), (4.4, 16)] if d < 2 else [(7, 0), (5.6, 16)], n, "japan", [0.4, 0.46, 0.5, 0.54, 0.66, 0.68, 0.5] if d < 2 else 0.5, caps=(False, True), cap_mat="bright")
    kit.beam((-46, -20, 8), (46, -20, 8), 3.6, 5, "japan", shade=0.54, edge=0.6)
    if d < 2:
        for x in (-18, 18):
            box_(kit, x - 2.6, x + 2.6, -22.6, -17.4, 4.2, 11, "japan", 0.5, 0.4)
        for x in (-45, 45):
            kit.lathe((x, -20, 10.2), [(2.2, 0), (2.2, 1.6), (1.0, 1.7)], 8 if d == 0 else 5, "bright", 0.6)
    return kit


def press_rollers(d):
    """Origin: the middle, at the foot of its four small wheels, which run on the bed's rails. Two rollers in an iron carriage; two wooden grips."""
    kit = Kit(d, 523); n = (16, 9, 6)[d]
    for y in (-4.8, 4.8):
        kit.lathe((-21, y, 11.6), [(1.2, -2.4), (1.2, 0), (3.2, 0.1), (3.7, 0.6), (3.7, 41.4), (3.2, 41.9), (1.2, 42), (1.2, 44.4)] if d < 2 else [(3.7, 0), (3.7, 42)], n, "roller", [0.4, 0.4, 0.5, 0.6, 0.6, 0.5, 0.4, 0.4] if d < 2 else 0.5, axis=X, caps=(d == 2, d == 2))
    for s in (-1, 1):
        box_(kit, s * 23.2 - 0.9, s * 23.2 + 0.9, -8.4, 8.4, 8.4, 17.6, "japan", 0.52, 0.5)
        box_(kit, *sorted((s * 23.6, s * 13.6)), -8.2, 8.2, 5.6, 7.0, "japan", 0.46, 0) if d == 0 else None
        for y in (-6.4, 6.4):
            kit.lathe((s * 15 - 1.1, y, 2.6), [(2.6, 0), (2.6, 2.2)], 10 if d == 0 else 6, "bright", 0.52, axis=X, caps=(True, True))
            if d < 2:
                kit.beam((s * 15 + s * 1.9, y, 2.6), (s * 15 + s * 1.9, y, 7), 1.0, 2.2, "japan", up=X, shade=0.5, edge=0, ends=(False, False))
    kit.beam((-23.4, 0, 17.4), (23.4, 0, 17.4), 3.4, 2.2, "japan", shade=0.56, edge=0.5)
    for x in (-13, 13):
        kit.lathe((x, 0, 18.4), [(1.0, 0), (1.0, 1.4), (1.7, 1.8), (2.1, 5), (1.6, 8.6), (1.9, 10), (0.01, 11.2)] if d == 0 else [(1.4, 0), (2.0, 5), (1.5, 11)], (10, 6, 4)[d], "T_Oak", [0.35, 0.4, 0.5, 0.66, 0.6, 0.66, 0.6] if d == 0 else 0.58, caps=(False, d > 0))
    return kit


def crack_line(x):
    """Where the disc has gone, from side to side."""
    return 2.4 + 0.10 * x + 0.9 * np.sin(x * 0.75 + 0.6) + 0.55 * np.sin(x * 1.9)


def press_ink_disc(d):
    """Origin: the middle of its underside. 30 across, iron, inked; cracked right across, the two halves a hair out of true."""
    kit = Kit(d, 524); R = 15.0
    cuts = np.linspace(-R, R, (29, 15, 9)[d]) if d else np.unique(np.concatenate([R * np.sin(np.linspace(-np.pi / 2, np.pi / 2, 27)), []]))
    for s in (-1, 1):
        gap, sink = 0.32, (0.0 if s > 0 else -0.35)
        rim = [np.sqrt(max(R * R - x * x, 0.0)) * s for x in cuts]
        inn = [np.clip(crack_line(x) + gap * s * (1.0 if d < 2 else 0), -abs(r), abs(r)) for x, r in zip(cuts, rim)]
        top = lambda x, y: 2.6 + sink + 0.5 * (1 - (x * x + y * y) / R / R)
        for k in range(len(cuts) - 1):
            x0, x1 = cuts[k], cuts[k + 1]
            quad = [(x0, inn[k]), (x1, inn[k + 1]), (x1, rim[k + 1]), (x0, rim[k])]
            shade = 0.5 + 0.05 * s
            for f0, f1, mat in ((0, 0.86, "ink"), (0.86, 1.0, "japan")) if d < 2 else ((0, 1.0, "ink"),):
                a = [(x, i + (r - i) * f) for (x, i, r), f in (((x0, inn[k], rim[k]), f0), ((x1, inn[k + 1], rim[k + 1]), f0), ((x1, inn[k + 1], rim[k + 1]), f1), ((x0, inn[k], rim[k]), f1))]
                kit.face([(x, y, top(x, y)) for x, y in a], Z, [(x / 60 + 0.5, y / 60 + 0.5) for x, y in a], mat, shade if mat == "ink" else 0.66)
            kit.face([(x, y, sink + 0.35) for x, y in quad], -Z, [(x / 200, y / 200) for x, y in quad], "japan", 0.35)
            a, c = quad[3], quad[2]
            kit.face([(*a, 0.35 + sink), (*c, 0.35 + sink), (*c, top(*c)), (*a, top(*a))], [unit([a[0], a[1], 0]), unit([c[0], c[1], 0]), unit([c[0], c[1], 0]), unit([a[0], a[1], 0])], [(a[0] / 200, 0), (c[0] / 200, 0), (c[0] / 200, 0.015), (a[0] / 200, 0.015)], "japan", 0.6)
            if d < 2:
                a, c = quad[0], quad[1]
                kit.face([(*a, 0.35 + sink), (*c, 0.35 + sink), (*c, top(*c)), (*a, top(*a))], -Y * s, [(a[0] / 200, 0), (c[0] / 200, 0), (c[0] / 200, 0.015), (a[0] / 200, 0.015)], "rust", 0.55)
    kit.lathe((0, 0, 0), [(4.2, 0), (4.0, 0.5)], (12, 8, 5)[d], "japan", 0.4, caps=(True, False))
    return kit


def wagon_spring(d):
    """Origin: its foot, middle. 90 long, five leaves, lying as it was found: arched up, on its two eyes."""
    kit = Kit(d, 525)
    wide = 5.4; steps = (12, 7, 4)[d]
    rise = lambda x: 12.0 * (1 - (x / 43.0) ** 2) + 1.5
    for k, half in enumerate((43, 34, 26, 18, 10)):
        n = steps if k < 2 else max(2, steps - 2 * k)
        xs = np.linspace(-half, half, n + 1); lift = 1.15 * k
        for a, c in zip(xs, xs[1:]):
            p, q = np.array([a, 0, rise(a) + lift]), np.array([c, 0, rise(c) + lift])
            kit.beam(p, q, wide - 0.25 * k, 1.1, "rust" if k % 2 else "T_Iron", shade=0.52 + 0.03 * k, edge=0.25 if d == 0 else 0, ends=(abs(a) == half, abs(c) == half))
    for s in (-1, 1):
        kit.lathe((s * 43.4, -wide / 2, 1.5), [(1.0, 0), (1.55, 0.05), (1.55, wide - 0.05), (1.0, wide)], (10, 7, 4)[d], "rust", [0.3, 0.6, 0.6, 0.3], axis=Y, caps=(True, True), cap_mat="T_TarPaper")
    box_(kit, -3.4, 3.4, -wide / 2 - 0.9, wide / 2 + 0.9, 12.4, 19.6, "T_Iron", 0.5, 0.4)
    return kit


def press_links(d):
    """What the repair adds, seen only on the whole press: rods from the spring to the platen, a clamp on the crown, straps and stove bolts across the disc."""
    kit = Kit(d, 526)
    for s in (-1, 1):
        kit.rod((s * 45, -4, 101), (s * 43.6, 15, 143), 0.9, 0.9, (7, 5, 3)[d], "bright", 0.55)
        if d < 2:
            kit.lathe((s * 45, -4, 103.4), [(1.7, 0), (1.7, 1.6)], 6, "bright", 0.6, caps=(True, True), smooth=False); box_(kit, s * 43.5 - 1.6, s * 43.5 + 1.6, 12, 20, 141, 142.4, "T_Iron", 0.55, 0.2)
    if d < 2:
        box_(kit, -4.4, 4.4, 9.6, 22.4, 161.2, 162.4, "T_Iron", 0.6, 0.3)
        for y in (11.4, 20.6):
            kit.lathe((0, y, 162.4), [(1.7, 0), (1.7, 1.5)], 6, "bright", 0.62, caps=(False, True), smooth=False)
        for x in (-7, 6):  # Two straps across the crack, flush enough for ink to be spread round them.
            y0, z = -22 + crack_line(x), 86 + 3.0
            box_(kit, -41 + x - 1.3, -41 + x + 1.3, y0 - 5, y0 + 5, z - 0.2, z + 0.5, "bright", 0.6, 0.15)
            for s in (-1, 1):
                kit.lathe((-41 + x, y0 + s * 3.4, z + 0.5), [(1.0, 0), (0.8, 0.4), (0.01, 0.55)], 7 if d == 0 else 5, "brass", 0.62)
    return kit


props.HUNG |= {"SM_PressPlaten", "SM_PressRollers", "SM_PressInkDisc", "_PressLinks"}

FLOOR = "floor, middle"
props.SHEETS["C"] = {
    "SM_LawDesk": (law_desk, 0.85, 1.0, FLOOR + "; the client's side is -y, drawers to +y", [160, 80, 76], "nothing: new"),
    "SM_SheriffDesk": (sheriff_desk, 0.85, 1.0, FLOOR + "; the visitor's side is -y, drawers to +y", [150, 78, 76], "nothing: new"),
    "SM_ChairPlain": (chair, 1.1, 1.0, FLOOR + "; the sitter faces -y; seat at 46", [45, 45, 92], "nothing: new"),
    "SM_TypeCase": (type_case, 1.1, 1.0, FLOOR + "; worked from -y", [92, 66, 109], "nothing: new"),
    "SM_PrintedSheet": (printed_sheet, 2.8, 1.0, "middle, lying at z 0; its head is at +y, to be read from -y", [30, 42, 1], "nothing: new"),
    "SM_Washtub": (washtub, 1.0, 1.4, FLOOR, [65, 60, 30], "nothing: new"),
    "SM_Trunk": (trunk, 1.0, 1.4, FLOOR + "; its front is -y", [84, 48, 51], "nothing: new"),
    "SM_RolledPlan": (rolled_plan, 1.4, 1.4, "middle, lying along x on z 0", [60, 11, 11], "nothing: new"),
}
props.SHEETS["D"] = {
    "SM_PressFrame": (press_frame, 1.0, 1.4, "middle of its foot; its front is -y", [110, 95, 165], "nothing: new"),
    "SM_PressPlaten": (press_platen, 1.2, 1.4, "middle of its lower face", [92, 46, 20], "nothing: new"),
    "SM_PressRollers": (press_rollers, 1.5, 1.6, "middle, at the foot of its wheels; rollers along x", [48, 17, 30], "nothing: new"),
    "SM_PressInkDisc": (press_ink_disc, 2.2, 1.6, "middle of its underside", [30, 30, 3], "nothing: new"),
    "SM_WagonSpring": (wagon_spring, 1.4, 1.8, "its foot, middle; lies along x, arched up", [90, 7, 20], "nothing: new"),
    "_PressLinks": (press_links, 1.4, 1.6, "", [0, 0, 0], ""),
}


def assemble(parts):
    """SM_PressWhole: the same painted parts, each in its place."""
    counts = []
    buildings.fresh()
    for d in range(3):
        whole = Kit(d, 1); lit = []
        for name, at in PARTS.items():
            kit = parts[(name, d)]
            whole.faces += [(pts + np.array(at, float), ns, uv, mat, sh) for pts, ns, uv, mat, sh in kit.faces]; lit += list(kit.lit)
        count, low, high = buildings.write("SM_PressWhole", d, whole, lit, ["T_PropsD"]); counts.append(count)
        if d == 0:
            least, most = low, high
    print("built SM_PressWhole", counts, np.round(least, 1), np.round(most, 1))
    buildings.record("county", [{"mesh": "SM_PressWhole", "kind": "static", "surface": "painted", "texture": "T_PropsD", "origin": "as SM_PressFrame: middle of its foot; its front is -y", "size": [110, 95, 165], "replaces": "nothing: new",
        "parts": {k: list(v) for k, v in PARTS.items() if not k.startswith("_")}, "min": [round(float(v), 1) for v in least], "max": [round(float(v), 1) for v in most], "triangles": counts}])


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    letters = [k for k in "CD" if not wanted or k in wanted or set(props.SHEETS[k]) & set(wanted) or (k == "D" and "SM_PressWhole" in wanted)]
    mixed = paints()
    for letter in letters:
        made = props.paint_sheet(letter, mixed, "county")
        if letter == "D":
            assemble(made)
