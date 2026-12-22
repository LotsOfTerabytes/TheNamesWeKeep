"""Paints T_FarTrees: each tree seen from the side, for the crossed cards that stand in for it in the distance.

blender -b --factory-startup -P art/blender/far.py     (after nature.py)
Four across, two up: pines A to C in the bottom row, aspens A and B in the top row.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
from math import radians
import paint

WIDE, TALL = 256, 512
scene = bpy.context.scene
scene.render.engine = "CYCLES"; scene.cycles.samples = 24; scene.cycles.use_denoising = False; scene.cycles.transparent_max_bounces = 48
scene.view_settings.view_transform = "Standard"; scene.render.film_transparent = True
scene.render.resolution_x, scene.render.resolution_y = WIDE, TALL
scene.render.image_settings.file_format = "PNG"; scene.render.image_settings.color_mode = "RGBA"

m = bpy.data.materials.new("Flat"); m.use_nodes = True
n, l = m.node_tree.nodes, m.node_tree.links
n.clear()
picture = n.new("ShaderNodeTexImage"); picture.image = bpy.data.images.load(os.path.join(paint.OUT, "T_Plants.png")); picture.image.alpha_mode = "CHANNEL_PACKED"
light = n.new("ShaderNodeVertexColor"); light.layer_name = "Light"
split = n.new("ShaderNodeSeparateColor"); l.new(light.outputs[0], split.inputs[0])
dim = n.new("ShaderNodeMix"); dim.data_type = "RGBA"; dim.blend_type = "MULTIPLY"; dim.inputs[0].default_value = 1
l.new(picture.outputs[0], dim.inputs[6]); l.new(split.outputs[0], dim.inputs[7])
glow, clear, both, out = n.new("ShaderNodeEmission"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeMixShader"), n.new("ShaderNodeOutputMaterial")
hard = n.new("ShaderNodeMath"); hard.operation = "GREATER_THAN"; hard.inputs[1].default_value = 0.35
l.new(picture.outputs[1], hard.inputs[0]); l.new(hard.outputs[0], both.inputs[0]); l.new(dim.outputs[2], glow.inputs[0])
l.new(clear.outputs[0], both.inputs[1]); l.new(glow.outputs[0], both.inputs[2]); l.new(both.outputs[0], out.inputs[0])

sheet = np.zeros((TALL * 2, WIDE * 4, 3), dtype=np.float32)
cover = np.zeros((TALL * 2, WIDE * 4), dtype=np.float32)
for name, column, row in (("PineA", 0, 0), ("PineB", 1, 0), ("PineC", 2, 0), ("AspenA", 0, 1), ("AspenB", 1, 1)):
    for old in list(bpy.data.objects):
        bpy.data.objects.remove(old)
    bpy.ops.import_scene.fbx(filepath=os.path.join(paint.OUT, "meshes", f"SM_{name}_LOD0.fbx"))
    for thing in bpy.data.objects:
        thing.data.materials.clear(); thing.data.materials.append(m)
    bpy.ops.object.camera_add(location=(0, -30, 5.1), rotation=(radians(90), 0, 0))
    scene.camera = bpy.context.object
    scene.camera.data.type = "ORTHO"; scene.camera.data.ortho_scale = 10.6  # The taller side: -0.2 to 10.4 m.
    file = os.path.join(paint.OUT, "far_part.png")
    scene.render.filepath = file
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(file, check_existing=False)
    image.colorspace_settings.name = "Non-Color"; image.alpha_mode = "CHANNEL_PACKED"
    pixels = np.empty(WIDE * TALL * 4, dtype=np.float32); image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    pixels = pixels.reshape(TALL, WIDE, 4)
    ink = pixels[:, :, 3]
    # Carry the tree's colour out past its edge, so no pale rim shows.
    spread = paint.blur(ink, 6) + 1e-4
    around = paint.blur(pixels[:, :, :3] * ink[:, :, None], 6) / spread[:, :, None]
    mean = (pixels[:, :, :3] * ink[:, :, None]).sum(axis=(0, 1)) / ink.sum()
    around = np.where(spread[:, :, None] > 0.02, around, mean)
    sheet[row * TALL:(row + 1) * TALL, column * WIDE:(column + 1) * WIDE] = np.where(ink[:, :, None] > 0.5, pixels[:, :, :3], around)
    cover[row * TALL:(row + 1) * TALL, column * WIDE:(column + 1) * WIDE] = np.clip(ink * 1.25, 0, 1)
os.remove(file)
paint.save("T_FarTrees", sheet, cover)
