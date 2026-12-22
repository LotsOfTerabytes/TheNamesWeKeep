"""Rosa's freight wagon, the Meridian coach, their wheels and pole, and the things carried on them.

blender -b --factory-startup -P art/blender/wagons.py -- [wagon] [coach]     (no names: both)

Space as in sculpt.py: cm, x forward, y to the left, z up. Origins are where the game drives them from
(ATNWKGreyboxWagon): on the ground under the middle of the bed; a wheel's is its hub, with the axle along y.

`Kit` is joinery to sculpt.py's clay: boards, rods, straps, turned and cut-out pieces with crisp edges. Each face has its own
place on the texture, kept by name, so every level of detail reads the same paint. horse.py uses it for harness.
"""
import json
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
from mathutils import Vector
from mathutils.geometry import tessellate_polygon
import paint
import sculpt as s
from sculpt import noise, step

F = np.float32
SIDE = int(os.environ.get("TNWK_TEXTURE", "2048"))


def rgb(*t):
    return np.array(t, dtype=F) / 255.0


def unit(v):
    v = np.asarray(v, dtype=np.float64)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def smooth_path(points, every):
    """A curve through points (Catmull-Rom), with a step about `every` cm long."""
    p = np.asarray(points, dtype=np.float64)
    p = np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]])
    out = []
    for i in range(1, len(p) - 2):
        a, b, c, d = p[i - 1:i + 3]
        for t in np.linspace(0, 1, max(int(np.linalg.norm(c - b) / every), 1), endpoint=False):
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(p[-2])
    return np.array(out)


class Patch:
    """One flat piece of the texture, w by h cm, and the faces that show it: lists of (place, normal, (u, v)); u, v run from 0."""

    def __init__(self, key, w, h, mat, polys, opt):
        self.key, self.w, self.h, self.mat, self.polys, self.opt = key, float(w), float(h), mat, polys, opt


