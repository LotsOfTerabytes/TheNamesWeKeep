"""The valley's wild animals, in rigid pieces the game swings at the joints (ATNWKWildlifePresenter).

blender -b --factory-startup -P art/blender/animals.py -- Deer Magpie ...     (no names: all; "sheets" only lays the paint together)

Every animal is sculpted at one scale: a beast stands 100 at the shoulder, a bird or fish is 100 from bill to tail; the
game makes it the size of its species. x forward, y to the animal's left, z up. Beasts, sitting birds and floating
ducks have the ground or the water at zero. Each piece leaves with its joint's pivot at the origin.

A joint is hidden like this: the whole animal is one blended shape, and a leg is the part of that shape near the leg.
Standing still, leg and body are one surface; swinging, the leg's round top turns inside the body.
"""
import json
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
import paint
import sculpt as s
from sculpt import ball, blend, both, chain, cut, limb, noise, step, vec

F = np.float32
WORK = os.path.join(paint.ROOT, "Saved", "Art", "animals")
SIDE = 2048
# Where each animal's paint lies: sheet, corner, side, in texels.
CELLS = {
    "Deer": ("AnimalsA", 0, 0, 1024), "Pronghorn": ("AnimalsA", 1024, 0, 1024), "Coyote": ("AnimalsA", 0, 1024, 1024), "Lion": ("AnimalsA", 1024, 1024, 1024),
    "Rabbit": ("AnimalsB", 0, 0, 682), "Raptor": ("AnimalsB", 683, 0, 682), "Waterfowl": ("AnimalsB", 1366, 0, 682),
    "Magpie": ("AnimalsB", 0, 683, 682), "Crow": ("AnimalsB", 683, 683, 682), "WaterfowlHen": ("AnimalsB", 1366, 683, 682), "Fish": ("AnimalsB", 0, 1366, 682),
}
# The species' Size in the game, for how far off each level of detail is seen.
SIZE = {"Deer": 100, "Pronghorn": 88, "Rabbit": 30, "Coyote": 58, "Lion": 72, "Magpie": 44, "Crow": 46, "Raptor": 58, "Waterfowl": 55, "WaterfowlHen": 55, "Fish": 38}


def rgb(r, g, b):
    return np.array((r, g, b), dtype=F) / 255.0


def mix(base, colour, amount):
    amount = np.clip(amount, 0, 1)
    return base + (colour - base) * amount[:, None]


def at_x(p, points):
    """Reads a line of (x, value) at each point's x."""
    points = sorted(points)
    return np.interp(p[..., 0], [a for a, _ in points], [b for _, b in points]).astype(F)


class Face:
    """The head's own space: x along the face from the poll, y across, z up off the face."""

    def __init__(self, poll, down):
        a = np.radians(down)
        self.poll = np.array(poll, dtype=F)
        self.frame = np.stack([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]], axis=1).astype(F)

    def __call__(self, p):
        return (p - self.poll) @ self.frame


def leaf(p, root, axis, facing, long, wide, thick, cup=0.8, tip=0.35):
    """An ear: a pointed, cupped blade from `root` along `axis`, open towards `facing`."""
    a = np.array(axis, dtype=float); a /= np.linalg.norm(a)
    f = np.array(facing, dtype=float); f -= a * (f @ a); f /= np.linalg.norm(f)
    turn = np.stack([a, np.cross(f, a), f], axis=1).astype(F)
    q = (p - vec(*root)) @ turn
    t = np.clip(q[..., 0] / long, 0, 1)
    out = np.sqrt(np.clip(4 * t * (1 - t), 0, 1)) * (1 - tip * t * t) * 0.92 + 0.10
    r = np.sqrt((q[..., 1] / (wide * out)) ** 2 + (q[..., 2] / thick) ** 2)
    d = (r - 1) * np.minimum(thick, wide * out) * 0.8
    d = np.maximum(d, np.abs(q[..., 0] - long * 0.5) - long * 0.5)
    hollow = (np.sqrt((q[..., 1] / (wide * out * 0.80)) ** 2 + ((q[..., 2] - thick) / (thick * 1.25)) ** 2) - 1) * thick * 0.8
    hollow = np.maximum(hollow, np.abs(q[..., 0] - long * 0.52) - long * 0.42)
    return cut(d, hollow, 0.3) if cup else d


def squash(p, flat):
    """Points for a shape to be made `flat` times as wide as it is deep."""
    q = p.copy(); q[..., 1] = q[..., 1] / flat
    return q


class Piece:
    def __init__(self, name, shape, tris, pivot=(0, 0, 0), voxel=0.8, care=1.0, mesh=None, joint=""):
        self.name, self.shape, self.tris, self.pivot, self.voxel, self.care, self.mesh, self.joint = name, shape, tris, pivot, voxel, care, mesh, joint


# --- beasts -------------------------------------------------------------------------------------------------------

def beast(core, front, hind, neck, head, tail, pivots, tris, soft=(6.0, 7.0, 8.0, 3.0, 2.0), split=True, extra=()):
    """The pieces of a four-legged animal from its shapes. `front` and `hind` are made for the left side."""
    kf, kh, kn, ks, kt = soft
    limbs = lambda p: blend(blend(core(p), both(p, front), kf), both(p, hind), kh)
    trunk = lambda p: blend(limbs(p), tail(p), kt)
    upper = lambda p: blend(neck(p), head(p), ks)
    whole = lambda p: blend(trunk(p), upper(p), kn)

    def leg(raw, k, y):
        def shape(p):
            q = p.copy(); q[..., 1] = y + np.abs(q[..., 1] - y)     # The outer side, twice: one leg serves left and right.
            own = raw(q)
            return np.maximum(blend(core(q), own, k), own - k * 0.62)
        return shape
    pieces = [Piece("Body", core, tris["Body"], joint="Body")]
    if split:
        pieces += [Piece("Neck", lambda p: np.maximum(blend(core(p), neck(p), kn), neck(p) - kn * 0.62), tris["Neck"], pivots["Neck"], joint="Neck"),
                   Piece("Head", lambda p: np.maximum(upper(p), head(p) - ks * 0.62), tris["Head"], pivots["Head"], 0.5, 3.4, joint="Head")]
    else:
        pieces += [Piece("Head", lambda p: np.maximum(blend(core(p), upper(p), kn), upper(p) - kn * 0.62), tris["Head"], pivots["Head"], 0.7, 2.4, joint="Head")]
    pieces += [Piece("LegFront", leg(front, kf, pivots["LegFront"][1]), tris["LegFront"], pivots["LegFront"], 0.55, 1.3, joint="LegFront"),
               Piece("LegHind", leg(hind, kh, pivots["LegHind"][1]), tris["LegHind"], pivots["LegHind"], 0.55, 1.3, joint="LegHind"),
               Piece("Tail", lambda p: np.maximum(blend(limbs(p), tail(p), kt), tail(p) - kt * 0.62), tris["Tail"], pivots["Tail"], 0.6, joint="Tail"),
               Piece("Far", trunk, (150,), voxel=1.2, care=0.10, joint="Far")]
    return whole, pieces + list(extra)


def cloven(p, x, y, size=1.0):
    """Fetlock, pastern and a two-toed hoof under a cannon bone at x."""
    q = p - vec(x, y, 0)
    d = ball(q, (0, 0, 10.0 * size), (2.7 * size, 2.5 * size, 3.0 * size))
    d = blend(d, limb(q, (0.4, 0, 8.4 * size), (3.0 * size, 0, 4.6 * size), 1.9 * size, 2.2 * size), 1.6)
    toe = both(q, lambda k: ball(k, (4.6 * size, 1.45 * size, 2.4 * size), (4.7 * size, 1.55 * size, 3.4 * size), s.turn_y(16)))
    d = blend(d, toe, 1.0)
    d = blend(d, both(q, lambda k: ball(k, (-2.3 * size, 1.3, 7.2 * size), (1.1, 0.8, 1.5))), 0.7)
    return np.maximum(d, -q[..., 2])


def paw(p, x, y, long, wide, high):
    q = p - vec(x, y, 0)
    d = ball(q, (long * 0.25, 0, high * 0.8), (long, wide, high))
    for i, dy in enumerate((-0.62, -0.21, 0.21, 0.62)):
        d = blend(d, ball(q, (long * (0.93 + 0.14 * (abs(dy) < 0.4)), wide * dy, high * 0.62), (long * 0.34, wide * 0.27, high * 0.62)), 0.5)
    return np.maximum(d, -q[..., 2])


def grazer_head(q, long=31.0, deep=1.0):
    """A deer's or pronghorn's head, in the face's space."""
    u = long / 31.0
    q = q / u
    d = ball(q, (5, 0, -2.6), (8.4, 5.4 * deep, 6.3))
    d = blend(d, both(q, lambda k: ball(k, (8.8, 2.5, -6.0), (7.2, 2.1, 4.6 * deep))), 2.0)
    d = blend(d, chain(q, [(5, 0, 0.2), (14, 0, -0.9), (23, 0, -2.4), (28, 0, -3.3)], [4.6, 3.7, 2.6, 2.5], 3), 2.4)
    d = blend(d, chain(q, [(11, 0, -5.7), (21, 0, -5.5), (27, 0, -5.7)], [3.0, 2.1, 1.8], 2), 2.2)
    d = blend(d, ball(q, (28.7, 0, -4.2), (3.0, 2.8, 3.3)), 1.6)
    d = blend(d, both(q, lambda k: ball(k, (9.0, 4.3, 0.1), (3.0, 1.5, 2.2))), 1.2)
    d = cut(d, both(q, lambda k: ball(k, (9.3, 6.0, -0.5), (1.8, 1.3, 1.35))), 0.5)
    d = np.minimum(d, both(q, lambda k: ball(k, (9.3, 4.45, -0.5), (1.65, 1.15, 1.35))))
    d = cut(d, both(q, lambda k: ball(k, (30.4, 2.3, -3.3), (1.2, 0.9, 0.7), s.turn_y(30))), 0.4)
    return d * u


