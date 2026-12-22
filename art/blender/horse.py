"""The horses: saddle horses and harness horses, each with its own coat.

blender -b --factory-startup -P art/blender/horse.py -- horsebay ...     (no names: all)

Joints match UTNWKGreyboxFigure::BuildHorse: legs hang from 100 up at 54 ahead and 58 behind, 17 out, and fold 52 up;
the neck turns at 62 ahead and 132 up.
"""
import os
import sys
import threading
import time
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
import paint
import sculpt as s
from sculpt import ball, blend, both, box, chain, cut, limb, loft, noise, step, vec
from wagons import Kit, bleed, open_sky, smooth_path, soften, unit

FILES = os.path.join(paint.ROOT, "Saved", "Art")
if os.environ.get("TNWK_TRY"):      # Work in progress goes to Saved/Art/try, away from what the game imports.
    FILES = os.path.join(FILES, "try"); paint.OUT = FILES; os.makedirs(FILES, exist_ok=True)

HERD = {
    "horsebay": dict(coat=(68, 46, 34), points=(28, 22, 20), mark="star", tack="saddle", blanket=(142, 118, 88), side=2048),
    "horsedark": dict(coat=(44, 34, 30), points=(22, 19, 20), mark="none", tack="saddle", blanket=(92, 98, 104)),
    "horsedun": dict(coat=(108, 95, 76), points=(40, 34, 31), mark="none", tack="saddle", blanket=(92, 70, 60), stripe=True),
    "teambrown": dict(coat=(62, 47, 38), points=(28, 23, 22), mark="blaze", tack="harness", heavy=1.10),
    "teamgrey": dict(coat=(126, 125, 123), points=(70, 69, 72), mark="none", tack="harness", heavy=1.10, dapple=True),
}
CREST = np.array([(34, 149.5), (48, 157.5), (62, 164), (80, 185), (95, 203.5), (104, 208)], dtype=np.float32)   # Ahead, up.


def once(shape):
    """Several parts ask how far the same points are from the coat: work it out once."""
    last = threading.local()

    def answer(p):
        if getattr(last, "asked", None) is not p:
            last.answer = shape(p); last.asked = p
        return last.answer
    return answer


def lift_clear(shape, gap, sideways=False):
    """Moves points out of `shape` until they are `gap` clear of it."""
    def settle(p):
        p = np.array(p, dtype=np.float32)
        for _ in range(8):
            short = gap - shape(p)
            if (short <= 0.02).all():
                break
            n = np.stack([shape(p + s.vec(*e)) - shape(p - s.vec(*e)) for e in ((0.4, 0, 0), (0, 0.4, 0), (0, 0, 0.4))], axis=-1)
            if sideways:
                n = n * s.vec(0.15, 1, 0.15)
            n /= np.maximum(s.length(n)[:, None], 1e-6)
            p = p + n * np.maximum(short, 0)[:, None]
        return p
    return settle


def skin_at(shape, centres, ways, most=70.0):
    """Where lines going out from `centres` leave the shape."""
    centres, ways = np.broadcast_arrays(np.asarray(centres, dtype=np.float32), np.asarray(ways, dtype=np.float32))
    ways = ways / np.maximum(s.length(ways)[:, None], 1e-6)
    low, high = np.zeros(len(ways), dtype=np.float32), np.full(len(ways), most, dtype=np.float32)
    for step_ in np.linspace(most, 0, 71):      # From outside in, to the outermost skin.
        inside = shape(centres + ways * step_) < 0
        low = np.where((low == 0) & inside, step_, low)
    high = low + 1.0
    for _ in range(8):
        mid = (low + high) / 2
        inside = shape(centres + ways * mid[:, None]) < 0
        low, high = np.where(inside, mid, low), np.where(inside, high, mid)
    return centres + ways * low[:, None]


def loop_on(shape, centre, across, up, count, arc=(0, 360), taut=True):
    """A strap's middle line round a shape, in the plane of `across` and `up`, and the way it faces. Pulled tight over hollows."""
    whole = arc[1] - arc[0] >= 360
    angle = np.radians(np.linspace(*arc, count, endpoint=not whole))
    across, up = np.array(across, dtype=float) / np.linalg.norm(across), np.array(up, dtype=float) / np.linalg.norm(up)
    ways = np.cos(angle)[:, None] * across + np.sin(angle)[:, None] * up
    p = skin_at(shape, np.array(centre, dtype=float)[None], ways)
    r = np.linalg.norm(p - np.array(centre), axis=1)
    if taut:
        for _ in range(60):                    # Each point no lower than the line between its neighbours.
            x, y = r * np.cos(angle), r * np.sin(angle)
            moved = r.copy()
            for i in range(len(r)):
                if not whole and i in (0, len(r) - 1):
                    continue
                j, k = (i - 1) % len(r), (i + 1) % len(r)
                d = (x[k] - x[j], y[k] - y[j]); c, si = np.cos(angle[i]), np.sin(angle[i])
                under = (x[j] * d[1] - y[j] * d[0]) / max(c * d[1] - si * d[0], 1e-6)
                moved[i] = max(r[i], under)
            if np.abs(moved - r).max() < 0.02:
                break
            r = moved
    return np.array(centre) + ways * r[:, None], ways