class Kit:
    def __init__(self):
        self.patches = {}   # By name; the first level of detail to use a patch decides what is painted there.
        self.models = {}    # (mesh, level) -> [Patch]
        self.source = {}
        self.now = None

    def model(self, name, level):
        self.at = (name, level)
        self.now = self.models.setdefault(self.at, [])

    def add(self, key, w, h, mat, polys, **opt):
        for i, poly in enumerate(polys):         # Every face looks the way its corners say.
            a, b, c = (np.asarray(poly[k][0], dtype=float) for k in (0, 1, 2))
            if np.cross(b - a, c - a) @ sum(np.asarray(q[1], dtype=float) for q in poly) < 0:
                polys[i] = poly[::-1]
        patch = Patch(key, w, h, mat, polys, opt)
        self.now.append(patch)
        if key not in self.patches:
            self.patches[key] = patch
            self.source[key] = self.at

    # --- pieces ---

    def box(self, key, at, half, mat, turn=None, bevel=0.35, skip=(), **opt):
        """A board. Grain runs along each face's longer way. skip: faces no one sees, such as "-z"."""
        at, half = np.array(at, dtype=float), np.array(half, dtype=float)
        turn = np.eye(3) if turn is None else np.asarray(turn, dtype=float)
        b = min(bevel, half.min() * 0.6)
        faces = {}
        for a in range(3):
            i, j = [k for k in range(3) if k != a]
            u, v = (i, j) if half[i] >= half[j] else (j, i)
            for sign in (1, -1):
                tag = "+-"[sign < 0] + "xyz"[a]
                if tag not in skip:
                    faces[(a, sign)] = (tag, u, v, [])

        def corner(local, face):
            a, sign = face
            _, u, v, _ = faces[face]
            n = turn[:, a] * sign
            return n, (local[u] + half[u], local[v] + half[v])

        def quad(face, points):
            """points: (place on the box, chart place on `face`, the face whose way it looks)."""
            made = []
            for place, chart, look in points:
                _, uv = corner(chart, face)
                made.append((at + turn @ place, turn[:, look[0]] * look[1], uv))
            middle = sum(turn[:, k[0]] * k[1] for k in {p[2] for p in points})
            c = np.cross(made[1][0] - made[0][0], made[2][0] - made[0][0])
            faces[face][3].append(made if c @ middle >= 0 else made[::-1])

        for face in faces:
            a, sign = face
            _, u, v, _ = faces[face]
            pts = []
            for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = np.zeros(3); p[a] = sign * half[a]; p[u] = su * (half[u] - b); p[v] = sv * (half[v] - b)
                pts.append((p, p, face))
            quad(face, pts)
        if b > 0:
            for a1 in range(3):
                for a2 in range(a1 + 1, 3):
                    c = 3 - a1 - a2
                    for s1 in (1, -1):
                        for s2 in (1, -1):
                            f1, f2 = (a1, s1), (a2, s2)
                            if f1 not in faces:
                                f1, f2 = f2, f1
                            if f1 not in faces:
                                continue
                            pts = []
                            for which, sc in ((0, -1), (0, 1), (1, 1), (1, -1)):
                                look = (f1, f2)[which]; other = (f2, f1)[which]
                                p = np.zeros(3); p[look[0]] = look[1] * half[look[0]]; p[other[0]] = other[1] * (half[other[0]] - b); p[c] = sc * (half[c] - b)
                                chart = p.copy()
                                if which:
                                    chart[f2[0]] = f2[1] * half[f2[0]]
                                pts.append((p, chart, look))
                            quad(f1, pts)
            for sx in (1, -1):
                for sy in (1, -1):
                    for sz in (1, -1):
                        trio = [(0, sx), (1, sy), (2, sz)]
                        home = next((f for f in trio if f in faces), None)
                        if home is None:
                            continue
                        pts = []
                        for look in trio:
                            p = np.array([sx, sy, sz]) * (half - b); p[look[0]] = look[1] * half[look[0]]
                            pts.append((p, p, look))
                        quad(home, pts)
        for face, (tag, u, v, polys) in faces.items():
            self.add(key + tag, 2 * half[u], 2 * half[v], mat, polys, **opt)

    def tube(self, key, points, radii, mat, sides=8, across=None, closed=False, caps=True, facet=False, phase=0.0, **opt):
        """A rod through points. radii: one number, one for each point, or pairs (along `across`, square to it)."""
        p = np.asarray(points, dtype=float)
        n = len(p)
        r = np.asarray(radii, dtype=float)
        r = np.broadcast_to(r if r.ndim == 2 else (np.stack([r, r], axis=-1) if r.ndim == 1 and len(r) == n else np.broadcast_to(r, 2)), (n, 2))
        way = unit(np.roll(p, -1, 0) - np.roll(p, 1, 0)) if closed else unit(np.gradient(p, axis=0))
        first = np.array(across if across is not None else ((0, 1, 0) if abs(way[0][1]) < 0.8 else (0, 0, 1)), dtype=float)
        a = []
        for i in range(n):
            first = unit(first - way[i] * (first @ way[i])) if across is None or i == 0 else unit(np.array(across, dtype=float) - way[i] * (np.array(across, dtype=float) @ way[i]))
            a.append(first)
        a = np.array(a); b = np.cross(way, a)
        angle = np.linspace(0, 2 * np.pi, sides + 1) + phase
        co, si = np.cos(angle), np.sin(angle)
        ring = p[:, None] + a[:, None] * (co[None, :, None] * r[:, None, None, 0]) + b[:, None] * (si[None, :, None] * r[:, None, None, 1])
        look = unit(a[:, None] * (co[None, :, None] * r[:, None, None, 1]) + b[:, None] * (si[None, :, None] * r[:, None, None, 0]))
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
        if closed:
            ring, look, run = np.concatenate([ring, ring[:1]]), np.concatenate([look, look[:1]]), np.append(run, run[-1] + np.linalg.norm(p[0] - p[-1]))
        girth = np.pi * (r.max(axis=0).sum())
        v = np.linspace(0, girth, sides + 1)
        polys = []
        for i in range(len(ring) - 1):
            for k in range(sides):
                corners = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)]
                flat = unit(sum(look[c] for c in corners))
                polys.append([(ring[c], flat if facet else look[c], (run[c[0]], v[c[1]])) for c in corners])
        self.add(key, run[-1], girth, mat, polys, round=True, **opt)
        if caps and not closed:
            for end, i, sign in (("<", 0, -1), (">", n - 1, 1)):
                w = 2 * r[i].max()
                if w < 0.5:
                    continue
                face = [(ring[i, k], way[i] * sign, (co[k] * r[i, 0] + w / 2, si[k] * r[i, 1] + w / 2)) for k in range(sides)]
                self.add(key + end, w, w, mat, [face if sign > 0 else face[::-1]], disc=True, **opt)

    def ribbon(self, key, points, outs, width, thick, mat, closed=False, back=False, sink=0.4, settle=None, **opt):
        """A strap: its middle line, the way its face looks, how wide and how thick. settle(p) may lift points clear of what is under."""
        p, o = np.asarray(points, dtype=float), unit(outs)
        way = unit(np.roll(p, -1, 0) - np.roll(p, 1, 0)) if closed else unit(np.gradient(p, axis=0))
        o = unit(o - way * (o * way).sum(axis=1, keepdims=True))
        w = np.cross(way, o)
        wide = np.broadcast_to(np.asarray(width, dtype=float), len(p))[:, None]
        left, right = p - w * wide / 2, p + w * wide / 2
        if settle:
            left, right = settle(left), settle(right)
        rows = np.stack([left - o * sink, left + o * thick, right + o * thick, right - o * sink], axis=1)
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
        if closed:
            rows, o, w, run = np.concatenate([rows, rows[:1]]), np.concatenate([o, o[:1]]), np.concatenate([w, w[:1]]), np.append(run, run[-1] + np.linalg.norm(p[0] - p[-1]))
        side = sink + thick
        v = [0, side, side + wide.max(), 2 * side + wide.max()]
        polys = []
        for i in range(len(rows) - 1):
            for k, looks in ((0, (-w + o * 0.3, -w + o * 0.6)), (1, (o - w * 0.25, o + w * 0.25)), (2, (w + o * 0.6, w + o * 0.3))):
                look = [unit(l) for l in looks]
                polys.append([(rows[i, k], look[0][i], (run[i], v[k])), (rows[i, k + 1], look[1][i], (run[i], v[k + 1])), (rows[i + 1, k + 1], look[1][i + 1], (run[i + 1], v[k + 1])), (rows[i + 1, k], look[0][i + 1], (run[i + 1], v[k]))])
            if back:
                polys.append([(rows[i, 3], -o[i], (run[i], v[3])), (rows[i, 0], -o[i], (run[i], v[3] + wide.max())), (rows[i + 1, 0], -o[i + 1], (run[i + 1], v[3] + wide.max())), (rows[i + 1, 3], -o[i + 1], (run[i + 1], v[3]))])
        self.add(key, run[-1], v[-1] + (wide.max() if back else 0), mat, polys, strap=(side, side + wide.max()), **opt)

    def lathe(self, key, at, axis, profile, mat, sides=16, **opt):
        """Turned on a lathe. profile: (how far along the axis, radius)."""
        at, axis = np.array(at, dtype=float), unit(axis)
        a = unit(np.cross(axis, (0, 0, 1) if abs(axis[2]) < 0.8 else (1, 0, 0))); b = np.cross(axis, a)
        angle = np.linspace(0, 2 * np.pi, sides + 1)
        around = a[None] * np.cos(angle)[:, None] + b[None] * np.sin(angle)[:, None]
        most = max(r for _, r in profile)
        u = np.linspace(0, 2 * np.pi * most, sides + 1)
        run, polys = 0.0, []
        for (t0, r0), (t1, r1) in zip(profile[:-1], profile[1:]):
            far = float(np.hypot(t1 - t0, r1 - r0))
            if far < 1e-6:
                continue
            look = unit(around * (t1 - t0) - axis[None] * (r1 - r0))
            for k in range(sides):
                quad = [(at + axis * t0 + around[k] * r0, look[k], (u[k], run)), (at + axis * t0 + around[k + 1] * r0, look[k + 1], (u[k + 1], run)),
                        (at + axis * t1 + around[k + 1] * r1, look[k + 1], (u[k + 1], run + far)), (at + axis * t1 + around[k] * r1, look[k], (u[k], run + far))]
                if r0 < 1e-3:
                    quad = [quad[0], quad[2], quad[3]]
                elif r1 < 1e-3:
                    quad = quad[:3]
                polys.append(quad)
            run += far
        self.add(key, u[-1], run, mat, polys, turned=True, **opt)

    def sheet(self, key, outline, at, across, up, thick, mat, back=True, rim=True, **opt):
        """A shape cut out of a board. outline: (across, up) points, anticlockwise seen from the front, which looks along across x up."""
        at, across, up = np.array(at, dtype=float), unit(across), unit(up)
        out = np.cross(across, up)
        o = np.array(outline, dtype=float)
        low = o.min(axis=0); size = o.max(axis=0) - low
        front = at + o[:, :1] * across + o[:, 1:] * up + out * thick / 2
        behind = front - out * thick
        cuts = tessellate_polygon([[Vector((x, y, 0)) for x, y in o]])
        for tag, place, sign in (("f", front, 1), ("b", behind, -1)):
            if sign < 0 and not back:
                continue
            polys = []
            for t in cuts:
                tri = [(place[k], out * sign, tuple(o[k] - low)) for k in t]
                c = np.cross(tri[1][0] - tri[0][0], tri[2][0] - tri[0][0]) @ out * sign
                polys.append(tri if c > 0 else tri[::-1])
            self.add(key + tag, size[0], size[1], mat, polys, outline=o - low, **opt)
        if rim:
            polys, run = [], 0.0
            for k in range(len(o)):
                j = (k + 1) % len(o)
                far = float(np.linalg.norm(o[j] - o[k])); d = (o[j] - o[k]) / max(far, 1e-6)
                look = across * d[1] - up * d[0]
                polys.append([(behind[k], look, (run, 0)), (behind[j], look, (run + far, 0)), (front[j], look, (run + far, thick)), (front[k], look, (run, thick))])
                run += far
            self.add(key + "r", run, thick, mat, polys, **opt)

    # --- laying out, meshes, paint ---

    def layout(self, corner=(0.0, 0.0), size=(1.0, 1.0), side=SIDE, pad=3):
        """Gives every patch a place inside one rectangle of the texture, as large as will fit."""
        wide, tall = int(size[0] * side), int(size[1] * side)
        order = sorted(self.patches.values(), key=lambda q: -min(q.w, q.h) * q.opt.get("fine", 1.0))

        def place(dense):
            x = y = shelf = 0
            spots = {}
            for q in order:
                d = dense * q.opt.get("fine", 1.0)
                long_, short = max(q.w, q.h) * d, min(q.w, q.h) * d
                a, b = int(np.ceil(max(long_, 2))) + 2 * pad, int(np.ceil(max(short, 2))) + 2 * pad
                if a > wide:
                    return None
                if x + a > wide:
                    x, y, shelf = 0, y + shelf, 0
                shelf = max(shelf, b)
                if y + shelf > tall:
                    return None
                spots[q.key] = (x, y, a, b)
                x += a
            return spots
        low, high, best = 0.05, 40.0, None
        for _ in range(18):
            mid = (low * high) ** 0.5
            tried = place(mid)
            if tried:
                low, best = mid, tried
            else:
                high = mid
        self.spots = {k: ((x + pad) / side + corner[0], (y + pad) / side + corner[1], (a - 2 * pad) / side, (b - 2 * pad) / side) for k, (x, y, a, b) in best.items()}
        self.dense = low

    def uv(self, patch, u, v):
        home = self.patches[patch.key]
        x, y, a, b = self.spots[patch.key]
        u, v = u / max(patch.w, 1e-6), v / max(patch.h, 1e-6)
        if home.h > home.w:
            u, v = v, u
        return x + u * a, y + v * b

    def mesh(self, name, level=0, called=None):
        """The Blender object. Its `carry` option, if a patch has one, comes back as one value for each point."""
        known, at, looks, faces, uvs, carry = {}, [], [], [], [], []
        for patch in self.models[(name, level)]:
            for poly in patch.polys:
                face = []
                for place, look, (u, v) in poly:
                    key = (*np.round(place, 3), *np.round(look, 2), patch.opt.get("carry"))
                    if key not in known:
                        known[key] = len(at); at.append(place); looks.append(look); carry.append(patch.opt.get("carry"))
                    face.append(known[key]); uvs.append(self.uv(patch, u, v))
                faces.append(face)
        mesh = bpy.data.meshes.new(called or name)
        mesh.from_pydata([tuple(map(float, p)) for p in at], [], faces)
        if len(mesh.polygons) != len(faces):
            raise RuntimeError(f"{name}: faces were dropped")
        mesh.uv_layers.new(name="UV").data.foreach_set("uv", np.array(uvs, dtype=F).ravel())
        mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))
        mesh.normals_split_custom_set_from_vertices(np.array(looks, dtype=F).tolist())
        thing = bpy.data.objects.new(called or name, mesh)
        bpy.context.scene.collection.objects.link(thing)
        return thing, carry

    def picture(self, side=SIDE, dark=None):
        """Paints every patch. dark: how open each texel is (0 to 1), from open_sky(). Returns the picture and where it is painted."""
        out = np.zeros((side, side, 3), dtype=F)
        filled = np.zeros((side, side), dtype=bool)
        for number, patch in enumerate(self.patches.values()):
            seed = (sum(ord(ch) * (i + 7) for i, ch in enumerate(patch.key)) % 997) * 1.0
            x, y, a, b = self.spots[patch.key]
            x0, y0, x1, y1 = (int(round(c * side)) for c in (x, y, x + a, y + b))
            x0, y0, x1, y1 = max(x0 - 1, 0), max(y0 - 1, 0), min(x1 + 1, side), min(y1 + 1, side)
            where = np.zeros((y1 - y0, x1 - x0, 6), dtype=F); hit = np.zeros(where.shape[:2], dtype=bool)
            for poly in patch.polys:
                spot = np.array([self.uv(patch, *c[2]) for c in poly]) * side - (x0, y0)
                data = np.array([np.concatenate([c[0], c[1]]) for c in poly])
                for k in range(1, len(poly) - 1):
                    t = spot[[0, k, k + 1]]; d = data[[0, k, k + 1]]
                    area = (t[1, 0] - t[0, 0]) * (t[2, 1] - t[0, 1]) - (t[1, 1] - t[0, 1]) * (t[2, 0] - t[0, 0])
                    if abs(area) < 1e-6:
                        continue
                    lx, ly = np.maximum(np.floor(t.min(axis=0)).astype(int) - 1, 0); hx, hy = np.minimum(np.ceil(t.max(axis=0)).astype(int) + 2, (hit.shape[1], hit.shape[0]))
                    if hx <= lx or hy <= ly:
                        continue
                    gx, gy = np.meshgrid(np.arange(lx, hx) + 0.5, np.arange(ly, hy) + 0.5)
                    w1 = ((gx - t[0, 0]) * (t[2, 1] - t[0, 1]) - (gy - t[0, 1]) * (t[2, 0] - t[0, 0])) / area
                    w2 = ((t[1, 0] - t[0, 0]) * (gy - t[0, 1]) - (t[1, 1] - t[0, 1]) * (gx - t[0, 0])) / area
                    w0 = 1 - w1 - w2
                    slack = 1.2 / max(np.sqrt(abs(area)), 1.0)
                    inside = (np.minimum(np.minimum(w0, w1), w2) > -slack)
                    here = where[ly:hy, lx:hx]; done = hit[ly:hy, lx:hx]
                    inside &= ~done | (np.minimum(np.minimum(w0, w1), w2) > 0)
                    here[inside] = np.stack([w0, w1, w2], axis=-1)[inside] @ d
                    done[inside] = True
            if not hit.any():
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
            u, v = (gx[hit] / side - x) / a, (gy[hit] / side - y) / b
            if patch.h > patch.w:
                u, v = v, u
            u, v = np.clip(u, 0, 1).astype(F) * patch.w, np.clip(v, 0, 1).astype(F) * patch.h
            open_ = np.full(len(u), 0.85, dtype=F) if dark is None else dark[y0:y1, x0:x1][hit]
            colour = finish(patch, u, v, where[hit][:, :3], unit(where[hit][:, 3:]).astype(F), open_, seed)
            piece = out[y0:y1, x0:x1]; piece[hit] = colour
            filled[y0:y1, x0:x1] |= hit
        return out, filled