def deer():
    pivots = {"Neck": (35, 0, 80), "Head": (65, 0, 130), "LegFront": (33, 9.5, 74), "LegHind": (-43, 9.0, 80), "Tail": (-61, 0, 91)}
    face = Face((65, 0, 131), 34)

    def core(p):
        d = ball(p, (0, 0, 78), (50, 15.5, 20.5))
        d = blend(d, ball(p, (27, 0, 76.5), (25, 15.0, 22.5)), 8)
        d = blend(d, ball(p, (-41, 0, 83), (22, 14.5, 19.5)), 8)
        d = blend(d, ball(p, (24, 0, 95), (17, 5, 6)), 7)
        d = blend(d, ball(p, (46, 0, 72), (9, 8.5, 12)), 7)
        return d + 0.25 * noise(p, 8.0, 4)

    def front(p):
        y = 9.5
        d = ball(p, (31, y, 74), (10.5, 5.9, 18), s.turn_y(-14))
        d = blend(d, chain(p, [(35, y, 68), (32.5, y, 55), (34.6, y, 34)], [8.0, 5.3, 2.8], 4), 5)
        d = blend(d, ball(p, (35.1, y, 32.5), (3.0, 2.7, 4.3)), 1.8)
        d = blend(d, limb(p, (34.6, y, 30), (34.2, y, 11), 2.0, 1.75), 1.6)
        return blend(d, cloven(p, 34.4, y), 1.4)

    def hind(p):
        y = 9.0
        d = ball(p, (-42, y, 80), (17, 7.4, 18.5), s.turn_y(20))
        d = blend(d, chain(p, [(-38, y, 72), (-33, y, 60), (-44, y, 48), (-54.6, y, 38)], [11.5, 8.4, 4.9, 2.9], 5), 6)
        d = blend(d, ball(p, (-55.2, y, 36.5), (3.4, 2.6, 4.4), s.turn_y(20)), 1.8)
        d = blend(d, limb(p, (-57.8, y, 39.0), (-47.6, y, 54), 1.5, 2.8), 3.4)
        d = blend(d, limb(p, (-55.0, y, 34), (-51.6, y, 11), 2.3, 1.85), 1.8)
        return blend(d, cloven(p, -51.4, y), 1.4)

    def neck(p):
        return chain(squash(p, 0.70), [(35, 0, 80), (44, 0, 94), (55, 0, 112), (65, 0, 129)], [14.5, 12.4, 9.2, 7.4], 7) * 0.85

    def doe(p):
        q = face(p)
        d = grazer_head(q)
        ear = both(q, lambda k: leaf(k, (1.0, 3.6, 2.0), (-0.42, 0.72, 0.66), (0.80, 0.42, 0.10), 21.5, 4.9, 1.7))
        return blend(d, ear, 1.2)

    def antlers(p):
        def one(k):
            q = k - vec(68.4, 2.6, 135.0)
            beam = chain(q, [(-1, 0, -2), (-4.5, 4.5, 8), (-3.5, 10.5, 17)], [1.75, 1.45, 1.3], 0.8)
            back = chain(q, [(-3.5, 10.5, 17), (-7, 14.5, 26), (-8, 14.5, 37)], [1.25, 1.05, 0.35], 0.6)
            back2 = chain(q, [(-7, 14.5, 26), (-3.0, 18.5, 34)], [1.0, 0.35], 0.6)
            fore = chain(q, [(-3.5, 10.5, 17), (3.0, 15, 23), (7.5, 14.5, 33)], [1.2, 1.0, 0.35], 0.6)
            fore2 = chain(q, [(3.0, 15, 23), (4.5, 20, 30)], [0.95, 0.35], 0.6)
            brow = limb(q, (-2.2, 1.6, 3), (1.8, 2.0, 6.5), 0.9, 0.35)
            return np.minimum.reduce([beam, back, back2, fore, fore2, brow])
        return both(p, one)
    buck = lambda p: blend(doe(p), antlers(p), 0.8)

    def tail(p):
        return chain(squash(p, 0.8), [(-58, 0, 92), (-63.5, 0, 86), (-65.5, 0, 76), (-65.0, 0, 69)], [2.8, 2.9, 2.5, 1.7], 2) * 0.9
    whole, pieces = beast(core, front, hind, neck, doe, tail, pivots,
                          {"Body": (760, 210, 60), "Neck": (260, 80, 28), "Head": (860, 230, 60), "LegFront": (310, 90, 36), "LegHind": (340, 100, 40), "Tail": (90, 28, 10)})
    keep = lambda p: np.maximum(blend(neck(p), buck(p), 3.0), buck(p) - 1.9)
    pieces.append(Piece("HeadBuck", keep, (1500, 420, 110), pivots["Head"], 0.42, 2.4, joint="Head"))

    def colour(p, n, part):
        q = face(p)
        z, y = p[:, 2], np.abs(p[:, 1])
        rag = noise(p, 7.0, 51)
        c = np.tile(rgb(146, 120, 93), (len(p), 1))
        c = mix(c, rgb(112, 90, 71), step(90, 101, z + 3 * rag) * (p[:, 0] < 40) * 0.75)                       # Darker along the back.
        c = mix(c, rgb(196, 178, 150), step(66, 57, z + 2 * rag + 0.10 * np.abs(p[:, 0] - 5)) * step(56, 44, np.abs(p[:, 0] + 4)) * step(-0.1, -0.8, n[:, 2]) * 0.95)
        c = mix(c, rgb(162, 126, 92), step(56, 42, z) * 0.7)
        c = mix(c, rgb(94, 76, 62), step(0.45, 0.75, noise(p, (10, 6, 10), 57) * 0.4 + step(66, 52, z) * step(38, 50, p[:, 0]) * (p[:, 0] > 30)) * (z > 50) * (z < 82) * 0.7)   # The breast.
        rump = step(-52, -59, p[:, 0] + 0.10 * np.abs(z - 84) + 1.2 * rag) * step(62, 70, z) * step(100, 95, z)
        c = mix(c, rgb(220, 210, 192), rump * 0.95)
        upper = np.isin(part, ("Neck", "Head", "HeadBuck"))
        under = upper * step(0.10, -0.75, n[:, 2] + 0.3 * n[:, 0] * 0)
        c = mix(c, rgb(170, 148, 122), under * 0.6)
        head = np.isin(part, ("Head", "HeadBuck")) & (q[:, 0] > -8)
        ear = head & (np.hypot(y, np.maximum(q[:, 2], 0)) > 6.8) & (q[:, 0] < 4)
        antler = (part == "HeadBuck") & (antlers(p) < doe(p) - 0.05)
        skin = head & ~ear & ~antler
        c = mix(c, rgb(178, 160, 136), skin * step(6, 14, q[:, 0] + 1.0 * rag) * 0.9)
        c = mix(c, rgb(84, 66, 54), skin * step(-1, 2, q[:, 0]) * step(11.5, 8.5, q[:, 0] + 0.9 * rag) * step(-0.5, 1.6, q[:, 2] + 0.4 * rag) * 0.85)     # The dark brow.
        c = mix(c, rgb(118, 96, 78), skin * step(1.9, 0.8, y) * step(9, 12, q[:, 0]) * (q[:, 2] > -3) * 0.55)
        c = mix(c, rgb(226, 218, 202), skin * step(22.5, 25.5, q[:, 0] + 0.7 * rag))
        c = mix(c, rgb(226, 218, 202), skin * step(-5.5, -7.2, q[:, 2]) * step(9, 13, q[:, 0]))
        c = mix(c, rgb(226, 218, 202), (part == "Neck") * step(118, 124, z + rag) * step(-0.1, -0.5, n[:, 2]) * 0.95)                                    # The throat.
        c = mix(c, rgb(36, 31, 31), skin * step(28.4, 29.8, q[:, 0] - 0.30 * (q[:, 2] + 4.0)))
        c = mix(c, rgb(60, 50, 46), skin * step(0.5, 0.2, np.abs(q[:, 2] + 6.0)) * step(23, 25, q[:, 0]) * 0.8)                                          # The mouth.
        c = mix(c, rgb(222, 208, 188), ear * step(0.1, 0.5, n @ face.frame[:, 0] * 0.8 + (n[:, 1] * np.sign(p[:, 1])) * 0.42) * 0.85)
        c = mix(c, rgb(86, 70, 58), ear * step(0.2, -0.2, n @ face.frame[:, 0]) * 0.35)
        c = mix(c, rgb(150, 122, 90), antler * 1.0)
        c = mix(c, rgb(212, 196, 166), antler * step(155, 168, z))
        c *= (1 + antler * 0.22 * noise(p, (1.0, 1.0, 5.0), 58))[:, None]
        c = eye(c, q * 1.0, skin, (9.3, -0.5), (1.9, 1.5), ring=rgb(214, 200, 178))
        t = part == "Tail"
        c = mix(c, rgb(224, 215, 198), t * 0.95)
        c = mix(c, rgb(34, 30, 30), t * step(74, 71.5, z + 0.4 * rag))
        hoof = np.isin(part, ("LegFront", "LegHind", "Far")) * step(6.0, 5.0, z - 0.25 * (np.mod(p[:, 0], 100) * 0))
        c = mix(c, rgb(46, 40, 38), hoof)
        c = mix(c, rgb(122, 96, 72), np.isin(part, ("LegFront", "LegHind")) * step(0.55, 0.9, n[:, 0]) * (z > 6) * (z < 40) * 0.35)
        return hair(c, p, 0.75)
    return whole, pieces, colour


def eye(c, q, where, at, size, ring=None, iris=None, glint=0.42):
    """An eye on the side of the face: a pale or dark lid, the dark ball, a brushed glint."""
    r = np.hypot((q[:, 0] - at[0]) / size[0], (q[:, 2] - at[1]) / size[1])
    where = where & (np.abs(q[:, 1]) > 1.5)
    if ring is not None:
        c = mix(c, ring, where * step(2.15, 1.55, r) * 0.65)
    c = mix(c, rgb(38, 30, 28), where * step(1.28, 1.06, r))
    if iris is not None:
        c = mix(c, iris, where * step(0.92, 0.82, r) * step(0.42, 0.50, r))
    shine = np.hypot((q[:, 0] - at[0] - 0.28 * size[0]) / size[0], (q[:, 2] - at[1] - 0.38 * size[1]) / size[1])
    return mix(c, rgb(226, 230, 232), where * step(glint * 0.75, glint * 0.5, shine))


def hair(c, p, strength=1.0):
    """Brushwork: broad soft patches, then strokes that lie along the coat."""
    broad = 0.075 * noise(p, (15, 11, 13), 53)
    strokes = 0.085 * step(-0.35, 0.35, noise(p, (7.0, 2.0, 2.6), 54)) - 0.042
    fine = 0.045 * noise(p, (3.6, 1.0, 1.2), 55)
    return c * (1 + strength * (broad + strokes + fine))[:, None]


def pronghorn():
    pivots = {"Neck": (36, 0, 81), "Head": (63, 0, 124), "LegFront": (34, 9.5, 74), "LegHind": (-42, 9.0, 80), "Tail": (-58, 0, 92)}
    face = Face((63, 0, 125), 38)

    def core(p):
        d = ball(p, (1, 0, 77), (49, 17.0, 23.0))
        d = blend(d, ball(p, (27, 0, 76), (25, 16.0, 24.0)), 8)
        d = blend(d, ball(p, (-39, 0, 82.5), (22, 15.5, 20.5)), 8)
        d = blend(d, ball(p, (25, 0, 96), (15, 5, 6)), 7)
        d = blend(d, ball(p, (46, 0, 73), (9, 8.5, 13)), 7)
        return d + 0.25 * noise(p, 8.0, 4)

    def front(p):
        y = 9.5
        d = ball(p, (32, y, 74), (10.5, 6.6, 18), s.turn_y(-14))
        d = blend(d, chain(p, [(36, y, 68), (33.5, y, 54), (35.6, y, 34)], [7.8, 5.0, 2.5], 4), 5)
        d = blend(d, ball(p, (36.1, y, 32.5), (2.8, 2.5, 4.2)), 1.8)
        d = blend(d, limb(p, (35.6, y, 30), (35.2, y, 11), 1.8, 1.6), 1.6)
        return blend(d, cloven(p, 35.4, y, 0.96), 1.4)

    def hind(p):
        y = 9.0
        d = ball(p, (-41, y, 80), (17, 8.2, 19), s.turn_y(20))
        d = blend(d, chain(p, [(-37, y, 72), (-32, y, 60), (-43, y, 48), (-53.4, y, 38)], [11.5, 8.2, 4.6, 2.7], 5), 6)
        d = blend(d, ball(p, (-54.0, y, 36.5), (3.2, 2.4, 4.3), s.turn_y(20)), 1.8)
        d = blend(d, limb(p, (-56.4, y, 39.0), (-46.4, y, 54), 1.4, 2.7), 3.4)
        d = blend(d, limb(p, (-53.8, y, 34), (-50.6, y, 11), 2.1, 1.7), 1.8)
        return blend(d, cloven(p, -50.4, y, 0.96), 1.4)

    def neck(p):
        return chain(squash(p, 0.74), [(36, 0, 81), (44, 0, 93), (54, 0, 109), (63, 0, 123)], [15.0, 13.4, 10.6, 8.6], 7) * 0.87

    def horns(p):
        def one(k):
            q = k - vec(68.0, 3.0, 128.5)
            main = chain(q, [(0, 0, -1), (0.5, 2.5, 10), (0.5, 6.0, 19), (-1.5, 7.2, 25), (-5.0, 5.4, 28.5)], [2.5, 2.3, 1.7, 1.2, 0.4], 1.0)
            prong = limb(q, (1.2, 3.6, 12.5), (6.6, 5.2, 17.5), 1.6, 0.5)
            return blend(main, prong, 1.4)
        return both(p, one)

    def skull(p):
        q = face(p)
        d = grazer_head(q, 34.0, 1.08)
        return blend(d, both(q, lambda k: leaf(k, (0.0, 4.2, 2.0), (-0.42, 0.55, 0.78), (0.80, 0.42, 0.10), 15.0, 3.7, 1.6)), 1.2)
    head = lambda p: blend(skull(p), horns(p), 0.8)

    def tail(p):
        return chain(p, [(-55, 0, 93), (-59.5, 0, 89), (-61.5, 0, 83)], [3.0, 2.9, 1.6], 2)
    whole, pieces = beast(core, front, hind, neck, head, tail, pivots,
                          {"Body": (760, 210, 60), "Neck": (260, 80, 28), "Head": (1050, 280, 74), "LegFront": (300, 86, 36), "LegHind": (330, 96, 40), "Tail": (60, 20, 8)})
    white = rgb(226, 218, 200)

    def colour(p, n, part):
        q = face(p) / (34.0 / 31.0)
        z, y, x = p[:, 2], np.abs(p[:, 1]), p[:, 0]
        rag = noise(p, 6.0, 51)
        c = np.tile(rgb(158, 126, 92), (len(p), 1))
        c = mix(c, rgb(126, 98, 72), step(92, 102, z + 3 * rag) * (x < 42) * 0.7)
        # White belly, rising square up the side behind the shoulder: the mark that tells a pronghorn a mile off.
        side = step(76 + 1.6, 76 - 1.6, z + 1.6 * rag + 0.0016 * (x - 2) ** 2 * 2.0) * step(-34, -28, x) * step(28, 23, x + 1.2 * rag)
        c = mix(c, white, side * np.isin(part, ("Body", "Far", "LegHind", "LegFront")))
        c = mix(c, white, step(60, 54, z) * step(-0.2, -0.7, n[:, 2]) * (z > 48) * 0.9)
        rump = step(-46, -50, x + 0.09 * np.abs(z - 84) + 1.4 * rag) * step(66, 72, z)
        c = mix(c, white, rump)
        c = mix(c, rgb(172, 146, 112), step(54, 42, z) * 0.7)
        c = mix(c, white, np.isin(part, ("LegFront", "LegHind")) * step(0.0, -0.6, n[:, 0]) * (z < 58) * (z > 8) * 0.55)
        nk = np.isin(part, ("Neck", "Body")) * (n[:, 0] - 0.6 * n[:, 2] > 0.30) * step(46, 52, x + (z - 76) * 0.2)
        along = z * 0.78 + x * 0.62                                                                                     # Up the neck.
        bars = np.maximum(step(4.0, 2.6, np.abs(along - 109 + 0.9 * rag)), step(3.8, 2.4, np.abs(along - 122.5 + 0.9 * rag)))
        c = mix(c, white, nk * bars * step(9.5, 7.5, y))
        c = mix(c, rgb(110, 76, 52), nk * step(3.2, 2.0, np.abs(along - 115.8 + 0.8 * rag)) * step(9, 7, y) * 0.65)
        mane = (part == "Neck") * step(2.6, 1.2, y) * (n[:, 2] > 0.2)
        c = mix(c, rgb(96, 66, 48), mane * 0.8)
        head_ = (part == "Head") & (q[:, 0] > -8)
        horn = head_ & (horns(p) < skull(p) - 0.05)
        ear = head_ & ~horn & (np.hypot(y, np.maximum(q[:, 2], 0)) > 6.6) & (q[:, 0] < 4)
        skin = head_ & ~horn & ~ear
        c = mix(c, white, skin * step(-2.2, -3.6, q[:, 2] + 0.5 * rag + 0.02 * q[:, 0]) * step(4, 7, q[:, 0]))              # White cheek and jaw.
        c = mix(c, white, skin * step(4.8, 3.0, q[:, 0]) * step(1.5, 3, q[:, 2]) * 0.4)
        c = mix(c, rgb(50, 40, 36), skin * step(9.5, 13, q[:, 0] + 0.8 * rag) * step(-3.0, -1.7, q[:, 2] + (q[:, 0] - 12) * 0.13 + 0.3 * rag) * 0.90)   # The black mask.
        c = mix(c, rgb(48, 38, 34), skin * step(-3.8, -4.8, q[:, 2]) * step(3.2, 2.2, np.abs(q[:, 0] - 6.2 + 0.5 * rag)) * 0.75)
        c = mix(c, white, skin * step(24.5, 26.5, q[:, 0]) * step(-4.2, -5.0, q[:, 2]))
        c = mix(c, rgb(30, 27, 28), skin * step(28.0, 29.4, q[:, 0] - 0.2 * (q[:, 2] + 4)))
        c = mix(c, white, ear * step(0.1, 0.5, n @ face.frame[:, 0] * 0.8 + n[:, 1] * np.sign(p[:, 1]) * 0.42) * 0.8)
        c = mix(c, rgb(60, 46, 40), ear * step(136, 142, z) * 0.6)
        c = mix(c, rgb(44, 40, 40), horn)
        c = mix(c, rgb(120, 108, 92), horn * step(148, 157, z) * 0.7)
        c *= (1 + horn * 0.25 * noise(p, (0.8, 0.8, 5.0), 58))[:, None]
        c = eye(c, q, skin, (9.3, -0.5), (2.05, 1.65), ring=rgb(70, 54, 46))
        c = mix(c, rgb(158, 126, 92), (part == "Tail") * step(0.0, 0.5, n[:, 2]))
        c = mix(c, rgb(42, 37, 36), np.isin(part, ("LegFront", "LegHind", "Far")) * step(5.8, 4.8, z))
        return hair(c, p, 0.75)
    return whole, pieces, colour


