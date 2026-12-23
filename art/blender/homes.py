"""Houses of the later chapters: workers' homes, Lark Siding, Rosa's freight office, a guest cottage, a sawmill, and the reading room, finished.

blender -b --factory-startup -P art/blender/homes.py -- [SM_Name ...]      (nothing named: everything)

Fronts face -y; the origin is the ground in the middle. Paints come from rooms.py. No lettering: sign boards are blank.
SM_ReadingRoomDone is a skin. It goes at the same place as SM_ReadingRoom and SM_ReadingRoomRoof, over them, and covers what was
unfinished; with SM_ReadingRoom hidden it stands as the walls by itself. The look is a proposal, waiting for the owner.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import paint
import buildings as b
import county
import rail
import rooms
from buildings import X, Y, Z, unit, four_walls
from county import cornice, false_front, panel_door, shop_window, sign
from rail import Yard, PI2


def door_at(kit, hole, mat, glass="T_Pane", town=False, trim="T_Planks", back=6, wide=9, proud=3.6, z=0):
    b.frame(kit, *hole, wide=wide, proud=proud, mat=trim, sill=False, depth=back + 2, head=2)
    kit.panel((0, back + 4, 0), X, Z, -Y, hole[0] - 4, hole[1] + 4, hole[2] - 4, hole[3] + 4, "T_TarPaper", 0.05)  # So no light shows round the leaf.
    kit.push(0, (hole[0] + (0 if town else 1), back, hole[2]))
    if town:
        panel_door(kit, hole[1] - hole[0], hole[3] - hole[2], mat, glass)
    else:
        b.leaf(kit, hole[1] - hole[0] - 2, hole[3] - hole[2] - 1, mat=mat, ledges=False)
    kit.pop()


def window_at(kit, hole, trim="T_Planks", sash="T_Whitewash", bars=(2, 2), curtain=None, back=8, wide=9, proud=3.2):
    b.frame(kit, *hole, wide=wide, proud=proud, mat=trim, depth=back, head=2)
    b.pane(kit, *hole, back=back, bars=bars, mat=sash)
    if curtain and kit.detail < 2:  # Drawn back a little each side, just inside the glass.
        a, c, z0, z1 = hole; w = (c - a) * 0.30
        for x0, x1, x2, x3 in ((a + 5, a + 5 + w * 0.6, a + 5 + w, a + 5), (c - 5 - w * 0.6, c - 5, c - 5, c - 5 - w)):
            kit.face([(x0, back - 0.25, z0 + 5), (x1, back - 0.25, z0 + 5), (x2, back - 0.25, z1 - 5), (x3, back - 0.25, z1 - 5)], -Y, [(0, 0), (w / 200, 0), (w / 200, 0.35), (0, 0.35)], curtain, 0.42)


def gables(kit, hx, hy, z, rise, mat, style="batten", cut=None):
    """The end walls above the plates, when the ridge runs along x."""
    for x, out in ((-hx, -1), (hx, 1)):
        kit.push(90 * out, (x, 0, 0))
        top = lambda u: z + 6 + rise * (1 - abs(u) / hy)
        if style == "batten":
            kit.fill((0, 4.6, 0), X, Z, -Y, -hy, hy, z, top, mat, step=26, thick=2.4, battens=(mat, 5.5, 2.0), backing="T_TarPaper", breaks=(0,), sides=False)
        else:
            half = lambda zz: hy * (1 - (zz - z) / rise)
            if kit.detail < 2:
                for p, q in ((-hy, 0), (0, hy)):
                    kit.panel((0, 3.4, 0), X, Z, -Y, p, q, z - 2, top, "T_TarPaper", 0.15)
                kit.fill((0, 3.2, 0), Z, X, -Y, z, z + rise - 5, lambda zz: -half(zz), half, mat, step=17, thick=1.6, lap=1.5, tilt=0.1, gap=0.3, sides=False, wander=0.06)
            else:
                kit.fill((0, 3.2, 0), X, Z, -Y, -hy, hy, z, top, mat, breaks=(0,), thick=1.6)
        if cut:
            cut(x)
        kit.pop()


def step_stone(kit, x, y, wide=96, deep=36, high=10):
    kit.stone((x, y, high * 0.35), (wide, deep, high * 1.3), shade=0.56, sides=(3, 8) if kit.detail == 0 else (2, 6), squash=0.35)


def worker_house(d):
    """500 x 420 x 380: two rooms the company built cheap and somebody has kept decent. Its door is at x -78."""
    kit = Yard(d, 801); kit.lean = True
    hx, hy, cy, top = 226.0, 170.0, 16.0, 226.0
    kit.push(0, (0, cy, 0))
    b.footing(kit, hx, hy, 60, high=8, proud=3, big=50)
    door = (-122, -34, 8, 206)
    def wall(name, half):
        own = {"front": [door, (50, 134, 104, 184)], "back": [(-140, -60, 110, 184), (50, 126, 110, 184)], "left": [(-38, 38, 108, 184)], "right": []}[name]
        b.siding(kit, "batten", name, half, 6, top, own, "T_Whitewash", "T_Planks", 0.16)
        for hole in own:
            if hole is door:
                door_at(kit, hole, "T_PaintBlue")
            else:
                window_at(kit, hole, curtain="T_Rail:tick" if name == "front" else "T_Rail:canvas")
        if name == "front" and d < 2:  # A box of something green under the window, and a bench by the door.
            kit.block(46, 138, -24, -4, 78, 96, "T_Planks", 0.5, edge=0.6)
            for x in np.arange(54, 134, 9 if d == 0 else 18):
                kit.stone((x, -14, 99), (13, 13, 12), mat="T_Rail:green", shade=0.62, sides=(2, 5))
            kit.block(-14, 34, -34, -4, 38, 42, "T_Planks", 0.6, edge=0.6)
            for x in (-8, 28):
                kit.block(x - 2, x + 2, -32, -6, 0, 38, "T_Planks", 0.46)
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 6, top, "T_Planks", at=0.2, thick=3.4)
    b.gable_roof(kit, hx, hy, top + 2, 118, over_x=22, over_y=24, cover="T_TarPaper", trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    gables(kit, hx, hy, top, 118, "T_Whitewash")
    b.stovepipe(kit, 120, 50, top + 60, 372, 8)
    step_stone(kit, -78, -hy - 18)
    kit.pop()
    return kit.settle()


def lark_house(d):
    """560 x 460 x 400: new boards on flat land by the mill. The door is in the middle under a little roof on two brackets."""
    kit = Yard(d, 802); kit.lean = True
    hx, hy, cy, top = 252.0, 180.0, 14.0, 236.0
    kit.push(0, (0, cy, 0))
    b.footing(kit, hx, hy, 40, high=12, proud=3, big=52)
    door = (-46, 46, 12, 212)
    def wall(name, half):
        own = {"front": [door, (-196, -110, 100, 194), (110, 196, 100, 194)], "back": [(-42, 42, 12, 208), (-190, -110, 108, 192), (110, 190, 108, 192)], "left": [(-44, 44, 104, 194)], "right": [(-120, -44, 104, 194), (50, 126, 104, 194)]}[name]
        b.siding(kit, "clap", name, half, 10, top, own, "T_Pine", "T_Planks", 0.04)
        for hole in own:
            if hole[2] == 12:
                door_at(kit, hole, "T_Planks" if name == "back" else "T_PaintSage")
            else:
                window_at(kit, hole, curtain="T_Rail:canvas" if name != "back" else None)
        if name == "front":
            b.awning(kit, 84, 70, 222, 252, "T_Shingles", 2)
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 10, top, "T_Planks", at=0.4, thick=3.6, wide=13)
    b.gable_roof(kit, hx, hy, top + 2, 122, over_x=26, over_y=30, cover="T_Shingles", trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    gables(kit, hx, hy, top, 122, "T_Pine", "clap")
    b.brick_stack(kit, 140, 40, 48, 48, top + 40, 398)
    if d < 2:
        kit.block(-60, 60, -hy - 46, -hy - 2, 0, 10, "T_Planks", 0.58, edge=0.8)
        # What is left of the building of it, stacked against the end wall.
        for k in range(4):
            kit.beam((-hx - 14 - 5 * k, -120 + 6 * k, 5 + 4.4 * k), (-hx - 14 - 5 * k, 130 - 8 * k, 5 + 4.4 * k), 22, 4, "T_Pine", shade=0.5 + 0.03 * k)
    else:
        kit.panel((0, -hy - 46, 0), X, Z, -Y, -60, 60, 0, 10, "T_Planks", 0.5)
    kit.pop()
    return kit.settle()


def lark_hall(d):
    """800 x 600 x 480: the hall at Lark Siding: one big room, its gable to the front, double doors, a small vent on the ridge."""
    kit = Yard(d, 803); kit.lean = True
    hx, hy, top, rise = 340.0, 276.0, 292.0, 142.0
    b.footing(kit, hx, hy, 40, high=14, proud=3, big=56)
    doors = (-76, 76, 14, 236)
    def wall(name, half):
        tall = [(u - 42, u + 42, 104, 236) for u in (-176, 0, 176)]
        own = {"front": [doors, (-262, -170, 104, 236), (170, 262, 104, 236)], "back": [(-46, 46, 14, 214), (-250, -160, 110, 230), (160, 250, 110, 230)], "left": tall, "right": tall}[name]
        b.siding(kit, "batten", name, half, 12, top, own, "T_Pine", "T_Planks", 0.10)
        for hole in own:
            if hole is doors:
                b.frame(kit, *hole, wide=13, proud=4.4, mat="T_Planks", sill=False, depth=8, head=3)
                kit.panel((0, 10, 0), X, Z, -Y, -80, 80, 8, 240, "T_TarPaper", 0.05)
                for a, turn in ((-75, False), (75, True)):
                    kit.push(0, (a - (74 if turn else 0), 6, 14)); b.leaf(kit, 74, 221, mat="T_PaintSage", ledges=False, straps=(46, 180), handle=not turn); kit.pop()
            elif hole[2] == 14:
                door_at(kit, hole, "T_Planks")
            else:
                window_at(kit, hole, bars=(2, 3))
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 12, top, "T_Planks", at=0.2, thick=3.6, wide=14)
    kit.push(90)  # The ridge runs from front to back.
    b.gable_roof(kit, hy, hx, top + 2, rise, over_x=24, over_y=44, cover="T_Shingles", trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    gables(kit, hy, hx, top, rise, "T_Pine")
    kit.pop()
    kit.push(0, (0, -hy, 0))
    # A blank board over the doors, and a square light above it.
    kit.push(0, (0, -2.6, 0)); sign(kit, 0, 268, 250, 34, field="T_PaintCream", trim="T_Planks"); kit.pop()
    kit.push(0, (0, -1.2, 0)); window_at(kit, (-26, 26, 330, 382), bars=(2, 2), back=0.8); kit.pop(); kit.pop()
    # The vent.
    def vent(name, h):
        b.siding(kit, "clap", name, h, 418, 452, [], "T_Planks")
        if d < 2:
            for z in (428, 436, 444):
                kit.board((0, 0, z), X, Z, -Y, (-2.6, 2.6), -h + 8, h - 8, 2.0, "T_PaintDark", 0.3, segs=[0, 1])
    kit.push(0, (0, 40, 0)); four_walls(kit, 34, 34, 418, 452, vent); b.cone_roof(kit, 46, 452, 480, n=4) if d < 2 else kit.lathe((0, 0, 452), [(56, 0), (0.01, 28)], 4, "T_Shingles", 0.5, start=np.pi / 4, smooth=False); kit.pop()
    if d < 2:
        for k, (deep, z) in enumerate(((84, 5), (44, 10))):
            kit.block(-120 + 14 * k, 120 - 14 * k, -hy - deep, -hy - 2, 0 if not k else 5, z, "T_Planks", 0.55 + 0.04 * k, edge=0.8)
        kit.push(0, (210, -hy - 30, 0)); bench(kit); kit.pop()
    return kit.settle()


def bench(kit, long=150):
    kit.block(-long / 2, long / 2, -18, 18, 42, 46, "T_Planks", 0.58, edge=0.8)
    for x in (-long / 2 + 14, long / 2 - 14):
        kit.block(x - 2.5, x + 2.5, -15, 15, 0, 42, "T_Planks", 0.46)


def freight_office(d):
    """700 x 560 x 460: Rosa's, 1910. Straw-yellow boards, green trim, a square front with a blank board across it. The office door is at
    x 150; the wide freight door, x -250 to -70, opens on a low dock."""
    kit = Yard(d, 804); kit.lean = True
    hx, hy, cy, top = 330.0, 204.0, 60.0, 318.0
    body, trim = "T_PaintStraw", "T_PaintSage"
    kit.push(0, (0, cy, 0))
    b.footing(kit, hx, hy, 40, high=12, proud=3, big=54)
    door, freight, light = (104, 196, 12, 222), (-250, -70, 30, 250), (222, 304, 92, 216)
    def wall(name, half):
        own = {"front": [freight, (-30, 72, 92, 216), door, light], "back": [(-60, 60, 12, 222), (-250, -160, 110, 200), (160, 250, 110, 200)], "left": [(-60, 30, 104, 206)], "right": [(-120, -40, 104, 206), (40, 120, 104, 206)]}[name]
        b.siding(kit, "clap", name, half, 10, top, own, body)
        for hole in own:
            if hole is freight:
                b.frame(kit, *hole, wide=12, proud=4.4, mat=trim, sill=False, depth=8, head=3)
                kit.push(0, (0, 5.5, 0)); rail.sliding_door(kit, 182, 30, 250, trim, at=-160); kit.pop()
            elif hole[2] == 12:
                door_at(kit, hole, trim, town=name == "front", trim=trim, back=8, wide=11, proud=4.2)
            else:
                window_at(kit, hole, trim=trim, sash="T_PaintCream", bars=(2, 2), wide=11, proud=4.0)
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 10, top, trim, at=0.4, thick=4.2, wide=15)
    false_front(kit, hx, hy, top, [(-hx, -200, 392), (-200, 200, 436), (200, hx, 392)], body, "clap")
    kit.push(0, (0, -hy, 0))
    cornice(kit, 200, 438, 20, 14, trim, brackets=7 if d == 0 else 4, side=8)
    for x in (-265, 265):
        kit.push(0, (x, 0, 0)); cornice(kit, 65, 394, 15, 11, trim, side=8); kit.pop()
    kit.push(0, (0, -3.4, 0)); sign(kit, 0, 372, 372, 62, field="T_PaintCream", trim=trim); kit.pop()
    if d < 2:  # A plain painted wheel at each end of the board: whose it is, without a word.
        for x in (-150, 150):
            kit.lathe((x, -6.2, 372), [(20, 0), (20, 1.6), (16.6, 1.6), (16.6, 0)], (24, 12)[d], trim, 0.62, axis=-Y); kit.lathe((x, -6.2, 372), [(4.4, 0), (4.4, 2.2), (0.01, 2.4)], (12, 7)[d], trim, 0.66, axis=-Y)
            for k in range(8 if d == 0 else 4):
                t = PI2 * k / (8 if d == 0 else 4); w = np.array([np.cos(t), 0, np.sin(t)]); kit.beam(np.array([x, -6.8, 372]) + w * 3, np.array([x, -6.8, 372]) + w * 17.5, 2.0, 1.4, trim, up=Y, shade=0.6, edge=0)
    b.awning(kit, 120, 92, 246, 282, "T_Shingles", 3) if False else None
    kit.push(0, (185, 0, 0)); b.awning(kit, 138, 96, 246, 280, "T_Shingles", 2); kit.pop()
    # The dock: a wagon's bed is a little higher, so things slide down on to it.
    kit.fill((-160, 0, 26), X, Y, Z, -116, 116, -118, -2, "T_Planks", step=19, thick=4, tilt=0.15, sides=False, ragged=0.8)
    kit.block(-276, -44, -118, -114, 0, 26, "T_Planks", 0.42)
    for x, m in ((-276, -X), (-44, X)):
        kit.panel((x, 0, 0), Y, Z, m, -116, 0, 0, 27, "T_Planks", 0.4)
    if d < 2:
        for x in (-262, -160, -58):
            kit.block(x - 7, x + 7, -123, -118, 0, 32, "T_Planks", 0.5, edge=1.0)
        kit.block(100, 200, -44, -2, 0, 9, "T_Planks", 0.58, edge=0.8)
        # Freight waiting: a barrel, two crates, sacks on the dock.
        for x, y, z, s, turn in ((-240, -78, 30, 44, 8), (-236, -80, 74, 34, -12)):
            kit.push(turn, (x, y, z)); kit.block(-s / 2, s / 2, -s * 0.4, s * 0.4, 0, s, "T_Pine", 0.52, edge=0.6)
            for f in (-1, 1):
                for zz in (4, s - 4):
                    kit.board((0, f * s * 0.4, zz), X, Z, Y * f, (-3, 3), -s / 2 - 1, s / 2 + 1, 1.8, "T_Planks", 0.55, segs=[0, 1])
            kit.pop()
        for k in range(3):
            kit.stone((-86 + 4 * k, -76 - 3 * k, 40 + 17 * k), (56, 36, 22), mat="T_Rail:canvas", shade=0.55, sides=(4, 9) if d == 0 else (3, 6), squash=0.55)
        # An iron arm for a lamp by the office door.
        kit.bend([(88, 0, 214), (88, -26, 220), (88, -30, 214), (88, -30, 208)], 1.0, 6 if d == 0 else 4, "T_Iron", 0.58)
    kit.pop()
    county.shed_back(kit, hx, hy, top + 2, 66)
    b.stovepipe(kit, 210, 80, top + 20, 452, 8)
    kit.pop()
    return kit.settle()


def guest_cottage(d):
    """560 x 520 x 400: a small painted house with a porch across the front, a bed made up for whoever comes. Its door is in the middle."""
    kit = Yard(d, 805); kit.lean = True
    hx, hy, cy, top, floor_ = 246.0, 168.0, 66.0, 238.0, 18.0
    body, trim = "T_PaintCream", "T_PaintBlue"
    kit.push(0, (0, cy, 0))
    b.footing(kit, hx, hy, 40, high=14, proud=3, big=50)
    door = (-46, 46, floor_, 220)
    def wall(name, half):
        own = {"front": [door, (-192, -106, 98, 196), (106, 192, 98, 196)], "back": [(-44, 44, floor_, 216), (106, 186, 110, 196)], "left": [(-44, 44, 100, 196)], "right": [(-44, 44, 100, 196)]}[name]
        b.siding(kit, "clap", name, half, 12, top, own, body)
        for hole in own:
            if hole[2] == floor_:
                door_at(kit, hole, trim, town=name == "front", trim=trim)
            else:
                window_at(kit, hole, trim=trim, sash="T_PaintCream", curtain="T_Rail:canvas")
                if d < 2 and name == "front":  # Shutters, hooked back.
                    for x0 in (hole[0] - 9 - 36, hole[1] + 9):
                        kit.board((0, -0.4, 0), Z, X, -Y, (x0, x0 + 36), hole[2] - 2, hole[3] + 2, 3.0, trim, 0.5, segs=[0, 1])
                        for zz in np.linspace(hole[2] + 8, hole[3] - 8, 9) if d == 0 else ():
                            kit.board((0, -3.4, zz), X, Z, -Y, (-3, 3), x0 + 5, x0 + 31, 0.9, trim, 0.62, segs=[0, 1], edge=0)
    four_walls(kit, hx, hy, 0, top, wall)
    b.corner_boards(kit, hx, hy, 12, top, trim, at=0.4, thick=3.6, wide=13)
    b.gable_roof(kit, hx, hy, top + 2, 116, over_x=26, over_y=22, cover="T_Shingles", trim=trim, under="T_Planks", rafters=d == 0, soffit=False)
    gables(kit, hx, hy, top, 116, body, "clap")
    b.brick_stack(kit, -130, 30, 48, 48, top + 40, 398)
    # The porch.
    deep = 118
    kit.push(0, (0, -hy, 0))
    kit.fill((0, 0, floor_ - 4), X, Y, Z, -hx + 4, hx - 4, -deep, 0, "T_Planks", step=19, thick=4, tilt=0.15, gap=0.7, sides=False, ragged=0.8)
    kit.board((0, -deep + 2, 0), X, Z, -Y, (0, floor_ - 4), -hx + 4, hx - 4, 2.6, "T_Planks", 0.44, segs=[0, 1])
    for s in (-1, 1):
        kit.panel((s * (hx - 4), 0, 0), Y, Z, X * s, -deep + 2, 0, 0, floor_, "T_Planks", 0.36)
    b.roof_slope(kit, hx + 12, -deep - 16, 200, 0, 234, "T_Shingles", thick=3)
    way = unit([0, deep + 16, 34]); kit.panel((0, -deep - 16, 199.6), X, way, -np.cross(X, way), -hx - 12, hx + 12, 0, np.hypot(deep + 16, 34), "T_Planks", 0.40)
    kit.beam((-hx + 6, -deep + 10, 198), (hx - 6, -deep + 10, 198), 9, 13, trim, shade=0.5)
    if d < 2:
        kit.board((0, -deep - 16, 200), X, Z, -Y, (-10, 3.4), -hx - 13, hx + 13, 2.4, trim, 0.55, segs=[0, 1], back=True)
    for x in (-hx + 12, -88, 88, hx - 12):
        kit.beam((x, -deep + 10, floor_), (x, -deep + 10, 192), 9, 9, body, up=X, edge=1.2, ends=(False, False))
        if d == 0:
            for s in (-1, 1):
                if abs(x + s * 26) < hx - 12:
                    kit.beam((x + s * 4, -deep + 10, 166), (x + s * 26, -deep + 10, 190), 4, 6, trim, ends=(False, False), edge=0)
    if d < 2:
        for a, c in ((-hx + 12, -88), (88, hx - 12)):
            kit.beam((a, -deep + 10, 92), (c, -deep + 10, 92), 7, 6, body, ends=(False, False)); kit.beam((a, -deep + 10, 34), (c, -deep + 10, 34), 5, 6, body, ends=(False, False))
            for x in np.linspace(a, c, 12 if d == 0 else 7)[1:-1]:
                kit.beam((x, -deep + 10, 36), (x, -deep + 10, 90), 3.0, 3.0, body, up=X, ends=(False, False), edge=0)
        kit.block(-62, 62, -deep - 26, -deep + 2, 0, 9, "T_Planks", 0.56, edge=0.8)
    kit.pop(); kit.pop()
    return kit.settle()


def sawmill(d):
    """1000 x 560 x 380: a long roof on posts, open all round: a log on its carriage, the blade, boards coming off, slabs heaped behind."""
    kit = Yard(d, 806); kit.lean = True; r = kit.r
    import props
    hx, hy, top = 470.0, 236.0, 262.0
    for x in np.linspace(-hx + 20, hx - 20, 5):
        for y in (-hy, hy):
            kit.beam((x, y, -40), (x, y, top - 4), 19, 19, "T_Planks", up=X, shade=0.46, edge=1.4, ends=(False, False))
            if d < 2:
                for s in (-1, 1):
                    if abs(x + s * 52) < hx:
                        kit.beam((x + s * 4, y, top - 62), (x + s * 52, y, top - 12), 8, 10, "T_Planks", shade=0.44, ends=(False, False))
        kit.beam((x, -hy, top - 2), (x, hy, top - 2), 13, 18, "T_Planks", shade=0.4)
    for y in (-hy, hy):
        kit.beam((-hx, y, top + 6), (hx, y, top + 6), 17, 16, "T_Planks", shade=0.48)
    b.gable_roof(kit, hx, hy, top + 12, 92, over_x=26, over_y=40, cover="T_TarPaper", trim="T_Planks", under="T_Planks", rafters=d == 0, soffit=False)
    # The frame the saw is in, and its blade.
    for y in (-46, 46):
        kit.beam((-430, y, 52), (430, y, 52), 15, 17, "T_Planks", shade=0.48)
        for x in np.arange(-410, 411, 164):
            kit.beam((x, y, 0), (x, y, 44), 13, 13, "T_Planks", up=X, shade=0.4, ends=(False, False))
        if d < 2:
            kit.beam((-425, y, 61.5), (425, y, 61.5), 4, 2.4, "T_Rail:steel", shade=0.6)
    n = (32, 16, 8)[d]
    kit.lathe((40, 57, 66), [(0.01, -0.6), (52, -0.5), (52, 0.5), (0.01, 0.6)], n, "T_Rail:steel", [0.5, 0.62, 0.62, 0.5], axis=Y)
    kit.rod((40, 40, 66), (40, 150, 66), 4, 4, (8, 5, 3)[d], "T_Rail:steel", 0.5); kit.rod((40, 120, 66), (40, 142, 66), 22, 22, (16, 9, 6)[d], "T_Rail:oxide", 0.5)
    if d < 2:
        kit.beam((40, 131, 80), (-260, 131, 30), 14, 1.2, "T_Rail:leather", shade=0.5); kit.rod((-260, 120, 40), (-260, 142, 40), 26, 26, (16, 9)[d], "T_Rail:oxide", 0.5)
        kit.block(-330, -200, 86, 176, 0, 24, "T_Planks", 0.4)
    # The carriage, with a log dogged down on it, half cut.
    kit.block(-360, -20, -40, 40, 63, 73, "T_Planks", 0.5, edge=1.0)
    props.log(kit, (-350, 6, 104), (-40, 6, 102), 32, 29, (14, 9, 6)[d], (5, 2, 1)[d], 0.04)
    if d < 2:
        for x in (-300, -90):
            kit.block(x - 5, x + 5, -36, -26, 73, 120, "T_Iron", 0.5); kit.beam((x, -30, 118), (x, -6, 126), 5, 5, "T_Iron", shade=0.55)
        for x in np.arange(120, 420, 62):  # Rollers past the blade, and the boards on them.
            kit.rod((x, -44, 66), (x, 44, 66), 5, 5, (9, 5)[d], "T_Rail:rust", 0.5)
        for k in range(4):
            kit.beam((130 + 7 * k, -14 + 5 * k, 73 + 4 * k), (410 - 9 * k, -12 + 5 * k, 73 + 4 * k), 28, 3.8, "T_Pine", shade=0.55 + 0.04 * k)
        kit.lathe((40, 78, 0), [(74, 0), (50, 16), (22, 30), (0.01, 36)], (14, 8)[d], "T_Rail:straw", [0.4, 0.55, 0.62, 0.66])  # Sawdust.
    # Finished lumber at one end, logs waiting outside the other.
    kit.push(90, (380, -150, 0)); stack(kit, 150, 80, 4 if d < 2 else 1); kit.pop()
    props.heap(kit, (3, 2) if d < 2 else (2,), 230, 24 if d < 2 else 34, (11, 7, 5)[d], along=X, spread=10) if False else None
    kit.push(0, (-330, -160, 0)); props.heap(kit, (3, 2, 1), 230, 20, (10, 7, 5)[d], spread=12); kit.pop()
    return kit.settle()


def stack(kit, half, wide, rows, thick=4.6, gap=2.2, mat="T_Pine"):
    """Sawn boards, laid with laths between so the air gets through. half: half its length along x; wide: across. Returns the height."""
    d = kit.detail; z = 0.0
    for x in np.linspace(-half + 20, half - 20, 3):
        kit.beam((x, -wide / 2, 4), (x, wide / 2, 4), 9, 8, "T_Planks", shade=0.36)
    z = 8.0
    if d == 2:
        kit.block(-half, half, -wide / 2, wide / 2, z, z + rows * (thick + gap), mat, 0.5); return z + rows * (thick + gap)
    for k in range(rows):
        lines = np.linspace(-wide / 2, wide / 2, max(2, round(wide / 21)) + 1)
        for a, c in zip(lines, lines[1:]):
            slip = kit.r.uniform(-5, 5) if d == 0 else 0
            kit.board((slip, 0, z), X, Y, Z, (a + 0.4, c - 0.4), -half, half, thick, mat, 0.52 + kit.r.normal(0, 0.09), segs=[0, 1], back=False)
        z += thick
        if k < rows - 1:
            for x in np.linspace(-half + 20, half - 20, 3):
                kit.beam((x, -wide / 2, z + gap / 2), (x, wide / 2, z + gap / 2), 4, gap, "T_Planks", shade=0.4, edge=0)
            z += gap
    return z


# --- the reading room, finished ------------------------------------------------------------------------------------------------

def reading_room_done(d):
    """Painted boards, a green frame round everything, glass in both windows, a proper board over the door, a lamp beside it."""
    kit = Yard(d, 807)
    body, trim = "T_PaintCream", "T_PaintSage"
    RX, RY = b.ROOM_X, b.ROOM_Y
    door = (-43, 43, 0, 210); windows = [(-200, -100, 100, 200), (100, 200, 100, 200)]
    # Outside, 1.5 clear of the old battens. In each wall's own frame the old boards' faces are at y 5.1 and their battens at 3.3.
    def outside(name, half):
        holes = {"front": [door], "right": windows}.get(name, [])
        kit.fill((0, 2.4, 0), Z, X, -Y, 13, 312, -half - 0.4, half + 0.4, body, step=17, thick=1.6, lap=1.4, joint=430, tilt=0.1, gap=0.3, holes=[(c, e, a, q) for a, q, c, e in holes], sides="low" if d == 0 else False, wander=0.05)
        for a, q in ([(-half - 2.4, -43), (43, half + 2.4)] if name == "front" else [(-half - 2.4, half + 2.4)]):
            kit.board((0, 0, 0), X, Z, -Y, (-2, 16), a, q, 2.4, trim, 0.46, ends=(True, True), segs=[0, 0.5, 1])
        kit.board((0, 0, 0), X, Z, -Y, (290, 313), -half - 2.6, half + 2.6, 2.6, trim, 0.5, ends=(True, True), segs=[0, 0.5, 1])
    four_walls(kit, RX + 10, RY + 10, 0, 300, lambda n, h: outside(n, h))
    # Corner boards, wide enough to hide the old ones.
    def corners(name, half):
        for s in (-1, 1):
            a, q = sorted((s * (half + 5.6), s * (half - 16)))
            kit.board((0, 0, 0), Z, X, -Y, (a, q), 14, 312, 5.6, trim, 0.52, segs=[0, 1], ends=(False, True))
    four_walls(kit, RX + 10, RY + 10, 0, 300, corners)

    # Inside: the same planks, painted at last. Trim, rail and posts stand through it, as they were.
    def inside(name, half):
        holes = {"front": [door], "right": windows}.get(name, [])
        for z0, z1, mat, sh in ((10.5, 91, trim, 0.5), (95, 301, body, 0.54)):
            kit.fill((0, 15.15, 0), Z, X, Y, z0, z1, -half, half, mat, step=20, holes=[(max(c, z0), min(e, z1), a, q) for a, q, c, e in holes if min(e, z1) > max(c, z0)], thick=0.35, joint=330, tilt=0.0, gap=0.5, wander=0.05, sides=False, edge=0)
    four_walls(kit, RX + 5, RY + 5, 0, 300, lambda n, h: inside(n, h - 15))

    # New trim over the old, a little prouder; linings painted; sashes glazed.
    kit.push(0, (0, -RY - 10, 0))
    b.frame(kit, *door, wide=13, proud=5.6, mat=trim, sill=False, depth=0, head=6)
    kit.pop()
    kit.push(0, (0, -RY - 4.9, 0))
    for u, m in ((-43, X), (43, -X)):
        kit.panel((u + 0.55 * m[0], 0, 0), Y, Z, m, -6, 19, 0, 210, trim, 0.44)
    kit.panel((0, 0, 209.4), X, Y, -Z, -43, 43, -6, 19, trim, 0.4)
    kit.pop()
    kit.push(90, (RX + 10, 0, 0))
    for hole in windows:
        a, c, z0, z1 = hole
        b.frame(kit, *hole, wide=12, proud=5.0, mat=trim, depth=0, head=3)
        for u, m in ((a, X), (c, -X)):
            kit.panel((u + 0.55 * m[0], 0, 0), Y, Z, m, -1, 25, z0, z1, trim, 0.44)
        kit.panel((0, 0, z1 - 0.55), X, Y, -Z, a, c, -1, 25, trim, 0.4); kit.panel((0, 0, z0 + 0.55), X, Y, Z, a, c, -1, 25, trim, 0.62)
        kit.push(0, ((a + c) / 2, 10, z0)); sash(kit, 98.6, 99, body); kit.pop()
    kit.pop()

    # The gables, boarded and painted like the walls, over the old ones; and the last of the shingles.
    rise, foot = b.ROOF_RISE, b.ROOF_FOOT
    for x, out in ((-RX - 10, -1), (RX + 10, 1)):
        kit.push(90 * out, (x, 0, 0))
        hy = RY + 6; half = lambda z: max(0.5, hy * (1 - (z - foot) / rise) - 3)
        if d < 2:
            kit.fill((0, 1.6, 0), Z, X, -Y, foot, foot + rise - 12, lambda z: -half(z), half, body, step=17, thick=1.6, lap=1.3, tilt=0.1, gap=0.3, sides=False, wander=0.05)
            z0 = foot + rise * 0.40  # A louvred vent, square.
            kit.board((0, 0.4, 0), X, Z, -Y, (z0, z0 + 40), -20, 20, 0.6, "T_PaintDark", 0.2, segs=[0, 1])
            for z in np.arange(z0 + 5, z0 + 38, 7) if d == 0 else ():
                kit.board((0, 0, z), X, Z, -Y, (-2.6, 2.6), -20, 20, 1.8, trim, 0.56, segs=[0, 1])
            for u0, u1 in ((-25, -20), (20, 25)):
                kit.board((0, 0, 0), Z, X, -Y, (u0, u1), z0 - 5, z0 + 45, 2.6, trim, 0.54, segs=[0, 1])
            for c0, c1 in ((z0 - 5, z0), (z0 + 40, z0 + 45)):
                kit.board((0, 0, 0), X, Z, -Y, (c0, c1), -25, 25, 2.8, trim, 0.56, segs=[0, 1])
        else:
            kit.fill((0, 1.6, 0), X, Z, -Y, -hy, hy, foot, lambda u: foot + (rise - 8) * (1 - abs(u) / hy), body, breaks=(0,), thick=1.6)
        kit.pop()
    over = 38.0; slope = rise / (RY + 10); y0, z0 = RY + 48, foot - slope * over + 2.4
    up = unit(np.array([0, -y0, foot + rise + 2.4 - z0])); nrm = np.cross(X, up); nrm = nrm if nrm[2] > 0 else -nrm; tall = np.hypot(y0, foot + rise + 2.4 - z0)
    eave = np.array([0, y0, z0]); steps = 13 if d == 0 else 1
    edges = np.linspace(100, tall - 8, steps + 1)
    for k, (a, c) in enumerate(zip(edges, edges[1:])):
        kit.face([eave + X * -445 + up * a + nrm * 7.4, eave + X * -110 + up * a + nrm * 7.4, eave + X * -110 + up * c + nrm * 5.4, eave + X * -445 + up * c + nrm * 5.4], nrm, [(-2.2, 0.1 * k), (-0.55, 0.1 * k), (-0.55, 0.1 * k + (0.098 if d == 0 else 1.3)), (-2.2, 0.1 * k + (0.098 if d == 0 else 1.3))], "T_Shingles", 0.52 + kit.r.normal(0, 0.04))
        if d == 0:
            kit.face([eave + X * -445 + up * a + nrm * 4.6, eave + X * -110 + up * a + nrm * 4.6, eave + X * -110 + up * a + nrm * 7.4, eave + X * -445 + up * a + nrm * 7.4], -up, [(0, 0.01), (1.6, 0.01), (1.6, 0.02), (0, 0.02)], "T_Shingles", 0.66)

    # The board over the door: where the company's was, and bigger. Two mouldings, a painted field, nothing written.
    kit.push(0, (0, -RY - 17.2, 0))
    kit.fill((0, 0, 0), Z, X, -Y, 218, 285, -292, 292, trim, step=67 / 3 if d == 0 else 67, thick=2.6, gap=0.2, tilt=0.05, sides=True if d == 0 else False, wander=0.03, shade=0.5)
    kit.panel((0, 0.2, 0), X, Z, Y, -292, 292, 218, 285, trim, 0.2)
    if d < 2:
        for z in (220, 283):
            kit.board((0, 0, z), X, Z, -Y, (-3.4, 3.4), -296, 296, 5.2, body, 0.56, segs=[0, 0.5, 1])
        for x in (-292, 292):
            kit.board((x, 0, 0), Z, X, -Y, (-3.4, 3.4), 217, 286, 5.2, body, 0.54, segs=[0, 1])
        kit.block(-302, 302, -11, 8, 286.4, 291, trim, 0.62, edge=0.8)
        kit.block(103, 117, -5.2, -2, 226, 280, body, 0.55, edge=0.8)  # The old lantern's arm comes through here.
    for x in (-292, 292):
        kit.panel((x, 0, 0), Y, Z, X * np.sign(x), -2.6, 6, 218, 286, trim, 0.4)
    kit.pop()

    # The lamp on the other side of the door from the old lantern's arm, and a stone to step on.
    kit.push(0, (-92, -RY - 13, 0)); porch_lamp(kit, 176); kit.pop()
    kit.stone((0, -RY - 40, -4), (150, 58, 11), shade=0.56, sides=(3, 10) if d == 0 else (2, 6), squash=0.25)
    return kit.settle()


def sash(kit, wide, high, mat, thick=4.6):
    """A glazed sash standing on z 0, middle at x 0: frame, four lights, and glass you see through, with two strokes of sky on it."""
    d = kit.detail; f = 6.5
    for a, c in ((-wide / 2, -wide / 2 + f), (wide / 2 - f, wide / 2)):
        kit.block(a, c, -thick / 2, thick / 2, 0, high, mat, 0.54, edge=0.6)
    for a, c in ((0, f + 1.5), (high - f, high)):
        kit.block(-wide / 2 + f, wide / 2 - f, -thick / 2, thick / 2, a, c, mat, 0.52, edge=0.6)
    kit.block(-1.5, 1.5, -thick * 0.36, thick * 0.36, f, high - f, mat, 0.55, edge=0.4); kit.block(-wide / 2 + f, wide / 2 - f, -thick * 0.36, thick * 0.36, high / 2 - 1.5, high / 2 + 1.5, mat, 0.55, edge=0.4)
    if d == 2:
        return
    for x0, x1, z0, z1 in ((-wide / 2 + f, -1.5, high / 2 + 1.5, high - f), (1.5, wide / 2 - f, f + 1.5, high / 2 - 1.5)):
        w, h = x1 - x0, z1 - z0
        for a, c in ((0.18, 0.30), (0.38, 0.43)):
            for s in (-1, 1):
                kit.face([(x0 + w * a, 0.1 * s, z0 + 1), (x0 + w * c, 0.1 * s, z0 + 1), (x0 + w * (c + 0.42), 0.1 * s, z1 - 1), (x0 + w * (a + 0.42), 0.1 * s, z1 - 1)], Y * s, [(0.1, 0.1), (0.2, 0.1), (0.2, 0.9), (0.1, 0.9)], "T_Rooms:daysky", 0.7)


def porch_lamp(kit, z):
    """A square lamp on a bracket, on the wall y = 0. Not lit; its flame's place is (0, -24, z + 14)."""
    d = kit.detail; iron = "T_Rail:black"
    kit.block(-5, 5, -1.6, 0, z - 14, z + 20, iron, 0.5, edge=0.5)
    if d < 2:
        kit.bend([(0, -1, z - 10), (0, -13, z - 11), (0, -24, z - 3)], 1.2, 6 if d == 0 else 4, iron, 0.58)
    for a, c, e in ((7.5, -3, 0), (9.5, 0, 1.6), (10, 28, 30)):
        kit.block(-a, a, -24 - a, -24 + a, z + c, z + e, iron, 0.55, edge=0.4)
    if d < 2:
        for sx in (-1, 1):
            for sy in (-1, 1):
                kit.beam((sx * 8.4, -24 + sy * 8.4, z + 1), (sx * 8.4, -24 + sy * 8.4, z + 29), 1.6, 1.6, iron, up=X, shade=0.6, edge=0, ends=(False, False))
        kit.lathe((0, -24, z + 1.6), [(4, 0), (4.4, 5), (1.6, 6.6), (1.6, 9)], (10, 6)[d], "T_Rail:brass", 0.58)
    kit.lathe((0, -24, z + 7), [(3.2, 0), (4.2, 5), (3.0, 11), (2.4, 18)], (10, 6, 4)[d], "T_Rail:lens", 0.7)
    kit.lathe((0, -24, z + 30), [(14, 0), (5, 8), (4, 9), (5.4, 11), (0.01, 14)] if d < 2 else [(13, 0), (0.01, 13)], 4, iron, 0.6, smooth=False, start=np.pi / 4)


