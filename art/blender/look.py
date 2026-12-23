"""Pictures of finished figures, for judging them.

blender -b --factory-startup -P art/blender/look.py -- Amos [HorseBay ...]     a turnaround of each, to Saved/Art/look
                                                   -- --heads Nell Rosa        a row of faces from TNWK_SKETCH heads, to Saved/Art/look/heads_*.png
                                                   -- --faces Nell Rosa        the same from finished figures
                                                   -- --pose Nell Amos         standing, walking, sitting and riding, to Saved/Art/look/pose_<Name>.png
                                                   -- --sheet Nell Rosa …      a row to a person, standing, sitting, riding and close, to Saved/Art/look/sheet.png
                                                   -- --cast [--black] Amos …  a line-up at the game's scales, to Saved/Art/cast.png or cast_black.png
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
from math import cos, radians, sin
from mathutils import Matrix, Vector
import paint

ART = os.path.join(paint.ROOT, "Saved", "Art")
SCALES = dict(nell=.95, bea=.97, rosa=.96, tom=1.03, silas=1.0, june=.95, nathan=1.04, archie=.65, road_man=1.02, road_man_2=.98, clerk=.99, guard=1.02, driver=1.0, harker=1.03, pike=.97, dane=1.0, suit=1.0, girl=.77, foreman=1.03,
              bertha=.96, worker=1.01, workerb=.99, hired=1.03, nell1910=.95, greta=.96, anders=1.04, moody=.95, tanner=1.02, crane=.94, walt=1.02, ida=.95, lucy=.72, workerwoman=.96, judge=1.0, prosecutor=1.04, courier=.96, apprentice=.94,
              amosprison=1.0, rosa1910=.96, tom1910=.95, june1910=.95, nathan1910=1.04, archie1910=.88, silas1910=1.0, bertha1910=.94)
scene = bpy.context.scene


def clear():
    for old in list(bpy.data.objects):
        bpy.data.objects.remove(old)


def load(name, sketch=False):
    """The figure's objects, its mesh wearing its own texture."""
    folder, pictures = (os.path.join(ART, "sketch"),) * 2 if sketch else (ART, paint.OUT)
    with bpy.data.libraries.load(os.path.join(folder, f"figure_{name.lower()}.blend")) as (there, here):
        here.objects = [o for o in there.objects]
    body = next(o for o in here.objects if o and o.type == "MESH")
    material = bpy.data.materials.new("Look"); material.use_nodes = True
    n, l = material.node_tree.nodes, material.node_tree.links
    picture = n.new("ShaderNodeTexImage"); picture.image = bpy.data.images.load(os.path.join(pictures, f"T_{name}.png")); picture.image.alpha_mode = "NONE"
    l.new(picture.outputs[0], n["Principled BSDF"].inputs["Base Color"]); n["Principled BSDF"].inputs["Roughness"].default_value = 0.85
    body.data.materials.clear(); body.data.materials.append(material)
    return body, next((o for o in here.objects if o and o.type == "ARMATURE"), None)


def light(black=False):
    if not black:
        for energy, colour, turn in ((3.6, (1, 0.94, 0.84), (radians(50), 0, radians(55))), (0.9, (0.7, 0.8, 1), (radians(60), 0, radians(160)))):
            sun = bpy.data.lights.new("S", "SUN"); sun.energy = energy; sun.color = colour; sun.angle = 0.1
            lamp = bpy.data.objects.new("S", sun); lamp.rotation_euler = turn; scene.collection.objects.link(lamp)
    scene.world = scene.world or bpy.data.worlds.new("Sky"); scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.70, 1); scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.6