def coyote():
    pivots = {"Neck": (34, 0, 79), "Head": (63, 0, 104), "LegFront": (33, 8.6, 74), "LegHind": (-42, 8.4, 79), "Tail": (-59, 0, 89)}
    face = Face((63, 0, 106), 15)

    def core(p):
        d = ball(p, (0, 0, 79), (49, 14.0, 17.5))
        d = blend(d, ball(p, (27, 0, 76.5), (24, 14.5, 21.5)), 8)
        d = blend(d, ball(p, (-41, 0, 83), (21, 13.4, 16.5)), 8)
        d = blend(d, ball(p, (26, 0, 93), (18, 8, 7)), 7)
        d = blend(d, ball(p, (45, 0, 75), (10, 9.5, 14)), 7)
        return d + 0.55 * noise(p, (9.0, 4.0, 4.0), 4)

    def front(p):
        y = 8.6
        d = ball(p, (31, y, 74), (10.5, 6.0, 17), s.turn_y(-14))
        d = blend(d, chain(p, [(34, y, 68), (31.0, y, 54), (33.0, y, 28)], [7.8, 5.2, 3.1], 4), 5)
        d = blend(d, ball(p, (33.3, y, 25), (3.2, 3.1, 4.0)), 1.8)
        d = blend(d, limb(p, (33.0, y, 23), (35.0, y, 8), 2.8, 2.8), 1.8)
        return blend(d, paw(p, 36.5, y, 6.4, 4.4, 4.0), 1.6)

    def hind(p):
        y = 8.4
        d = ball(p, (-41, y, 79), (16, 7.3, 17.5), s.turn_y(22))
        d = blend(d, chain(p, [(-36, y, 72), (-30, y, 58), (-42, y, 43), (-53.5, y, 31)], [11.0, 8.2, 4.8, 3.0], 5), 6)
        d = blend(d, ball(p, (-54.4, y, 29.5), (3.3, 2.7, 4.2), s.turn_y(22)), 1.8)
        d = blend(d, limb(p, (-56.8, y, 32), (-45.4, y, 47), 1.5, 2.7), 3.4)
        d = blend(d, limb(p, (-54.0, y, 27), (-50.0, y, 8), 2.8, 2.7), 1.8)
        return blend(d, paw(p, -48.4, y, 6.2, 4.3, 3.9), 1.6)

    def neck(p):
        return chain(squash(p, 0.82), [(34, 0, 79), (46, 0, 90), (62, 0, 103)], [15.5, 14.4, 10.5], 7) * 0.9 + 0.5 * noise(p, (6.0, 3.0, 3.0), 5)

    def head(p):
        q = face(p)
        d = ball(q, (5.5, 0, -1.5), (10.0, 7.4, 7.8))
        d = blend(d, both(q, lambda k: ball(k, (6.0, 5.2, -5.0), (8.0, 4.4, 6.4), s.turn_y(-10))), 2.5)
        d = blend(d, chain(q, [(11, 0, -2.6), (20, 0, -4.4), (31.5, 0, -5.2)], [5.4, 3.5, 2.5], 3), 3.0)
        d = blend(d, chain(q, [(11, 0, -7.0), (21, 0, -7.4), (29, 0, -7.4)], [3.6, 2.3, 1.5], 3), 1.4)
        d = blend(d, ball(q, (33.4, 0, -4.2), (2.1, 1.9, 1.7)), 0.8)
        d = blend(d, both(q, lambda k: ball(k, (12.2, 4.2, 0.6), (3.2, 1.6, 1.7))), 1.2)
        d = cut(d, both(q, lambda k: ball(k, (13.2, 5.5, -0.9), (1.7, 1.2, 1.1), s.turn_y(18))), 0.5)
        d = np.minimum(d, both(q, lambda k: ball(k, (12.9, 4.0, -0.9), (1.5, 1.25, 1.15))))
        return blend(d, both(q, lambda k: leaf(k, (0.5, 3.6, 2.5), (-0.20, 0.36, 0.91), (0.86, 0.50, 0.10), 19.0, 5.6, 2.0, tip=0.62)), 1.6)

    def tail(p):
        return chain(p, [(-56, 0, 89), (-64, 0, 82), (-72, 0, 64), (-75, 0, 44), (-74, 0, 27)], [4.4, 6.2, 8.0, 7.6, 1.8], 4) + 0.9 * noise(p, (2.2, 2.2, 9.0), 6)
    whole, pieces = beast(core, front, hind, neck, head, tail, pivots,
                          {"Body": (720, 200, 60), "Neck": (240, 74, 26), "Head": (900, 240, 64), "LegFront": (320, 92, 36), "LegHind": (340, 98, 40), "Tail": (170, 50, 14)}, soft=(6.0, 7.0, 8.0, 3.0, 3.0))
    cream = rgb(212, 198, 172)

    def colour(p, n, part):
        q = face(p)
        z, y, x = p[:, 2], np.abs(p[:, 1]), p[:, 0]
        rag = noise(p, 5.0, 51)
        lay = noise(p, (8.0, 2.4, 2.8), 52)
        c = np.tile(rgb(150, 130, 104), (len(p), 1))
        c = mix(c, rgb(98, 86, 74), step(84, 97, z + 4 * rag) * (x < 60) * (z > 78) * 0.75)                    # The grizzled saddle.
        c = mix(c, rgb(46, 42, 40), step(92, 99, z + 5 * lay) * (x < 48) * 0.6)
        c = mix(c, rgb(178, 164, 140), (z > 74) * step(0.35, 0.75, lay) * 0.35)
        c = mix(c, cream, step(68, 60, z + 1.5 * rag) * step(0.0, -0.6, n[:, 2]) * (z > 50) * 0.9)
        c = mix(c, rgb(150, 122, 94), step(60, 46, z) * np.isin(part, ("LegFront", "LegHind", "Far")) * 0.75)        # Rusty legs.
        c = mix(c, cream, np.isin(part, ("LegFront", "LegHind")) * step(0.1, -0.7, n[:, 0]) * (z < 54) * 0.5)
        c = mix(c, rgb(70, 56, 46), (part == "LegFront") * step(0.6, 0.95, n[:, 0]) * (z < 46) * (z > 14) * 0.55)
        neck_ = part == "Neck"
        c = mix(c, cream, np.maximum(neck_, (part == "Body") & (x > 38)) * step(0.05, -0.5, n[:, 2] - 0.15 * n[:, 0]) * 0.9)
        c = mix(c, rgb(120, 98, 78), neck_ * step(0.45, -0.1, n[:, 2]) * step(-0.4, 0.0, n[:, 2]) * step(0.2, 0.6, lay) * 0.35)
        head_ = (part == "Head") & (q[:, 0] > -8)
        ear = head_ & (q[:, 2] > 6.0) & (q[:, 0] < 6)
        skin = head_ & ~ear
        c = mix(c, rgb(140, 120, 98), skin * 0.8)
        c = mix(c, rgb(148, 116, 88), skin * step(12, 16, q[:, 0] + 0.7 * rag) * 0.85)                                    # Rust along the muzzle.
        c = mix(c, rgb(148, 118, 90), skin * step(2.5, -1, q[:, 0]) * step(1, 4, q[:, 2]) * 0.6)
        c = mix(c, cream, skin * step(-3.6, -5.4, q[:, 2] + 0.5 * rag) * step(2, 8, q[:, 0]))
        c = mix(c, rgb(226, 216, 196), skin * step(-5.0, -5.9, q[:, 2]) * step(17, 20, q[:, 0]))
        c = mix(c, rgb(44, 36, 34), skin * step(0.42, 0.18, np.abs(q[:, 2] + 6.45 - 0.012 * (30 - q[:, 0]))) * step(15, 18, q[:, 0]) * 0.85)
        c = mix(c, rgb(32, 28, 29), skin * step(32.0, 32.8, q[:, 0] + 0.35 * (q[:, 2] + 4.2)) * (q[:, 2] > -6.0))
        inner = n @ face.frame[:, 0] * 0.86 + n[:, 1] * np.sign(p[:, 1]) * 0.42
        c = mix(c, rgb(150, 116, 88), ear * 0.8)
        c = mix(c, rgb(206, 190, 164), ear * step(0.35, 0.65, inner) * 0.85)
        c = mix(c, rgb(66, 52, 46), ear * step(17.5, 20.5, q[:, 2]) * 0.6)
        c = eye(c, q, skin, (12.9, -0.9), (1.75, 1.25), ring=rgb(214, 200, 174), iris=rgb(168, 126, 62))
        tail_ = part == "Tail"
        c = mix(c, rgb(120, 102, 84), tail_ * step(-0.3, -0.8, n[:, 0]) * 0.5)
        c = mix(c, rgb(186, 166, 136), tail_ * step(0.0, 0.7, n[:, 0]) * 0.6)
        c = mix(c, rgb(38, 34, 34), tail_ * step(42, 34, z + 2.5 * lay))
        c = mix(c, rgb(60, 50, 44), tail_ * step(4.5, 2.5, np.abs(z - 76 + rag)) * step(0, -0.6, n[:, 0]) * 0.6)
        foot = np.isin(part, ("LegFront", "LegHind"))
        toes = np.abs(np.mod((p[:, 1] - np.where(part == "LegFront", 8.6, 8.4)) / 1.82, 1.0) - 0.0)
        c = mix(c, rgb(70, 52, 44), foot * step(4.6, 3.6, z) * (n[:, 0] > 0.1) * step(0.14, 0.05, np.minimum(toes, 1 - toes)) * 0.7)
        return hair(c, p, 1.15)
    return whole, pieces, colour


