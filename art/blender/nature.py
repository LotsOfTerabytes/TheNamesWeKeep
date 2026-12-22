"""Builds the valley's plants and rocks, each with its own levels of detail, and writes them as FBX.

blender -b --factory-startup -P art/blender/nature.py

Plants use T_Plants (art/blender/leaves.py). Vertex colour: R light reaching this point, G how far it sways, B this
bough's own shade. Normals on foliage point away from the heart of the plant, so a crown is lit as one rounded mass.
A tree is modelled at 10 m; the game scales it.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
from mathutils import Vector, noise as bnoise
import paint

OUT = os.path.join(paint.OUT, "meshes")
UP = np.array([0.0, 0.0, 1.0])


def unit(v):
    v = np.asarray(v, dtype=float)
    return v / max(np.linalg.norm(v), 1e-9)


class Shape:
    def __init__(self):
        self.at, self.normal, self.colour, self.uv, self.faces = [], [], [], [], []

    def point(self, at, normal, uv, colour):
        self.at.append(tuple(at)); self.normal.append(tuple(unit(normal))); self.uv.append(tuple(uv)); self.colour.append(tuple(np.clip(colour, 0, 1)) + (1.0,))
        return len(self.at) - 1

    def card(self, root, tip, across, cell, wide, heart, light, sway, shade, bends=2, sag=0.0, fold=0.0, puff=0.75):
        """A strip from root to tip carrying one cell of the sheet; `fold` lifts its edges into a shallow V."""
        root, tip, across = np.array(root, float), np.array(tip, float), unit(across)
        face = unit(np.cross(tip - root, across))
        u0, v0 = cell[0] / 4 + 0.004, cell[1] / 4 + 0.003
        rows = []
        for step in range(bends + 1):
            t = step / bends
            middle = root + (tip - root) * t + UP * (-sag * t * t)
            row = []
            for side in ((-1, 0, 1) if fold else (-1, 1)):
                at = middle + across * side * wide * 0.5 + face * fold * abs(side) * wide
                normal = unit(at - heart) * puff + face * (1 - puff) * np.sign(face[2] + 1e-6)
                lit = light[0] + (light[1] - light[0]) * t
                row.append(self.point(at, normal, (u0 + 0.242 * (side + 1) / 2, v0 + 0.244 * t), (lit, sway[0] + (sway[1] - sway[0]) * t, shade)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(len(a) - 1):
                self.faces.append((a[i], a[i + 1], b[i + 1], b[i]))

    def trunk(self, points, radii, cell, sides, light, sway):
        u0, v0 = cell[0] / 4 + 0.01, cell[1] / 4 + 0.01
        for part in range(len(points) - 1):
            rings = []
            for end in (0, 1):
                k = part + end
                ring = []
                for s in range(sides + 1):
                    turn = 2 * np.pi * s / sides
                    way = np.array([np.cos(turn), np.sin(turn), 0])
                    ring.append(self.point(np.array(points[k]) + way * radii[k], way, (u0 + 0.23 * s / sides, v0 + 0.23 * end), (light[k], sway[k], 0.5)))
                rings.append(ring)
            for s in range(sides):
                self.faces.append((rings[0][s], rings[0][s + 1], rings[1][s + 1], rings[1][s]))

    def write(self, name):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.at, [], self.faces)
        uv = mesh.uv_layers.new(name="UV")
        colour = mesh.color_attributes.new("Light", "FLOAT_COLOR", "CORNER")
        for loop in mesh.loops:
            uv.data[loop.index].uv = self.uv[loop.vertex_index]
            colour.data[loop.index].color = self.colour[loop.vertex_index]
        mesh.normals_split_custom_set_from_vertices(self.normal)
        mesh.update()
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(thing)
        mesh.materials.append(bpy.data.materials.get("M") or bpy.data.materials.new("M"))
        bpy.ops.object.select_all(action="DESELECT")
        thing.select_set(True)
        bpy.context.view_layer.objects.active = thing
        os.makedirs(OUT, exist_ok=True)
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="OFF", colors_type="LINEAR", add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z")
        print("built", name, sum(len(f) - 2 for f in self.faces), "triangles")


def pine(seed, full, detail):
    """detail 0 near, 1 middle, 2 far."""
    r = np.random.default_rng(seed)
    tree = Shape()
    tall = 10.0
    lean = r.normal(0, 0.12, 2)
    spine = lambda z: np.array([lean[0] * (z / tall) ** 2, lean[1] * (z / tall) ** 2, z])
    stops = [-0.3, 1.2, 3.4, 6.2, 9.7] if detail == 0 else [-0.3, 3.0, 9.7]
    tree.trunk([spine(z) for z in stops], [0.17 * (1 - max(z, 0) / tall) ** 0.8 + 0.012 + (0.07 if z < 0 else 0) for z in stops], (2, 3), (8, 5, 3)[detail],
        [0.75, 0.6, 0.45, 0.5, 0.9][:len(stops)], [0.0, 0.0, 0.05, 0.12, 0.3][:len(stops)])
    levels, around, scale = [(17, 6, 1.05), (11, 5, 1.4), (7, 4, 1.8)][detail]
    base = 1.15 + r.uniform(0, 0.5)
    for level in range(levels):
        t = level / (levels - 1)
        z = base + (tall - 0.75 - base) * t ** 0.92
        reach = (2.05 * (1 - t) ** 0.78 + 0.34) * full * r.uniform(0.86, 1.10)
        count = max(3, int(round(around * (1.05 - 0.35 * t))))
        spin = r.uniform(0, 2 * np.pi)
        for bough in range(count):
            if r.random() < 0.07 and t < 0.6:
                continue  # A gap where a bough came down.
            turn = spin + 2 * np.pi * bough / count + r.normal(0, 0.20)
            out = np.array([np.cos(turn), np.sin(turn), 0])
            long = reach * r.uniform(0.80, 1.14)
            rise = -0.42 + 0.85 * t + r.normal(0, 0.10)
            root = spine(z) + out * 0.03
            tip = root + out * long + UP * long * rise
            side = np.cross(UP, out) + UP * r.normal(0, 0.25)
            tree.card(root, tip, side, (int(r.integers(0, 4)), 0), long * 0.92 * scale, spine(z - 0.6 - 0.8 * (1 - t)), (0.30 + 0.25 * t, 0.86 + 0.14 * t),
                (0.05 + 0.2 * t, 0.35 + 0.4 * t), r.uniform(0.25, 0.75), bends=(3, 2, 1)[detail], sag=long * 0.13, fold=-0.13 if detail < 2 else 0.0)
            # Greenery hanging below the bough: seen from the side, this is what fills the crown.
            hang = root + out * long * 0.10
            tree.card(hang - UP * 0.10, tip * 0.94 + root * 0.06 - UP * long * 0.16, UP + out * 0.2, (int(r.integers(0, 4)), 0), long * 0.78 * scale, spine(z - 0.9), (0.26 + 0.25 * t, 0.70 + 0.18 * t),
                (0.05 + 0.2 * t, 0.35 + 0.4 * t), r.uniform(0.2, 0.7), bends=(2, 1, 1)[detail], sag=long * 0.10, puff=0.9)
    for turn in (0.3, 1.87):  # The leader.
        tree.card(spine(tall - 1.25), spine(tall + 0.25), (np.cos(turn), np.sin(turn), 0), (int(r.integers(0, 4)), 0), 0.85, spine(tall - 1.6), (0.75, 1.0), (0.3, 0.8), 0.5, bends=1)
    return tree


def aspen(seed, detail):
    r = np.random.default_rng(seed)
    tree = Shape()
    tall = 10.0
    lean = r.normal(0, 0.35, 2)
    spine = lambda z: np.array([lean[0] * (z / tall) ** 2 + 0.10 * np.sin(z * 0.9 + seed), lean[1] * (z / tall) ** 2, z])
    stops = [-0.3, 1.5, 3.5, 5.6, 8.6] if detail == 0 else [-0.3, 3.5, 8.6]
    tree.trunk([spine(z) for z in stops], [0.135 * (1 - max(z, 0) / tall) ** 0.7 + 0.012 + (0.05 if z < 0 else 0) for z in stops], (3, 3), (7, 5, 3)[detail],
        [0.9, 0.85, 0.7, 0.55, 0.7][:len(stops)], [0.0, 0.0, 0.05, 0.15, 0.35][:len(stops)])
    clumps, cards, size = [(20, 6, 1.7), (13, 4, 2.3), (8, 3, 3.1)][detail]
    for clump in range(clumps):
        t = (clump + 0.5) / clumps
        z = 3.3 + 6.1 * t
        reach = 1.75 * np.sin(np.pi * np.clip(0.18 + 0.80 * t, 0, 1)) ** 0.8
        turn = clump * 2.399 + r.normal(0, 0.3)
        middle = spine(z) + np.array([np.cos(turn), np.sin(turn), 0]) * reach * r.uniform(0.45, 0.85)
        heart = spine(z - 0.5)
        if detail == 0 and clump % 2 == 0:
            tree.trunk([spine(z - 1.3), middle], [0.045, 0.012], (3, 3), 4, [0.5, 0.6], [0.1, 0.4])
        for card in range(cards):
            way = unit(r.normal(0, 1, 3) + np.array([0, 0, 0.5]))
            across = unit(np.cross(way, r.normal(0, 1, 3)))
            root = middle - way * size * 0.45
            low = np.clip(0.42 + 0.50 * t + 0.10 * way[2], 0, 1)
            tree.card(root, root + way * size, across, (int(r.integers(0, 4)), 1), size * 0.95, heart, (low, min(1, low + 0.18)), (0.3, 0.75), r.uniform(0.2, 0.8), bends=1, puff=0.9)
    return tree


def far(column, row):
    """A tree in the distance: two crossed cards of the picture art/blender/far.py paints."""
    tree = Shape()
    for across in ((1, 0, 0), (0, 1, 0)):
        across = np.array(across, float)
        corners = []
        for up in (0, 1):
            for side in (-1, 1):
                at = across * side * 2.65 + UP * (-0.2 + 10.6 * up)
                corners.append(tree.point(at, unit(at - UP * 3.0) + UP * 0.35, (column / 4 + (side + 1) / 8, row / 2 + up / 2), (1.0, 0.25 * up, 0.5)))
        tree.faces.append((corners[0], corners[1], corners[3], corners[2]))
    return tree


def tuft(seed, dry, detail):
    """Grass: crossed cards about 60 cm across and 45 high."""
    r = np.random.default_rng(seed)
    clump = Shape()
    for card in range((5, 3, 2)[detail]):
        turn = np.pi * card / (5, 3, 2)[detail] + r.normal(0, 0.2)
        across = np.array([np.cos(turn), np.sin(turn), 0])
        foot = np.append(r.normal(0, 0.07, 2), -0.03) if detail < 2 else np.array([0, 0, -0.03])
        tall = r.uniform(0.38, 0.52)
        tip = foot + np.array([r.normal(0, 0.07), r.normal(0, 0.07), tall])
        clump.card(foot, tip, across, (int(r.integers(0, 2)) + (2 if dry else 0), 2), 0.62, foot - UP * 2.0, (0.52, 1.0), (0.0, 0.8), r.uniform(0.2, 0.8), bends=(2, 1, 1)[detail], puff=0.96)
    return clump


def scrub(seed, detail):
    r = np.random.default_rng(seed)
    bush = Shape()
    count = (9, 6, 3)[detail]
    for card in range(count):
        turn = 2 * np.pi * card / count + r.normal(0, 0.25)
        out = np.array([np.cos(turn), np.sin(turn), 0])
        foot = out * r.uniform(-0.05, 0.12) - UP * 0.05
        tip = foot + out * r.uniform(0.15, 0.50) + UP * r.uniform(0.62, 0.92)
        bush.card(foot, tip, np.cross(UP, out) + UP * r.normal(0, 0.1), (int(r.integers(0, 2)), 3), 1.05, np.array([0, 0, -0.1]), (0.38, 1.0), (0.0, 0.4), r.uniform(0.2, 0.8), bends=(2, 1, 1)[detail], puff=0.9)
    return bush


def rock(name, seed, size, cuts, deep=0.0):
    """A lump cut by flat planes, as rock breaks, with softened noise. Its texture is laid on by the material.
    `deep` cuts it further, stands the cuts upright and keeps their edges hard: a crag, not a boulder."""
    r = np.random.default_rng(seed)
    planes = []
    for _ in range(cuts):
        way = unit(r.normal(0, 1, 3) * (1, 1, 0.45 if deep else 0.8))
        planes.append((way, r.uniform(0.62 - deep, 0.90 - deep * 0.7)))
    for detail, divide in enumerate((4, 3, 2)):
        for old in list(bpy.data.objects):
            bpy.data.objects.remove(old)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=divide, radius=1)
        mesh = bpy.context.object.data
        at = np.array([v.co[:] for v in mesh.vertices])
        at /= np.linalg.norm(at, axis=1)[:, None]
        for way, stop in planes:
            over = at @ way - stop
            at -= np.outer(np.clip(over, 0, None) * (1.0 if deep else 0.94), way)
        lumps = np.array([bnoise.fractal(Vector(p * 1.7 + seed), 0.9, 2.1, 4) for p in at])
        layers = np.array([bnoise.noise(Vector((p[0] * 0.6, p[1] * 0.6, p[2] * 5.0 + seed))) for p in at])
        if deep:  # Beds of harder rock stand out in steps.
            step = np.floor((at[:, 2] + 0.25 * at[:, 0]) * 4.5)
            at[:, :2] *= (1 + 0.10 * np.array([bnoise.noise(Vector((s * 3.7, seed, 0.5))) for s in step]))[:, None]
        at *= (1 + (0.13 if deep else 0.075) * lumps + 0.035 * layers)[:, None]
        at *= np.array(size)
        shape = Shape()
        faces = [tuple(p.vertices) for p in mesh.polygons]
        flat = np.zeros_like(at)
        for a, b, c in faces:
            n = np.cross(at[b] - at[a], at[c] - at[a])
            flat[[a, b, c]] += n
        flat /= np.linalg.norm(flat, axis=1)[:, None] + 1e-9
        near = np.zeros(len(at)); count = np.zeros(len(at))
        for a, b, c in faces:
            for i, j in ((a, b), (b, c), (c, a)):
                bulge = np.dot(at[i] - at[j], flat[i]) / (np.linalg.norm(at[i] - at[j]) + 1e-9)
                near[i] += bulge; count[i] += 1; near[j] += np.dot(at[j] - at[i], flat[j]) / (np.linalg.norm(at[i] - at[j]) + 1e-9); count[j] += 1
        edge = np.clip(0.5 + near / count * 1.6, 0, 1)  # Above a half on ridges, below in hollows.
        ground = np.clip((at[:, 2] / size[2] + 0.75) / 0.8, 0, 1)
        if deep:
            for a, b, c in faces:
                own = unit(np.cross(at[b] - at[a], at[c] - at[a]))
                first = len(shape.at)
                for i in (a, b, c):
                    shape.point(at[i], own * 0.7 + flat[i] * 0.3, (at[i][0], at[i][1]), (0.45 + 0.55 * ground[i], 0.0, edge[i]))
                shape.faces.append((first, first + 1, first + 2))
        else:
            for i in range(len(at)):
                shape.point(at[i], flat[i], (at[i][0], at[i][1]), (0.45 + 0.55 * ground[i], 0.0, edge[i]))
            shape.faces = faces
        bpy.data.objects.remove(bpy.context.object)
        shape.write(f"{name}_LOD{detail}")


for old in list(bpy.data.objects):
    bpy.data.objects.remove(old)
for index, (seed, full) in enumerate([(1, 1.0), (2, 0.78), (3, 1.18)]):
    for detail in range(3):
        pine(seed, full, detail).write(f"SM_Pine{'ABC'[index]}_LOD{detail}")
    far(index, 0).write(f"SM_Pine{'ABC'[index]}_LOD3")
for index in range(2):
    for detail in range(3):
        aspen(20 + index, detail).write(f"SM_Aspen{'AB'[index]}_LOD{detail}")
    far(index, 1).write(f"SM_Aspen{'AB'[index]}_LOD3")
for index in range(4):
    for detail in range(3):
        tuft(40 + index, index >= 2, detail).write(f"SM_Grass{'ABCD'[index]}_LOD{detail}")
for index in range(2):
    for detail in range(3):
        scrub(60 + index, detail).write(f"SM_Scrub{'AB'[index]}_LOD{detail}")
rock("SM_RockA", 3, (1.0, 0.8, 0.6), 9)
rock("SM_RockB", 8, (0.9, 1.1, 0.5), 7)
rock("SM_RockC", 15, (0.7, 0.6, 0.9), 11)
rock("SM_CragA", 22, (6.0, 4.5, 7.0), 18, deep=0.32)
rock("SM_CragB", 31, (8.0, 5.0, 5.0), 16, deep=0.28)
