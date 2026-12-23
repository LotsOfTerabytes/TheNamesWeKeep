"""Sculpting by formula: shapes that blend like clay, turned into one skinned, painted mesh. Used by people.py and horse.py.

A Part is a shape (how far any point is from its surface, in cm, negative inside) and what it is made of. The mesh, its
normals, its painted texture and its creases all come from the same shapes, so they always agree.
Space: cm, x forward, y to the figure's left, z up, feet at zero. (Unreal's y is the other way; the import turns it.)
"""
import os
from concurrent.futures import ThreadPoolExecutor
import bpy
import numpy as np
import openvdb
import paint

F = np.float32
_CREW = ThreadPoolExecutor(int(os.environ.get("TNWK_THREADS", "12")))


def spread(work, p, size=24000):
    """The same work done on many points at once, in pieces small enough to stay in the processor's own memory."""
    pieces = [p[i:i + size] for i in range(0, len(p), size)]
    return np.concatenate(list(_CREW.map(work, pieces))) if pieces else np.zeros(0, dtype=F)


# --- shapes ------------------------------------------------------------------------------------------------------

def vec(*v):
    return np.array(v, dtype=F)


def length(v):
    return np.sqrt((v * v).sum(axis=-1))


def ball(p, at, radii, turn=None):
    q = p - vec(*at)
    if turn is not None:
        q = q @ turn
    radii = np.broadcast_to(np.asarray(radii, dtype=F), (3,))
    k0 = length(q / radii)
    k1 = length(q / (radii * radii))
    return k0 * (k0 - 1.0) / np.maximum(k1, 1e-6)


def limb(p, a, b, ra, rb):
    """A tapering rod with round ends."""
    a, b = vec(*a), vec(*b)
    d = b - a
    t = np.clip(((p - a) @ d) / max(float(d @ d), 1e-6), 0, 1)
    return length(p - a - t[..., None] * d) - (ra + (rb - ra) * t)


def chain(p, points, radii, k=1.0):
    out = None
    for i in range(len(points) - 1):
        piece = limb(p, points[i], points[i + 1], radii[i], radii[i + 1])
        out = piece if out is None else blend(out, piece, k)
    return out


def box(p, at, half, rounding=0.5, turn=None):
    q = p - vec(*at)
    if turn is not None:
        q = q @ turn
    q = np.abs(q) - (vec(*half) - rounding)
    return length(np.maximum(q, 0)) + np.minimum(q.max(axis=-1), 0) - rounding


def loft(p, keys, power=2.3, ends=1.0):
    """A tube of changing section up the z axis. keys: (z, half width across, half depth, how far forward)."""
    keys = np.array(sorted(keys), dtype=F)
    z = p[..., 2]
    # Eased between keys, so a waist curves rather than folds.
    i = np.clip(np.searchsorted(keys[:, 0], z) - 1, 0, len(keys) - 2)
    t = np.clip((z - keys[i, 0]) / (keys[i + 1, 0] - keys[i, 0]), 0, 1)
    t = t * t * (3 - 2 * t) * 0.6 + t * 0.4
    wide, deep, ahead = (keys[i, c] + (keys[i + 1, c] - keys[i, c]) * t for c in (1, 2, 3))
    r = (np.abs(p[..., 1] / wide) ** power + np.abs((p[..., 0] - ahead) / deep) ** power) ** (1.0 / power)
    side = (r - 1.0) * np.minimum(wide, deep)
    cap = np.maximum(z - keys[-1, 0], keys[0, 0] - z)
    return cut(side, -cap, ends) if ends > 0 else np.maximum(side, cap)


def turn_x(degrees):
    a = np.radians(degrees); c, s = np.cos(a), np.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]], dtype=F)


def turn_y(degrees):
    a = np.radians(degrees); c, s = np.cos(a), np.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]], dtype=F)


def turn_z(degrees):
    a = np.radians(degrees); c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], dtype=F)