def lion():
    pivots = {"Neck": (43, 0, 78), "Head": (76, 0, 99), "LegFront": (43, 9.4, 75), "LegHind": (-58, 9.4, 81), "Tail": (-81, 0, 92)}
    face = Face((76, 0, 101), 14)

    def core(p):
        d = ball(p, (-8, 0, 77), (64, 15.0, 17.5))
        d = blend(d, ball(p, (35, 0, 76), (28, 15.5, 21.5)), 9)
        d = blend(d, ball(p, (-57, 0, 84), (27, 15.0, 19.0)), 9)
        d = blend(d, both(p, lambda k: ball(k, (36, 6, 93), (13, 4.5, 7.0), s.turn_y(-20))), 5)       # Shoulder blades ride high in a cat.
        d = blend(d, ball(p, (-14, 0, 62), (34, 9, 6)), 7)                                             # The loose belly.
        d = blend(d, ball(p, (55, 0, 77), (11, 10, 13)), 7)
        return d + 0.25 * noise(p, 8.0, 4)

    def front(p):
        y = 9.4
        d = ball(p, (41, y, 75), (12, 6.5, 18), s.turn_y(-16))
        d = blend(d, chain(p, [(45, y, 68), (41.0, y, 53), (43.0, y, 27)], [9.0, 7.0, 4.6], 4), 5)
        d = blend(d, ball(p, (43.6, y, 23), (4.8, 4.5, 5.2)), 2.4)
        d = blend(d, limb(p, (43.4, y, 20), (45.4, y, 8), 4.3, 4.4), 2.4)
        return blend(d, paw(p, 47.0, y, 8.8, 6.3, 4.9), 2.2)

    def hind(p):
        y = 9.4
        d = ball(p, (-57, y, 80), (19, 7.6, 20), s.turn_y(24))
        d = blend(d, chain(p, [(-51, y, 73), (-43, y, 58), (-57, y, 42), (-70.0, y, 29)], [13.5, 10.6, 6.6, 4.1], 6), 7)
        d = blend(d, ball(p, (-71.0, y, 27), (4.3, 3.6, 5.0), s.turn_y(24)), 2.2)
        d = blend(d, limb(p, (-74.4, y, 30), (-64, y, 46), 1.6, 2.6), 3)
        d = blend(d, limb(p, (-70.0, y, 24), (-65.0, y, 8), 4.0, 4.0), 2.2)
        return blend(d, paw(p, -63.6, y, 8.6, 6.0, 4.7), 2.2)

    def neck(p):
        return chain(squash(p, 0.86), [(43, 0, 78), (58, 0, 88), (75, 0, 98)], [16.0, 14.2, 11.4], 7) * 0.92

    def head(p):
        q = face(p)
        d = ball(q, (6.5, 0, -1.0), (10.4, 8.8, 8.8))
        d = blend(d, both(q, lambda k: ball(k, (10.0, 5.2, -4.0), (7.0, 4.0, 5.2))), 2.5)
        d = blend(d, chain(q, [(12, 0, 1.6), (19.5, 0, -0.9), (23.0, 0, -2.0)], [5.0, 3.5, 2.7], 3), 3.0)
        d = blend(d, both(q, lambda k: ball(k, (20.8, 2.4, -4.8), (4.8, 3.2, 3.5))), 1.2)                 # Whisker pads.
        d = blend(d, ball(q, (17.6, 0, -8.2), (5.2, 3.9, 2.9)), 1.4)
        d = cut(d, np.maximum(np.abs(q[..., 2] + 7.5 - 0.02 * (q[..., 0] - 20) ** 2) - 0.12, 17.0 - q[..., 0]), 0.5)
        d = blend(d, ball(q, (24.6, 0, -2.2), (1.5, 2.1, 1.4)), 0.8)
        d = blend(d, both(q, lambda k: ball(k, (13.6, 4.8, 3.0), (3.2, 2.0, 1.7))), 1.4)
        d = cut(d, both(q, lambda k: ball(k, (16.4, 5.8, 1.1), (1.7, 1.6, 1.3))), 0.6)
        d = np.minimum(d, both(q, lambda k: ball(k, (15.4, 4.5, 1.1), (1.8, 1.7, 1.5))))
        return blend(d, both(q, lambda k: leaf(k, (1.6, 5.2, 4.5), (-0.24, 0.52, 0.82), (0.88, 0.44, 0.15), 9.6, 4.6, 1.9, tip=0.1)), 1.6)

    def tail(p):
        return chain(p, [(-77, 0, 93), (-88, 0, 83), (-98, 0, 62), (-108, 0, 40), (-122, 0, 27), (-140, 0, 28), (-150, 0, 34)], [5.4, 4.6, 3.9, 3.7, 3.7, 3.9, 2.8], 3)
    whole, pieces = beast(core, front, hind, neck, head, tail, pivots,
                          {"Body": (760, 210, 60), "Neck": (220, 70, 24), "Head": (900, 240, 64), "LegFront": (330, 94, 36), "LegHind": (350, 100, 40), "Tail": (200, 60, 18)}, soft=(6.0, 7.0, 8.0, 3.0, 3.0))
    pale = rgb(222, 208, 184)

    def colour(p, n, part):
        q = face(p)
        z, y, x = p[:, 2], np.abs(p[:, 1]), p[:, 0]
        rag = noise(p, 6.0, 51)
        c = np.tile(rgb(162, 134, 104), (len(p), 1))
        c = mix(c, rgb(126, 100, 78), step(88, 102, z + 3 * rag) * (x < 76) * 0.75)
        c = mix(c, pale, step(70, 60, z + 1.5 * rag) * step(0.1, -0.6, n[:, 2]) * (z > 48) * 0.85)
        c = mix(c, rgb(180, 156, 126), step(50, 20, z) * 0.55)
        c = mix(c, pale, np.isin(part, ("LegFront", "LegHind")) * step(0.0, -0.7, n[:, 0]) * (z < 58) * 0.4)
        c = mix(c, pale, np.maximum(part == "Neck", (part == "Body") & (x > 48)) * step(0.0, -0.6, n[:, 2]) * 0.85)
        head_ = (part == "Head") & (q[:, 0] > -10)
        ear = head_ & (q[:, 2] > 8.4) & (q[:, 0] < 6.5)
        skin = head_ & ~ear
        c = mix(c, pale, skin * step(-3.4, -5.4, q[:, 2] + 0.4 * rag) * step(3, 10, q[:, 0]))
        c = mix(c, rgb(234, 226, 210), skin * step(17.5, 19.5, q[:, 0]) * step(-2.4, -3.4, q[:, 2]))
        c = mix(c, rgb(62, 46, 40), skin * step(2.4, 1.4, np.abs(q[:, 0] - 17.4 + 0.3 * (q[:, 2] + 4) + 0.3 * rag)) * step(-2.0, -3.0, q[:, 2]) * step(-7.2, -6.2, q[:, 2]) * step(2.4, 3.4, y) * 0.8)       # Dark behind the whiskers.
        c = mix(c, rgb(238, 230, 214), skin * step(1.7, 1.0, np.abs(q[:, 0] - 17.2)) * step(1.4, 2.6, q[:, 2]) * step(2, 3, y) * (q[:, 2] < 5.6) * 0.55)
        c = mix(c, rgb(128, 92, 66), skin * step(1.9, 0.9, np.abs(y - 2.9)) * step(4, 7, q[:, 0]) * step(14, 11, q[:, 0]) * (q[:, 2] > 5) * 0.4)
        c = mix(c, rgb(70, 52, 46), skin * step(0.34, 0.10, np.abs(q[:, 2] + 7.45 - 0.02 * (q[:, 0] - 20) ** 2)) * step(15.5, 17.5, q[:, 0]) * 0.9)
        c = mix(c, rgb(150, 98, 84), skin * step(24.0, 24.9, q[:, 0] - 0.2 * (q[:, 2] + 2.2)) * (q[:, 2] > -3.8))
        c = mix(c, rgb(50, 38, 36), skin * step(0.6, 0.2, np.abs(y - 1.3)) * step(24.3, 25.0, q[:, 0]) * step(-2.2, -2.9, q[:, 2]) * 0.8)
        inner = n @ face.frame[:, 0] * 0.88 + n[:, 1] * np.sign(p[:, 1]) * 0.40
        c = mix(c, rgb(58, 46, 42), ear * step(0.2, -0.2, inner) * 0.85)
        c = mix(c, rgb(214, 196, 170), ear * step(0.35, 0.65, inner) * 0.85)
        r = np.hypot((q[:, 0] - 15.8) / 2.6, (q[:, 2] - 1.1) / 1.7)
        c = mix(c, rgb(58, 42, 38), skin * step(0.8, 0.2, np.abs(q[:, 0] - 18.2 - 0.25 * (1 - q[:, 2]))) * step(0.6, -0.2, q[:, 2]) * step(-2.8, -1.6, q[:, 2]) * step(2.0, 2.8, y) * 0.7)      # The line from eye to nose.
        c = mix(c, rgb(44, 34, 32), skin * step(1.25, 1.0, r) * (y > 2.6))
        c = mix(c, rgb(176, 148, 84), skin * step(0.86, 0.74, r) * (y > 2.6))
        c = mix(c, rgb(26, 22, 22), skin * step(0.42, 0.32, r) * (y > 2.6))
        c = mix(c, rgb(228, 230, 230), skin * (y > 2.6) * step(0.30, 0.18, np.hypot((q[:, 0] - 16.4) / 2.6, (q[:, 2] - 1.75) / 1.7)))
        tail_ = part == "Tail"
        c = mix(c, rgb(44, 36, 34), tail_ * step(-134, -141, x + 1.5 * rag))
        foot = np.isin(part, ("LegFront", "LegHind"))
        toes = np.mod((p[:, 1] - 9.4) / 2.6, 1.0)
        c = mix(c, rgb(98, 72, 56), foot * step(5.4, 4.2, z) * (n[:, 0] > 0.1) * step(0.13, 0.04, np.minimum(toes, 1 - toes)) * 0.7)
        return hair(c, p, 0.7)
    return whole, pieces, colour


def rabbit():
    pivots = {"Head": (44, 0, 65), "LegFront": (40, 11.5, 50), "LegHind": (-34, 15.5, 52), "Tail": (-66, 0, 60)}

    def core(p):
        d = ball(p, (2, 0, 60), (50, 21, 27))
        d = blend(d, ball(p, (34, 0, 57), (28, 18.5, 25)), 12)
        d = blend(d, ball(p, (-34, 0, 62), (35, 23.5, 34)), 14)
        return d + 0.5 * noise(p, (10, 5, 5), 4)

    def front(p):
        y = 11.5
        d = chain(p, [(38, y, 52), (36, y, 32), (43, y, 12)], [11.5, 7.6, 5.2], 7)
        return np.maximum(blend(d, ball(p, (48, y, 5), (10.5, 5.6, 5.4)), 4), -p[..., 2])

    def hind(p):
        y = 15.5
        d = ball(p, (-30, y, 49), (27, 10.5, 28), s.turn_y(20))
        d = blend(d, limb(p, (-14, y, 32), (-46, y, 13), 11.5, 6.6), 9)
        d = blend(d, limb(p, (-48, y, 7.6), (-8, y, 6.4), 6.8, 5.6), 5)
        d = blend(d, ball(p, (-4, y, 5.5), (8, 6.2, 5.6)), 3)
        return np.maximum(d, -p[..., 2])

    neck = lambda p: chain(p, [(43, 0, 65), (54, 0, 80), (63, 0, 93)], [17.5, 15.5, 13], 9)

    def head(p):
        d = ball(p, (70, 0, 98), (17.5, 12.6, 14.6), s.turn_y(20))
        d = blend(d, both(p, lambda k: ball(k, (76, 5.0, 91), (11, 6.0, 8.5), s.turn_y(20))), 4)
        d = blend(d, ball(p, (85.5, 0, 91), (9.5, 7.2, 8.6), s.turn_y(26)), 6)
        d = blend(d, both(p, lambda k: ball(k, (73.5, 9.8, 101.5), (6.0, 3.0, 5.2))), 2.4)
        d = np.minimum(d, both(p, lambda k: ball(k, (74.0, 10.2, 101.2), (3.9, 2.7, 3.7))))
        d = cut(d, limb(p, (94.5, 0, 91.5), (92.5, 0, 86.0), 0.35, 0.35), 0.8)
        ear = both(p, lambda k: leaf(k, (60.5, 4.6, 106), (-0.36, 0.22, 0.90), (0.55, 0.80, 0.05), 55, 8.6, 3.2, tip=0.25))
        return blend(d, ear, 2.4)

    tail = lambda p: chain(p, [(-62, 0, 58), (-71, 0, 63), (-76, 0, 70)], [6.5, 7.6, 5.0], 4) + 0.7 * noise(p, 3.0, 6)
    whole, pieces = beast(core, front, hind, neck, head, tail, pivots,
                          {"Body": (420, 130, 40), "Head": (780, 220, 64), "LegFront": (170, 52, 26), "LegHind": (260, 76, 40), "Tail": (80, 26, 10)}, soft=(6.0, 9.0, 9.0, 4.0, 4.0), split=False)
    pale = rgb(222, 212, 194)

    def colour(p, n, part):
        z, y, x = p[:, 2], np.abs(p[:, 1]), p[:, 0]
        rag = noise(p, 6.0, 51)
        lay = noise(p, (8.0, 2.6, 3.0), 52)
        c = np.tile(rgb(150, 130, 104), (len(p), 1))
        c = mix(c, rgb(88, 74, 62), step(-0.15, 0.55, lay) * step(48, 74, z) * 0.55)                              # Ticked, dark on buff.
        c = mix(c, rgb(196, 178, 148), step(0.35, 0.7, noise(p, (6.0, 2.0, 2.4), 56)) * 0.35)
        c = mix(c, pale, step(-0.05, -0.65, n[:, 2]) * (z > 14) * (z < 62) * np.isin(part, ("Body", "Far")) * 0.95)
        c = mix(c, rgb(176, 156, 126), np.isin(part, ("LegFront", "LegHind")) * step(40, 14, z) * 0.6)
        c = mix(c, pale, np.isin(part, ("LegFront", "LegHind")) * step(10, 4, z + rag) * 0.6)
        head_ = part == "Head"
        ear = head_ & (z > 112 + (x - 60) * 0.25) & (x < 67)
        skin = head_ & ~ear
        c = mix(c, rgb(160, 126, 92), skin * step(66, 52, x) * step(82, 96, z) * 0.6)                                    # A rusty nape.
        c = mix(c, pale, skin * step(90, 83, z + rag + (70 - x) * 0.25) * step(0.2, -0.4, n[:, 2]) * 0.95)
        c = mix(c, pale, skin * step(86, 91, x + 0.5 * rag) * 0.45)
        r = np.hypot((x - 74.0) / 4.3, (z - 101.2) / 4.0)
        c = mix(c, pale, skin * step(2.0, 1.5, r) * (y > 6) * 0.75)
        c = mix(c, rgb(52, 40, 34), skin * step(1.16, 1.0, r) * (y > 7))
        c = mix(c, rgb(166, 126, 70), skin * step(0.90, 0.82, r) * step(0.52, 0.60, r) * (y > 7))
        c = mix(c, rgb(232, 234, 234), skin * (y > 7) * step(0.30, 0.20, np.hypot((x - 75.6) / 4.3, (z - 102.8) / 4.0)))
        c = mix(c, rgb(150, 112, 100), skin * step(93.2, 94.6, x) * step(90.0, 91.0, z))
        c = mix(c, rgb(66, 50, 44), skin * step(0.7, 0.3, y) * (x > 90) * (z < 91.5) * 0.7)
        inner = n[:, 0] * 0.55 + n[:, 1] * np.sign(p[:, 1]) * 0.80
        c = mix(c, rgb(206, 172, 148), ear * step(0.30, 0.62, inner) * 0.8)
        c = mix(c, rgb(38, 34, 34), ear * step(149, 154, z + 0.8 * rag))                                                 # Black ear tips.
        tail_ = part == "Tail"
        c = mix(c, rgb(228, 220, 204), tail_ * 1.0)
        c = mix(c, rgb(44, 40, 40), tail_ * step(-0.05, 0.3, n[:, 0] * 0.6 + n[:, 2] * 0.6))
        return hair(c, p, 1.1)
    return whole, pieces, colour