def parts_of(c):
    big = c.get("heavy", 1.0)

    @once
    def coat(p):
        q = p.copy()
        # The barrel: deep at the girth, tucked at the flank, a dip for the back, the croup a little high.
        d = ball(q, (4, 0, 119), (56, 25.5 * big, 28.5 * big))
        d = blend(d, ball(q, (46, 0, 121), (27, 23.5 * big, 30 * big)), 9)
        d = blend(d, ball(q, (-46, 0, 126), (31, 26.0 * big, 26.5 * big)), 9)
        d = blend(d, ball(q, (34, 0, 142), (22, 9, 11)), 9)          # Withers.
        d = blend(d, both(q, lambda k: ball(k, (62, 11, 114), (15, 11.5 * big, 18))), 6)   # Breast, two halves.
        d = blend(d, both(q, lambda k: ball(k, (45, 17 * big, 124), (15, 8.5, 25), s.turn_y(-24))), 6)     # Shoulder blades.
        d = blend(d, both(q, lambda k: ball(k, (-56, 13 * big, 117), (22, 13.5 * big, 25), s.turn_y(12))), 7)   # Haunches.
        # Neck: deep where it joins, arched along the crest, fine behind the jaw.
        d = blend(d, chain(q, [(56, 0, 131), (72, 0, 152), (88, 0, 176), (99, 0, 194)], [21 * big, 16.5 * big, 12.6, 9.8], 6), 9)
        thin = np.abs(q[..., 1]) - (17.5 * big - 0.115 * np.clip(q[..., 2] - 130, 0, 70))
        d = np.where(q[..., 2] > 128, blend(d, np.maximum(d, thin), 0.01), d)

        def front(k):
            m = chain(k, [(52, 16 * big, 108), (54, 17, 88), (56.5, 17, 72), (56, 17, 54)], [12.5 * big, 9.2 * big, 6.6 * big, 5.6 * big], 5)
            m = blend(m, ball(k, (56.6, 17, 52.5), (5.6 * big, 5.4 * big, 6.6)), 2.2)
            m = blend(m, chain(k, [(55.5, 17, 47), (54.6, 17, 22)], [4.3 * big, 3.7 * big], 2), 4.0)
            m = blend(m, limb(k, (51.6, 17, 47), (51.4, 17, 23), 2.1 * big, 1.9 * big), 2.6)      # The tendon behind.
            m = blend(m, ball(k, (54.2, 17, 17.5), (4.9 * big, 4.7 * big, 4.9)), 2.2)
            return blend(m, limb(k, (55.4, 17, 14.5), (58.8, 17, 8.8), 3.9 * big, 4.6 * big), 2.0)

        def hind(k):
            m = chain(k, [(-52, 15 * big, 112), (-47, 17, 92), (-55, 17, 74), (-64, 17, 57)], [17.5 * big, 13.0 * big, 8.4 * big, 5.6 * big], 6)
            m = blend(m, ball(k, (-64.6, 17, 54), (6.4 * big, 4.9 * big, 7.0), s.turn_y(24)), 2.4)
            m = blend(m, limb(k, (-70.0, 17, 60), (-63.4, 17, 70), 2.0, 2.2), 2.2)      # Point of the hock.
            m = blend(m, chain(k, [(-63.8, 17, 48), (-61.8, 17, 22)], [4.5 * big, 4.0 * big], 2), 2.6)
            m = blend(m, limb(k, (-67.4, 17, 48), (-65.0, 17, 23), 2.1 * big, 1.9 * big), 1.6)
            m = blend(m, ball(k, (-62.0, 17, 17.5), (5.0 * big, 4.8 * big, 5.0)), 2.2)
            return blend(m, limb(k, (-60.8, 17, 14.5), (-57.6, 17, 8.8), 4.0 * big, 4.7 * big), 2.0)
        d = blend(d, both(q, front), 7)
        d = blend(d, both(q, hind), 7)
        if big > 1.05:  # Feather on the heels.
            d = blend(d, both(q, lambda k: np.minimum(ball(k, (53.0, 17, 13), (6.6, 6.2, 8)), ball(k, (-63, 17, 13), (6.8, 6.4, 8))) + 0.9 * noise(k, (1.4, 1.4, 6), 3)), 2.0)
        return blend(d, head(q), 5.0) + 0.25 * noise(q, 9.0, 4)

    # The head lies along a line from the poll down to the nose.
    poll, nose = np.array([101.0, 0, 200.0]), np.array([143.0, 0, 163.0])
    along = (nose - poll) / np.linalg.norm(nose - poll)
    down = np.array([along[2], 0, -along[0]])
    frame = np.stack([along, [0, 1, 0], -down], axis=1).astype(np.float32)   # Columns: along the face, across, up off the face.

    def face_space(p):
        return (p - poll.astype(np.float32)) @ frame

    def head(p):
        q = face_space(p)
        d = ball(q, (9, 0, -5), (15, 8.6, 11.5))
        d = blend(d, both(q, lambda k: ball(k, (13, 4.6, -10.5), (11.5, 3.6, 8.5))), 3.0)             # Jowls.
        d = blend(d, chain(q, [(8, 0, 1.0), (26, 0, -0.8), (42, 0, -2.6), (51, 0, -4.6)], [7.0, 6.2, 5.0, 4.9], 4), 4.0)
        d = blend(d, chain(q, [(20, 0, -9.0), (38, 0, -9.0), (50, 0, -9.4)], [5.2, 4.0, 3.9], 3), 4.0)
        d = blend(d, ball(q, (52.5, 0, -6.8), (6.0, 5.6, 6.4)), 3.0)                                      # Muzzle.
        d = blend(d, both(q, lambda k: limb(k, (15, 6.4, 0.6), (28, 5.4, -4.8), 1.3, 0.7)), 1.8)               # Cheekbone.
        d = blend(d, both(q, lambda k: ball(k, (13.5, 6.9, 0.2), (3.9, 1.9, 2.9))), 1.4)
        d = cut(d, both(q, lambda k: ball(k, (13.8, 9.0, -0.8), (2.8, 2.0, 2.05))), 0.7)
        d = cut(d, both(q, lambda k: ball(k, (54.5, 4.6, -4.0), (2.3, 1.7, 1.15), s.turn_y(30))), 0.7)          # Nostrils.
        ear = both(q, lambda k: cut(ball(k, (-3.0, 4.9, 8.6), (3.0, 1.9, 7.6), s.turn_y(22)), ball(k, (-0.6, 5.6, 9.4), (1.9, 1.3, 6.0), s.turn_y(22)), 0.4))
        return blend(d, ear, 1.4)

    def eyes(p):
        return both(face_space(p), lambda k: ball(k, (13.7, 6.75, -0.7), (2.7, 1.95, 2.15)))

    def hooves(p):
        def one(k, x):
            z = k[..., 2]
            wide = 5.4 * big + (9.5 - z) * 0.16
            r = np.sqrt(((k[..., 0] - x - (9.5 - z) * 0.28) / 1.10) ** 2 + (k[..., 1] - 17) ** 2) - wide
            return cut(r, -(z - 9.6 + (k[..., 0] - x) * 0.18), 0.8)
        return np.maximum(both(p, lambda k: np.minimum(one(k, 58.6), one(k, -57.8))), -p[..., 2])

    def mane(p):
        # Hair lies on the neck: a skin of it from the crest down, in locks of uneven length, most on the near side.
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        root = x + 0.16 * np.clip(np.interp(x, CREST[:, 0], CREST[:, 1]) - z, 0, 30)       # Where on the crest this strand grew.
        fall = np.interp(root, CREST[:, 0], CREST[:, 1]) - z
        whole = np.interp(root, (34, 42, 52, 66, 88, 104), (3, 9, 20, 30, 29, 15))
        lock = root / 5.6 + 0.45 * np.sin(root * 0.31)
        n = np.floor(lock); part = lock - n
        ragged = 0.80 + 0.17 * np.sin(n * 2.4) - 0.26 * np.abs(part - 0.5) * 2
        near = step(-2.0, 1.0, y)
        reach = whole * ragged * (0.28 + 0.72 * near)
        t = np.clip(fall / np.maximum(reach, 1), 0, 1.2)
        strands = noise(np.stack([root, y * 0.2, z * 0.05], axis=-1), (1.7, 5, 1), 5)
        thick = 0.4 + 2.5 * step(33, 58, root) * (1 - t ** 2.2) * (0.72 + 0.28 * np.sin(np.pi * part)) + 0.55 * strands
        lying = np.maximum(coat(p) - thick, np.maximum((fall - reach) * 0.55, np.maximum(35 - x, x - 104) * 0.8))
        up = chain(p, [(a, 0.6, b - 1.2) for a, b in CREST], [0.4, 1.3, 2.8, 3.2, 3.0, 1.8], 2.0) + 0.6 * noise(p, (2.2, 2.0, 5.0), 5)
        fore = blend(chain(p, [(102, 0.4, 207.5), (110, 1.4, 203), (117.5, 2.2, 191.5)], [2.6, 2.4, 0.5], 1.6), chain(p, [(102, -0.4, 207.5), (110.5, -1.2, 202), (115.5, -1.0, 194.5)], [2.4, 2.0, 0.5], 1.6), 1.0)
        return blend(blend(lying, up, 1.4), fore + 0.4 * noise(p, (1.6, 1.0, 6.0), 5), 0.8)

    def tail(p):
        d = chain(p, [(-72, 0, 139), (-80, 0, 134), (-86, 0, 118), (-88, 0, 98)], [3.2, 4.0, 5.0, 5.4], 5.0)
        for i, (y, x, low, r) in enumerate(((-3.6, -86, 60, 3.4), (3.4, -87, 54, 3.6), (0, -91.5, 46, 3.8), (0.6, -83.5, 64, 3.2), (-2.2, -90.5, 52, 3.0), (2.4, -91, 66, 3.0))):
            sway = 1.6 * np.sin(i * 2.1)
            d = blend(d, chain(p, [(-85, y * 0.5, 118), (0.6 * x - 34.4, y * 0.85, 105), (x, y, 90), (x + 1.0 + sway * 0.4, y * 1.05 + sway * 0.3, 74), (x + 3.0 + sway, y * 0.7 + sway, low)], [3.6, r + 0.9, r + 0.7, r - 0.4, 0.4], 5.0), 2.0)
        return d + 1.0 * noise(p, (1.9, 1.9, 15.0), 6)

    parts = [("coat", coat, "coat"), ("eyes", eyes, "eye"), ("hooves", hooves, "hoof"), ("mane", mane, "mane"), ("tail", tail, "mane")]

    if c["tack"] == "saddle":
        def blanket(p):
            shape = box(p, (-6, 0, 134), (31, 40, 25), 3.0)
            return np.maximum(shape, coat(p) - 1.7) + 0.2 * noise(p, 5.0, 7)

        def saddle(p):
            seat = np.maximum(box(p, (-6, 0, 146), (21, 24, 15), 4.0), coat(p) - 4.0)
            swell = blend(ball(p, (12, 0, 154.5), (6.5, 13.5, 8.5)), limb(p, (14.5, 0, 158), (17.5, 0, 167.5), 2.4, 1.8), 2.5)
            swell = blend(swell, ball(p, (18, 0, 168.8), (3.8, 3.8, 1.5)), 0.7)
            cantle = np.maximum(ball(p, (-26, 0, 153), (6.5, 17.5, 14)), -ball(p, (-18, 0, 163), (9.5, 14, 14)))
            skirt = np.maximum(box(p, (-7, 0, 136), (26, 40, 15), 5.0), coat(p) - 3.0)
            return blend(blend(blend(seat, swell, 3.0), cantle, 3.0), skirt, 1.6)

        def fenders(p):
            return both(p, lambda k: blend(ball(k, (1.0, 31.2, 117), (9.0, 1.7, 21), s.turn_x(3)), limb(k, (0.5, 27.0, 141), (1.0, 31.0, 122), 2.2, 2.0), 1.5))
        roll = lambda p: np.maximum(limb(p, (-39, -25, 152.5), (-39, 25, 152.5), 6.4, 6.4), np.abs(p[..., 1]) - 24) + 0.35 * noise(p, (3, 6, 3), 8)
        parts += [("blanket", blanket, "blanket"), ("saddle", saddle, "leather"), ("fenders", fenders, "leather"), ("roll", roll, "roll")]
    else:
        def collar(p):
            q = (p - vec(*COLLAR)) @ s.turn_y(COLLAR_TURN)
            r = np.sqrt((q[..., 1] / 0.80) ** 2 + ((q[..., 2] + 1.0) / 1.20) ** 2)
            thick = 4.3 + 0.9 * step(6, -22, q[..., 2])
            tube = np.sqrt((r - 24.6 * big) ** 2 + (q[..., 0] / 0.85) ** 2) * 0.80 - thick
            return blend(tube, ball(q, (0.5, 0, 35.5 * big), (3.6, 3.2, 4.4)), 2.5)      # The cap at the top.
        parts += [("collar", collar, "harness")]
    shapes = {name: shape for name, shape, _ in parts}
    return parts, face_space, lambda q: q @ frame.T + poll, shapes, head


