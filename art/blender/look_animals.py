"""Pictures of the wild animals put together as the game does it: at its joints, turned by its own sums.

blender -b --factory-startup -P art/blender/look_animals.py -- Deer Magpie ...     (no names: all)
TNWK_LOOK=stand,run limits the poses; TNWK_LOD=1 shows another level of detail.
The joints are read out of TNWKWildlifePresenter.cpp, and must be the ones the pieces were cut at (animals.json).
"""
import json
import os
import re
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
from math import cos, radians, sin
from mathutils import Matrix
import paint

LOOK = os.path.join(paint.ROOT, "Saved", "Art", "look-animals")
CODE = open(os.path.join(paint.ROOT, "Source", "TNWKAI", "Private", "Wildlife", "TNWKWildlifePresenter.cpp"), encoding="utf-8").read()
MADE = {e["mesh"]: e for e in json.load(open(os.path.join(paint.ROOT, "art", "manifest", "animals.json")))}
NAMES = ["Deer", "Buck", "Pronghorn", "Coyote", "Lion", "Rabbit", "Magpie", "Crow", "Raptor", "Waterfowl", "WaterfowlHen", "Fish"]
JOINTS = ("Neck", "Head", "LegFront", "LegHind", "Tail", "Wing")


def pivots(name):
    """The row of the code's table for one set: joint positions, then the reach and nod of the head."""
    row = re.search(r'\{ TEXT\("[a-z_]+"\), TEXT\("%s"\),(.*)\},' % name, CODE)
    if not row:
        return None
    at = [tuple(float(v) for v in m.split(",")) for m in re.findall(r"FVector\(([^)]*)\)", row.group(1))]
    tail = [float(v) for v in re.findall(r"([-\d.]+)f", row.group(1).rsplit(")", 1)[1])]
    return dict(zip(JOINTS, at)), tail


def turn(pitch=0.0, yaw=0.0, roll=0.0):
    """Unreal's FRotator, for points whose y has been turned over."""
    p, y, r = radians(pitch), radians(yaw), radians(roll)
    sp, cp, sy, cy, sr, cr = sin(p), cos(p), sin(y), cos(y), sin(r), cos(r)
    rows = [[cp * cy, cp * sy, sp], [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]]
    m = Matrix(rows).transposed()          # Unreal multiplies from the left.
    flip = Matrix.Diagonal((1, -1, 1))
    return (flip @ m @ flip).to_4x4()


def place(at):
    return Matrix.Translation((at[0], -at[1], at[2]))


def bring(name, texture):
    path = os.path.join(paint.OUT, "meshes", name)
    lod = int(os.environ.get("TNWK_LOD", "0"))
    while lod and not os.path.exists(f"{path}_LOD{lod}.fbx"):
        lod -= 1
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=f"{path}_LOD{lod}.fbx")
    thing = next(o for o in bpy.data.objects if o not in before)
    mesh = thing.data; mesh.transform(thing.matrix_world); bpy.data.objects.remove(thing)
    # Whatever units the file came in with, the manifest says how long the piece is.
    long = max(v.co[2] for v in mesh.vertices) - min(v.co[2] for v in mesh.vertices); wide = max(v.co[0] for v in mesh.vertices) - min(v.co[0] for v in mesh.vertices)
    size = MADE[name]["size"]
    mesh.transform(Matrix.Scale((size[2] + size[0]) / (long + wide), 4))
    material = bpy.data.materials.get(texture)
    if not material:
        material = bpy.data.materials.new(texture); material.use_nodes = True
        n, l = material.node_tree.nodes, material.node_tree.links
        picture = n.new("ShaderNodeTexImage"); picture.image = bpy.data.images.load(os.path.join(paint.OUT, texture + ".png")); picture.image.alpha_mode = "NONE"
        l.new(picture.outputs[0], n["Principled BSDF"].inputs["Base Color"]); n["Principled BSDF"].inputs["Roughness"].default_value = 0.9
        n["Principled BSDF"].inputs["Specular IOR Level"].default_value = 0.2
        material.use_backface_culling = True
    mesh.materials.clear(); mesh.materials.append(material)
    return mesh