def shoot(path, across, up, width, pixels, samples=16):
    cam = bpy.data.cameras.new("C"); cam.type = "ORTHO"; cam.sensor_fit = "HORIZONTAL"; cam.ortho_scale = width; cam.clip_end = 5000
    eye = bpy.data.objects.new("C", cam); eye.location = (900, across, up); eye.rotation_euler = (radians(90), 0, radians(90)); scene.collection.objects.link(eye); scene.camera = eye
    scene.render.engine = "CYCLES"; scene.cycles.samples = samples; scene.cycles.use_denoising = False; scene.view_settings.view_transform = "Standard"
    scene.render.threads_mode = "FIXED"; scene.render.threads = int(os.environ.get("TNWK_THREADS", "12"))
    scene.render.resolution_x, scene.render.resolution_y = pixels
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def turnaround(name):
    clear()
    body, _ = load(name)
    horse = "horse" in name.lower() or name.lower().startswith("team")
    shots = [("full", 25, 92, 215, (0, 0)), ("side", 90, 92, 215, (0, 0)), ("back", 205, 92, 215, (0, 0)), ("face", 22, 162, 46, (3, 0)), ("profile", 88, 162, 46, (3, 0))] if not horse else [("front", 30, 110, 300, (0, 0)), ("side", 90, 110, 300, (0, 0)), ("back", 215, 110, 300, (0, 0)), ("head", 50, 175, 110, (105, 0)), ("legs", 75, 50, 130, (0, 0))]
    for part, angle, up, size, (x, y) in shots:
        for old in list(scene.collection.objects):
            scene.collection.objects.unlink(old)
        turned = bpy.data.objects.new("Turn", body.data); turned.rotation_euler[2] = radians(-angle)
        scene.collection.objects.link(turned)
        light()
        pixels = (560, 900) if not horse else (760, 700)
        # `size` is the longer side of the picture.
        shoot(os.path.join(ART, "look", f"{name}_{part}.png"), x * sin(radians(-angle)), up, size * pixels[0] / max(pixels), pixels)


def heads(names, sketch):
    """Each face from three sides, a column to a person."""
    for start in range(0, len(names), 5):
        some = names[start:start + 5]
        clear()
        wide = 38
        for i, name in enumerate(some):
            body, _ = load(name, sketch)
            # A child's head is larger in sculpting space: shown at the same size as the rest.
            for row, angle in enumerate((8, 38, 88)):
                turned = bpy.data.objects.new("Turn", body.data); scene.collection.objects.link(turned)
                turned.matrix_world = Matrix.Translation((0, i * wide, -row * 44)) @ Matrix.Rotation(radians(-angle), 4, "Z") @ Matrix.Translation((-2, 0, 0))
                if not sketch:  # Only from the collar up.
                    slab = turned.modifiers.new("Cut", "BOOLEAN")
                    turned.modifiers.remove(slab)
            if not sketch:
                break
        light()
        if sketch:
            shoot(os.path.join(ART, "look", f"heads_{start // 5}.png"), (len(some) - 1) * wide / 2, 163 - 44, len(some) * wide, (len(some) * 380, 1320))


POSES = {
    "stand": {},
    "walk": dict(hip_l=(24, 0), hip_r=(-24, 0), knee_l=-6, knee_r=-34, shoulder_l=(-18, 5), shoulder_r=(18, 5), elbow_l=20, elbow_r=28),
    "sit": dict(hip_l=(86, -6), hip_r=(86, -6), knee_l=-84, knee_r=-84, shoulder_l=(30, -5), shoulder_r=(30, -5), elbow_l=58, elbow_r=58),
    "ride": dict(hip_l=(42, 32), hip_r=(42, 32), knee_l=-58, knee_r=-58, shoulder_l=(22, 5), shoulder_r=(22, 5), elbow_l=58, elbow_r=58),
}


def pose(rig, how):
    """Forward and outward turns at each joint, as UTNWKGreyboxFigure makes them."""
    for bone in rig.pose.bones:
        if bone.name not in how:
            continue
        turn = how[bone.name]
        pitch, out = turn if isinstance(turn, tuple) else (turn, 0)
        side = 1 if bone.name.endswith("_l") else -1
        # Swung out first, then lifted forward, about the joint, in the parent's space.
        spin = Matrix.Rotation(radians(-pitch), 4, "Y") @ Matrix.Rotation(radians(out * side), 4, "X")
        rest = bone.bone.matrix_local
        at = Matrix.Translation(rest.to_translation())
        change = at @ spin @ at.inverted()
        bone.matrix_basis = rest.inverted() @ change @ rest


