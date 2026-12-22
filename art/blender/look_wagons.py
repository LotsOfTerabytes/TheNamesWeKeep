"""Pictures of teams, wagons and moving horses, for judging the work of horse.py and wagons.py.

blender -b --factory-startup -P art/blender/look_wagons.py -- turn:TeamBrown pose:HorseBay part:WagonBody ride:wagon ride:coach
Pictures go to Saved/Art/look-wagons/.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
from math import cos, radians, sin
from mathutils import Matrix, Vector
import paint

FILES = os.path.join(paint.ROOT, "Saved", "Art")
if os.environ.get("TNWK_TRY"):
    FILES = os.path.join(FILES, "try"); paint.OUT = FILES
OUT = os.path.join(paint.ROOT, "Saved", "Art", "look-wagons")
os.makedirs(OUT, exist_ok=True)
scene = bpy.context.scene
materials = {}


def material(texture):
    if texture not in materials:
        m = bpy.data.materials.new("Look" + texture); m.use_nodes = True
        n, l = m.node_tree.nodes, m.node_tree.links
        picture = n.new("ShaderNodeTexImage"); picture.image = bpy.data.images.load(os.path.join(paint.OUT, texture + ".png")); picture.image.alpha_mode = "NONE"
        l.new(picture.outputs[0], n["Principled BSDF"].inputs["Base Color"]); n["Principled BSDF"].inputs["Roughness"].default_value = 0.85
        materials[texture] = m
    return materials[texture]


def clear():
    for old in list(bpy.data.objects):
        bpy.data.objects.remove(old)


def dress(thing, texture):
    thing.data.materials.clear(); thing.data.materials.append(material(texture))


def figure(name, at=(0, 0, 0)):
    with bpy.data.libraries.load(os.path.join(FILES, f"figure_{name.lower()}.blend")) as (there, here):
        here.objects = [o for o in there.objects]
    rig = next(o for o in here.objects if o.type == "ARMATURE"); body = next(o for o in here.objects if o.type == "MESH")
    for o in (rig, body):
        scene.collection.objects.link(o)
    dress(body, "T_" + name)
    rig.location = at
    return rig, body


def piece(name, level=0, at=(0, 0, 0), turned=False, texture=None):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(paint.OUT, "meshes", f"SM_{name}_LOD{level}.fbx"))
    thing = next(o for o in bpy.data.objects if o not in before and o.type == "MESH")
    size = max(thing.dimensions)
    grown = 100.0 if size < 6 else 1.0
    turn = Matrix.Rotation(radians(180), 4, "Z") if turned else Matrix()
    thing.matrix_world = Matrix.Translation(at) @ turn @ Matrix.Scale(grown, 4) @ thing.matrix_world
    dress(thing, texture or ("T_Coach" if "Coach" in name else "T_Wagon"))
    return thing


def swing(rig, bone, forward=0.0, yaw=0.0):
    """As the game turns a joint: forward is towards +x for something that hangs, up for something that stands ahead."""
    b = rig.pose.bones[bone]
    own = b.bone.matrix_local.to_3x3()
    want = Matrix.Rotation(radians(yaw), 3, "Z") @ Matrix.Rotation(radians(-forward), 3, "Y")
    b.matrix_basis = (own.inverted() @ want @ own).to_4x4()


def shoot(file, angle, height, across, aim=(0, 0), size=(760, 700), above=0.0, ground=True):
    """From `angle` degrees round (0 is from the front, 90 from its left), looking down `above` degrees."""
    for old in [o for o in scene.collection.objects if o.type in ("CAMERA", "LIGHT") or o.name.startswith("Ground")]:
        bpy.data.objects.remove(old)
    a, up = radians(angle), radians(above)
    way = Vector((cos(a) * cos(up), sin(a) * cos(up), sin(up)))
    cam = bpy.data.cameras.new("C"); cam.type = "ORTHO"; cam.ortho_scale = across; cam.clip_end = 9000
    eye = bpy.data.objects.new("C", cam); eye.location = Vector((aim[0], aim[1], height)) + way * 2500; eye.rotation_euler = way.to_track_quat("Z", "Y").to_euler()
    scene.collection.objects.link(eye); scene.camera = eye
    for energy, colour, tilt, round_ in ((3.6, (1, 0.94, 0.84), 48, angle + 40), (0.9, (0.7, 0.8, 1), 60, angle - 70)):
        sun = bpy.data.lights.new("S", "SUN"); sun.energy = energy; sun.color = colour; sun.angle = 0.1
        lamp = bpy.data.objects.new("S", sun); lamp.rotation_euler = Vector((cos(radians(round_)) * sin(radians(tilt)), sin(radians(round_)) * sin(radians(tilt)), cos(radians(tilt)))).to_track_quat("Z", "Y").to_euler()
        scene.collection.objects.link(lamp)
    if ground:
        plate = bpy.data.meshes.new("Ground"); plate.from_pydata([(-2000, -2000, 0), (2000, -2000, 0), (2000, 2000, 0), (-2000, 2000, 0)], [], [(0, 1, 2, 3)])
        m = bpy.data.materials.get("Floor") or bpy.data.materials.new("Floor"); m.use_nodes = True; m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.30, 0.26, 0.20, 1); m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 1
        plate.materials.append(m)
        scene.collection.objects.link(bpy.data.objects.new("Ground", plate))
    scene.world = scene.world or bpy.data.worlds.new("Sky"); scene.world.use_nodes = True
    back = scene.world.node_tree.nodes["Background"]; back.inputs[0].default_value = (0.55, 0.62, 0.70, 1); back.inputs[1].default_value = 0.6
    scene.render.engine = "CYCLES"; scene.cycles.samples = 14; scene.cycles.use_denoising = False; scene.view_settings.view_transform = "Standard"
    scene.render.threads_mode = "FIXED"; scene.render.threads = int(os.environ.get("TNWK_THREADS", "12"))
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = os.path.join(OUT, file + ".png")
    bpy.ops.render.render(write_still=True)


POSES = {
    "a": dict(fl=(28, 0), fr=(-28, -31), bl=(-28, -31), br=(28, 0), nod=5, yaw=0),
    "b": dict(fl=(-28, -31), fr=(28, 0), bl=(28, 0), br=(-28, -31), nod=-5, yaw=25),
    "c": dict(fl=(28, -31), fr=(28, -31), bl=(28, -31), br=(28, -31), nod=0, yaw=-25),
    "d": dict(fl=(-28, 0), fr=(-28, 0), bl=(-28, 0), br=(-28, 0), nod=5, yaw=25),
}


def pose(rig, p):
    for leg in ("fl", "fr", "bl", "br"):
        swing(rig, "hip_" + leg, p[leg][0]); swing(rig, "knee_" + leg, p[leg][1])
    swing(rig, "neck", p["nod"], p["yaw"])


if __name__ == "__main__":
    for ask in sys.argv[sys.argv.index("--") + 1:]:
        kind, name = ask.split(":")
        clear()
        if kind == "turn":
            figure(name)
            for part, angle, up, size, aim, above in (("1front", 35, 112, 300, (0, 0), 0), ("2side", 90, 112, 300, (0, 0), 0), ("3back", 215, 112, 300, (0, 0), 12), ("4head", 60, 175, 105, (105, 0), 0), ("5neck", 75, 150, 130, (55, 0), 20), ("6legs", 105, 50, 150, (0, 0), 0)):
                shoot(f"{name}_{part}", angle, up, size, aim, above=above)
        elif kind == "pose":
            rig, body = figure(name)
            for key, p in POSES.items():
                pose(rig, p)
                shoot(f"{name}_pose_{key}1", 90, 112, 300)
                shoot(f"{name}_pose_{key}2", 40 if key in "ac" else 150, 118, 270, (0, 0), above=18)
        elif kind == "brief":
            rig, body = figure(name)
            for part, angle, up, size, aim, above in (("1side", 90, 112, 290, (15, 0), 5), ("2behind", 200, 120, 230, (-10, 0), 18), ("3head", 55, 175, 105, (105, 0), 5)):
                shoot(f"{name}_brief{part}", angle, up, size, aim, above=above)
            pose(rig, POSES["b"]); shoot(f"{name}_brief4moving", 130, 118, 290, above=15)
        elif kind == "small":
            for i, thing in enumerate(("FlourSack", "Strongbox", "StrongboxOpen", "StrongboxLid")):
                piece(thing, 0, ((i - 1.5) * 85, 0, 10 if thing.endswith("Lid") else 0), texture="T_Wagon")
            shoot("z_small", 255, 20, 350, above=28)
            clear()
            for i, (thing, x, z) in enumerate((("WagonBody", 0, 0), ("CoachBody", 0, 0))):
                for level in (1, 2):
                    piece(thing, level, ((level - 1.5) * 380, i * 330, 0))
                    for wx in (-95, 95):
                        for wy in (-74, 74):
                            piece("CoachWheel" if i else "Wheel", level, ((level - 1.5) * 380 + wx, i * 330 + wy, 52), wy > 0)
            shoot("z_levels", 285, 60, 900, (0, 165), above=25)
        elif kind == "near":
            figure(name)
            for part, angle, up, size, aim, above in (("1face", 70, 182, 62, (118, 0), 0), ("2brow", 20, 185, 60, (118, 0), 5), ("3tack", 80, 128, 95, (0, 0), 12), ("4chest", 40, 128, 110, (55, 0), 5), ("5rump", 150, 120, 120, (-50, 0), 15), ("6feet", 70, 15, 60, (54, 0), 8)):
                shoot(f"{name}_near{part}", angle, up, size, aim, above=above)
        elif kind == "part":
            name, *level = name.split("@")
            thing = piece(name, int(level[0]) if level else 0)
            box = [thing.matrix_world @ Vector(c) for c in thing.bound_box]
            low, high = [min(c[i] for c in box) for i in range(3)], [max(c[i] for c in box) for i in range(3)]
            big = max(high[i] - low[i] for i in range(3)) * 1.12; middle = [(a + b) / 2 for a, b in zip(low, high)]
            print(name, "from", np.round(low, 1), "to", np.round(high, 1), len(thing.data.polygons), "polygons")
            tag = f"{name}{level[0] if level else ''}"
            for part, angle, above in (("1", 40, 18), ("2", 90, 0), ("3", 215, 25)):
                shoot(f"{tag}_{part}", angle, middle[2], big, middle[:2], above=above, ground=low[2] > -1)
        elif kind == "ride":
            name, *level = name.split("@")
            level = int(level[0]) if level else 0
            coach = name == "coach"
            piece("CoachBody" if coach else "WagonBody", level); piece("PoleAndTrees", level, texture="T_Wagon")
            for x in (-95, 95):
                for y in (-74, 74):
                    piece("CoachWheel" if coach else "Wheel", level, (x, y, 52), y > 0)
            for y, horse in ((-48, "TeamBrown"), (48, "TeamGrey")):
                if os.path.exists(os.path.join(paint.OUT, f"T_{horse}.png")):
                    figure(horse, (290, y, 0))
            tag = f"{name}{level or ''}"
            for part, angle, up, size, aim, above in (("1front", 35, 110, 560, (130, 0), 14), ("2side", 90, 110, 620, (145, 0), 3), ("3back", 215, 110, 400, (0, 0), 20), ("4seat", 60, 130, 240, (90, 0), 25), ("5hitch", 100, 95, 260, (250, 0), 30), ("6low", 250, 80, 330, (0, 0), 6)):
                shoot(f"{tag}_{part}", angle, up, size, aim, above=above)