def pose(name, kind):
    """The pieces of one animal and where each goes, as ATNWKWildlifePresenter::Draw works it out."""
    own = "Deer" if name == "Buck" else name
    out = []
    if own in ("Deer", "Pronghorn", "Coyote", "Lion", "Rabbit"):
        at, (reach, nod) = pivots(own)
        quick = {"stand": 0.0, "graze": 0.0, "walk": 0.12, "run": 1.0, "run2": 1.0, "far": 0.0}[kind]
        phase = {"run": 0.20, "run2": 0.70, "walk": 0.25}.get(kind, 0.0)
        down = 1.0 if kind == "graze" else 0.0
        swing = 0.0 if quick == 0 else 20 + 26 * quick
        leg = lambda walk, run: turn(swing * sin(2 * np.pi * (phase + (run if quick > 0.3 else walk))))
        hop = own == "Rabbit"
        lift = (max(0, sin(2 * np.pi * phase)) * 0.55 if hop else abs(sin(2 * np.pi * phase)) * 0.16) * quick * 100
        body = Matrix.Translation((0, 0, lift)) @ turn(cos(2 * np.pi * phase) * (16 if hop else 7) * quick - down * 5)
        if kind == "far":
            out.append(("Far", body))
        else:
            out.append(("Body", body))
            for joint, side, walk, run in (("LegFront", -1, 0.0, 0.0), ("LegFront", 1, 0.5, 0.09), ("LegHind", -1, 0.75, 0.52), ("LegHind", 1, 0.25, 0.60)):
                x, y, z = at[joint]
                out.append((joint, body @ place((x, abs(y) * side, z)) @ leg(walk, run)))
            out.append(("Tail", body @ place(at["Tail"]) @ turn(0, 8 * sin(2 * np.pi * phase))))
        neck = turn(-reach * down - 12 * quick)
        head = "Buck/Head" if name == "Buck" else "Head"
        if own == "Rabbit":
            out.append((head, body @ place(at["Head"]) @ neck))
        else:
            joint = body @ place(at["Neck"]) @ neck
            out.append(("Neck", joint))
            out.append((head, joint @ place(np.array(at["Head"]) - np.array(at["Neck"])) @ turn(nod * down)))
    elif own == "Fish":
        at, _ = pivots(own)
        out = [("Body", Matrix.Identity(4)), ("Tail", place(at["Tail"]) @ turn(0, 22))]
    elif kind in ("stand", "graze"):
        song = own in ("Magpie", "Crow")
        out = [("BodyGround", turn((14 if song else 0) - (0 if kind == "stand" else 40 if song else 62)))]
    else:
        wings = "Waterfowl" if own == "WaterfowlHen" else own
        at, _ = pivots(wings)
        x, y, z = at["Wing"]
        beat = {"fly": 6, "up": 40, "under": 6}[kind]
        out = [("BodyAir", Matrix.Identity(4)), (f"{wings}/Wing", place((x, -abs(y), z)) @ turn(0, 0, beat)), (f"{wings}/WingRight", place((x, abs(y), z)) @ turn(0, 0, -beat))]
    return [(f"SM_{own}_{piece}" if "/" not in piece else "SM_" + piece.replace("/", "_"), m) for piece, m in out]