def posed(name):
    clear()
    spots = []
    for i, (label, how) in enumerate(POSES.items()):
        views = {"stand": (30,), "walk": (75,), "sit": (35, 90, 200), "ride": (20, 90, 200)}[label]
        for angle in views:
            body, rig = load(name)
            for thing in (body, rig):
                scene.collection.objects.link(thing)
            pose(rig, how)
            rig.matrix_world = Matrix.Translation((0, len(spots) * 118, 0)) @ Matrix.Rotation(radians(-angle), 4, "Z")
            spots.append(label)
    light()
    shoot(os.path.join(ART, "look", f"pose_{name}.png"), (len(spots) - 1) * 59, 88, len(spots) * 118, (1960, 460), 12)


def sheet(names):
    """A row to a person: front, side, back, sitting, riding, riding from behind, and the face, larger."""
    clear()
    views = (("stand", 25), ("stand", 90), ("stand", 200), ("sit", 60), ("ride", 25), ("ride", 160), ("face", 28))
    for row, name in enumerate(names):
        for column, (how, angle) in enumerate(views):
            body, rig = load(name)
            for thing in (body, rig):
                scene.collection.objects.link(thing)
            pose(rig, POSES.get(how, {}))
            size = 4.0 if how == "face" else 1.0
            if how == "face":  # Only the head, cut off at the collar.
                mesh = body.data; keep = [v.co.z > 141 for v in mesh.vertices]
                import bmesh
                b = bmesh.new(); b.from_mesh(mesh); bmesh.ops.delete(b, geom=[v for v, k in zip(b.verts, keep) if not k], context="VERTS"); b.to_mesh(mesh); b.free()
            rig.matrix_world = Matrix.Translation((0, column * 105 + (28 if how == "face" else 0), -row * 200 - (160 * size - 85 if how == "face" else 0))) @ Matrix.Rotation(radians(-angle), 4, "Z") @ Matrix.Scale(size, 4)
    light()
    wide = len(views) * 105 + 55
    shoot(os.path.join(ART, "look", "sheet.png"), wide / 2 - 55, 92 - (len(names) - 1) * 100, wide, (1900, int(1900 * 200 * len(names) / wide)), 14)


def cast(names, black):
    clear()
    rows = [names] if black or len(names) <= 8 else [names[:8], names[8:]]
    for row, some in enumerate(rows):
        for i, name in enumerate(some):
            body, _ = load(name)
            scale = SCALES.get(name.lower(), 1.0)
            thing = bpy.data.objects.new("Turn", body.data); scene.collection.objects.link(thing)
            thing.matrix_world = Matrix.Translation((0, (i + (8 - len(some)) / 2 * (len(rows) > 1)) * 92, -row * 205)) @ Matrix.Rotation(radians(-18), 4, "Z") @ Matrix.Scale(scale, 4)
            if black:
                body.data.materials.clear(); m = bpy.data.materials.new("Black"); m.use_nodes = True
                m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0, 0, 0, 1); m.node_tree.nodes["Principled BSDF"].inputs["Specular IOR Level"].default_value = 0
                body.data.materials.append(m)
    light(black)
    most = max(len(r) for r in rows)
    shoot(os.path.join(ART, "cast_black.png" if black else "cast.png"), (most - 1) * 46, 98 - (len(rows) - 1) * 102, most * 92 + 10, (most * 240, 560 * len(rows)), 24)


if __name__ == "__main__":
    asked = sys.argv[sys.argv.index("--") + 1:]
    flags, names = [a for a in asked if a.startswith("--")], [a for a in asked if not a.startswith("--")]
    if "--heads" in flags:
        heads(names, True)
    elif "--pose" in flags:
        for each in names:
            posed(each)
    elif "--sheet" in flags:
        sheet(names)
    elif "--cast" in flags:
        cast(names, "--black" in flags)
    else:
        for each in names:
            turnaround(each)