def blend(a, b, k):
    """Both, joined as clay is smoothed over a join k cm wide."""
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def cut(a, b, k=0.3):
    """a with b taken out of it."""
    h = np.clip(0.5 - 0.5 * (a + b) / k, 0, 1)
    return a + (-b - a) * h + k * h * (1 - h)


def both(p, shape):
    """The same shape on the figure's left and right: `shape` is made for the left (y above zero)."""
    q = p.copy(); q[..., 1] = np.abs(q[..., 1])
    return shape(q)


# --- noise ---------------------------------------------------------------------------------------------------------

_TABLE = np.random.default_rng(1903).random((64, 64, 64)).astype(F)


def noise(p, size, seed=0):
    """Smooth lumps `size` cm across (one number, or one for each axis), -1 to 1."""
    q = p / np.asarray(size, dtype=F) + seed * 7.31
    i = np.floor(q).astype(np.int32)
    f = q - i
    f = f * f * (3 - 2 * f)
    out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = np.abs(1 - dx - f[..., 0]) * np.abs(1 - dy - f[..., 1]) * np.abs(1 - dz - f[..., 2])
                out = out + w * _TABLE[(i[..., 0] + dx) & 63, (i[..., 1] + dy) & 63, (i[..., 2] + dz) & 63]
    return out * 2 - 1