# --- birds and fish ---------------------------------------------------------------------------------------------------

class Wing:
    """A left wing: a cambered shell, thick in front, with the flight feathers cut into its edge and, on soaring birds, parted at the tip."""

    def __init__(self, half, lead, trail, thick, feathers, slots=0, slot_from=0.62, arch=0.06):
        self.half, self.lead, self.trail, self.thick, self.feathers, self.slots, self.slot_from, self.arch = half, lead, trail, thick, feathers, slots, slot_from, arch

    def line(self, u, points):
        return np.interp(u, [a for a, _ in points], [b for _, b in points])

    def height(self, u, t):
        return self.half * self.arch * np.sin(np.clip(u, 0, 1) * np.pi * 0.85) + self.thick * 0.9 * np.sin(np.pi * np.clip(t, 0, 1)) * (1 - 0.7 * u)

    def skin(self, u, t):
        """Half the wing's thickness."""
        return self.thick * (0.16 + 0.84 * (1 - np.clip(t, 0, 1)) ** 1.5) * (1 - 0.72 * np.clip(u, 0, 1))

    def mesh(self, spans, chords):
        ends = self.slot_from if self.slots else 1.0
        us = np.linspace(0, ends, spans + 1); ts = np.linspace(0, 1, chords + 1) ** 1.25
        points, faces = [], []
        grid = {}
        for i, u in enumerate(us):
            for j, t in enumerate(ts):
                a, b = self.line(u, self.lead), self.line(u, self.trail)
                x = a + (b - a) * t
                if j == chords and 0 < i < spans:
                    x += (a - b) * (0.034 if i % 2 else -0.012)     # Feather ends.
                for side in (1, -1):
                    edge = j in (0, chords) and side < 0
                    if edge:
                        grid[i, j, side] = grid[i, j, 1]; continue
                    lift = 0.0 if j in (0, chords) else self.skin(u, t) * side
                    grid[i, j, side] = len(points)
                    points.append((x, u * self.half, self.height(u, t) + lift))
        for i in range(spans):
            for j in range(chords):
                a, b, c, d = (grid[k] for k in ((i, j, 1), (i, j + 1, 1), (i + 1, j + 1, 1), (i + 1, j, 1)))
                faces += [(a, b, c), (a, c, d)]
                a, b, c, d = (grid[k] for k in ((i, j, -1), (i, j + 1, -1), (i + 1, j + 1, -1), (i + 1, j, -1)))
                faces += [(a, c, b), (a, d, c)]
        for i in (0, spans):                                          # Close both ends.
            for j in range(chords):
                a, b, c, d = grid[i, j, 1], grid[i, j + 1, 1], grid[i, j + 1, -1], grid[i, j, -1]
                rim = [(a, c, b), (a, d, c)] if i == 0 else [(a, b, c), (a, c, d)]
                faces += [f for f in rim if len(set(f)) == 3]
        # Parted feathers: long leaves from the wing's end, fanned from straight out to swept back.
        for k in range(self.slots):
            t = (k + 0.5) / self.slots
            u = self.slot_from
            a, b = self.line(u, self.lead), self.line(u, self.trail)
            root = np.array([a + (b - a) * (0.06 + 0.86 * t), u * self.half * (0.93 - 0.10 * t)])
            reach = self.half * (1 - u) * (0.92 + 0.30 * np.sin(np.pi * (0.15 + 0.75 * (1 - t)))) * (1.06 - 0.45 * t ** 2)
            turn = np.radians(6 - 62 * t)
            way = np.array([np.sin(turn), np.cos(turn)]); across = np.array([way[1], -way[0]])
            wide = abs(a - b) / self.slots * 0.62
            z = self.height(u, 0.35) + 0.5 * self.thick * (0.4 - t) * 0.5
            first = len(points)
            outline = [(0.0, 0.75), (0.55, 1.0), (0.90, 0.72), (1.04, 0.0), (0.88, -0.60), (0.55, -0.86), (0.0, -0.75)]
            for lift in (0.18, -0.18):
                for along, over in outline:
                    q = root + way * reach * along + across * wide * over
                    points.append((q[0], q[1], z + lift + reach * 0.13 * along * along + self.half * 0.012 * along))
            m = len(outline)
            for i in range(1, m - 1):
                faces += [(first, first + i + 1, first + i), (first + m, first + m + i, first + m + i + 1)]
        return np.array(points, dtype=F), np.array(faces, dtype=int)[:, ::-1]

    def where(self, p):
        """Along the wing and back across it, 0 to 1 each."""
        u = np.abs(p[:, 1]) / self.half
        a, b = self.line(np.minimum(u, self.slot_from if self.slots else 1), self.lead), self.line(np.minimum(u, self.slot_from if self.slots else 1), self.trail)
        return u, (a - p[:, 0]) / np.maximum(a - b, 1e-3)

    def quills(self, p):
        """Which flight feather, and how far across it (0 its dark side, 1 its light edge)."""
        u, t = self.where(p)
        row = (u + 0.10 * t * (0.4 + u)) * self.feathers
        return np.floor(row), row - np.floor(row), u, t


def fan(p, x0, x1, w0, w1, z0, z1, thick=0.7, round_=0.0, fork=0.0):
    """A flat tail from x0 back to x1."""
    t = np.clip((x0 - p[..., 0]) / (x0 - x1), 0, 1)
    wide = w0 + (w1 - w0) * t
    y = np.abs(p[..., 1])
    end = x1 + round_ * (y / max(w1, 1)) ** 2 - fork * (y / max(w1, 1))
    d = np.maximum(np.abs(p[..., 2] - (z0 + (z1 - z0) * t) + 0.02 * y * y / max(w1, 1)) - thick, (y - wide) * 0.95)
    return np.maximum(np.maximum(d, p[..., 0] - x0), end - p[..., 0]) * 0.9


def tipped(p, at, up):
    """Points in the space of a body whose nose is raised `up` degrees about `at`."""
    return (p - vec(*at)) @ s.turn_y(-up)


FLY = (460, 150, 44)
SIT = (620, 200, 56)


def quill_paint(c, k, u, t, edge, dark=0.22, light=0.30):
    """Flight feathers and their coverts, each with a lit edge."""
    flight = step(0.40, 0.46, t)
    c = c * (1 - flight * dark * step(0.55, 0.0, k))[:, None]
    c = mix(c, edge, flight * step(0.80, 0.95, k) * light)
    return mix(c * (1 - 0.30 * step(0.10, 0.0, np.abs(t - 0.44)))[:, None], edge, step(0.05, 0.02, np.abs(t - 0.37)) * light * 0.8)