COLLAR, COLLAR_TURN = (57, 0, 137), -30.0


def tack_of(c, face_space, from_face, shapes, head):
    """Straps, rods and rings, made as joinery so their edges are clean. They lie on the sculpted horse."""
    big = c.get("heavy", 1.0)
    kit = Kit(); kit.model("tack", 0)
    coat = shapes["coat"]
    team = c["tack"] == "harness"
    lea = "harness" if team else "leather"
    ends = {1: "l", -1: "r"}

    # --- the bridle, in the head's own space: x down the face, z up off it.
    def on_head(key, points, ways, width, closed=False, thick=0.55, mat=lea):
        p = skin_at(lambda q: head(from_face(q).astype(np.float32)), np.array(points), np.array(ways), 30)
        kit.ribbon(key, lift_clear(coat, 0.15)(from_face(p)), (np.asarray(ways, dtype=float)) @ (from_face(np.eye(3)) - from_face(np.zeros((1, 3)))), width, thick, mat, closed=closed, sink=0.5, dust=False)

    def hoop(x, z, count, arc=(0, 360), slant=0.0):
        a = np.radians(np.linspace(*arc, count, endpoint=arc[1] - arc[0] < 360))
        ways = np.stack([slant * np.sin(a), np.cos(a), np.sin(a)], axis=1)
        return np.tile((x, 0, z), (count, 1)), ways
    on_head("nose", *hoop(33.0, -4.5, 20), 2.3, closed=True)
    on_head("brow", *hoop(6.5, -1.5, 11, (4, 176)), 1.9)
    for side, tag in ends.items():
        x = np.array([-1.5, 0.5, 3.0, 8.0, 15.0, 23.0, 32.0, 40.0, 46.0]); z = np.array([1.6, 0.6, -0.8, -2.9, -4.2, -5.2, -6.4, -7.5, -8.3])
        on_head("cheek" + tag, np.stack([x, 0 * x, z], axis=1), np.tile((0, side, 0), (len(x), 1)), 1.7)
        a = np.linspace(0, 2 * np.pi, 10, endpoint=False)
        kit.tube("bit" + tag, from_face(np.stack([47.6 + 2.9 * np.cos(a), np.full(10, 6.2 * side), -8.9 + 2.9 * np.sin(a)], axis=1)), 0.42, "steel", sides=5, closed=True, across=(0, 1, 0), dust=False)
        if team:                              # Blinders, a brass stud on each.
            fwd, off = from_face(np.array([[1.0, 0.16 * side, 0]]))[0] - from_face(np.zeros((1, 3)))[0], from_face(np.array([[0, 0, 1.0]]))[0] - from_face(np.zeros((1, 3)))[0]
            shape_ = [(-5.2, -3.8), (4.2, -4.4), (5.6, -1.0), (5.0, 3.6), (0.5, 4.8), (-4.8, 3.8)]
            across = fwd * side; out = [(u * side, v) for u, v in shape_][::side]
            kit.sheet("blind" + tag, out, from_face(np.array([[15.5, 9.8 * side, 0.4]]))[0], across, off, 0.7, lea, dust=False)
    bit = from_face(np.array([[47.6, 6.4, -8.9]]))[0]

    hair = lambda p: np.minimum(coat(p), shapes["mane"](p))
    if not team:
        # Reins: outside the neck and the mane on both sides, meeting at the horn.
        for side, tag in ends.items():
            path = smooth_path([bit * (1, side, 1), (124, 11.5 * side, 160.5), (108, 17.0 * side, 156.5), (88, 20.0 * side, 156), (66, 20.5 * side, 158.5), (46, 15.5 * side, 162.5), (30, 7.0 * side, 166.5), (20.5, 2.6 * side, 167.0)], 5.0)
            path[2:-2] = lift_clear(hair, 2.4, True)(path[2:-2])
            for _ in range(3):
                path[1:-1] = path[1:-1] * 0.5 + (path[:-2] + path[2:]) * 0.25
            kit.tube("rein" + tag, path, (0.85, 0.42), "leather", sides=5, across=(0, 0.25, 1), dust=False, carry="rein")
        a = np.linspace(0, 2 * np.pi, 10, endpoint=False)
        kit.tube("reinloop", np.stack([17.4 + 2.9 * np.cos(a), 2.9 * np.sin(a), np.full(10, 166.4)], axis=1), 0.5, "leather", sides=5, closed=True, dust=False, carry="root")

        around = lambda p: np.minimum(coat(p), np.minimum(shapes["blanket"](p), shapes["saddle"](p)))
        p, o = loop_on(coat, (13, 0, 122), (0, 1, 0), (0, 0, 1), 26, (155, 385))
        kit.ribbon("cinch", p, o, 9.0, 0.9, "mohair", carry="root")
        for side, tag in ends.items():
            # The latigo and its ring, just under the skirt.
            q = p[1 if side < 0 else -2]
            a = np.linspace(0, 2 * np.pi, 10, endpoint=False)
            kit.tube("ring" + tag, np.stack([13 + 3.4 * np.cos(a), np.full(10, (abs(q[1]) + 1.6) * side), 117.5 + 3.4 * np.sin(a)], axis=1), 0.55, "steel", sides=5, closed=True, across=(0, 1, 0), carry="root")
            z = np.array([118.0, 124, 130, 136])
            up = skin_at(around, np.stack([np.full(4, 13.0), 0 * z, z], axis=1), np.tile((0, side, 0), (4, 1)))
            kit.ribbon("latigo" + tag, up, np.tile((0, side, 0.15), (4, 1)), 4.2, 0.7, "leather", carry="root")
        # Breast collar: from the saddle, over the points of the shoulders, with a strap down between the legs.
        p, o = loop_on(coat, (26, 0, 126), (0, 1, 0), (1, 0, -0.19), 33, (-4, 184))
        kit.ribbon("breast", p, o, 3.6, 0.8, "leather", settle=lift_clear(coat, 0.15), carry="body")
        front = np.array([(16 - 0.0 * i, 0, 90) for i in range(1)])
        down = np.array([(74, 0, 113), (72, 0, 105), (66, 0, 98), (56, 0, 93.5), (44, 0, 91), (30, 0, 90.5), (17, 0, 91)], dtype=np.float32)
        down = skin_at(coat, down * (1, 0, 0) + (0, 0, 118), down - (down * (1, 0, 0) + (0, 0, 118)) + (np.linspace(16, 0, 7)[:, None] * (1, 0, 0)))
        kit.ribbon("tie", down, down - (30, 0, 120), 2.6, 0.7, "leather", carry="root")
        for side, tag in ends.items():
            # Stirrup leather out of the bottom of the fender, a keeper, and a bent-wood stirrup to take a foot from behind.
            line = lift_clear(shapes["fenders"], 0.35, True)(np.array([(1.2, 33.2, 113), (1.4, 34.0, 105), (1.7, 35.4, 100), (2.0, 37.2, 96.6)]) * (1, side, 1))
            kit.ribbon("leather" + tag, line, np.tile((0.0, side, 0.28), (4, 1)), 4.4, 0.75, "leather", back=True, sink=0.6, carry="root")
            kit.box("keeper" + tag, (1.6, 34.8 * side, 101.6), (2.7, 1.3, 1.0), "leather", turn=s.turn_x(-24 * side), bevel=0.3, carry="root")
            a = np.radians(np.linspace(-32, 212, 13))
            bow = np.stack([np.full(13, 2.0), (38.0 + 6.1 * np.cos(a)) * side, 88.6 + np.where(np.sin(a) > 0, 8.0, 6.4) * np.sin(a)], axis=1)
            kit.tube("bow" + tag, bow, (0.62, 2.5), "gear", sides=6, across=None, facet=False, carry="root", weather=0.2)
            kit.box("tread" + tag, (2.0, 38.0 * side, 84.9), (3.3, 5.9, 0.85), "gear", bevel=0.35, carry="root", weather=0.2)
        for y in (-14, 14):
            a = np.linspace(0, 2 * np.pi, 14, endpoint=False)
            kit.ribbon(f"rollstrap{y}", np.stack([-39 + 6.9 * np.cos(a), np.full(14, float(y)), 152.5 + 6.9 * np.sin(a)], axis=1), np.stack([np.cos(a), 0 * a, np.sin(a)], axis=1), 2.2, 0.45, "leather", closed=True, carry="root")
        return kit

    # --- harness ---
    turn = s.turn_y(COLLAR_TURN).astype(float)
    ring = lambda q: np.array(COLLAR) + np.asarray(q, dtype=float) @ turn.T
    girths = lambda p: np.minimum(coat(p), shapes["collar"](p))
    for side, tag in ends.items():
        a = np.radians(np.linspace(-14, 194, 19))[::-1] - np.pi / 2 if False else np.radians(np.linspace(8, 172, 17))
        r = 25.6 * big
        local = np.stack([3.6 + 0.0 * a, side * r * 0.80 * np.sin(a) + side * 1.0, r * 1.20 * np.cos(a) - 1.0], axis=1)
        local = np.concatenate([[(4.6, side * 5.8, local[0, 2] + 9.5), (4.2, side * 4.6, local[0, 2] + 4.0)], local])
        kit.tube("hame" + tag, ring(local), (1.15, 1.6), "gear", sides=6, across=(1, 0, 0), carry="root", weather=0.1)
        top = ring(local[:1])[0]
        kit.lathe("knob" + tag, top, unit(ring(local[:1])[0] - ring(local[1:2])[0]), [(-0.4, 1.3), (0.6, 1.7), (1.0, 1.1), (2.2, 2.1), (3.6, 2.2), (4.8, 1.2), (5.0, 0.0)], "brass", sides=8, carry="root", dust=False)
        for i, (z, name) in enumerate(((14, "line"),)):      # The ring the lines run through.
            b = np.linspace(0, 2 * np.pi, 10, endpoint=False)
            at = ring([(6.2, side * 21.6 * big, z)])[0]
            kit.tube(name + "ring" + tag, at + np.stack([0.4 * np.cos(b), 2.3 * np.cos(b), 2.3 * np.sin(b)], axis=1), 0.42, "brass", sides=5, closed=True, across=(1, 0, 0), carry="root", dust=False)
    b1, b2 = ring([(5.4, -5.0, -31.5 * big)])[0], ring([(5.4, 5.0, -31.5 * big)])[0]
    kit.ribbon("hamestrap", np.linspace(b1, b2, 4), np.tile(ring([(1, 0, -0.5)])[0] - np.array(COLLAR), (4, 1)), 2.6, 0.9, lea, back=True, carry="root")
    b1, b2 = ring([(5.4, -5.6, 33.0 * big)])[0], ring([(5.4, 5.6, 33.0 * big)])[0]
    kit.ribbon("hametop", np.linspace(b1, b2, 4), np.tile(ring([(1, 0, 0.3)])[0] - np.array(COLLAR), (4, 1)), 2.2, 0.8, lea, back=True, carry="root")

    # Back pad with its two rings, and the girth under it.
    p, o = loop_on(coat, (14, 0, 122), (0, 1, 0), (0, 0, 1), 25, (-12, 192))
    kit.ribbon("pad", p, o, np.interp(np.linspace(-1, 1, 25), (-1, -0.45, 0, 0.45, 1), (5.0, 7.5, 9.5, 7.5, 5.0)), 1.7, lea, carry="root")
    p, o = loop_on(coat, (14, 0, 122), (0, 1, 0), (0, 0, 1), 19, (190, 350))
    kit.ribbon("belly", p, o, 5.0, 0.8, lea, carry="root")
    crown = skin_at(coat, np.array([[14, 0, 122]]), np.array([[0, 0, 1.0]]))[0]
    for side, tag in ends.items():
        b = np.linspace(0, 2 * np.pi, 10, endpoint=False)
        top = skin_at(coat, np.array([[14, 0, 122]]), np.array([[0, 0.34 * side, 1.0]]))[0]
        kit.tube("terret" + tag, top + (0, 0, 4.4) + np.stack([0 * b, 2.3 * np.cos(b), 2.3 * np.sin(b)], axis=1), 0.42, "brass", sides=5, closed=True, across=(1, 0, 0), carry="root", dust=False)
        # Traces: from the hames, through the pad, past the haunch to the singletree.
        start = ring([(5.5, side * 21.0 * big, -7)])[0]
        path = smooth_path([start, (40, 29.5 * side * big, 120), (14, 29.5 * side * big, 115.5), (-20, 29.0 * side * big, 109), (-55, 30.5 * side * big, 100), (-84, 31.5 * side, 88), (-107, 31.5 * side, 79.0)], 8.0)
        path[1:-2] = lift_clear(coat, 1.0, True)(path[1:-2])
        kit.ribbon("trace" + tag, path, np.tile((0, side, 0.12), (len(path), 1)), 4.4, 0.8, lea, back=True, sink=0.3, carry="root")
        # Lines: bit, hame ring, pad ring. From there the pole's own mesh carries them back.
        at = ring([(6.2, side * 21.6 * big, 14)])[0]
        path = smooth_path([bit * (1, side, 1), (124, 12.5 * side, 164), (106, 18.0 * side, 162), at + (12, 0.6 * side, 5), at, (40, 17 * side, 156), top + (0, 0, 4.4)], 5.0)
        path[2:-2] = lift_clear(hair, 1.8, True)(path[2:-2])
        for _ in range(2):
            path[1:-1] = path[1:-1] * 0.5 + (path[:-2] + path[2:]) * 0.25
        kit.tube("line" + tag, path, (0.95, 0.42), lea, sides=5, across=(0, 0.25, 1), carry="rein", dust=False)
        # Breeching side strap, forward to the pad.
        z = np.linspace(107, 103.5, 8)
        path = skin_at(coat, np.stack([np.linspace(-34, 12, 8), 0 * z, z], axis=1), np.tile((0, side, 0), (8, 1)))
        kit.ribbon("side" + tag, path, np.tile((0, side, -0.1), (8, 1)), 3.0, 0.7, lea, carry="root")
        # Two hip straps down to the breeching.
        for name, x0, x1 in (("hipa", -44, -36), ("hipb", -57, -62)):
            t = np.linspace(0, 1, 11)
            a = np.radians(82 - 92 * t)
            path = skin_at(coat, np.stack([x0 + (x1 - x0) * t, 0 * t, np.full(11, 122.0) - 13 * t], axis=1), np.stack([0 * t, side * np.cos(a), np.sin(a)], axis=1))
            kit.ribbon(name + tag, path, np.stack([0 * t, side * np.cos(a), np.sin(a)], axis=1), 2.6, 0.7, lea, carry="root")
    # The breeching itself, round behind the haunches, clear of the tail.
    p, o = loop_on(coat, (-42, 0, 107), (0, 1, 0), (-1, 0, 0), 29, (-14, 194))
    kit.ribbon("breech", p, o, 6.6, 1.3, lea, back=True, settle=lift_clear(coat, 0.1), carry="root")
    # Along the back to the dock.
    x = np.linspace(9, -69, 14)
    path = skin_at(coat, np.stack([x, 0 * x, np.full(14, 122.0)], axis=1), np.tile((0, 0, 1.0), (14, 1)))
    kit.ribbon("spine", path, np.tile((0, 0, 1.0), (14, 1)), 3.0, 0.8, lea, carry="root")
    kit.box("crossing", skin_at(coat, np.array([[-50, 0, 122.0]]), np.array([[0, 0, 1.0]]))[0] + (0, 0, 0.7), (4.0, 3.4, 0.6), lea, carry="root")
    return kit