def step(low, high, v):
    t = np.clip((v - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


# --- a sculpture -----------------------------------------------------------------------------------------------------

class Sculpture:
    """parts: list of (name, shape function of points, material name)."""

    def __init__(self, parts):
        self.parts = parts

    def distances(self, p):
        return np.stack([shape(p) for _, shape, _ in self.parts])

    def distance(self, p):
        out = None
        for _, shape, _ in self.parts:
            d = shape(p)
            out = d if out is None else np.minimum(out, d)
        return out

    def normal(self, p, e=0.12):
        out = np.zeros_like(p)
        for corner in ((1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)):  # Four looks round the point are enough.
            d = np.array(corner, dtype=F)
            out += d * self.distance(p + d * e)[:, None]
        return out / np.maximum(length(out)[:, None], 1e-6)

    def mesh(self, low, high, voxel):
        """The surface inside a box, as points and triangles."""
        size = np.ceil((np.array(high) - np.array(low)) / voxel).astype(int) + 1
        field = np.empty(size, dtype=F)
        ys, zs = (np.arange(size[a], dtype=F) * voxel + low[a] for a in (1, 2))
        xs = np.arange(size[0], dtype=F) * voxel + low[0]
        # Most of a box is empty or solid. Ask each small block how far off the surface is, and work out only the near ones.
        b = 8
        starts = [np.arange(0, n, b) for n in size]
        middles = np.stack(np.meshgrid(*[np.minimum(st + b / 2, n - 1) * voxel + low[a] for a, (st, n) in enumerate(zip(starts, size))], indexing="ij"), axis=-1).astype(F)
        far = spread(self.distance, middles.reshape(-1, 3)).reshape(middles.shape[:3])
        reach = b * voxel * 0.87 * 1.5 + 2.5

        def block(index):
            i, j, k = index
            here = tuple(slice(starts[a][v], starts[a][v] + b) for a, v in enumerate((i, j, k)))
            if abs(far[i, j, k]) > reach:
                field[here] = far[i, j, k]
                return
            grid = np.stack(np.meshgrid(xs[here[0]], ys[here[1]], zs[here[2]], indexing="ij"), axis=-1)
            field[here] = self.distance(grid.reshape(-1, 3)).reshape(grid.shape[:3])
        near = [tuple(v) for v in np.argwhere(np.abs(far) <= reach)]
        for index in np.argwhere(np.abs(far) > reach):
            block(tuple(index))
        # Neighbouring near blocks go together, a row at a time.
        rows = {}
        for i, j, k in near:
            rows.setdefault((i, j), []).append(k)

        def row(item):
            (i, j), ks = item
            run = [ks[0]]
            for k in ks[1:] + [None]:
                if k is not None and k == run[-1] + 1:
                    run.append(k); continue
                here = (slice(starts[0][i], starts[0][i] + b), slice(starts[1][j], starts[1][j] + b), slice(starts[2][run[0]], starts[2][run[-1]] + b))
                grid = np.stack(np.meshgrid(xs[here[0]], ys[here[1]], zs[here[2]], indexing="ij"), axis=-1)
                field[here] = self.distance(grid.reshape(-1, 3)).reshape(grid.shape[:3])
                run = [k]
        list(_CREW.map(row, rows.items()))
        field[[0, -1]] = np.maximum(field[[0, -1]], voxel); field[:, [0, -1]] = np.maximum(field[:, [0, -1]], voxel); field[:, :, [0, -1]] = np.maximum(field[:, :, [0, -1]], voxel)
        vdb = openvdb.FloatGrid(background=float(voxel * 3))
        vdb.copyFromArray(np.clip(field, -voxel * 3, voxel * 3))
        points, triangles, quads = vdb.convertToPolygons(isovalue=0.0, adaptivity=0.0)
        points = points.astype(F) * voxel + np.array(low, dtype=F)
        return points, np.concatenate([triangles.reshape(-1, 3), quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]]).astype(int)


def build(name, points, triangles, target):
    """A Blender object from points, thinned to about `target` triangles, facing outwards."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], triangles.tolist())
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    only(thing)
    if len(triangles) > target:
        thin = thing.modifiers.new("Thin", "DECIMATE"); thin.ratio = target / len(triangles); thin.use_symmetry = False
        bpy.ops.object.modifier_apply(modifier=thin.name)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.delete_loose()
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    return thing


def only(thing):
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing


def points_of(mesh):
    p = np.empty(len(mesh.vertices) * 3, dtype=F); mesh.vertices.foreach_get("co", p)
    return p.reshape(-1, 3)


def unwrap(thing, corner, size, angle=66, groups=None):
    """Lays the surface out flat inside one rectangle of the texture. groups: a number for each face; two groups never share a
    piece, so a face deep in a bonnet isn't laid on top of the bonnet."""
    only(thing)
    for group in ([None] if groups is None else np.unique(groups)):
        if group is not None:
            for part in (thing.data.vertices, thing.data.edges):
                part.foreach_set("select", np.zeros(len(part), dtype=bool))
            thing.data.polygons.foreach_set("select", groups == group)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_mode(type="FACE")
        if group is None:
            bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=np.radians(angle), island_margin=0.004, area_weight=0.6)
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.mode_set(mode="EDIT")
    if groups is not None:
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.average_islands_scale()
        bpy.ops.uv.pack_islands(margin=0.004, shape_method="AABB")
    bpy.ops.object.mode_set(mode="OBJECT")
    layer = thing.data.uv_layers.active.data
    uv = np.empty(len(layer) * 2, dtype=F); layer.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2); uv = (uv - uv.min(axis=0)) / (uv.max(axis=0) - uv.min(axis=0))
    uv = np.array(corner, dtype=F) + uv * (np.array(size, dtype=F) - 0.008) + 0.004
    layer.foreach_set("uv", uv.ravel())