def crowlike(magpie):
    """Magpie and crow: the same walk, different birds."""
    half = 66 if magpie else 94
    if magpie:
        wing = Wing(half, [(0, 13), (0.35, 17), (0.62, 14), (0.85, 5), (1, -8)], [(0, -13), (0.35, -13), (0.62, -13), (0.85, -14), (1, -13)], 2.0, 15)
    else:
        wing = Wing(half, [(0, 13), (0.30, 18), (0.55, 17), (0.66, 13), (1, 0)], [(0, -16), (0.30, -17), (0.55, -14), (0.66, -10), (1, -8)], 2.2, 15, slots=6, slot_from=0.66)

    def torso(q, folded):
        """The trunk along x, middle at the origin."""
        if magpie:
            d = ball(q, (0, 0, 0), (18.5, 9.0, 9.4))
            d = blend(d, ball(q, (9, 0, 1), (11, 8.6, 9.0)), 5)
            d = blend(d, ball(q, (-14, 0, 1.0), (10, 5.6, 5.4)), 5)
            t = np.minimum(fan(q, -14, -58, 3.6, 7.0 if folded else 10.5, 1.5, 0.5, 0.7, round_=16), fan(q, -14, -68, 3.2, 3.4 if folded else 5.0, 2.0, 1.0, 0.7, round_=5))
        else:
            d = ball(q, (0, 0, 0), (21, 10.4, 10.6))
            d = blend(d, ball(q, (10, 0, 1), (13, 9.6, 10.0)), 5)
            d = blend(d, ball(q, (-17, 0, 1.0), (12, 6.6, 6.0)), 5)
            t = fan(q, -17, -53, 4.6, 7.6 if folded else 15.0, 1.5, 0.5, 0.8, round_=7)
        d = blend(d, t, 1.6)
        if folded:
            long = 24 if magpie else 32
            d = blend(d, both(q, lambda k: ball(k, (-7 - (0 if magpie else 6), 7.2 if magpie else 8.4, 2.6), (long, 3.6, 6.6 if magpie else 7.8), s.turn_y(4))), 1.2)
        return d

    def skull(q):
        """The head, its middle at the origin."""
        d = ball(q, (0, 0, 0), (7.6, 5.7, 6.0) if magpie else (8.6, 6.6, 6.7))
        n = 1.0 if magpie else 1.35
        d = blend(d, limb(q, (5, 0, -0.6), (13.0 * (1.0 if magpie else 1.16), 0, -2.2 * n), 2.3 * n, 0.5), 1.4)
        return d
    lift = 28.0 if magpie else 29.0
    up = 24
    sit_head = (17.0, 0, 46.0) if magpie else (19.0, 0, 48.0)
    middle = (0.0, 0, lift)
    fly_middle = (14.0 if magpie else 4.0, 0, 22.0)
    fly_head = (fly_middle[0] + (22.0 if magpie else 26.0), 0, 25.0)

    def stand(p):
        q = tipped(p, middle, up)
        d = torso(q, True)
        d = blend(d, chain(p, [(9, 0, lift + 5), (14, 0, lift + 12), sit_head], [8.0, 6.6, 5.4], 4), 5)
        d = blend(d, skull(p - vec(*sit_head)), 2.5)

        def leg(k):
            t = blend(limb(k, (-1, 4.0, lift - 5), (-2.5, 4.4, 14.5), 4.2, 1.9), limb(k, (-2.5, 4.4, 14.5), (0.8, 4.6, 1.6), 1.15, 1.05), 1.0)
            for dx, dy in ((9.0, 0.0), (7.4, 3.6), (7.4, -3.4), (-6.0, 0.4)):
                t = blend(t, limb(k, (0.8, 4.6, 1.4), (0.8 + dx, 4.6 + dy, 0.7), 1.0, 0.55), 0.6)
            return t
        return blend(d, both(p, leg), 1.8)

    def fly(p):
        q = p - vec(*fly_middle)
        d = torso(q, False)
        d = blend(d, chain(p, [(fly_middle[0] + 12, 0, 23.5), fly_head], [7.6, 5.6], 4), 5)
        d = blend(d, skull(p - vec(*fly_head)), 2.5)
        return blend(d, both(q, lambda k: ball(k, (3.5, 8.0, 3.2), (13, 4.0, 3.4))), 3)      # Where the wing joins.
    white = rgb(226, 224, 216)
    ink = rgb(38, 39, 46)
    gloss = rgb(52, 80, 92) if magpie else rgb(62, 66, 84)
    rises = np.radians(14)

    def colour(p, n, part):
        out = np.tile(ink, (len(p), 1))
        lay = noise(p, (5.0, 1.8, 2.2), 52)
        if (part == "Wing").all():
            i, k, u, t = wing.quills(p)
            top = n[:, 2] > 0
            out = mix(out, gloss, step(0.30, 0.48, t) * (0.70 if magpie else 0.45) * (0.5 + 0.5 * top))
            if magpie:
                panel = step(0.55, 0.62, u) * step(0.42, 0.50, t) * step(0.97, 0.90, t) * step(0.10, 0.22, k)
                out = mix(out, white, panel * 0.95)                                                               # White hands.
                out = mix(out, white, step(0.36, 0.24, u) * step(0.30, 0.22, np.abs(t - 0.26)) * 0.9 * top)           # And white shoulders.
            out = quill_paint(out, k, u, t, np.where(top[:, None], rgb(112, 122, 134), rgb(96, 100, 108)), 0.35, 0.28)
            return out * (1 + 0.10 * lay)[:, None]
        sit = part == "BodyGround"
        q = np.where(sit[:, None], tipped(p, middle, up), p - vec(*fly_middle)).astype(F)
        h = p - np.where(sit[:, None], vec(*sit_head), vec(*fly_head))
        out = mix(out, gloss, step(0.0, 0.7, n[:, 2]) * step(8, -6, q[:, 0]) * 0.55)
        out = mix(out, gloss, step(-0.2, 0.5, lay) * 0.20)
        out *= (1 + 0.12 * step(0.2, 0.6, noise(p, 3.2, 57)))[:, None]
        if magpie:
            y = np.abs(q[:, 1])
            belly = step(9, 3, q[:, 0] - 0.4 * q[:, 2] + 0.8 * lay) * step(-16, -11, q[:, 0]) * step(1.5, -1.5, q[:, 2] + 0.6 * lay)
            out = mix(out, white, belly)
            shoulder = sit * step(6.2, 5.0, np.hypot((q[:, 0] + 2) / 2.3, (q[:, 2] - 5.6) / 0.75) + 0.6 * lay) * (y > 4)
            out = mix(out, white, shoulder)
            tail_ = step(-20, -26, q[:, 0])
            out = mix(out, rgb(44, 84, 82), tail_ * 0.65)
            out = mix(out, rgb(78, 66, 98), tail_ * step(8, 3, np.abs(q[:, 0] + 58)) * 0.45)
            lines = np.abs(np.mod(q[:, 1] / 2.6 + 0.5, 1) - 0.5)
        else:
            tail_ = step(-20, -26, q[:, 0])
            lines = np.abs(np.mod(q[:, 1] / 3.2 + 0.5, 1) - 0.5)
        out *= (1 - tail_ * 0.40 * step(0.10, 0.03, lines))[:, None]
        # The folded wing's feathers.
        if sit.any():
            row = np.mod((q[:, 2] + 0.18 * q[:, 0]) / 2.4, 1)
            onwing = sit * (np.abs(q[:, 1]) > 5.6) * step(-2, -8, q[:, 0])
            out = mix(out, rgb(104, 118, 134), onwing * step(0.80, 0.95, row) * 0.45)
            out *= (1 - onwing * 0.3 * step(0.25, 0.0, row))[:, None]
        bill = step(5.6, 6.8, h[:, 0]) * (np.hypot(h[:, 1], h[:, 2] + 1.6) < 4.5) * (np.abs(h[:, 2]) < 5)
        out = mix(out, rgb(56, 54, 56), bill)
        out *= (1 - 0.5 * bill * step(0.45, 0.15, np.abs(h[:, 2] + 0.9 + 0.12 * h[:, 0])))[:, None]
        r = np.hypot(h[:, 0] - 3.3, h[:, 2] - 1.1)
        side = np.abs(h[:, 1]) > 2.8
        out = mix(out, rgb(20, 18, 20), side * step(1.7, 1.4, r))
        out = mix(out, rgb(92, 84, 82), side * step(0.4, 0.15, np.abs(r - 1.7)) * 0.7)
        out = mix(out, rgb(228, 230, 232), side * step(0.6, 0.35, np.hypot(h[:, 0] - 3.7, h[:, 2] - 1.7)))
        out = mix(out, rgb(54, 52, 54), sit * step(15, 13, p[:, 2]) * (np.abs(p[:, 0]) < 12))
        return out
    name = "Magpie" if magpie else "Crow"
    shoulder = (fly_middle[0] + 4, 7.0 if magpie else 8.0, 25.5)
    pieces = [Piece("BodyAir", fly, FLY, voxel=0.45, care=1.2, joint="Body"),
              Piece("BodyGround", stand, SIT, voxel=0.45, care=1.2, joint="Body"),
              Piece("Wing", None, None, shoulder, mesh=lambda lod: wing.mesh(*((10, 4), (6, 2), (3, 2))[lod]) if not wing.slots or lod < 2 else plain(wing).mesh(3, 2), joint="Wing")]
    return {"BodyAir": fly, "BodyGround": stand, "tip": {"BodyGround": 14}}, pieces, colour


def plain(wing):
    """The same wing with its tip closed, for far off."""
    return Wing(wing.half * 0.94, wing.lead, wing.trail, wing.thick, wing.feathers, 0, arch=wing.arch)


def raptor():
    wing = Wing(114, [(0, 15), (0.25, 22), (0.48, 23), (0.62, 17), (1, 4)], [(0, -21), (0.25, -21), (0.48, -17), (0.62, -11), (1, -8)], 2.8, 20, slots=6, slot_from=0.62, arch=0.05)

    def torso(q, folded):
        d = ball(q, (0, 0, 0), (24, 10.8, 10.6))
        d = blend(d, ball(q, (11, 0, 0.5), (14, 10.6, 10.4)), 6)
        d = blend(d, ball(q, (-19, 0, 1.0), (13, 7.4, 6.4)), 6)
        d = blend(d, fan(q, -20, -56, 6.0, 8.5 if folded else 19.0, 1.6, 0.4, 0.8, round_=8), 2.0)
        return blend(d, both(q, lambda k: ball(k, (-12, 8.8, 2.6), (33, 4.0, 8.2), s.turn_y(4))), 1.4) if folded else d

    def skull(q):
        d = ball(q, (0, 0, 0), (9.0, 7.4, 7.2))
        d = blend(d, chain(q, [(6.5, 0, -0.4), (10.6, 0, -1.2), (12.2, 0, -4.0)], [3.0, 2.1, 0.5], 1.0), 1.4)
        return blend(d, both(q, lambda k: limb(k, (0.8, 4.8, 3.2), (6.0, 3.6, 2.0), 1.4, 0.9)), 1.2)        # The heavy brow.
    middle, up = (0, 0, 34), 56
    sit_head = (15.5, 0, 64)
    fly_middle, fly_head = (6, 0, 0), (35, 0, 1.5)

    def stand(p):
        d = torso(tipped(p, middle, up), True)
        d = blend(d, limb(p, (9, 0, 50), sit_head, 9.4, 7.2), 5)
        d = blend(d, skull(p - vec(*sit_head)), 3)

        def leg(k):
            t = blend(limb(k, (3, 5.0, 26), (1.0, 5.4, 12), 6.6, 2.6), limb(k, (1.0, 5.4, 12), (2, 5.6, 2.2), 1.7, 1.6), 1.4)
            for dx, dy in ((8.6, 0.0), (6.6, 4.2), (6.6, -4.0), (-5.6, 0.4)):
                t = blend(t, limb(k, (2, 5.6, 1.8), (2 + dx, 5.6 + dy, 0.8), 1.5, 0.7), 0.6)
            return t
        return blend(d, both(p, leg), 2.4)

    def fly(p):
        q = p - vec(*fly_middle)
        d = torso(q, False)
        d = blend(d, limb(p, (20, 0, 0.6), fly_head, 9.0, 7.0), 5)
        d = blend(d, skull(p - vec(*fly_head)), 3)
        d = blend(d, both(q, lambda k: ball(k, (4.5, 9.6, 3.4), (16, 4.5, 3.8))), 3)
        return blend(d, both(q, lambda k: limb(k, (-14, 3.4, -5.6), (-27, 3.0, -3.4), 2.8, 1.8)), 1.6)          # Feet tucked under the tail.
    brown, cream, rust = rgb(104, 78, 58), rgb(216, 200, 172), rgb(166, 98, 62)

    def colour(p, n, part):
        lay = noise(p, (6.0, 2.0, 2.4), 52)
        if (part == "Wing").all():
            i, k, u, t = wing.quills(p)
            top = n[:, 2] > 0
            above = np.tile(brown, (len(p), 1))
            above = mix(above, rgb(134, 106, 80), step(0.15, 0.5, noise(p, (4, 4, 4), 58)) * step(0.44, 0.36, t) * 0.6)
            above = mix(above, rgb(70, 54, 44), step(0.44, 0.52, t) * 0.55)
            above = mix(above, rgb(62, 48, 40), step(0.84, 0.90, t) * step(0.70, 0.60, u) * 0.6)
            below = np.tile(cream, (len(p), 1))
            below = mix(below, rgb(172, 128, 90), step(0.10, 0.5, noise(p, (3, 3, 3), 58)) * step(0.36, 0.28, t) * 0.65)
            below = mix(below, rgb(66, 52, 44), step(0.12, 0.05, t) * step(0.46, 0.38, u) * 0.85)                   # The dark leading bar of a red-tail.
            below = mix(below, rgb(120, 104, 88), step(0.45, 0.5, t) * step(0.35, 0.15, np.abs(np.mod(t * 9, 1) - 0.5)) * 0.35)
            below = mix(below, rgb(72, 60, 52), step(0.86, 0.92, t) * step(0.70, 0.60, u) * 0.75)
            out = np.where(top[:, None], above, below)
            tips = step(wing.slot_from + 0.10, wing.slot_from + 0.22, u)
            out = mix(out, rgb(58, 47, 42), tips * 0.85)
            inner = u < wing.slot_from
            painted = quill_paint(out, k, u, t, np.where(top[:, None], rgb(150, 126, 100), rgb(228, 216, 192)), 0.24, 0.30)
            return np.where(inner[:, None], painted, out) * (1 + 0.10 * lay)[:, None]
        sit = part == "BodyGround"
        q = np.where(sit[:, None], tipped(p, middle, up), p - vec(*fly_middle)).astype(F)
        h = p - np.where(sit[:, None], vec(*sit_head), vec(*fly_head))
        out = np.tile(brown, (len(p), 1))
        out = mix(out, rgb(138, 108, 80), step(0.1, 0.5, noise(p, (4, 3, 3), 58)) * 0.5)
        under = step(0.5, -2.5, q[:, 2] + 0.8 * lay)
        out = mix(out, cream, under * step(19, 13, q[:, 0] - 0.2 * q[:, 2]))
        streak = step(0.10, 0.45, noise(p, (4.5, 1.3, 1.3), 59)) * step(5.0, 3.0, np.abs(q[:, 0] - 2 + 0.3 * lay))
        out = mix(out, rgb(108, 78, 58), under * streak * 0.8)                                                    # The belly band.
        tail_ = step(-22, -27, q[:, 0])
        out = mix(out, np.where((n[:, 2] > 0)[:, None], rust, rgb(202, 160, 130)), tail_)
        out = mix(out, rgb(62, 46, 40), tail_ * step(2.0, 1.2, np.abs(q[:, 0] + 50.5 - 8 * (np.abs(q[:, 1]) / 19) ** 2)) * 0.85)
        out = mix(out, cream, tail_ * step(-53, -54.4, q[:, 0] - 8 * (np.abs(q[:, 1]) / 19) ** 2) * 0.8)
        lines = np.abs(np.mod(q[:, 1] / 4.2 + 0.5, 1) - 0.5)
        out *= (1 - tail_ * 0.32 * step(0.10, 0.03, lines))[:, None]
        if sit.any():
            row = np.mod((q[:, 2] + 0.2 * q[:, 0]) / 3.0, 1)
            onwing = sit * (np.abs(q[:, 1]) > 7.6) * step(6, -2, q[:, 0])
            out = mix(out, rgb(96, 72, 54), onwing * 0.9)
            out = mix(out, rgb(176, 148, 116), onwing * step(0.80, 0.95, row) * 0.5)
        out = mix(out, rgb(94, 66, 48), step(-13, -7, h[:, 0]) * (np.abs(h[:, 2]) < 9) * 0.7 * (np.abs(h[:, 1]) < 9))
        out = mix(out, rgb(188, 162, 128), step(-6, -2, h[:, 0]) * step(-2.6, -4.2, h[:, 2]) * (h[:, 2] > -10) * 0.8)
        bill = step(7.0, 8.0, h[:, 0]) * (np.abs(h[:, 2]) < 7)
        out = mix(out, rgb(188, 162, 84), bill)
        out = mix(out, rgb(48, 46, 50), bill * step(8.8, 9.8, h[:, 0]))
        r = np.hypot(h[:, 0] - 4.0, h[:, 2] - 1.0)
        side = np.abs(h[:, 1]) > 3.4
        out = mix(out, rgb(44, 32, 28), side * step(2.2, 1.9, r))
        out = mix(out, rgb(140, 94, 52), side * step(1.6, 1.4, r))
        out = mix(out, rgb(22, 18, 18), side * step(1.05, 0.9, r))
        out = mix(out, rgb(230, 230, 228), side * step(0.6, 0.35, np.hypot(h[:, 0] - 4.6, h[:, 2] - 1.6)))
        out = mix(out, rgb(190, 164, 92), sit * step(13, 11, p[:, 2]) * (np.abs(p[:, 0] - 3) < 13))
        out = mix(out, rgb(40, 36, 36), sit * step(8.4, 9.4, p[:, 0]) * (p[:, 2] < 3))
        return out * (1 + 0.10 * lay)[:, None]
    pieces = [Piece("BodyAir", fly, FLY, voxel=0.5, care=1.0, joint="Body"), Piece("BodyGround", stand, SIT, voxel=0.5, care=0.6, joint="Body"),
              Piece("Wing", None, None, (11, 8.5, 4), mesh=lambda lod: wing.mesh(*((11, 4), (6, 2))[lod]) if lod < 2 else plain(wing).mesh(3, 2), joint="Wing")]
    return {"BodyAir": fly, "BodyGround": stand, "tip": {}}, pieces, colour