def bleed(picture, filled, times=8):
    known = filled.copy()
    for _ in range(times):
        total = np.zeros_like(picture); hits = np.zeros(known.shape, dtype=F)
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            k = np.roll(known, way, axis); total += np.roll(picture, way, axis) * k[..., None]; hits += k
        new = ~known & (hits > 0)
        picture[new] = total[new] / hits[new][:, None]
        known |= new
    picture[~known] = picture[filled].mean(axis=0)
    return picture


def open_sky(things, side=1024, reach=22.0, samples=20):
    """How open each texel is to the air round it, worked out one object at a time (Cycles ambient occlusion)."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"; scene.cycles.samples = samples; scene.cycles.use_denoising = False; scene.cycles.device = "CPU"
    scene.render.threads_mode = "FIXED"; scene.render.threads = int(os.environ.get("TNWK_THREADS", "12"))
    scene.world = scene.world or bpy.data.worlds.new("Sky")
    scene.world.light_settings.distance = reach
    image = bpy.data.images.new("Open", side, side, float_buffer=True); image.colorspace_settings.name = "Non-Color"
    m = bpy.data.materials.new("Open"); m.use_nodes = True
    node = m.node_tree.nodes.new("ShaderNodeTexImage"); node.image = image
    m.node_tree.nodes.active = node; node.select = True
    everything = list(scene.collection.objects)
    for thing in things:
        for other in everything:
            other.hide_render = other is not thing
        old = list(thing.data.materials)
        thing.data.materials.clear(); thing.data.materials.append(m)
        s.only(thing)
        bpy.ops.object.bake(type="AO", margin=3, use_clear=False)
        thing.data.materials.clear()
        for o in old:
            thing.data.materials.append(o)
    for other in everything:
        other.hide_render = False
    pixels = np.empty(side * side * 4, dtype=F); image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(side, side, 4)[:, :, 0]


def soften(grey, side):
    """Takes the grain out of open_sky() and brings it to the texture's size."""
    calm = paint.blur(grey, 1.1)
    times = side // len(grey)
    if times > 1:
        calm = paint.blur(np.repeat(np.repeat(calm, times, 0), times, 1), times * 0.6)
    return np.clip(calm, 0, 1)


# --- what things are made of -------------------------------------------------------------------------------------------------

OCHRE, INK, GILT, OXBLOOD = rgb(185, 137, 59), rgb(31, 42, 56), rgb(184, 146, 58), rgb(106, 44, 36)
WOODS = {  # Colour, how strong the grain, how much the edges wear pale.
    "board": (rgb(118, 99, 78), 0.20, 0.42), "deck": (rgb(104, 91, 76), 0.24, 0.30), "stake": (rgb(84, 69, 55), 0.16, 0.45),
    "gear": (rgb(68, 55, 46), 0.13, 0.40), "seat": (rgb(126, 105, 80), 0.16, 0.45), "tread": (rgb(106, 90, 72), 0.20, 0.55)}
PLAIN = {"iron": rgb(62, 60, 60), "steel": rgb(112, 110, 106), "brass": rgb(132, 112, 72), "leather": rgb(76, 55, 42), "harness": rgb(40, 33, 31), "oxblood": rgb(80, 42, 35),
         "canvas": rgb(158, 148, 126), "rope": rgb(138, 122, 96), "sack": rgb(204, 190, 160), "ink": rgb(27, 34, 44), "inkdeep": rgb(23, 28, 36), "curtain": rgb(50, 44, 42), "glass": rgb(146, 160, 160),
         "gilt": GILT, "roof": rgb(40, 42, 46), "mohair": rgb(132, 112, 86), "void": rgb(20, 22, 27), "paper": rgb(196, 172, 128)}