def paint_texture(thing, side, colour_of):
    """Paints each texel by asking colour_of(points) at its place on the surface."""
    mesh = thing.data
    mesh.calc_loop_triangles()
    count = len(mesh.loop_triangles)
    loops = np.empty(count * 3, dtype=np.int32); mesh.loop_triangles.foreach_get("loops", loops)
    corners = np.empty(count * 3, dtype=np.int32); mesh.loop_triangles.foreach_get("vertices", corners)
    layer = mesh.uv_layers.active.data
    uv = np.empty(len(layer) * 2, dtype=F); layer.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)[loops].reshape(-1, 3, 2) * side
    at = points_of(mesh)[corners].reshape(-1, 3, 3)
    where = np.zeros((side, side, 3), dtype=F)
    filled = np.zeros((side, side), dtype=bool)
    for t in range(count):
        a, b, c = uv[t]
        x0, y0 = np.floor(uv[t].min(axis=0)).astype(int); x1, y1 = np.ceil(uv[t].max(axis=0)).astype(int) + 1
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, side), min(y1, side)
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
            w = np.stack([wa, wb, wc], axis=-1)[inside]
            where[y0:y1, x0:x1][inside] = w @ at[t]
            filled[y0:y1, x0:x1][inside] = True
    picture = np.zeros((side, side, 3), dtype=F)
    p = where[filled]
    picture[filled] = spread(colour_of, p)
    # Colour runs a little way past every edge, so seams don't show from afar.
    known = filled.copy()
    for _ in range(8):
        total = np.zeros_like(picture); hits = np.zeros((side, side), dtype=F)
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            k = np.roll(known, way, axis); total += np.roll(picture, way, axis) * k[..., None]; hits += k
        new = ~known & (hits > 0)
        picture[new] = total[new] / hits[new][:, None]
        known |= new
    picture[~known] = picture[filled].mean(axis=0)
    return picture


def shade(sculpture, p, colour, edge=0.30, cool=(0.80, 0.86, 1.0), dark=0.46):
    """What a painter adds: dark in the folds, light on worn edges, warm above and cool below."""
    n = sculpture.normal(p)
    near = np.clip(sculpture.distance(p + n * 1.2) / 1.2, 0, 1)
    wide = np.clip(sculpture.distance(p + n * 6.0) / 6.0, 0, 1)
    open_ = 0.45 * near + 0.55 * wide
    lit = dark + (1 - dark) * step(0.15, 0.95, open_)
    # How sharply the surface turns here: above zero on an edge, below in a crease.
    inside = -sculpture.distance(p - n * 0.7) / 0.7
    ridge = np.clip((1.0 - inside) * 2.0, 0, 1)
    up = n[:, 2] * 0.5 + 0.5
    tint = np.array(cool, dtype=F) + (np.array([1.05, 1.01, 0.94], dtype=F) - np.array(cool, dtype=F)) * step(0.1, 0.8, up * 0.6 + open_ * 0.4)[:, None]
    out = colour * lit[:, None] * tint * (0.90 + 0.16 * up)[:, None]
    return out * (1 + edge * ridge)[:, None]


def rig(name, bones, thing, weights):
    """bones: {name: (head, tail, parent)}. weights: {name: one weight for each point}."""
    frame = bpy.data.armatures.new(name)
    rig_ = bpy.data.objects.new(name, frame)
    bpy.context.scene.collection.objects.link(rig_)
    only(rig_)
    bpy.ops.object.mode_set(mode="EDIT")
    for bone, (head, tail, parent) in bones.items():
        made = frame.edit_bones.new(bone); made.head, made.tail = head, tail
        if parent:
            made.parent = frame.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    total = np.maximum(sum(weights.values()), 1e-6)
    for bone, w in weights.items():
        group = thing.vertex_groups.new(name=bone)
        share = w / total
        for index in np.nonzero(share > 0.004)[0]:
            group.add([int(index)], float(share[index]), "REPLACE")
    thing.parent = rig_
    fit = thing.modifiers.new("Rig", "ARMATURE"); fit.object = rig_
    return rig_


def export(name, rig_, thing, folder="figures"):
    out = os.path.join(paint.OUT, folder)
    os.makedirs(out, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    rig_.select_set(True); thing.select_set(True)
    bpy.context.view_layer.objects.active = rig_
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"}, mesh_smooth_type="OFF", colors_type="NONE",
        add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z", primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL")
    print("built", name, len(thing.data.loop_triangles) or len(thing.data.polygons), "triangles")


def fresh():
    for kind in (bpy.data.objects, bpy.data.meshes, bpy.data.armatures):
        for old in list(kind):
            kind.remove(old)
    bpy.context.scene.unit_settings.scale_length = 0.01  # One unit is a centimetre, here and in Unreal.