def painter(c, shape, face_space):
    rgb = lambda t: np.array(t, dtype=np.float32) / 255.0
    colours = dict(coat=rgb(c["coat"]), eye=rgb((26, 19, 18)), hoof=rgb((82, 72, 62)), mane=rgb(c["points"]), leather=rgb((74, 53, 40)), harness=rgb((40, 33, 31)), blanket=rgb(c.get("blanket", (120, 100, 80))), roll=rgb((112, 116, 110)))
    names = np.array([m for _, _, m in shape.parts])
    table = np.stack([colours[m] for m in names])

    def colour_of(p):
        apart = shape.distances(p); apart[0] += 0.45     # Near an edge, what lies on the coat wins.
        which = np.argmin(apart, axis=0)
        kind = names[which]
        base = table[which].copy()
        coat = kind == "coat"
        points = rgb(c["points"])
        q = face_space(p)
        x, y, z = p.T
        on_head = (x > 98) & (z > 140)
        # The coat's own depth: darker along the back and crest, warmer on the flank, paler at the elbow, flank and belly.
        back = step(134, 150, z + 3 * noise(p, 11.0, 50)) * (np.abs(x) < 80) * step(0.2, 1.0, 1 - np.abs(y) / 26)
        base = np.where(coat[:, None], base * (1 - 0.22 * back)[:, None], base)
        warm = coat * step(-0.1, 0.8, noise(p, (30, 22, 22), 49)) * 0.16
        base += (base * rgb((280, 258, 238)) - base) * warm[:, None]
        # Dark below the knee and on the nose; lighter under the belly and at the flank.
        low = step(70, 45, z + 6 * noise(p, 9.0, 51))
        muzzle = step(41, 53, q[:, 0] + 2.0 * noise(p, 4.0, 52)) * on_head
        base = np.where(coat[:, None], base + (points - base) * (np.maximum(low, muzzle * 0.85) * 0.92)[:, None], base)
        ears = coat * on_head * step(9, 15, q[:, 2]) * 0.6
        base += (points - base) * ears[:, None]
        soft = coat * step(114, 94, z) * step(80, 92, z) * (np.abs(x) < 46) * 0.45
        base += (base * rgb((330, 322, 300)) - base) * soft[:, None]
        # Muscle seen through the coat, as broad strokes that follow the body.
        sheen = coat * (0.08 * noise(p, (17, 12, 15), 53) + 0.06 * noise(p, (6, 4, 7), 54) + 0.03 * noise(p, (3.0, 0.8, 1.2), 55))
        base *= (1 + sheen)[:, None]
        if c.get("dapple"):
            net = np.sqrt(np.clip(np.abs(noise(p, 6.5, 56)) * 1.6, 0, 1))
            place = coat * step(72, 100, z) * (1 - 0.6 * step(126, 150, z)) * np.where(on_head, 0.25, 1.0) * (0.6 + 0.4 * noise(p, 30, 57))
            base *= (1 + (0.30 * net - 0.20) * place)[:, None]
        if c.get("stripe"):                      # A dun's line down the back, and faint bars above the knee.
            line = coat * step(3.2, 1.8, np.abs(y) + 0.6 * noise(p, 4.0, 65)) * (z > 135) * (x < 40)
            bars = coat * step(0.2, 0.7, np.sin(z * 0.9 + 2 * noise(p, 6.0, 66))) * step(62, 68, z) * step(88, 78, z) * 0.35
            base += (points - base) * np.maximum(line * 0.75, bars)[:, None]
        front = coat * on_head * (q[:, 2] > -3.5)
        if c["mark"] in ("star", "blaze"):
            a = np.abs(q[:, 1])
            star = step(3.1, 1.7, np.hypot(a * 1.1, (q[:, 0] - 13) * 0.62) + 0.8 * noise(p, 1.8, 57))
            stripe = step(2.0, 1.0, a + 0.7 * noise(p, 2.8, 58)) * step(8, 12, q[:, 0]) * step(48, 42, q[:, 0])
            white = front * (star if c["mark"] == "star" else np.maximum(star, stripe))
            base += (rgb((214, 206, 194)) - base) * white[:, None] * 0.92
        hair = kind == "mane"
        locks = 0.32 * noise(p, (1.0, 1.4, 13.0), 59) + 0.18 * noise(p, (2.6, 3.0, 20.0), 60)
        base *= (1 + hair * locks)[:, None]
        base += (rgb((112, 92, 80)) - base) * (hair * step(0.45, 0.95, noise(p, (0.9, 2.0, 16.0), 67)) * 0.22)[:, None]
        leather = np.isin(kind, ("leather", "harness"))
        base *= (1 + leather * (0.14 * noise(p, 5.0, 61) + 0.06 * noise(p, 1.2, 62)))[:, None]
        polished = (kind == "leather") * step(150, 158, z) * 0.18
        base += (rgb((146, 112, 86)) - base) * polished[:, None]
        woven = kind == "blanket"
        band = woven * (np.abs(np.mod(x + 31, 12.0) - 6.0) < 1.6) * (np.abs(x + 6) > 15)
        base += (rgb((74, 62, 58)) - base) * (band * 0.75)[:, None]
        base *= (1 + woven * 0.07 * noise(p, (0.7, 0.7, 0.7), 63))[:, None]
        hoof = kind == "hoof"
        base *= (1 + hoof * (0.10 * np.sin(z * 2.6 + noise(p, 3.0, 68)) + 0.12 * step(6.5, 9.5, z)))[:, None]
        dust = np.isin(kind, ("coat", "hoof")) * step(30, 2, z + 5 * noise(p, 6.0, 64)) * 0.40
        base += (rgb((150, 130, 104)) - base) * dust[:, None]
        nostril = coat * np.exp(-(((q[:, 0] - 54.2) / 2.0) ** 2 + ((np.abs(q[:, 1]) - 4.4) / 1.6) ** 2 + ((q[:, 2] + 4.0) / 1.1) ** 2))
        base *= (1 - 0.70 * nostril)[:, None]
        lips = coat * on_head * step(0.42, 0.10, np.abs(q[:, 2] + 9.6 + (54 - q[:, 0]) * 0.07)) * step(43.5, 46.5, q[:, 0])
        base *= (1 - 0.62 * lips)[:, None]
        lid = coat * np.exp(-(((q[:, 0] - 13.7) / 3.4) ** 2 + ((np.abs(q[:, 1]) - 7.2) / 2.4) ** 2 + ((q[:, 2] + 0.6) / 2.6) ** 2))
        base *= (1 - 0.45 * lid)[:, None]
        out = s.shade(shape, p, base, edge=0.12, cool=(0.82, 0.86, 0.98), dark=0.50)
        out = np.where((hoof & (z < 2.0))[:, None], base * 0.92, out)          # The rim and sole take the wall's colour.
        eye = kind == "eye"
        glint = eye & (np.hypot(q[:, 0] - 13.2, q[:, 2] - 0.25) < 0.42)
        return np.clip(np.where(glint[:, None], rgb((222, 224, 226)), out), 0, 1)
    return colour_of