def finish(patch, u, v, p, n, open_, seed):
    """The painter's hand on one patch: its own colour, grain, worn edges, dirt, then light and shade."""
    mat, opt = patch.mat, patch.opt
    hu, hv = patch.w, patch.h
    if opt.get("outline") is not None:
        o = opt["outline"]; edge = np.full(len(u), 1e3, dtype=F)
        for k in range(len(o)):
            a, b = o[k], o[(k + 1) % len(o)]
            d = b - a; t = np.clip(((u - a[0]) * d[0] + (v - a[1]) * d[1]) / max(d @ d, 1e-6), 0, 1)
            edge = np.minimum(edge, np.hypot(u - a[0] - d[0] * t, v - a[1] - d[1] * t))
    elif opt.get("strap"):
        a, b = opt["strap"]; edge = np.minimum(np.abs(v - a), np.abs(b - v))
    elif opt.get("round") or opt.get("turned"):
        edge = np.minimum(u, hu - u) if opt.get("round") else np.minimum(v, hv - v)
    elif opt.get("disc"):
        edge = np.maximum(hu / 2 - np.hypot(u - hu / 2, v - hv / 2), 0)
    else:
        edge = np.minimum(np.minimum(u, hu - u), np.minimum(v, hv - v))
    long_, cross = (u, v) if hu >= hv else (v, u)
    if opt.get("grain") == "across":
        long_, cross = cross, long_
    g = np.stack([long_, cross, np.full_like(u, seed)], axis=-1)
    rough = noise(p, 3.2, 3) * 0.6 + noise(p, 1.1, 4) * 0.4      # Breaks up every edge, so wear never looks ruled.
    wash = noise(p, (24, 18, 14), 5) * 0.6 + noise(p, 8.0, 6) * 0.4
    if mat in WOODS:
        base, grain, wear = WOODS[mat]
        streak = noise(g, (34.0, 0.9, 1.0), 7) * 0.55 + noise(g, (16.0, 2.6, 1.0), 8) * 0.45
        own = 1 + 0.13 * np.sin(seed * 1.7) + 0.08 * wash
        colour = base * (own * (1 + grain * streak))[:, None]
        grey = np.clip(0.30 + 0.30 * wash + 0.10 * np.sin(seed), 0, 0.6) * opt.get("weather", 1.0)      # Sun-silvered.
        colour += (colour.mean(axis=1, keepdims=True) * rgb(262, 255, 240) - colour) * grey[:, None] * 0.7
        crack = step(0.60, 0.86, noise(g, (22.0, 0.55, 1.0), 9)) * 0.42
        colour *= (1 - crack)[:, None]
        if opt.get("trim") == "ochre":                                          # Old paint, gone at the edges and where hands go.
            left = step(0.35, -0.15, rough * 0.8 + 0.55 * noise(g, (12, 2.5, 1), 10) - np.clip(edge - 0.3, 0, 1.4) * 0.45)
            colour += (OCHRE * (0.92 + 0.10 * streak)[:, None] * rgb(246, 246, 250) - colour) * (left * 0.74)[:, None]
        pale = step(0.55, 0.05, edge + 0.32 * rough) * wear
        colour += (np.minimum(base * 1.55, 0.86) - colour) * pale[:, None]
        for x, y in opt.get("nails", ()):
            r = np.hypot(u - x, v - y)
            colour *= (1 - 0.72 * step(0.75, 0.45, r))[:, None]
            colour *= (1 - 0.16 * step(5.0, 0.0, np.abs(cross - (y if hu >= hv else x))) * (r < 5))[:, None]
    else:
        base = PLAIN[mat]
        colour = np.repeat(base[None], len(u), 0) * (1 + 0.10 * wash)[:, None]
        if mat in ("ink", "inkdeep"):
            sheen = noise(g, (40, 7, 1.0), 11)
            colour *= (1 + 0.07 * sheen)[:, None]
            colour += (colour * 1.7 + rgb(14, 15, 16) - colour) * (step(0.45, 0.08, edge + 0.2 * rough) * 0.55)[:, None]
            line = opt.get("line")
            if line:                                                              # Thin gilt lines, a hand's breadth in from the edge.
                wide = opt.get("line_wide", 0.42)
                at = np.abs(edge - line)
                hand = 0.04 * noise(p, 6.0, 12)
                gilt = step(wide + 0.16, wide - 0.10, at + hand)
                colour += (GILT * (0.95 + 0.16 * noise(p, 5.0, 13))[:, None] - colour) * gilt[:, None] * 0.95
            if opt.get("mark"):                                                  # Meridian's mark: a circle crossed by one upright line.
                x, y, r = opt["mark"]
                ring = np.abs(np.hypot(u - x, v - y) - r) - 0.62
                bar = np.maximum(np.abs(v - y) - 0.55, np.abs(u - x) - r * 1.42)     # A door's chart runs up along u.
                gilt = step(0.20, -0.12, np.minimum(ring, bar))
                colour += (GILT * (1.0 + 0.14 * noise(p, 4.0, 14))[:, None] - colour) * gilt[:, None]
        elif mat in ("iron", "steel"):
            colour *= (1 + 0.12 * noise(p, 2.0, 15))[:, None]
            rust = step(0.15, 0.75, noise(p, 5.0, 16)) * (0.30 if mat == "iron" else 0.14)
            colour += (rgb(104, 72, 52) - colour) * rust[:, None]
            colour += (rgb(150, 146, 140) - colour) * (step(0.40, 0.05, edge + 0.22 * rough) * 0.55)[:, None]
            for x, y in opt.get("nails", ()):
                r = np.hypot(u - x, v - y)
                colour *= (1 - 0.35 * step(1.25, 0.85, r) + 0.75 * step(0.8, 0.3, np.hypot(u - x + 0.12, v - y - 0.12)))[:, None]
        elif mat in ("leather", "harness", "oxblood", "curtain"):
            colour *= (1 + 0.10 * noise(p, 4.0, 17) + 0.05 * noise(p, 1.0, 18))[:, None]
            pale = step(0.55, 0.10, edge + 0.20 * rough) * (0.42 if mat != "curtain" else 0.2)
            colour += (np.minimum(base * 1.5 + 0.06, 0.8) - colour) * pale[:, None]
            if opt.get("strap") and hu > 12:
                stitch = step(0.16, 0.04, np.abs(edge - 0.85)) * (np.mod(long_, 1.1) < 0.7)
                colour += (rgb(172, 146, 110) - colour) * (stitch * 0.30)[:, None]
        elif mat in ("canvas", "sack"):
            weave = noise(g, (0.8, 0.8, 1.0), 19) * 0.035 + noise(p, (9, 7, 7), 20) * 0.08
            colour *= (1 + weave)[:, None]
            colour += (colour * rgb(196, 178, 150) - colour) * (step(0.0, 0.8, noise(p, 13.0, 21)) * 0.5)[:, None]
        elif mat == "rope":
            colour *= (0.90 + 0.20 * np.sin((long_ + cross * 1.2) * 3.0))[:, None]
        elif mat == "mohair":
            colour *= (0.92 + 0.12 * np.sin(cross * 4.2))[:, None]
            colour += (rgb(84, 70, 60) - colour) * (step(1.3, 0.9, np.abs(edge - 1.6)) * 0.35)[:, None]
        elif mat in ("brass", "gilt"):
            colour *= (1 + 0.10 * noise(p, 2.5, 22))[:, None]
            colour += (rgb(236, 208, 140) - colour) * (step(0.4, 0.05, edge) * 0.4)[:, None]
        elif mat == "glass":
            colour *= (0.55 + 0.5 * step(0.0, 0.9, 0.5 + 0.35 * np.sin((u + v * 0.5) * 0.45 + 0.6)))[:, None]        # One soft slant of sky.
        elif mat == "roof":
            colour *= (1 + 0.08 * noise(p, (30, 6, 6), 23))[:, None]
    if opt.get("rows"):                                                            # Boards drawn on a far-off panel.
        gap = np.mod((v if opt.get("rows_along", "u") == "u" else u) + 0.5 * opt["rows"], opt["rows"]) - 0.5 * opt["rows"]
        colour *= (1 - 0.55 * step(0.9, 0.3, np.abs(gap)))[:, None]
    if opt.get("post"):
        colour = opt["post"](colour, u, v, p)
    # Road dust from below, more on the flat tops down there.
    clean = opt.get("clean", 1.0)
    dust = step(76, 18, p[:, 2] + 9 * noise(p, 11.0, 24)) * 0.34 * clean if opt.get("dust", True) else 0
    colour = colour + (rgb(158, 138, 110) - colour) * np.broadcast_to(np.asarray(dust, dtype=F), len(u))[:, None]
    # Light and shade: warm where it is open to the sky, cool and never black in the corners.
    up = n[:, 2] * 0.5 + 0.5 if not opt.get("spin") else np.full(len(u), 0.55, dtype=F)
    lit = 0.40 + 0.60 * step(0.05, 0.92, open_)
    cool, warm = np.array((0.82, 0.88, 1.0), dtype=F), np.array((1.05, 1.01, 0.94), dtype=F)
    tint = cool + (warm - cool) * step(0.10, 0.85, 0.5 * up + 0.5 * open_)[:, None]
    return np.clip(colour * lit[:, None] * tint * (0.86 + 0.20 * up)[:, None], 0, 1)


# --- the vehicles --------------------------------------------------------------------------------------------------------------

RIGHT = -1      # The figure's right is y below zero here.
RAIL = (172.0, 130.5)   # The dash rail both vehicles share, ahead and up: the lines are hitched over it.


def running_gear(k, n, lod, wood, metal, dusty=1.0):
    """Axles, bolsters, reach, fifth wheel and brake, the same under both."""
    b = 0.5 if lod == 0 else 0
    for x, e in ((-95, "r"), (95, "f")):
        k.box(f"{n}/axle{e}", (x, 0, 52), (5, 65, 5.2), wood, bevel=b, clean=dusty)
        if lod < 2:
            k.box(f"{n}/bolster{e}", (x, 0, 61.6), (5.6, 56, 4.4), wood, bevel=b, clean=dusty)
            for y in (-46, 46):
                k.box(f"{n}/clip{e}{y}", (x, y, 57), (6.3, 1.6, 10.6), metal, bevel=0.25 if lod == 0 else 0, skip=("-z",))
    k.box(f"{n}/reach", (0, 0, 52), (91, 3.6, 4), wood, bevel=b, clean=dusty)
    if lod < 2:
        for x, e in ((-95, "r"), (95, "f")):
            for y in (-1, 1):
                k.tube(f"{n}/hound{e}{y}", [(x * 0.42, 3 * y, 52), (x, 30 * y, 54)], 2.6, wood, sides=4, facet=True, phase=np.pi / 4, clean=dusty)
        k.box(f"{n}/beam", (-37, 0, 60), (2.6, 71, 3.0), wood, bevel=b, clean=dusty)
        for y in (-74, 74):
            k.box(f"{n}/shoe{y}", (-40.6, y, 58), (2.3, 4.0, 7), wood, bevel=b, clean=dusty)
        k.tube(f"{n}/rod", [(-36, -52, 61), (127, -56, 63)], 0.8, metal, sides=5 if lod == 0 else 3)
        k.tube(f"{n}/shaft", [(127, -54, 63), (127, -69, 63)], 1.1, metal, sides=6 if lod == 0 else 3)
        k.tube(f"{n}/lever", [(127, -69, 60), (126, -69.4, 92), (121, -69.6, 128), (117, -69.8, 158)], [(0.8, 1.9), (0.8, 1.8), (0.7, 1.5), (0.8, 1.0)], metal, sides=6 if lod == 0 else 4, across=(0, 1, 0))
    if lod == 0:
        a = np.linspace(0, 2 * np.pi, 20, endpoint=False)
        k.tube(f"{n}/fifth", np.stack([95 + 21 * np.cos(a), 21 * np.sin(a), np.full(20, 57.3)], axis=1), (1.8, 0.8), metal, sides=4, closed=True, across=(0, 0, 1), facet=True)
        k.lathe(f"{n}/grip", (117, -69.8, 157), (-0.12, 0, 1), [(0, 1.0), (1, 1.5), (7, 1.6), (9, 1.2), (9.6, 0)], "gear", sides=8, dust=False)
        a = np.radians(np.linspace(62, 112, 9))
        k.tube(f"{n}/ratchet", np.stack([127 + 62 * np.cos(a), np.full(9, -67.4), 62 + 62 * np.sin(a)], axis=1), (0.5, 1.3), metal, sides=4, across=(0, 1, 0), facet=True)


