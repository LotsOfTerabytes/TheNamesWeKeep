"""Paints the tiling ground, rock, bark and wood textures. Colour in RGB, height in alpha (for blending one into another).

blender -b --factory-startup -P art/blender/ground.py [-- name ...]
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import numpy as np
import paint

# name: source, brush size in pixels of the 1024 result, shadow-to-light colours, how much of the scan's own colour stays, edge strength
GROUND = {
    "T_Grass": ("sparse_grass", 6, [(48, 60, 38), (76, 88, 52), (104, 112, 68), (138, 138, 90)], 0.22, 0.05),
    "T_DryGrass": ("withered_grass", 6, [(78, 70, 48), (112, 101, 68), (144, 130, 90), (176, 162, 118)], 0.20, 0.05),
    "T_Dirt": ("dirt_floor", 7, [(92, 76, 60), (118, 99, 79), (138, 118, 96), (160, 141, 117)], 0.25, 0.05),
    "T_Bank": ("brown_mud_rocks_01", 7, [(56, 46, 38), (90, 75, 59), (124, 106, 85), (160, 144, 121)], 0.40, 0.08),
    "T_Forest": ("forrest_ground_01", 7, [(48, 44, 30), (80, 70, 45), (112, 94, 60), (146, 124, 82)], 0.40, 0.06),
    "T_Cliff": ("rock_face_03", 10, [(58, 56, 62), (96, 88, 86), (128, 117, 108), (164, 152, 135)], 0.35, 0.10),
    "T_Rock": ("rock_boulder_dry", 9, [(62, 60, 64), (98, 92, 88), (128, 120, 111), (160, 152, 139)], 0.35, 0.10),
    "T_Bark": ("pine_bark", 5, [(48, 34, 28), (86, 62, 47), (122, 90, 67), (158, 124, 95)], 0.35, 0.10),
    "T_Planks": ("weathered_planks", 5, [(66, 54, 44), (112, 95, 76), (148, 129, 104), (182, 164, 136)], 0.45, 0.08),
    "T_PlanksInside": ("raw_plank_wall", 5, [(86, 58, 36), (142, 102, 66), (178, 137, 92), (208, 171, 122)], 0.45, 0.08),
}

wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(GROUND)
for name in wanted:
    source, size, colours, keep, edge = GROUND[name]
    scan = paint.load(source + "_Diffuse.jpg", 1024)
    height = paint.load(source + "_Displacement.jpg", scan.shape[0])[:, :, 0]
    # Even out the scan's own light and dark patches: they would show as a repeat across a hillside.
    scan = np.clip(scan - paint.blur(scan, scan.shape[0] / 7) + scan.mean(axis=(0, 1)), 0, 1)
    strokes = paint.brush(scan, size)
    strokes = 0.8 * paint.brush(strokes, size * 0.6) + 0.2 * strokes
    colour = paint.palette(strokes, colours, keep)
    broad = paint.brush(height[:, :, None].repeat(3, axis=2), size)[:, :, 0]
    colour += (paint.edges(broad, size * 0.8) * edge)[:, :, None] * np.array([1.0, 0.96, 0.86])
    # A little drift between warm and cool, as if mixed on a palette.
    drift = paint.noise(colour.shape, 9, 5)[:, :, None] * np.array([0.010, 0.003, -0.010])
    side = min(1024, colour.shape[0])
    low, high = np.percentile(broad, [2, 98])
    paint.save(name, paint.shrink(colour + drift, side), paint.shrink(np.clip((broad - low) / (high - low), 0, 1), side))
