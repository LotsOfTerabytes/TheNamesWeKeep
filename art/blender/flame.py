"""A tongue of flame, 100 cm tall about its middle, as the campfire stretches and turns it. The material does the burning.

blender -b --factory-startup -P art/blender/flame.py
"""
import json
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
import paint

for old in list(bpy.data.objects):
    bpy.data.objects.remove(old)
bpy.context.scene.unit_settings.scale_length = 0.01
for level, (rings, sides) in enumerate(((14, 12), (8, 8), (5, 6))):
    points, faces = [], []
    for i in range(rings + 1):
        t = i / rings
        wide = 50 * (np.sin(np.pi * min(1, t * 0.86 + 0.14)) ** 0.8) * (1 - t) ** 0.55 * 1.25 if i < rings else 0.4
        lean = 9 * np.sin(t * 4.2) * t
        for k in range(sides):
            turn = 2 * np.pi * k / sides + t * 1.3
            fold = 1 + 0.16 * np.sin(3 * turn + 5 * t)
            points.append((np.cos(turn) * wide * fold + lean, np.sin(turn) * wide * fold, -50 + 100 * t))
    for i in range(rings):
        for k in range(sides):
            a, b = i * sides + k, i * sides + (k + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    mesh = bpy.data.meshes.new(f"SM_Flame_LOD{level}")
    mesh.from_pydata([tuple(map(float, p)) for p in points], [], faces)
    uv = mesh.uv_layers.new(name="UV")
    for loop in mesh.loops:
        i, k = divmod(loop.vertex_index, sides)
        uv.data[loop.index].uv = (k / sides, i / rings)
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.materials.append(bpy.data.materials.get("Flame") or bpy.data.materials.new("Flame"))
    thing = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    bpy.ops.object.select_all(action="DESELECT"); thing.select_set(True); bpy.context.view_layer.objects.active = thing
    bpy.ops.export_scene.fbx(filepath=os.path.join(paint.OUT, "meshes", mesh.name + ".fbx"), use_selection=True, object_types={"MESH"}, mesh_smooth_type="OFF", add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z")
with open(os.path.join(paint.ROOT, "art", "manifest", "effects.json"), "w", encoding="utf-8") as file:
    json.dump([{"mesh": "SM_Flame", "kind": "static", "surface": "own", "material": "M_Flame", "origin": "middle", "size": [100, 100, 100], "replaces": "the campfire's cones"}], file, indent=1)
print("built flame")