def dash_rail(k, n, lod, metal, foot):
    if lod < 2:
        k.tube(f"{n}/rail", [(RAIL[0], -48, RAIL[1]), (RAIL[0], 48, RAIL[1])], 1.1, metal, sides=6 if lod == 0 else 4, dust=False)
        for y in (-47, 0, 47):
            k.tube(f"{n}/railpost{y}", [(foot[0], y, foot[1]), (RAIL[0], y, RAIL[1])], 0.8, metal, sides=5 if lod == 0 else 3, dust=False)


def wagon_body(k, lod):
    """Rosa's freight wagon, 1903: hard used and well kept."""
    n = "wagon"; k.model("SM_WagonBody", lod)
    b, small = (0.5, 0.25) if lod == 0 else (0, 0)
    running_gear(k, n, lod, "gear", "iron")
    if lod == 2:
        k.box(n + "/far/bed", (0, 0, 78), (140, 60, 7), "deck", bevel=0, rows=17, fine=0.4)
        for y in (-1, 1):
            k.box(f"{n}/far/side{y}", (0, 62 * y, 106), (140, 2.6, 21.6), "board", bevel=0, rows=14.2, fine=0.5, skip=("-z",))
        k.box(n + "/far/tail", (-139.5, 0, 106), (2, 60, 21), "board", bevel=0, rows=14, fine=0.5, skip=("-z",))
        k.box(n + "/far/front", (138.5, 0, 99), (1.6, 60, 14), "board", bevel=0, rows=14, fine=0.5, skip=("-z",))
        k.box(n + "/far/load", (4, 0, 101), (56, 52, 16), "canvas", bevel=0, fine=0.5, skip=("-z",))
        k.box(n + "/far/seat", (105, 0, 147), (17, 58, 3), "seat", bevel=0, fine=0.5)
        k.box(n + "/far/riser", (105, 0, 136), (13, 50, 8), "void", bevel=0, fine=0.3, skip=("-z", "+z"))
        k.box(n + "/far/back", (83.5, 0, 160), (1.4, 58, 6), "seat", bevel=0, fine=0.5)
        k.box(n + "/far/foot", (147, 0, 108.7), (16, 56, 1.4), "tread", bevel=0, fine=0.5)
        k.box(n + "/far/toe", (167.6, 0, 116), (8, 56, 1.2), "tread", turn=s.turn_y(-55), bevel=0, fine=0.5)
        k.box(n + "/far/tools", (0, 70.6, 86), (22, 7, 10.5), "board", bevel=0, fine=0.5)
        for y in (-1, 1):
            for x in (-128, -66, 66, 128):
                k.box(f"{n}/far/stake{x}{y}", (x, 65.6 * y, 99), (2.6, 1.4, 30), "stake", bevel=0, fine=0.4, skip=("-z", "+y" if y < 0 else "-y"))
        return
    for y in (-38, 38):
        k.box(f"{n}/sill{y}", (0, y, 70.4), (138, 4, 4.4), "gear", bevel=b)
    for x in (-120, -60, 0, 60, 120):
        k.box(f"{n}/cross{x}", (x, 0, 78), (4, 59.5, 3.1), "gear", bevel=b, skip=("+z",))
    for i in range(7):
        k.box(f"{n}/deck{i}", (0, -51.6 + 17.2 * i, 83), (139.5, 8.35, 2), "deck", bevel=b, skip=() if lod == 0 else ("-z",))
    stakes = (-128, -66, 0, 66, 128)
    for side in (-1, 1):
        for i in range(3):
            nails = [(x + 139.5 + d, 6.7 + e) for x in stakes for d, e in ((-1.4, 3.4), (1.4, -3.4))]
            k.box(f"{n}/side{side}{i}", (0, 60.7 * side, 92 + 14.1 * i), (139.5, 1.4, 6.75), "board", bevel=b, nails=nails)
        k.box(f"{n}/bead{side}", (0, 62.7 * side, 113.2), (139.0, 0.7, 1.5), "stake", bevel=small, trim="ochre", skip=("+y" if side < 0 else "-y",))
        k.box(f"{n}/cap{side}", (0, 60.7 * side, 127.4), (139.6, 1.8, 0.4), "iron", bevel=small)
        for x in stakes:
            k.box(f"{n}/stake{x}{side}", (x, 64.9 * side, 100), (2.7, 1.8, 29.5), "stake", bevel=b, trim=None)
            k.box(f"{n}/pocket{x}{side}", (x, 65.0 * side, 77.6), (3.7, 2.5, 3.4), "iron", bevel=small, nails=[(1.0, 3.4), (6.4, 3.4)])
        for e in (-1, 1):
            for z in (92, 120):
                k.box(f"{n}/corner{side}{e}{z}", (128.6 * e, 62.35 * side, z), (10.8, 0.4, 1.9), "iron", bevel=small, nails=[(2.5, 1.9), (19, 1.9)], skip=("+y" if side < 0 else "-y",))
                k.box(f"{n}/wrap{side}{e}{z}", ((141.0 if e < 0 else 140.4) * e, 53.0 * side, z if e < 0 or z < 100 else 106), (0.4, 9.6, 1.9), "iron", bevel=small, nails=[(2.5, 1.9), (13, 1.9)], skip=("+x" if e < 0 else "-x",))
    for i in range(3):
        k.box(f"{n}/tail{i}", (-139.4, 0, 92 + 14.1 * i), (1.3, 59.2, 6.75), "board", bevel=b)
    for i in range(2):
        k.box(f"{n}/front{i}", (138.6, 0, 92 + 14.1 * i), (1.3, 59.2, 6.75), "board", bevel=b)
    for y in (-34, 0, 34):
        k.box(f"{n}/batten{y}", (-141.6, y, 105), (1.0, 3.0, 20), "stake", bevel=b, skip=("+x",))
        k.box(f"{n}/hinge{y}", (-142.8, y, 91), (0.35, 1.8, 8), "iron", bevel=small, nails=[(3, 1.8), (13, 1.8)], skip=("+x",))
    # Seat on its springs, over two risers.
    for x in (91, 119):
        k.box(f"{n}/riser{x}", (x, 0, 129.4), (3.2, 61, 1.7), "stake", bevel=b)
    for y in (-46, 46):
        for name, sign in (("low", -1), ("high", 1)):
            x = np.linspace(-15.5, 15.5, 9 if lod == 0 else 5)
            k.tube(f"{n}/spring{name}{y}", np.stack([105 + x, np.full(len(x), float(y)), 137.8 + sign * 6.2 * (1 - (x / 15.5) ** 2)], axis=1), (2.0, 0.55), "steel", sides=4, across=(0, 1, 0), facet=True, dust=False)
        k.box(f"{n}/seatiron{y}", (105, y, 145.4), (17, 2.2, 0.7), "iron", bevel=small)
        k.tube(f"{n}/arm{y}", [(87, y * 1.2, 146), (84.5, y * 1.2, 154), (82, y * 1.2, 167)], (1.6, 0.6), "iron", sides=4, across=(0, 1, 0), facet=True, dust=False)
    for i, x in enumerate((96.5, 113.6)):
        k.box(f"{n}/seat{i}", (x, 0, 148.1), (8.3, 58, 1.9), "seat", bevel=0.8 if lod == 0 else 0, weather=0.6)
    k.box(f"{n}/back", (84.2, 0, 161.5), (1.3, 58, 5.2), "seat", turn=s.turn_y(-9), bevel=0.7 if lod == 0 else 0, weather=0.6)
    # Where the feet go.
    for i, x in enumerate((138.4, 154.0)):
        k.box(f"{n}/foot{i}", (x, 0, 108.7), (7.5, 56, 1.3), "tread", bevel=b)
    k.box(f"{n}/toe", (167.6, 0, 116.2), (8.2, 56, 1.2), "tread", turn=s.turn_y(-55), bevel=b)
    for y in (-44, 44):
        k.tube(f"{n}/footiron{y}", [(139.5, y, 88), (150, y, 97), (162, y, 107)], (1.5, 0.6), "iron", sides=4, across=(0, 1, 0), facet=True)
    dash_rail(k, n, lod, "iron", (166, 112))
    # The tool box on the near side.
    k.box(f"{n}/toolbox", (0, 71, 85), (21, 7, 9), "board", bevel=b, weather=0.5)
    k.box(f"{n}/toollid", (0, 71.2, 95), (22, 7.8, 1.1), "board", bevel=b, trim="ochre")
    k.box(f"{n}/hasp", (0, 78.4, 91), (1.4, 0.4, 3.6), "iron", bevel=0, skip=("-y",))
    # Today's load, packed below the top board: two crates forward, the rest under canvas. The back third is left clear.
    k.box(f"{n}/crateA", (45, -29, 98.8), (21, 25, 13.8), "seat", bevel=b, rows=9.2, skip=("-z",))
    k.box(f"{n}/crateB", (45, 27, 96.5), (21, 27, 11.5), "board", bevel=b, rows=7.7, skip=("-z",))
    for name, y, h in (("A", -29, 113.4), ("B", 27, 108.8)):
        for x in (29, 61):
            k.box(f"{n}/slat{name}{x}", (x, y, h), (2.6, 24, 0.8), "stake", bevel=small, skip=("-z",))
    k.box(f"{n}/tarp", (-14, 0, 101), (34, 53, 16.2), "canvas", bevel=5.5 if lod == 0 else 3, skip=("-z",))
    if lod == 0:
        for x in (-32, 4):
            path = [(x, -54, 86), (x, -53.4, 110), (x, -48, 117.4), (x, 0, 117.6), (x, 48, 117.4), (x, 53.4, 110), (x, 54, 86)]
            k.tube(f"{n}/lash{x}", path, 0.8, "rope", sides=5, dust=False)
        k.tube(f"{n}/lashlong", [(-48.6, 8, 88), (-48.4, 8, 110), (-43, 8, 117.7), (-14, 8, 118.2), (15, 8, 117.7), (20.4, 8, 110), (20.6, 8, 88)], 0.8, "rope", sides=5, dust=False)
        for side in (-1, 1):
            t = np.linspace(0, 1, 7)
            k.tube(f"{n}/chain{side}", np.stack([-142.4 + 13 * t, (50 + 15.6 * t) * side, 121 - 7 * np.sin(np.pi * t)], axis=1), 0.7, "iron", sides=4, dust=False)
    # Her tool roll, strapped on top.
    k.tube(f"{n}/roll", [(-14, y, 121.6) for y in (-23, -21, 21, 23)], [2.6, 4.3, 4.3, 2.6], "oxblood", sides=10 if lod == 0 else 6, dust=False)
    if lod == 0:
        a = np.linspace(0, 2 * np.pi, 12, endpoint=False)
        for y in (-12, 12):
            k.ribbon(f"{n}/rollstrap{y}", np.stack([-14 + 4.5 * np.cos(a), np.full(12, float(y)), 121.6 + 4.5 * np.sin(a)], axis=1), np.stack([np.cos(a), 0 * a, np.sin(a)], axis=1), 2.0, 0.4, "leather", closed=True, dust=False)


