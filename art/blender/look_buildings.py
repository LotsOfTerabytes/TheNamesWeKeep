"""Pictures of the finished buildings and props, read back from their FBX files, to judge before Unreal.

blender -b --factory-startup -P art/blender/look_buildings.py -- [view ...]      Writes Saved/Art/look-buildings/<view>.png
Places are in Unreal's axes, as in the C++; put() turns y over.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from math import radians
from mathutils import Vector
import paint

OUT = os.path.join(paint.ROOT, "Saved", "Art", "look-buildings")
scene = bpy.context.scene
scene.unit_settings.scale_length = 0.01  # One unit is a centimetre, as in buildings.py.
SHEETS = {}  # mesh: painted sheet, read from the manifest
import json
for topic in ("buildings", "props", "county", "things"):
    file = os.path.join(paint.ROOT, "art", "manifest", topic + ".json")
    if os.path.exists(file):
        for e in json.load(open(file, encoding="utf8")):
            if e.get("surface") == "painted":
                SHEETS[e["mesh"]] = e["texture"]


def material(name, tiled=True, glow=0.0, colour=None):
    key = f"{name}{'' if tiled else ' painted'}{glow}"
    old = bpy.data.materials.get(key)
    if old:
        return old
    m = bpy.data.materials.new(key); m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    body = n["Principled BSDF"]; body.inputs["Roughness"].default_value = 0.9; body.inputs["Specular IOR Level"].default_value = 0.15
    if colour:
        body.inputs["Base Color"].default_value = (*colour, 1)
        if glow:
            body.inputs["Emission Color"].default_value = (*colour, 1); body.inputs["Emission Strength"].default_value = glow
        return m
    picture = n.new("ShaderNodeTexImage"); picture.image = bpy.data.images.load(os.path.join(paint.OUT, name + ".png"), check_existing=True); picture.image.alpha_mode = "CHANNEL_PACKED"
    side = n.new("ShaderNodeNewGeometry"); front = n.new("ShaderNodeMath"); front.operation = "SUBTRACT"; front.inputs[0].default_value = 1
    l.new(side.outputs["Backfacing"], front.inputs[1]); l.new(front.outputs[0], body.inputs["Alpha"])  # One-sided, as in the game: a hole shows as a hole.
    if not tiled:
        l.new(picture.outputs[0], body.inputs["Base Color"])
        return m
    light = n.new("ShaderNodeVertexColor"); light.layer_name = "Light"
    split = n.new("ShaderNodeSeparateColor"); l.new(light.outputs[0], split.inputs[0])
    # As the game's own material does it: shade is cool and never black; each board has its own tone.
    reach = n.new("ShaderNodeMix"); reach.data_type = "RGBA"; reach.inputs[6].default_value = (0.42, 0.45, 0.51, 1); reach.inputs[7].default_value = (1.06, 1.04, 1.0, 1); l.new(split.outputs[0], reach.inputs[0])
    tone = n.new("ShaderNodeMapRange"); tone.inputs[3].default_value = 0.80; tone.inputs[4].default_value = 1.20; l.new(split.outputs[2], tone.inputs[0])
    a = n.new("ShaderNodeVectorMath"); a.operation = "MULTIPLY"; l.new(picture.outputs[0], a.inputs[0]); l.new(reach.outputs[2], a.inputs[1])
    b = n.new("ShaderNodeVectorMath"); b.operation = "SCALE"; l.new(a.outputs[0], b.inputs[0]); l.new(tone.outputs[0], b.inputs[3])
    l.new(b.outputs[0], body.inputs["Base Color"])
    return m


STOCK = {}


def put(name, at=(0, 0, 0), yaw=0.0, level=0, pitch=0.0, roll=0.0, scale=(1, 1, 1), glow=0.0):
    key = (name, level, glow)
    if key not in STOCK:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=os.path.join(paint.OUT, "meshes", f"{name}_LOD{level}.fbx"))
        thing = next(o for o in set(bpy.data.objects) - before if o.type == "MESH")
        mesh = thing.data; mesh.transform(thing.matrix_world)
        for slot in range(len(mesh.materials)):
            own = mesh.materials[slot].name.split(".")[0]
            mesh.materials[slot] = material("Glow", glow=glow, colour=(1.0, 0.80, 0.52)) if glow else material(SHEETS[name], False) if name in SHEETS else material(own)
        for made in set(bpy.data.objects) - before:
            bpy.data.objects.remove(made)
        STOCK[key] = mesh
    thing = bpy.data.objects.new(name, STOCK[key])
    thing.location = (at[0], -at[1], at[2]); thing.rotation_euler = (radians(-roll), radians(-pitch), radians(-yaw)); thing.scale = scale
    scene.collection.objects.link(thing)
    return thing


def clear():
    for old in list(scene.collection.objects):
        bpy.data.objects.remove(old)


def day(height=38, way=35, ground=True, z=0.0):
    sun = bpy.data.lights.new("Sun", "SUN"); sun.energy = 4.2; sun.color = (1, 0.93, 0.80); sun.angle = 0.02
    lamp = bpy.data.objects.new("Sun", sun); lamp.rotation_euler = (radians(90 - height), 0, radians(way)); scene.collection.objects.link(lamp)
    sky((0.50, 0.62, 0.82), 0.85)
    if ground:
        floor(z)


def sky(colour, strength):
    scene.world = scene.world or bpy.data.worlds.new("Sky"); scene.world.use_nodes = True
    back = scene.world.node_tree.nodes["Background"]; back.inputs[0].default_value = (*colour, 1); back.inputs[1].default_value = strength


def floor(z=0.0):
    mesh = bpy.data.meshes.new("Ground"); s = 9000
    mesh.from_pydata([(-s, -s, z), (s, -s, z), (s, s, z), (-s, s, z)], [], [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new(name="UV"); uv.data.foreach_set("uv", [0, 0, 45, 0, 45, 45, 0, 45])
    mesh.materials.append(material("T_Dirt", False)); scene.collection.objects.link(bpy.data.objects.new("Ground", mesh))


def lamp(at, power, colour=(1.0, 0.86, 0.66), size=8.0):
    light = bpy.data.lights.new("Lamp", "POINT"); light.energy = power; light.color = colour; light.shadow_soft_size = size
    thing = bpy.data.objects.new("Lamp", light); thing.location = (at[0], -at[1], at[2]); scene.collection.objects.link(thing)


def shoot(view, eye, to, lens=24, size=(832, 546), samples=16):
    cam = bpy.data.cameras.new("Eye"); cam.lens = lens; cam.clip_end = 60000; cam.clip_start = 5
    thing = bpy.data.objects.new("Eye", cam); thing.location = (eye[0], -eye[1], eye[2])
    thing.rotation_euler = (Vector((to[0], -to[1], to[2])) - thing.location).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(thing); scene.camera = thing
    scene.render.engine = "CYCLES"; scene.cycles.samples = samples; scene.cycles.use_denoising = True; scene.cycles.max_bounces = 4; scene.cycles.transparent_max_bounces = 16
    scene.render.threads_mode = "FIXED"; scene.render.threads = int(os.environ.get("TNWK_THREADS", "3"))
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = os.path.join(OUT, view + ".png")
    bpy.ops.render.render(write_still=True)


def room(level=0, roof=True, dressed=True):
    at = (0, 1200, 0)
    put("SM_ReadingRoom", at, level=level); put("SM_ReadingRoomFloor", at, level=level); put("SM_ChalkPress", (0, 1300, 0), level=level)
    if roof:
        put("SM_ReadingRoomRoof", at, level=level)


VIEWS = {}


def view(maker):
    VIEWS[maker.__name__] = maker
    return maker


@view
def room_front():
    day(); room(); put("SM_Door", (-185, 861, 0), roll=6)
    shoot("room_front", (-330, 120, 170), (20, 900, 190))


@view
def room_corner():
    day(way=60); room(); put("SM_Door", (-42, 906, 0), 88)
    shoot("room_corner", (900, 450, 230), (150, 1100, 170))


@view
def room_west():
    day(way=-60); room()
    shoot("room_west", (-1050, 1750, 230), (-200, 1200, 200))


@view
def room_inside():
    sky((0.03, 0.05, 0.10), 0.5); room(); lamp((-210, 1190, 212), 70000 * 3)
    shoot("room_inside", (330, 960, 165), (-250, 1300, 130), lens=20)


@view
def room_inside_door():
    sky((0.03, 0.05, 0.10), 0.5); room(); lamp((-210, 1190, 212), 70000 * 3)
    shoot("room_inside_door", (-300, 1440, 165), (200, 950, 130), lens=20)


@view
def room_levels():
    day()
    for k in range(3):
        for name in ("SM_ReadingRoom", "SM_ReadingRoomRoof"):
            put(name, (-1100 + 1100 * k, 1600, 0), level=k)
    shoot("room_levels", (0, -500, 260), (0, 1600, 180), lens=24)


def supper():
    """The room as supper finds it, placed by the C++."""
    room()
    put("SM_Table", (-210, 1190, 0), 90)
    from math import cos, sin
    def on(x, y): return (-210 - y, 1190 + x)
    put("SM_StewPot", (*on(0, 0), 75.5), 30)
    for p in range(8):
        a = (-62 + 62 * (p % 3)) if p < 6 else (-80 if p == 6 else 80); c = (-28 if p < 3 else 28) if p < 6 else 0
        put("SM_Bowl", (*on(a, c), 75.5)); put("SM_Cup", (*on(a + 14, c * 0.75), 75.5), p * 70)
    for q in range(6):
        put("SM_Stool", (*on(-65 + 65 * (q % 3), -85 if q < 3 else 85), 0), q * 50)
    put("SM_Stool", (*on(-125, 0), 0)); put("SM_Stool", (*on(125, 0), 0), 40)
    put("SM_HangingLamp", (-210, 1190, 232)); put("SM_HangingLampGlass", (-210, 1190, 232), glow=6)
    put("SM_Stove", (300, 1010, 0)); put("SM_StovePipe", (315, 1010, 90)); put("SM_CoffeePot", (290, 1018, 90), 200)
    put("SM_Bedroll", (290, 1330, 0)); put("SM_CalendarPage", (180, 1487, 150)); put("SM_Shelf", (-60, 1490, 175)); put("SM_Crate", (345, 1190, 0), 90)
    sky((0.03, 0.05, 0.10), 0.6); lamp((-210, 1190, 196), 2600000, size=5)


@view
def p_supper():
    supper(); shoot("p_supper", (250, 960, 170), (-230, 1270, 105), lens=20)


@view
def p_stove():
    supper(); shoot("p_stove", (-20, 1090, 160), (330, 1190, 85), lens=17)


@view
def p_table():
    supper(); shoot("p_table", (-60, 1075, 150), (-215, 1200, 72), lens=26)


@view
def f_front():
    day(height=48, way=-25); room(); put("SM_Door", (-185, 861, 0), roll=6); put("SM_StovePipe", (315, 1010, 90)); put("SM_Lantern", (110, 835, 236)); put("SM_LanternGlass", (110, 835, 236))
    put("SM_WindowBoards", (413, 1050, 150), 90); put("SM_WindowBoards", (413, 1350, 150), 90); put("SM_CompanyHouse", (1400, 1600, 0))
    shoot("f_front", (620, 230, 190), (120, 1000, 205), lens=20)


@view
def f_wall():
    supper(); lamp((120, 1300, 200), 400000); shoot("f_wall", (95, 1290, 160), (110, 1490, 160), lens=20)


@view
def f_levels():
    day(height=42, way=-30)
    for k in range(3):
        put("SM_ReadingRoom", (-1300 + 1000 * k, 1500, 0), level=k); put("SM_ReadingRoomRoof", (-1300 + 1000 * k, 1500, 0), level=k)
        put("SM_CompanyHouse", (-1000 + 900 * k, 500, 0), 90, level=k); put("SM_WaterTower", (1700, 700 + 700 * k, 0), level=k)
    shoot("f_levels", (0, -900, 420), (120, 900, 170), lens=20)


@view
def g_under():
    day(way=-60, height=42)
    put("SM_CompanyHouse", (300, 0, 0)); put("SM_Bunkhouse", (-900, 700, 0)); put("SM_ClaimCabin", (-700, -500, 0), 90)
    shoot("g_under", (-250, -120, 110), (100, 60, 260), lens=16)


@view
def g_tanks():
    day(way=-60, height=42)
    put("SM_WaterTank", (-300, 400, 0)); put("SM_WaterTower", (400, 600, 0)); put("SM_WoodStack", (0, 0, 0)); put("SM_Archive", (1500, 2200, 0), 30); put("SM_ReadingRoom", (-1300, 1100, 0)); put("SM_ReadingRoomRoof", (-1300, 1100, 0))
    shoot("g_tanks", (0, -420, 150), (0, 500, 330), lens=15)


@view
def b_yard():
    day(way=-60, height=42)
    put("SM_Bunkhouse", (0, 0, 0)); put("SM_Cookhouse", (1300, -150, 0), 10); put("SM_WaterTower", (700, 900, 0), 200)
    shoot("b_yard", (520, -1150, 200), (560, 0, 240), lens=16)


@view
def b_riggs():
    day(way=-40, height=42)
    put("SM_Platform", (900, 900, 0)); put("SM_Depot", (1100, 1050, 20)); put("SM_PostCounter", (950, 830, 20)); put("SM_WaterTank", (-500, 1100, 0))
    shoot("b_riggs", (250, -150, 190), (560, 950, 190), lens=17)


@view
def b_archive():
    day(way=-50, height=42)
    put("SM_Archive", (0, 0, 0)); put("SM_RuinChimney", (1250, -150, 0)); put("SM_RuinFooting", (1630, -410, 0)); put("SM_CharredBeam", (1750, -200, 20), 30, pitch=9)
    shoot("b_archive", (700, -1500, 190), (330, 0, 260), lens=19)


@view
def b_creek():
    sky((0.30, 0.42, 0.66), 0.5); floor()
    sun = bpy.data.lights.new("Moon", "SUN"); sun.energy = 1.6; sun.color = (0.62, 0.75, 1.0)
    moon = bpy.data.objects.new("Moon", sun); moon.rotation_euler = (radians(50), 0, radians(-150 + 180)); scene.collection.objects.link(moon)
    put("SM_BunkhouseEnd"); put("SM_DoorBar", (0, 190, 123))
    shoot("b_creek", (-260, -420, 165), (30, 200, 170), lens=20)


@view
def b_bridge():
    day(way=-60, height=42, z=-120)
    put("SM_Bridge"); shoot("b_bridge", (-1750, -900, 150), (-350, 0, -20), lens=24)


@view
def b_small():
    day(way=-40, height=42)
    for k in range(3): put("SM_FenceRail", (-700 + 300 * k, 420, 0))
    put("SM_FencePost", (240, 330, 0)); put("SM_HitchingRail", (-380, 180, 0)); put("SM_Trough", (0, 160, 0)); put("SM_SignPost", (330, 160, 0)); put("SM_SignBoard", (404, 160, 214)); put("SM_SignBoard", (404, 160, 182))
    put("SM_LampPost", (240, 60, 0)); put("SM_Lantern", (272, 60, 204)); put("SM_LanternGlass", (272, 60, 204), glow=2); put("SM_WindowBoards", (560, 200, 90))
    shoot("b_small", (60, -420, 175), (60, 160, 95), lens=20)


@view
def p_camp():
    day(way=-40, height=40)
    put("SM_Campfire"); put("SM_LogSeat", (-70, -165, 0)); put("SM_LogSeat", (-150, 85, 0)); put("SM_LogSeat", (120, 125, 0))
    put("SM_Barrel", (190, 250, 0)); put("SM_Crate", (110, 260, 0), 20); put("SM_Bucket", (55, 190, 0)); put("SM_Coil", (112, 258, 41)); put("SM_Lantern", (110, 262, 61)) if False else put("SM_Lantern", (30, 262, 20)); put("SM_LanternGlass", (30, 262, 20))
    put("SM_WoodStack", (-120, 330, 0)); put("SM_LogPile", (-330, 250, 0), 25); put("SM_FallenLog", (-60, 520, 0), 8)
    shoot("p_camp", (60, -330, 185), (0, 120, 45), lens=22)


@view
def r1_houses():
    day(way=-50, height=42)
    put("SM_CompanyHouse", (1400, 0, 0)); put("SM_CompanyHouse", (1400, 800, 0)); put("SM_ClaimCabin", (900, -900, 0), 0); put("SM_LineShack", (300, 900, 0), -60)
    shoot("r1_houses", (150, -330, 190), (1100, 180, 190), lens=17)


@view
def r1_claim():
    day(way=30, height=42)
    put("SM_ClaimCabin", (0, 0, 0)); put("SM_LineShack", (-900, 200, 0), 20)
    shoot("r1_claim", (330, -900, 190), (-160, 0, 190), lens=20)


@view
def doors():
    day()
    for k in range(3):
        put("SM_Door", (-60 + 110 * k, 300, 0), level=k)
    put("SM_Door", (400, 330, 0), 180)
    shoot("doors", (150, -60, 130), (170, 300, 105), lens=24)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(VIEWS)
    for name in wanted:
        clear(); VIEWS[name]()
        print("looked at", name, flush=True)