SHARE = 0.80   # Of the texture: the sculpted horse below, its straps above.
MARGIN = 3


def make(name, c):
    began = time.time()
    tell = lambda what: print(f"{what}: {time.time() - began:.0f} s", flush=True)
    s.fresh()
    side = int(os.environ.get("TNWK_TEXTURE", c.get("side", 1024)))
    parts, face_space, from_face, shapes, head = parts_of(c)
    shape = s.Sculpture(parts)
    title = "".join(w.capitalize() for w in (("horse", name[5:]) if name.startswith("horse") else ("team", name[4:])))
    kit = tack_of(c, face_space, from_face, shapes, head)
    kit.layout((0, SHARE), (1, 1 - SHARE), side, 2)
    straps, carry = kit.mesh("tack", called="Straps")
    straps.data.calc_loop_triangles()
    spent = len(straps.data.loop_triangles)
    tell("straps")
    points, triangles = shape.mesh((-106, -44, -1.7), (160, 44, 222), 0.85)
    thing = s.build(name, points, triangles, 15000 - spent)
    s.unwrap(thing, (0, 0), (1, SHARE), 70)
    tell("shape")
    # How open each place is with everything on, straps and all; then paint.
    dark = soften(open_sky_of(thing, straps, 1024), side)
    tell("open")
    body = s.paint_texture(thing, side, painter(c, shape, face_space))
    tack, filled = kit.picture(side, dark)
    top = int(SHARE * side)
    contact = 0.62 + 0.38 * step(0.10, 0.75, dark)
    picture = body * contact[..., None]
    picture[top:] = bleed(tack, filled)[top:]
    paint.save("T_" + title, picture)

    tell("paint")
    p = s.points_of(thing.data)
    d = shape.distances(p) if len(p) < 30000 else None
    what = np.array([m for m, _, _ in shape.parts])[np.argmin(d, axis=0)]
    n = s.spread(lambda q: shape.normal(q, 0.5), p)
    rim = (what == "hooves") & (p[:, 2] < 4)        # Hooves meet the ground square, with no dark line.
    n[rim, 2] = np.maximum(n[rim, 2], 0.12); n /= np.maximum(s.length(n)[:, None], 1e-6)
    thing.data.polygons.foreach_set("use_smooth", np.ones(len(thing.data.polygons), dtype=bool))
    thing.data.normals_split_custom_set_from_vertices(n.tolist())
    material = bpy.data.materials.get("Figure") or bpy.data.materials.new("Figure")
    for each in (thing, straps):
        each.data.materials.clear(); each.data.materials.append(material)
    straps.data.uv_layers[0].name = thing.data.uv_layers[0].name
    s.only(thing); straps.select_set(True); bpy.ops.object.join()

    p = s.points_of(thing.data)
    what = np.concatenate([what, [k or "strap" for k in carry]])
    weights = carried(p, what)
    bones = {"root": ((0, 0, 100), (0, 0, 130), None), "neck": ((62, 0, 132), (100, 0, 200), "root"), "tail": ((-74, 0, 138), (-88, 0, 90), "root")}
    for part, x in (("f", 54.0), ("b", -58.0)):
        for tag, sign in (("l", 1), ("r", -1)):
            bones["hip_" + part + tag] = ((x, 17 * sign, 100), (x, 17 * sign, 60), "root")
            bones["knee_" + part + tag] = ((x, 17 * sign, 52), (x, 17 * sign, 12), "hip_" + part + tag)
    frame = s.rig("SK_" + title, bones, thing, weights)
    thing.data.calc_loop_triangles()
    s.export("SK_" + title, frame, thing)
    print("straps", spent, "triangles; texture", side)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(FILES, f"figure_{title.lower()}.blend"))


