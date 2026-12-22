"""A quick picture of the exported plants and rocks, to judge shapes before Unreal. Writes Saved/Art/preview.png."""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
from math import radians
import paint

scene = bpy.context.scene
for old in list(bpy.data.objects):
    bpy.data.objects.remove(old)


def material(name, texture, cut):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    picture = n.new("ShaderNodeTexImage")
    picture.image = bpy.data.images.load(os.path.join(paint.OUT, texture + ".png"))
    picture.image.alpha_mode = "CHANNEL_PACKED"
    light = n.new("ShaderNodeVertexColor"); light.layer_name = "Light"
    split = n.new("ShaderNodeSeparateColor"); l.new(light.outputs[0], split.inputs[0])
    dim = n.new("ShaderNodeMix"); dim.data_type = "RGBA"; dim.blend_type = "MULTIPLY"; dim.inputs[0].default_value = 1
    l.new(picture.outputs[0], dim.inputs[6]); l.new(split.outputs[0], dim.inputs[7])
    body = n["Principled BSDF"]; body.inputs["Roughness"].default_value = 0.95
    l.new(dim.outputs[2], body.inputs["Base Color"])
    if cut:
        hard = n.new("ShaderNodeMath"); hard.operation = "GREATER_THAN"; hard.inputs[1].default_value = 0.4
        l.new(picture.outputs[1], hard.inputs[0]); l.new(hard.outputs[0], body.inputs["Alpha"])
    return m


plants, stone = material("Plants", "T_Plants", True), material("Stone", "T_Rock", False)


def put(name, at, size=1.0, turn=0):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(paint.OUT, "meshes", name + ".fbx"))
    for thing in set(bpy.data.objects) - before:
        thing.location, thing.scale = at, [s * size for s in thing.scale]
        thing.rotation_euler[2] += radians(turn)
        thing.data.materials.clear()
        thing.data.materials.append(stone if "Rock" in name or "Crag" in name else plants)


put("SM_PineA_LOD0", (-9, 2, 0)); put("SM_PineB_LOD0", (-4.5, 5, 0), 0.8); put("SM_PineC_LOD0", (0, 3, 0), 1.1)
put("SM_PineA_LOD1", (4.2, 3, 0)); put("SM_PineA_LOD2", (7.6, 3, 0))
put("SM_AspenA_LOD0", (11.6, 3, 0), 0.75); put("SM_AspenB_LOD0", (14.4, 5, 0), 0.8); put("SM_AspenA_LOD1", (17.5, 3, 0), 0.75)
for i in range(4):
    for k in range(5):
        put(f"SM_Grass{'ABCD'[i]}_LOD0", (-7 + i * 2.4 + k * 0.42, -7.5 + (k % 2) * 0.5, 0), 1.0, k * 50)
put("SM_ScrubA_LOD0", (3.6, -7, 0)); put("SM_ScrubB_LOD0", (5.6, -6.6, 0), 1.2)
put("SM_RockA_LOD0", (8, -6.6, 0.2)); put("SM_RockB_LOD0", (10.6, -6, 0.2)); put("SM_RockC_LOD0", (12.6, -6.8, 0.3)); put("SM_CragA_LOD0", (24, 14, 3))
bpy.ops.mesh.primitive_plane_add(size=300)
floor = bpy.data.materials.new("Floor"); floor.use_nodes = True
floor.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.15, 0.07, 1)
bpy.context.object.data.materials.append(floor)
bpy.ops.object.light_add(type="SUN", rotation=(radians(52), 0, radians(-38)))
bpy.context.object.data.energy = 4; bpy.context.object.data.color = (1, 0.93, 0.82)
scene.world = scene.world or bpy.data.worlds.new("Sky"); scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.56, 0.78, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.8
bpy.ops.object.camera_add(location=(4.5, -21, 3.4), rotation=(radians(87), 0, 0))
scene.camera = bpy.context.object; scene.camera.data.lens = 24
scene.render.engine = "CYCLES"; scene.cycles.samples = 12; scene.cycles.use_denoising = False; scene.cycles.transparent_max_bounces = 24
scene.view_settings.view_transform = "Standard"
scene.render.resolution_x, scene.render.resolution_y = 1500, 800
scene.render.filepath = os.path.join(paint.ROOT, "Saved", "Art", "preview.png")
bpy.ops.render.render(write_still=True)