def coach_body(k, lod):
    """The Meridian company's pay coach: a light mud wagon, clean and dear."""
    n = "coach"; k.model("SM_CoachBody", lod)
    b, small = (0.7, 0.3) if lod == 0 else (0, 0)
    tidy = dict(clean=0.55)
    running_gear(k, n, lod, "inkdeep", "iron", 0.6)
    shell = [(-116, 104), (-113, 94), (-104, 87), (-86, 83), (-28, 81), (30, 83), (46, 88), (54, 97), (56, 110), (56, 204), (-116, 204)]
    k.sheet(n + "/shell", shell, (0, 0, 0), (1, 0, 0), (0, 0, 1), 116, "ink", line=3.4, **tidy)
    k.box(n + "/roof", (-30, 0, 207), (95, 63, 2.6), "roof", bevel=1.4 if lod == 0 else 0, dust=False)
    boot = [(-116, 86), (-133, 90), (-141, 101), (-141, 120), (-134, 137), (-116, 143)]
    k.sheet(n + "/boot", boot, (0, 0, 0), (1, 0, 0), (0, 0, 1), 104, "harness", **tidy)
    box_ = [(56, 88), (112, 88), (124, 96), (128, 108), (124, 146), (56, 146)]
    k.sheet(n + "/box", box_, (0, 0, 0), (1, 0, 0), (0, 0, 1), 104, "ink", line=3.0, **tidy)
    k.box(n + "/cushion", (105, 0, 155.6), (17.5, 56, 4.4), "harness", bevel=2.0 if lod == 0 else 0, dust=False)
    k.box(n + "/seatbox", (105, 0, 148.6), (15, 53, 3), "ink", bevel=small, skip=("-z", "+z"), dust=False)
    k.box(n + "/foot", (145, 0, 118.7), (19, 51, 1.3), "inkdeep", bevel=small, dust=False)
    k.box(n + "/toe", (167.5, 0, 124.6), (6.6, 51, 1.1), "ink", turn=s.turn_y(-58), bevel=small, dust=False)
    windows = ((-86, 20), (-28, 17), (29, 18))
    for side in (-1, 1):
        inner = "+y" if side < 0 else "-y"
        k.box(f"{n}/door{side}", (-28, 59.0 * side, 142.5), (24, 1.1, 57), "ink", bevel=small, line=2.6, mark=(26, 24, 8.5), skip=(inner,), **tidy)
        for i, (x, half) in enumerate(windows):
            out = 60.6 if i == 1 else 58.7
            k.box(f"{n}/void{side}{i}", (x, out * side, 171), (half, 0.5, 20), "void", bevel=0, skip=(inner,), dust=False)
            k.box(f"{n}/curtain{side}{i}", (x, (out + 0.8) * side, 180), (half - 0.6, 0.8, 11), "curtain", bevel=small, skip=(inner,), dust=False)
            if lod < 2:
                k.tube(f"{n}/furl{side}{i}", [(x - half + 0.8, (out + 1.5) * side, 168.4), (x + half - 0.8, (out + 1.5) * side, 168.4)], 1.9, "curtain", sides=7 if lod == 0 else 4, dust=False)
                for name, at, size in (("l", (x - half, 171), (1.3, 21.3)), ("r", (x + half, 171), (1.3, 21.3)), ("t", (x, 191), (half + 1.3, 1.3)), ("b", (x, 151), (half + 1.3, 1.3))):
                    k.box(f"{n}/frame{side}{i}{name}", (at[0], (out + 1.0) * side, at[1]), (size[0], 1.4, size[1]), "ink", bevel=small, line=1.3, line_wide=0.3, skip=(inner,), dust=False)
            if lod == 0:
                for d in (-0.5, 0.5):
                    k.box(f"{n}/tab{side}{i}{d}", (x + half * d, (out + 3.3) * side, 173), (0.9, 0.3, 7), "leather", bevel=0, skip=(inner,), dust=False)
        if lod < 2:
            for x0, x1 in ((-115, -53), (-3, 55)):
                k.box(f"{n}/belt{side}{x0}", ((x0 + x1) / 2, 59.1 * side, 145.4), ((x1 - x0) / 2, 0.9, 1.5), "ink", bevel=small, skip=(inner,), **tidy)
                k.box(f"{n}/bead{side}{x0}", ((x0 + x1) / 2, 60.1 * side, 145.4), ((x1 - x0) / 2, 0.4, 0.45), "gilt", bevel=0, skip=(inner,), dust=False)
            # Lamp, step, door handle.
            k.box(f"{n}/lampback{side}", (63, 57 * side, 160), (3, 6, 1.2), "iron", bevel=0, dust=False)
            k.box(f"{n}/lamp{side}", (63, 65 * side, 160), (4.4, 4.4, 6.4), "glass", bevel=small, dust=False)
            for name, z, half in (("low", 153, 1.2), ("high", 167, 1.4)):
                k.box(f"{n}/lamp{name}{side}", (63, 65 * side, z), (5.3, 5.3, half), "brass", bevel=small, dust=False)
            k.lathe(f"{n}/chimney{side}", (63, 65 * side, 168), (0, 0, 1), [(0, 3.4), (3.0, 1.7), (5.0, 1.7), (5.6, 2.5), (6.6, 0)], "brass", sides=8 if lod == 0 else 5, dust=False)
            k.box(f"{n}/step{side}", (-28, 67 * side, 62), (11, 5.6, 0.8), "iron", bevel=small)
            for x in (-37, -19):
                k.tube(f"{n}/hang{side}{x}", [(x, 57 * side, 85), (x, 67 * side, 76), (x, 67 * side, 62)], 0.8, "iron", sides=4)
        if lod == 0:
            k.tube(f"{n}/handle{side}", [(-9, 60.4 * side, 136), (-9, 62.2 * side, 137), (-9, 62.2 * side, 142), (-9, 60.4 * side, 143)], 0.55, "brass", sides=5, dust=False)
        # The leather springs she hangs on.
        x = np.array([-117, -108, -60, 0, 60, 106, 115]) if lod == 0 else np.array([-117, 0, 115])
        z = np.array([85, 79.5, 77.6, 77.0, 77.6, 79.5, 85]) if lod == 0 else np.array([83, 77, 83])
        if lod < 2:
            k.ribbon(f"{n}/brace{side}", np.stack([x, np.full(len(x), 46.0 * side), z], axis=1), np.tile((0, 0, 1.0), (len(x), 1)), 7.5, 1.4, "harness", back=True, sink=1.0, **tidy)
            for e in (-1, 1):
                k.tube(f"{n}/stand{side}{e}", [(95 * e, 46 * side, 60), (107 * e, 46 * side, 72), (115 * e, 46 * side, 86)], (2.6, 1.1), "iron", sides=4, across=(0, 1, 0), facet=True)
        # Seat rail.
        k.tube(f"{n}/seatrail{side}", [(120, 54.5 * side, 152), (114, 55.5 * side, 166), (96, 55.5 * side, 171), (88, 50 * side, 174), (87, 0, 175)], 0.9, "iron", sides=6 if lod == 0 else 3, dust=False)
    dash_rail(k, n, lod, "iron", (163, 119))
    if lod < 2:
        for y in (-32, 32):
            k.box(f"{n}/bootstrap{y}", (-141.6, y, 111), (0.5, 2.0, 15), "leather", bevel=0, skip=("+x",), dust=False)
            k.box(f"{n}/buckle{y}", (-142.3, y, 106), (0.4, 2.9, 2.4), "brass", bevel=0, skip=("+x",), dust=False)
        # Roof rail.
        c = [(-118, -54), (-112, -59), (52, -59), (58, -54), (58, 54), (52, 59), (-112, 59), (-118, 54)]
        k.tube(f"{n}/rooffence", [(x, y, 219) for x, y in c], 0.95, "iron", sides=6 if lod == 0 else 3, closed=True, dust=False)
        for i, (x, y) in enumerate([(x, 59 * q) for x in (-112, -58, -2, 52) for q in (-1, 1)] + [(-118, 0), (58, 0)]):
            k.tube(f"{n}/roofpost{i}", [(x, y, 208.6), (x, y, 219)], 0.75, "iron", sides=5 if lod == 0 else 3, dust=False)
        k.box(n + "/crown", (-30, 0, 210.6), (86, 54, 1.4), "roof", bevel=1.0 if lod == 0 else 0, skip=("-z",), dust=False)