# --- output ------------------------------------------------------------------------------------------------------------------

PIECES = {}
GROUND = "middle of the footprint, ground level; front is -y"
rail.piece("SM_WorkerHouse", worker_house, GROUND, "door's middle at x -78, its foot at (-78, -154, 8)", [500, 420, 380], PIECES)
rail.piece("SM_LarkHouse", lark_house, GROUND, "door in the middle, its foot at (0, -166, 12)", [560, 460, 400], PIECES)
rail.piece("SM_LarkHall", lark_hall, GROUND, "double doors in the middle, x -76 to 76, foot at (0, -276, 14); ridge runs front to back", [800, 600, 480], PIECES)
rail.piece("SM_FreightOffice", freight_office, GROUND, "office door at x 150, its foot at (150, -144, 12); freight door x -250 to -70 on a dock 30 high; blank board 372 x 62, middle (0, -148, 372)", [700, 560, 460], PIECES)
rail.piece("SM_GuestCottage", guest_cottage, GROUND, "porch across the front, floor at z 18; door in the middle, its foot at (0, -102, 18)", [560, 520, 400], PIECES)
rail.piece("SM_Sawmill", sawmill, GROUND, "open on all sides; the blade is at (40, 57, 66)", [1000, 560, 380], PIECES)
rail.piece("SM_ReadingRoomDone", reading_room_done, "floor, middle of the room, exactly as SM_ReadingRoom", "goes over SM_ReadingRoom and its roof: painted outside and in, sashes in both windows (see-through), blank board 584 x 67 at (0, -317, 251), lamp at (-92, -337, 190), not lit. The door is still SM_Door", [840, 700, 510], PIECES)


if __name__ == "__main__":
    rail.main(PIECES, lambda only=None: None, "homes")