def waterfowl(hen=False):
    wing = Wing(76, [(0, 11), (0.28, 16), (0.55, 13), (0.80, 3), (1, -12)], [(0, -12), (0.28, -12), (0.55, -12), (0.80, -14), (1, -16)], 2.4, 18)

    def skull(q):
        d = ball(q, (0, 0, 0), (8.4, 5.9, 6.6))
        d = blend(d, ball(q, (4.0, 0, -1.6), (6.4, 4.8, 4.8)), 2)
        bill = ball(q, (13.0, 0, -3.0), (7.6, 3.5, 1.7), s.turn_y(10))
        return blend(d, bill, 1.6)
    float_head, fly_head = (31, 0, 41), (42, 0, 14)

    def swim(p):
        d = ball(p, (-5, 0, 9.5), (39, 16.4, 13.6))
        d = blend(d, ball(p, (20, 0, 10), (17, 14.0, 13.4)), 8)
        d = blend(d, ball(p, (-34, 0, 14.5), (15, 9.6, 8.0)), 7)
        d = blend(d, fan(p, -38, -57, 5.6, 4.4, 15.5, 20.5, 1.2, round_=6), 3)
        d = blend(d, chain(p, [(22, 0, 15), (28, 0, 27), float_head], [9.6, 6.6, 5.6], 5), 6)
        d = blend(d, skull(p - vec(*float_head)), 2.5)
        return blend(d, both(p, lambda k: ball(k, (-12, 11.4, 15.5), (32, 5.6, 8.0), s.turn_y(-5))), 1.6)

    def fly(p):
        d = ball(p, (-8, 0, 10), (31, 12.6, 11.6))
        d = blend(d, ball(p, (8, 0, 10), (17, 11.6, 11.4)), 7)
        d = blend(d, ball(p, (-32, 0, 11), (13, 8.0, 6.4)), 7)
        d = blend(d, fan(p, -36, -55, 5.6, 8.6, 11.5, 12.0, 0.9, round_=6), 3)
        d = blend(d, chain(p, [(14, 0, 11), (28, 0, 12.5), fly_head], [9.4, 6.0, 5.4], 5), 6)
        d = blend(d, skull(p - vec(*fly_head)), 2.5)
        return blend(d, both(p, lambda k: ball(k, (4, 10.4, 13.6), (14, 4.2, 3.6))), 3)
    buff, dark = rgb(152, 130, 104), rgb(84, 68, 56)

    def mottle(c, p):
        c = mix(c, dark, step(-0.1, 0.45, noise(p, (3.0, 1.6, 1.5), 58)) * 0.50)
        return mix(c, rgb(200, 178, 144), step(0.10, 0.6, noise(p, (2.8, 1.5, 1.4), 59)) * 0.35)

    def colour(p, n, part):
        lay = noise(p, (5.0, 2.0, 2.2), 52)
        if (part == "Wing").all():
            i, k, u, t = wing.quills(p)
            top = n[:, 2] > 0
            above = np.tile(rgb(122, 110, 96), (len(p), 1))
            above = mix(above, rgb(88, 78, 70), step(0.44, 0.52, t) * 0.7)
            glass = step(0.46, 0.38, u) * step(0.06, 0.12, u)
            above = mix(above, rgb(226, 222, 212), glass * np.maximum(step(0.05, 0.03, np.abs(t - 0.50)), step(0.05, 0.03, np.abs(t - 0.90))))
            above = mix(above, rgb(58, 74, 122), glass * step(0.53, 0.56, t) * step(0.87, 0.84, t))                  # The blue glass in the wing.
            below = np.tile(rgb(206, 200, 188), (len(p), 1))
            below = mix(below, rgb(150, 142, 132), step(0.46, 0.54, t) * 0.7)
            out = quill_paint(np.where(top[:, None], above, below), k, u, t, rgb(190, 180, 164), 0.22, 0.22)
            return out * (1 + 0.08 * lay)[:, None]
        sit = part == "BodyGround"
        h = p - np.where(sit[:, None], vec(*float_head), vec(*fly_head))
        x, z, y = p[:, 0], p[:, 2], np.abs(p[:, 1])
        up_neck = np.where(sit, z - 20, (x - 17) * 0.9)
        if hen:
            out = mottle(np.tile(buff, (len(p), 1)), p)
            out = mix(out, rgb(188, 166, 134), step(2, 8, up_neck) * 0.75)
            out = mix(out, rgb(92, 74, 58), step(2.6, 4.2, h[:, 2]) * (h[:, 0] > -10) * 0.8)
            out = mix(out, rgb(70, 56, 48), (h[:, 0] > -5) * step(0.9, 0.5, np.abs(h[:, 2] - 1.2)) * 0.6)
            bill_colour = rgb(138, 112, 82)
        else:
            out = np.tile(rgb(176, 172, 164), (len(p), 1))
            out *= (1 + 0.10 * noise(p, (1.2, 3.0, 1.2), 57))[:, None]
            out = mix(out, rgb(122, 108, 94), step(16, 21, z + lay) * step(17, 10, x) * sit * 0.85)
            out = mix(out, rgb(122, 108, 94), step(0.3, 0.7, n[:, 2]) * step(17, 10, x) * ~sit * 0.85)
            out = mix(out, rgb(40, 40, 42), step(-29, -34, x + 0.8 * lay))
            out = mix(out, rgb(226, 222, 212), step(-43, -46, x))
            out = mix(out, rgb(104, 64, 48), step(11, 16, x + 0.10 * (z - 10) + 0.8 * lay))                        # Chestnut breast.
            out = mix(out, rgb(228, 224, 214), step(3.6, 5.0, up_neck))
            out = mix(out, rgb(38, 72, 56), step(6.6, 7.8, up_neck))
            out = mix(out, rgb(58, 98, 74), step(6.6, 7.8, up_neck) * step(0.0, 0.8, n[:, 2] + 0.3 * lay) * 0.6)
            bill_colour = rgb(172, 156, 78)
        bill = step(7.6, 8.8, h[:, 0]) * (np.abs(h[:, 2]) < 7)
        out = mix(out, bill_colour, bill)
        out = mix(out, rgb(56, 50, 46), bill * step(0.9, 0.4, np.hypot((h[:, 0] - 11.5) * 0.7, y - 1.6)) * (n[:, 2] > 0) * 0.8)
        out = mix(out, rgb(60, 54, 48), bill * step(18.6, 19.8, h[:, 0]) * 0.8)
        r = np.hypot(h[:, 0] - 2.6, h[:, 2] - 1.6)
        side = (np.abs(h[:, 1]) > 3.0)
        out = mix(out, rgb(24, 20, 20), side * step(1.6, 1.3, r))
        out = mix(out, rgb(230, 232, 232), side * step(0.6, 0.35, np.hypot(h[:, 0] - 3.1, h[:, 2] - 2.1)))
        row = np.mod((z + 0.16 * x) / 3.4, 1)
        onwing = sit * (y > 8.5) * step(8, 0, x) * step(8, 10, z) * step(-38, -32, x)
        out = mix(out, rgb(196, 184, 164), onwing * step(0.80, 0.95, row) * 0.45)
        out *= (1 - onwing * 0.20 * step(0.25, 0.0, row))[:, None]
        out = mix(out, rgb(70, 62, 54), step(2.0, 0.5, z) * sit * 0.4)                                               # The wet line.
        return out * (1 + 0.09 * lay)[:, None]
    pieces = [Piece("BodyAir", fly, FLY, voxel=0.5, care=1.0, joint="Body"), Piece("BodyGround", swim, SIT, voxel=0.5, care=1.6, joint="Body")]
    if not hen:
        pieces.append(Piece("Wing", None, None, (4, 8.5, 14), mesh=lambda lod: wing.mesh(*((12, 4), (6, 2), (3, 2))[lod]), joint="Wing"))
    return {"BodyAir": fly, "BodyGround": swim, "tip": {}}, pieces, colour


def fish():
    pivot = (-28, 0, 0)

    def front(p):
        d = ball(p, (12, 0, 0), (38, 7.4, 11.4))
        d = blend(d, limb(p, (-10, 0, 0.4), (-34, 0, 0.6), 7.6, 3.6), 9)
        d = np.maximum(d, np.abs(p[..., 1]) - 7.4)
        back = np.maximum(np.maximum(np.abs(p[..., 1]) - 0.7, np.abs(p[..., 0] + 0.5) - 8.5), p[..., 2] - 17.5 + 0.35 * np.abs(p[..., 0] - 5))
        back = np.maximum(back, -p[..., 2])
        side = both(p, lambda k: ball(k, (24, 9.5, -6.5), (7.5, 5.6, 0.9), s.turn_x(-24)))
        hip = both(p, lambda k: ball(k, (-6, 6.2, -9.0), (5.5, 4.2, 0.9), s.turn_x(-34)))
        return blend(blend(d, back, 1.0), np.minimum(side, hip), 1.0)

    def rear(p):
        d = chain(squash(p, 0.62), [(-24, 0, 0.5), (-34, 0, 0.6), (-39, 0, 0.6)], [5.2, 3.7, 3.4], 2) * 0.8
        t = np.clip((-35 - p[..., 0]) / 15, 0, 1)
        z = np.abs(p[..., 2] - 0.6)
        fin = np.maximum(np.maximum(np.abs(p[..., 1]) - 0.7, z - (3.0 + 8.2 * t)), np.maximum(-50 + 4.5 * (1 - z / 11.2) - p[..., 0], p[..., 0] + 35))
        return blend(d, fin * 0.9, 1.0)

    def colour(p, n, part):
        z, y = p[:, 2], np.abs(p[:, 1])
        lay = noise(p, (7.0, 3.0, 3.0), 52)
        out = np.tile(rgb(116, 118, 92), (len(p), 1))
        out = mix(out, rgb(58, 66, 54), step(1.0, 6.0, z + lay))
        out = mix(out, rgb(188, 182, 154), step(-3.0, -7.5, z + lay))
        out = mix(out, rgb(156, 104, 88), step(2.0, 0.8, np.abs(z - 0.2 + 0.4 * lay)) * step(36, 26, p[:, 0]) * 0.6)
        out = mix(out, rgb(40, 42, 38), step(0.42, 0.55, noise(p, (2.4, 2.4, 2.4), 58)) * step(-3, 1, z) * step(40, 24, p[:, 0]) * 0.85)
        out = mix(out, rgb(104, 104, 82), (y < 1.0) * (z > 11) * 0.6)
        out = mix(out, rgb(66, 64, 52), step(1.0, 0.3, np.abs(p[:, 0] - 31 + 0.05 * z * z)) * 0.5)
        r = np.hypot(p[:, 0] - 40.5, z - 2.4)
        out = mix(out, rgb(184, 166, 110), step(2.5, 2.1, r) * (y > 1.5))
        out = mix(out, rgb(22, 22, 22), step(1.5, 1.2, r) * (y > 1.5))
        out = mix(out, rgb(228, 232, 232), step(0.7, 0.4, np.hypot(p[:, 0] - 41.1, z - 3.0)) * (y > 1.5))
        rays = np.abs(np.mod(np.arctan2(z - 0.6, -p[:, 0] - 28) * 9, 1) - 0.5)
        out *= (1 - 0.3 * (part == "Tail") * step(-36, -39, p[:, 0]) * step(0.2, 0.08, rays))[:, None]
        return out * (1 + 0.10 * lay)[:, None]
    whole = lambda p: blend(front(p), rear(p), 2.0)
    return whole, [Piece("Body", front, (150, 70), voxel=0.5, care=1.0, joint="Body"), Piece("Tail", rear, (60, 30), pivot, 0.45, 1.0, joint="Tail")], colour


MAKERS = {"Deer": deer, "Pronghorn": pronghorn, "Coyote": coyote, "Lion": lion, "Rabbit": rabbit, "Magpie": lambda: crowlike(True), "Crow": lambda: crowlike(False),
          "Raptor": raptor, "Waterfowl": waterfowl, "WaterfowlHen": lambda: waterfowl(True), "Fish": fish}