def wheel(k, name, lod, spokes, wood, trim, metal):
    """Dished: the rim stands out past the feet of the spokes. Its outer side looks to the right (y below zero)."""
    n = name; k.model("SM_" + name, lod)
    axis = (0, -1, 0)
    around = (48, 28, 14)[lod]
    spin = dict(spin=True, dust=False)

    def road(colour, u, v, p):
        r = np.hypot(p[:, 0], p[:, 2])
        dust = step(34, 50, r + 5 * noise(p, 7.0, 31)) * (0.30 if trim == "ochre" else 0.15)
        return colour + (rgb(158, 138, 110) - colour) * dust[:, None]

    def rim(colour, u, v, p):
        a = np.arctan2(p[:, 2], p[:, 0]); r = np.hypot(p[:, 0], p[:, 2])
        seam = np.abs(np.mod(a / (2 * np.pi) * spokes / 2 + 0.25, 1.0) - 0.5) * (2 * np.pi * r) / (spokes / 2)
        colour = colour * (1 - 0.6 * step(0.5, 0.15, seam))[:, None]
        if trim == "gilt":
            gilt = step(0.55, 0.30, np.abs(r - 47))
            colour = colour + (GILT - colour) * gilt[:, None]
        return road(colour, u, v, p)
    if lod == 2:
        k.lathe(f"{n}/far/rim", (0, 0, 0), axis, [(4.2, 44), (4.2, 52), (-0.8, 52), (-0.8, 44)][::-1], wood, sides=around, post=rim, fine=0.6, **spin)
    else:
        k.lathe(f"{n}/tyre", (0, 0, 0), axis, [(-0.9, 50.3), (-0.9, 52), (4.3, 52), (4.3, 50.3)], metal, sides=around, post=road, **spin)
        k.lathe(f"{n}/felloe", (0, 0, 0), axis, [(4.0, 50.4), (4.0, 44.6), (3.4, 43.8), (0.0, 43.8), (-0.6, 44.6), (-0.6, 50.4)] if lod == 0 else [(4.0, 50.4), (4.0, 43.8), (-0.6, 43.8), (-0.6, 50.4)], wood, sides=around, post=rim, **spin)
    for i in range(spokes):
        a = 2 * np.pi * i / spokes
        out = np.array((np.cos(a), 0, np.sin(a)))
        side = np.array((-np.sin(a), 0, np.cos(a)))
        at = [out * r + np.array(axis) * t for r, t in (((7.5, -1.2), (20, -0.2), (45, 1.7)) if lod == 0 else ((7.5, -1.2), (45, 1.7)))]
        k.tube(f"{n}/spoke{i % 5}" if lod < 2 else f"{n}/spoke{i % 5}", at, [(1.7, 2.6), (1.6, 2.0), (1.35, 1.7)] if lod == 0 else [(1.7, 2.5), (1.35, 1.7)], wood, sides=(6, 4, 3)[lod], across=side, caps=False, **spin)
    hub = [(-8.5, 0), (-8.5, 5.6), (-6.5, 7.0), (-3.2, 9.4), (2.6, 9.4), (5.2, 7.6), (8.0, 6.2), (8.0, 4.2), (10.2, 3.9), (10.8, 3.0), (10.8, 0)]
    k.lathe(f"{n}/hub", (0, 0, 0), axis, hub if lod == 0 else [(-8.5, 0), (-8.5, 6), (-3, 9.4), (2.6, 9.4), (8.0, 6.2), (10.5, 3.9), (10.5, 0)] if lod == 1 else [(-8, 8), (4, 8.6), (10, 0)], wood, sides=(16, 9, 5)[lod], **spin)
    if lod == 0:
        for name_, t, r, mat, tint in (("in", -6.4, 7.9, metal, None), ("out", 5.6, 7.9, metal, None), ("band", 3.1, 9.0, "stake" if trim == "ochre" else "gilt", "ochre" if trim == "ochre" else None), ("nut", 9.4, 4.6, "brass", None)):
            k.lathe(f"{n}/{name_}", (0, 0, 0), axis, [(t - 0.9, r - 1.6), (t - 0.9, r + 0.4), (t + 0.9, r + 0.4), (t + 0.9, r - 1.6)], mat, sides=16, trim=tint, **spin)


def pole_and_trees(k, lod):
    """The pole, doubletree, singletrees, the yoke at the horses' breasts, and the lines back to the rail."""
    n = "pole"; k.model("SM_PoleAndTrees", lod)
    b, small = (0.5, 0.25) if lod == 0 else (0, 0)
    high = lambda x: 60 + (x - 98) * 30 / 292
    k.tube(n + "/pole", [(98, 0, high(98)), (200, 0, high(200)), (390, 0, high(390))] if lod < 2 else [(98, 0, high(98)), (390, 0, high(390))], [(5.2, 5.2), (5.0, 5.0), (3.2, 3.2)] if lod < 2 else [5.2, 3.2], "gear", sides=(8, 6, 4)[lod], facet=lod == 2)
    k.box(n + "/double", (168, 0, 74.6), (2.8, 54, 3.2), "gear", bevel=b)
    for y in (-48, 48):
        if lod == 0:
            k.tube(f"{n}/single{y}", [(181, y + d, 78) for d in (-32, -29, 0, 29, 32)], [1.5, 1.9, 2.8, 1.9, 1.5], "gear", sides=8)
        else:
            k.tube(f"{n}/single{y}", [(181, y + d, 78) for d in (-32, 0, 32)], [1.6, 2.8, 1.6], "gear", sides=5 if lod == 1 else 3)
        if lod < 2:
            k.tube(f"{n}/link{y}", [(168, y, 78.2), (174, y, 79.6), (181, y, 78)], 1.1, "iron", sides=5 if lod == 0 else 3)
            k.box(f"{n}/band{y}", (181, y, 78), (3.2, 1.8, 3.2), "iron", bevel=small)
            for d in (-31.5, 31.5):
                k.tube(f"{n}/hook{y}{d}", [(181, y + d, 78), (184.5, y + d, 79.4), (187, y + d, 78.6)], 0.9, "steel", sides=5 if lod == 0 else 3)
        # From the yoke up to the foot of each collar.
        k.ribbon(f"{n}/breast{y}", [(384, y, 95.5), (377.5, y, 100.5), (369.5, y, 109.0)] if lod < 2 else [(384, y, 95.5), (369.5, y, 109.0)], np.tile((0.7, 0, 0.7), (3 if lod < 2 else 2, 1)), 4.0, 0.9, "harness", back=lod < 2)
    k.tube(n + "/yoke", [(384, y, 95.5) for y in ((-54, -48, 0, 48, 54) if lod < 2 else (-54, 54))], [1.7, 2.0, 2.7, 2.0, 1.7] if lod < 2 else 2.2, "gear", sides=(8, 5, 3)[lod])
    if lod < 2:
        k.box(n + "/yokering", (384, 0, 93), (1.6, 3.9, 5.8), "iron", bevel=small)
        k.box(n + "/bolt", (168, 0, 74.6), (3.4, 3.4, 5.0), "iron", bevel=small)
        k.tube(n + "/cap", [(378, 0, high(378)), (391, 0, high(391))], [3.7, 3.4], "iron", sides=8 if lod == 0 else 6)
    ends = iter((44, 36, 20, 12))
    for y in (48, -48):
        for d in (10.0, -10.0):
            e = next(ends)
            path = smooth_path([(304, y + d, 156.5), (272, y + d * 0.8, 160.5), (244, y + d * 0.55, 161.5), (214, (y + d * 0.4) * 0.55 + e * 0.45, 148), (RAIL[0], e, RAIL[1] + 1.3), (RAIL[0] - 1.4, e, RAIL[1] - 1.0), (RAIL[0] - 1.6, e, RAIL[1] - 9)], (6, 16, 40)[lod])
            k.tube(f"{n}/line{y}{d}", path, (0.95, 0.45), "harness", sides=(5, 4, 3)[lod], across=(0, 1, 0.01), dust=False)