def shoot(file, pieces, angle, lift, size, middle, tall=False):
    scene = bpy.context.scene
    for old in list(bpy.data.objects):
        bpy.data.objects.remove(old)
    for name, matrix in pieces:
        thing = bpy.data.objects.new(name, bring(name, MADE[name]["texture"])); thing.matrix_world = matrix
        scene.collection.objects.link(thing)
    cam = bpy.data.cameras.new("C"); cam.type = "ORTHO"; cam.ortho_scale = size; cam.clip_end = 5000
    eye = bpy.data.objects.new("C", cam); scene.collection.objects.link(eye); scene.camera = eye
    a, b = radians(angle), radians(lift)
    way = np.array([cos(a) * cos(b), sin(a) * cos(b), sin(b)])
    eye.location = np.array(middle) + way * 900; eye.rotation_euler = (radians(90 - lift), 0, radians(angle + 90))
    for energy, colour, tilt in ((3.4, (1, 0.94, 0.86), (radians(48), 0, radians(angle + 35))), (0.8, (0.7, 0.8, 1), (radians(65), 0, radians(angle - 60)))):
        sun = bpy.data.lights.new("S", "SUN"); sun.energy = energy; sun.color = colour; sun.angle = 0.1
        lamp = bpy.data.objects.new("S", sun); lamp.rotation_euler = tilt; scene.collection.objects.link(lamp)
    scene.world = scene.world or bpy.data.worlds.new("Sky"); scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.70, 1); scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    scene.render.engine = "CYCLES"; scene.cycles.samples = 12; scene.cycles.use_denoising = False; scene.view_settings.view_transform = "Standard"
    scene.render.threads_mode = "FIXED"; scene.render.threads = int(os.environ.get("TNWK_THREADS", "2"))
    scene.render.resolution_x, scene.render.resolution_y = 720, 600
    scene.render.filepath = os.path.join(LOOK, file + ".png")
    bpy.ops.render.render(write_still=True)


BEAST = [("stand", 82, 4, 235, (0, 0, 78)), ("three", 38, 12, 215, (0, 0, 78)), ("back", 215, 14, 215, (0, 0, 78)), ("face", 55, 6, 62, None), ("walk", 82, 4, 235, (0, 0, 78)), ("run", 75, 8, 245, (0, 0, 84)), ("run2", 285, 8, 245, (0, 0, 84)), ("graze", 60, 8, 235, (12, 0, 62)), ("far", 82, 4, 235, (0, 0, 78))]
BIRD = [("stand", 80, 5, 130, (-8, 0, 28)), ("three", 35, 14, 120, (0, 0, 28)), ("face", 62, 6, 44, None), ("fly", 40, 48, 235, (0, 0, 15)), ("under", 60, -60, 235, (0, 0, 15)), ("up", 15, 8, 200, (0, 0, 35)), ("graze", 80, 5, 130, (0, 0, 15))]
FACE = {"Deer": (77, 0, 128), "Buck": (76, 0, 142), "Pronghorn": (76, 0, 124), "Coyote": (76, 0, 108), "Lion": (88, 0, 98), "Rabbit": (70, 0, 118), "Magpie": (18, 0, 43), "Crow": (20, 0, 44), "Raptor": (17, 0, 62), "Waterfowl": (34, 0, 38), "WaterfowlHen": (34, 0, 38)}

if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else NAMES
    only = [v for v in os.environ.get("TNWK_LOOK", "").split(",") if v]
    # The code and the pieces must agree about every joint.
    for mesh, entry in MADE.items():
        found = re.match(r"joint (\w+), \((.*)\) on", entry["origin"])
        table = pivots(entry["animal"])
        if found and table and found.group(1) in table[0]:
            cut_at = [float(v) for v in found.group(2).split(",")]; code = table[0][found.group(1)]
            if [abs(v) for v in cut_at] != [abs(v) for v in code]:
                raise SystemExit(f"{mesh}: cut at {cut_at}, turned at {code}")
    os.makedirs(LOOK, exist_ok=True)
    for name in wanted:
        beast = name in ("Deer", "Buck", "Pronghorn", "Coyote", "Lion", "Rabbit")
        shots = BEAST if beast else BIRD if name != "Fish" else [("stand", 82, 4, 130, (0, 0, 0)), ("fly", 60, 55, 130, (0, 0, 0))]
        for shot, angle, lift, size, middle in shots:
            if only and shot not in only:
                continue
            kind = {"three": "stand", "back": "stand", "face": "stand"}.get(shot, shot)
            if name == "Lion" and size > 200:
                size *= 1.25
            shoot(f"{name}_{shot}", pose(name, kind), angle, lift, size, middle or FACE[name])
        print("looked at", name)