# --- making -----------------------------------------------------------------------------------------------------------

def bounds(shape):
    """A box round a shape, felt out coarsely."""
    step_ = 3.0
    axes = [np.arange(a, b, step_, dtype=F) for a, b in ((-160, 104), (-30, 30), (-22, 184))]
    grid = np.stack(np.meshgrid(*axes, indexing="ij"), axis=-1).reshape(-1, 3)
    near = grid[s.spread(shape, grid) < 3.4]
    return near.min(axis=0) - 3.2, near.max(axis=0) + 3.2


def make(name):
    s.fresh()
    whole, pieces, colour = MAKERS[name]()
    sheet, left, low_, side = CELLS[name]
    things, owners, normals = [], [], []
    for piece in pieces:
        if piece.mesh is None:
            form = s.Sculpture([(piece.name, piece.shape, "")])
            low, high = bounds(piece.shape)
            points, triangles = form.mesh(low, high, piece.voxel)
        levels = piece.tris or (0, 0, 0)
        for lod, target in enumerate(levels):
            title = f"{called(name, piece)}_LOD{lod}"
            if piece.mesh is not None:
                p, t = piece.mesh(lod)
                p = p + np.array(piece.pivot, dtype=F)
                mesh = bpy.data.meshes.new(title); mesh.from_pydata(p.tolist(), [], t.tolist())
                thing = bpy.data.objects.new(title, mesh); bpy.context.scene.collection.objects.link(thing)
            else:
                thing = s.build(title, points, triangles, target)
            things.append(thing); owners.append((piece, lod))
    # One lay-out for all of them. Heads get more paint than haunches; the middle and far levels get less.
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = things[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=np.radians(68), island_margin=0.0, area_weight=0.6)
    bpy.ops.object.mode_set(mode="OBJECT")
    # Within one figure every piece is first brought to the same paint per centimetre.
    for thing, (piece, lod) in zip(things, owners):
        layer = thing.data.uv_layers.active.data
        uv = np.empty(len(layer) * 2, dtype=F); layer.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
        flat = uv.reshape(-1, 3, 2)
        area = 0.5 * np.abs((flat[:, 1, 0] - flat[:, 0, 0]) * (flat[:, 2, 1] - flat[:, 0, 1]) - (flat[:, 1, 1] - flat[:, 0, 1]) * (flat[:, 2, 0] - flat[:, 0, 0])).sum()
        real = sum(f.area for f in thing.data.polygons)
        uv *= np.sqrt(real / max(area, 1e-9)) * 0.002 * np.sqrt(piece.care) * (1.0, 0.45, 0.22)[lod]
        layer.foreach_set("uv", uv.ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=3.0 / side, shape_method="AABB")
    bpy.ops.object.mode_set(mode="OBJECT")

    where = np.zeros((side, side, 3), dtype=F); facing = np.zeros((side, side, 3), dtype=F)
    owner = np.full((side, side), -1, dtype=np.int32)
    for index, thing in enumerate(things):
        rasterise(thing, side, index, where, facing, owner)
    print(name, "paint used", round(float((owner >= 0).mean()), 2))
    picture = np.zeros((side, side, 3), dtype=F)
    for piece in pieces:
        mine = [i for i, (q, _) in enumerate(owners) if q is piece]
        filled = np.isin(owner, mine)
        p, n = where[filled], facing[filled]
        picture[filled] = in_pieces(lambda a, b, w=whole, q=piece: painted(a, b, w, q, colour), p, n)
    known = owner >= 0
    mean = picture[known].mean(axis=0)
    for _ in range(6):
        total = np.zeros_like(picture); hits = np.zeros((side, side), dtype=F)
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            k = np.roll(known, way, axis); total += np.roll(picture, way, axis) * k[..., None]; hits += k
        new = ~known & (hits > 0)
        picture[new] = total[new] / hits[new][:, None]
        known |= new
    picture[~known] = mean
    os.makedirs(WORK, exist_ok=True)
    np.save(os.path.join(WORK, name + ".npy"), (np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8))

    entries, whole_count = {}, 0
    for thing, (piece, lod) in zip(things, owners):
        mesh = thing.data
        p = s.points_of(mesh)
        # Beasts and birds alike keep their paint inside their own cell of the sheet.
        layer = mesh.uv_layers.active.data
        uv = np.empty(len(layer) * 2, dtype=F); layer.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
        uv = (uv * side + np.array([left, low_], dtype=F)) / SIDE
        layer.foreach_set("uv", uv.ravel())
        n = smooth_normals(p, mesh, whole, piece)
        out = p - np.array(piece.pivot, dtype=F)
        tip = whole.get("tip", {}).get(piece.name, 0) if isinstance(whole, dict) else 0
        if tip:     # The game stands these birds up itself, so they leave lying that much flatter.
            turn = s.turn_y(tip)
            out, n = out @ turn.T, n @ turn.T
        mesh.vertices.foreach_set("co", out.astype(F).ravel())
        mesh.materials.append(bpy.data.materials.get("Animal") or bpy.data.materials.new("Animal"))
        mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), dtype=bool))
        mesh.normals_split_custom_set_from_vertices(n.tolist())
        mesh.update()
        key = called(name, piece)
        write(thing, f"{key}_LOD{lod}")
        note(entries, key, sheet, piece, lod, mesh, out, name)
        if piece.joint == "Wing":                                    # The right wing is the left one's mirror, not its turn.
            other = mesh.copy(); other.name = f"{key}Right_LOD{lod}"
            twin = bpy.data.objects.new(other.name, other); bpy.context.scene.collection.objects.link(twin)
            flip = out * np.array([1, -1, 1], dtype=F)
            other.vertices.foreach_set("co", flip.astype(F).ravel()); other.flip_normals()
            other.normals_split_custom_set_from_vertices((n * np.array([1, -1, 1], dtype=F)).tolist())
            write(twin, f"{key}Right_LOD{lod}")
            note(entries, key + "Right", sheet, piece, lod, other, flip, name)
    manifest(name, entries)


def called(name, piece):
    """The mesh's name. A buck is a deer with another head, and the game asks for that by the buck's own name."""
    return "SM_Buck_Head" if piece.name == "HeadBuck" else f"SM_{name}_{piece.name}"


def in_pieces(work, p, n, size=24000):
    jobs = [(p[i:i + size], n[i:i + size]) for i in range(0, len(p), size)]
    return np.concatenate(list(s._CREW.map(lambda j: work(*j), jobs))) if jobs else np.zeros((0, 3), dtype=F)


def calm(c, keep=0.80):
    """Greyer: the game's film response brings colour back."""
    grey = c @ paint.LUMA
    return grey[:, None] + (c - grey[:, None]) * keep


def settled(p, form):
    """The nearest places on the true surface. A coarse level cuts its corners, and would be painted as if in shadow."""
    for _ in range(3):
        p = p - form.normal(p, 0.3) * np.clip(form.distance(p), -4, 4)[:, None]
    return p


def painted(p, n, whole, piece, colour):
    """The coat's colour with the painter's light on it."""
    part = np.full(len(p), piece.name)
    if piece.mesh is not None:
        base = calm(colour(p - np.array(piece.pivot, dtype=F), n, part))         # A wing's feathers are counted from its own joint.
        return base * np.where(n[:, 2:3] > 0, 1.03, 0.84)
    full = whole[piece.name] if isinstance(whole, dict) else whole
    own = s.Sculpture([("", piece.shape, "")])
    all_ = s.Sculpture([("", full, "")])
    p = settled(p, own)
    # Skin that shows is lit as the whole animal; what a joint hides is lit as its own piece, for when it swings out.
    shows = step(0.9, 0.35, np.abs(full(p)))
    smooth = own.normal(p, 0.4) * (1 - shows)[:, None] + all_.normal(p, 0.4) * shows[:, None]
    base = calm(colour(p, smooth / np.maximum(s.length(smooth), 1e-6)[:, None], part))
    soft = dict(edge=0.16, cool=(0.86, 0.89, 0.98), dark=0.60)
    return s.shade(own, p, base, **soft) * (1 - shows)[:, None] + s.shade(all_, p, base, **soft) * shows[:, None]


def smooth_normals(p, mesh, whole, piece):
    if piece.mesh is not None:
        faces = np.array([f.vertices[:] for f in mesh.polygons]); at = p[faces]
        flat = np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0])
        n = np.zeros_like(p)
        for c in range(3):
            np.add.at(n, faces[:, c], flat)
        # Edges shared by both faces of a thin wing would light sideways; they take the light from above instead.
        n[:, 2] += np.where(np.abs(n[:, 2]) < 0.2 * s.length(n), s.length(n), 0)
        return n / np.maximum(s.length(n), 1e-6)[:, None]
    full = whole[piece.name] if isinstance(whole, dict) else whole
    p = settled(p, s.Sculpture([("", piece.shape, "")]))
    shows = step(1.6, 0.6, np.abs(full(p)))[:, None]
    n = s.Sculpture([("", piece.shape, "")]).normal(p, 0.6) * (1 - shows) + s.Sculpture([("", full, "")]).normal(p, 0.6) * shows
    return n / np.maximum(s.length(n), 1e-6)[:, None]


def rasterise(thing, side, index, where, facing, owner):
    """Which place on which piece each texel shows."""
    mesh = thing.data
    mesh.calc_loop_triangles()
    count = len(mesh.loop_triangles)
    loops = np.empty(count * 3, dtype=np.int32); mesh.loop_triangles.foreach_get("loops", loops)
    corners = np.empty(count * 3, dtype=np.int32); mesh.loop_triangles.foreach_get("vertices", corners)
    layer = mesh.uv_layers.active.data
    uv = np.empty(len(layer) * 2, dtype=F); layer.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)[loops].reshape(-1, 3, 2) * side
    at = s.points_of(mesh)[corners].reshape(-1, 3, 3)
    flat = np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0]); flat /= np.maximum(s.length(flat), 1e-9)[:, None]
    for t in range(count):
        a, b, c = uv[t]
        x0, y0 = np.maximum(np.floor(uv[t].min(axis=0)).astype(int), 0); x1, y1 = np.minimum(np.ceil(uv[t].max(axis=0)).astype(int) + 1, side)
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9 or x1 <= x0 or y1 <= y0:
            continue
        x, y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        wb = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area
        wc = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area
        wa = 1 - wb - wc
        slack = 1.0 / max(np.sqrt(abs(area)), 1.0)
        inside = (wa > -slack) & (wb > -slack) & (wc > -slack)
        if inside.any():
            where[y0:y1, x0:x1][inside] = np.stack([wa, wb, wc], axis=-1)[inside] @ at[t]
            facing[y0:y1, x0:x1][inside] = flat[t]
            owner[y0:y1, x0:x1][inside] = index


def write(thing, name):
    out = os.path.join(paint.OUT, "meshes"); os.makedirs(out, exist_ok=True)
    s.only(thing)
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, name + ".fbx"), use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="OFF", colors_type="NONE", add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z")


def note(entries, key, sheet, piece, lod, mesh, points, name):
    entry = entries.setdefault(key, {"mesh": key, "kind": "static", "surface": "painted", "texture": "T_" + sheet, "animal": name, "origin": f"joint {piece.joint}, {tuple(piece.pivot)} on the animal" if piece.pivot != (0, 0, 0) else "ground or water under the animal",
                                     "size": [round(float(v)) for v in points.max(axis=0) - points.min(axis=0)], "triangles": [], "screen": []})
    entry["triangles"].append(len(mesh.polygons))
    # Level 1 from 20 m and level 2 from 60 m for a deer, nearer for small things. Pieces are small, so their share of the screen is too.
    radius = 0.5 * float(np.linalg.norm(points.max(axis=0) - points.min(axis=0))) * SIZE[name] / 100
    away = (0, 2000, 6000)[lod] * max(SIZE[name] / 100, 0.45)
    entry["screen"].append(1.0 if lod == 0 else round(2 * radius / away, 4))


def manifest(name, entries):
    file = os.path.join(paint.ROOT, "art", "manifest", "animals.json")
    os.makedirs(os.path.dirname(file), exist_ok=True)
    old = json.load(open(file)) if os.path.exists(file) else []
    kept = [e for e in old if e["animal"] != name]
    order = list(CELLS)
    rows = sorted(kept + list(entries.values()), key=lambda e: (order.index(e["animal"]), ))
    with open(file, "w", newline="\n") as f:
        f.write("[\n" + ",\n".join("  " + json.dumps(e) for e in rows) + "\n]\n")
    for e in entries.values():
        print("built", e["mesh"], e["triangles"], "triangles")


def sheets():
    for sheet in ("AnimalsA", "AnimalsB"):
        picture = np.full((SIDE, SIDE, 3), 0.42, dtype=F)
        for name, (on, left, low, side) in CELLS.items():
            file = os.path.join(WORK, name + ".npy")
            if on == sheet and os.path.exists(file):
                picture[low:low + side, left:left + side] = np.load(file).astype(F) / 255
        paint.save("T_" + sheet, picture)


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for name in [n for n in wanted if n != "sheets"] or ([] if wanted else list(MAKERS)):
        make(name)
    sheets()