def strongbox(k, lod):
    """Iron-bound, for pay: closed; open, with the packets in it; and the lid by itself, hung from its back edge."""
    b, small = (0.5, 0.2) if lod == 0 else (0, 0)
    calm = dict(dust=False)

    def lid(up, back):
        k.box("strong/lid", (0, back, up + 4.5), (31, 20, 4.5), "ink", bevel=b, line=2.6, line_wide=0.35, **calm)
        for x in (-20, 20):
            k.box(f"strong/lidstrap{x}", (x, back, up + 4.7), (2.4, 20.5, 4.9), "iron", bevel=small, nails=[(4, 2.4), (20, 2.4), (37, 2.4)], skip=("-z",), **calm)
        k.box("strong/hasp", (0, back - 20.6, up + 1), (2.6, 0.6, 4.6), "steel", bevel=small, **calm)

    def body():
        for x in (-20, 20):
            k.box(f"strong/strap{x}", (x, 0, 13.6), (2.4, 20.5, 13.5), "iron", bevel=small, nails=[(4, 2.4), (13, 2.4), (23, 2.4)], skip=("+z",), **calm)
        for x in (-1, 1):
            k.box(f"strong/end{x}", (31.2 * x, 0, 13.6), (0.6, 20.6, 1.8), "iron", bevel=small, **calm)
            if lod == 0:
                k.tube(f"strong/handle{x}", [(31.5 * x, -7, 19), (34 * x, -6, 18.5), (34.4 * x, 0, 16.5), (34 * x, 6, 18.5), (31.5 * x, 7, 19)], 0.8, "steel", sides=5, **calm)
        k.box("strong/lock", (0, -20.8, 20), (4, 0.8, 4.4), "steel", bevel=small, **calm)
    k.model("SM_Strongbox", lod); k.box("strong/case", (0, 0, 13.5), (31, 20, 13.5), "ink", bevel=b, line=2.6, line_wide=0.35, **calm); body(); lid(27, 0)
    k.model("SM_StrongboxLid", lod); lid(0, -20)
    k.model("SM_StrongboxOpen", lod); body()
    for name, at, half in (("n", (0, 19, 13.5), (31, 1, 13.5)), ("s", (0, -19, 13.5), (31, 1, 13.5)), ("e", (30, 0, 13.5), (1, 18, 13.5)), ("w", (-30, 0, 13.5), (1, 18, 13.5)), ("base", (0, 0, 1), (29, 18, 1))):
        k.box("strong/wall" + name, at, half, "ink", bevel=0, **calm)
    if lod < 2:
        turn = np.random.default_rng(9)
        for i in range(8 if lod else 14):
            x, y = -21 + 14 * (i % 4), -11.5 + 11.5 * ((i // 4) % 3)
            k.box(f"strong/packet{i}", (x, y, 18.5 + 1.2 * (i // 4) + 0.3 * (i % 3)), (6.4, 4.6, 0.7), "paper", turn=s.turn_z(turn.uniform(-14, 14)) @ s.turn_x(turn.uniform(-9, 9)), bevel=0, **calm)
        k.box("strong/packets", (0, 0, 16.6), (28.5, 17.6, 1), "paper", bevel=0, rows=5, skip=("-z",), **calm)
    else:
        k.box("strong/packets", (0, 0, 16.6), (28.5, 17.6, 1), "paper", bevel=0, rows=5, skip=("-z",), **calm)


SACK = (0.0, 0.0, 0.17, 0.13)      # Its place on T_Wagon.


def flour_sack(material):
    """One plump sack, lying down: three levels of detail from one sculpture."""
    def cloth(p):
        q = p - s.vec(0, 0, 17.0)
        ends = np.abs(q[..., 1]) / 35.0
        slack = 1.4 * noise(p, (6.0, 9.0, 6.0), 41) + 1.0 * np.sin(q[..., 0] * 0.55 + 2 * noise(p, 14, 42)) * step(0.62, 0.95, ends)
        d = s.blend(s.box(q, (0, 0, 0), (21.8, 32.5, 16.4), 14.0), s.ball(q, (0, 0, 0), (22.6, 34.0, 18.2)), 4.0) + slack * 0.7
        ears = s.both(p, lambda e: np.minimum(s.limb(e, (13, 27, 15), (18.0, 33.8, 13.5), 5.0, 1.5), s.limb(e, (-13, 27, 15), (-18.0, 33.8, 13.5), 5.0, 1.5)))
        return np.maximum(s.blend(d, ears, 5.0), -p[..., 2])
    shape = s.Sculpture([("cloth", cloth, "sack")])

    def colour(p):
        base = np.repeat(PLAIN["sack"][None], len(p), 0) * (1 + 0.05 * noise(p, (9, 9, 9), 43) + 0.03 * noise(p, 0.8, 44))[:, None]
        base += (base * rgb(214, 196, 166) - base) * (step(12, 1, p[:, 2] + 4 * noise(p, 6, 45)) * 0.7)[:, None]
        seam = step(0.55, 0.2, np.abs(np.abs(p[:, 1]) - 31.2 + 0.3 * noise(p, 4, 46))) * step(0.0, 0.5, np.sin(p[:, 0] * 2.2) + 0.3)
        base *= (1 - 0.45 * seam)[:, None]
        band = step(0.7, 0.35, np.abs(np.abs(p[:, 1]) - 15)) * step(0.1, 0.5, noise(p, 3.0, 47) + 0.75) * (p[:, 2] > 8)
        base += (rgb(96, 108, 122) - base) * (band * 0.62)[:, None]                     # The mill's two faded blue bands: no words.
        return np.clip(s.shade(shape, p, base, edge=0.10, cool=(0.84, 0.88, 0.98), dark=0.52), 0, 1)
    points, triangles = shape.mesh((-28, -40, -1), (28, 40, 40), 1.0)
    made = []
    for lod, target in enumerate((1500, 440, 130)):
        if lod == 0:
            thing = s.build("SM_FlourSack", points, triangles, target)
            s.unwrap(thing, SACK[:2], SACK[2:], 66)
        else:
            thing = made[0].copy(); thing.data = made[0].data.copy(); bpy.context.scene.collection.objects.link(thing); s.only(thing)
            thin = thing.modifiers.new("Thin", "DECIMATE"); thin.ratio = target / 1500; bpy.ops.object.modifier_apply(modifier=thin.name)
        made.append(thing)
    picture = s.paint_texture(made[0], SIDE, colour)
    for thing in made:
        look = s.spread(lambda q: shape.normal(q, 0.6), s.points_of(thing.data))
        thing.data.polygons.foreach_set("use_smooth", np.ones(len(thing.data.polygons), dtype=bool))
        thing.data.normals_split_custom_set_from_vertices(look.tolist())
        thing.data.materials.clear(); thing.data.materials.append(material)
    return made, picture


# --- making them --------------------------------------------------------------------------------------------------------------------

def export(thing, name):
    folder = os.path.join(paint.OUT, "meshes"); os.makedirs(folder, exist_ok=True)
    s.only(thing)
    bpy.ops.export_scene.fbx(filepath=os.path.join(folder, name + ".fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="OFF", colors_type="NONE", bake_anim=False, axis_forward="-Y", axis_up="Z")


def finish_set(kit, texture, room, extra=None):
    """Lays out, bakes, paints and writes every mesh in a kit."""
    kit.layout((0, room), (1, 1 - room), SIDE)
    material = bpy.data.materials.new("Painted")
    things = {}
    for name, lod in kit.models:
        thing, _ = kit.mesh(name, lod); thing.data.materials.append(material); things[(name, lod)] = thing
    needed = [things[at] for at in dict.fromkeys(kit.source.values())][::-1]     # The nearest level goes last, so it is what stays.
    picture, filled = kit.picture(SIDE, soften(open_sky(needed, 1024, 24.0, 20), SIDE))
    picture = bleed(picture, filled)
    if extra:
        made, other = extra(material)
        row, col = int(SACK[3] * SIDE), int(SACK[2] * SIDE)
        picture[:row, :col] = other[:row, :col]
        for lod, thing in enumerate(made):
            things[("SM_FlourSack", lod)] = thing
    paint.save(texture, picture)
    print(f"dense {kit.dense * SIDE / SIDE:.2f} texels to a cm")
    counts = {}
    for (name, lod), thing in things.items():
        export(thing, f"{name}_LOD{lod}")
        thing.data.calc_loop_triangles(); p = s.points_of(thing.data)
        counts.setdefault(name, []).append(len(thing.data.loop_triangles))
        if lod == 0:
            print(name, "from", np.round(p.min(axis=0), 1), "to", np.round(p.max(axis=0), 1))
    for name, c in counts.items():
        print(name, c, "triangles")


def rosa():
    s.fresh(); kit = Kit()
    for lod in range(3):
        wagon_body(kit, lod); wheel(kit, "Wheel", lod, 14, "gear", "ochre", "iron"); pole_and_trees(kit, lod); strongbox(kit, lod)
    finish_set(kit, "T_Wagon", 0.135, flour_sack)


def meridian():
    s.fresh(); kit = Kit()
    for lod in range(3):
        coach_body(kit, lod); wheel(kit, "CoachWheel", lod, 12, "ink", "gilt", "iron")
    finish_set(kit, "T_Coach", 0.0)


if __name__ == "__main__":
    if os.environ.get("TNWK_TRY"):
        paint.OUT = os.path.join(paint.ROOT, "Saved", "Art", "try")
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["wagon", "coach"]
    for name in wanted:
        {"wagon": rosa, "coach": meridian}[name]()