def open_sky_of(thing, straps, side):
    """open_sky() for the horse with its straps on: both seen, both baked."""
    both_ = thing.copy(); both_.data = thing.data.copy(); more = straps.copy(); more.data = straps.data.copy()
    for each in (both_, more):
        bpy.context.scene.collection.objects.link(each)
    more.data.uv_layers[0].name = both_.data.uv_layers[0].name
    s.only(both_); more.select_set(True); bpy.ops.object.join()
    grey = open_sky([both_], side, 9.0, 16)
    bpy.data.objects.remove(both_)
    return grey


def carried(p, what):
    """Who carries what: a share for each joint, for each point."""
    x, y, z = p.T
    root = np.isin(what, ("saddle", "blanket", "fenders", "roll", "collar", "root"))
    skin = np.isin(what, ("coat", "hooves", "mane", "eyes", "body", "strap", "rein"))
    neck = step(52, 84, x + (z - 132) * 0.62) * step(116, 140, z + 0.25 * np.clip(x - 60, 0, None))
    neck = np.where(root | (what == "tail") | (what == "body"), 0, neck)
    neck = np.where(what == "rein", step(26, 78, x), np.where(what == "strap", 1.0 * (x > 95), neck))
    weights = {}
    used = np.zeros(len(p), dtype=np.float32)
    for part, at in (("f", 54.0), ("b", -58.0)):
        for tag, sign in (("l", 1), ("r", -1)):
            reach = step(108, 74, z) * step(36, 20, np.abs(x - at)) * step(1.0, 8.0, y * sign)
            reach = np.where(np.isin(what, ("coat", "hooves")), reach, 0)
            shin = step(60, 45, z)
            weights["hip_" + part + tag], weights["knee_" + part + tag] = reach * (1 - shin), reach * shin
            used += reach
    weights["neck"] = neck * np.clip(1 - used, 0, 1)
    weights["tail"] = np.where(what == "tail", step(-74, -80, x), 0) * np.clip(1 - used, 0, 1)
    weights["root"] = np.clip(1 - used - weights["neck"] - weights["tail"], 0, 1)
    return weights


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(HERD)
    for name in wanted:
        make(name, HERD[name])
