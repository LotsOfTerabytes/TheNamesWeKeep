"""Pictures of what county.py and press.py made, read back from their FBX files, to judge before Unreal.

blender -b --factory-startup -P art/blender/look_county.py -- [view ...]      Writes Saved/Art/look-county/<view>.png
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import look_buildings as look
from look_buildings import day, floor, lamp, put, shoot, sky
import paint

look.OUT = os.path.join(paint.ROOT, "Saved", "Art", "look-county")
SHARP = dict(samples=24)
VIEWS = {}


def view(maker):
    VIEWS[maker.__name__] = maker
    return maker


def street():
    for k in range(-2, 3):
        put("SM_Boardwalk", (800 * k, -420, 0))
    put("SM_SeatShopA", (-780, 0, 0)); put("SM_LawOffice", (0, 0, 0)); put("SM_SeatShopB", (760, 0, 0)); put("SM_SheriffOffice", (1540, 0, 0))


@view
def law():
    day(way=150, height=45); put("SM_LawOffice"); put("SM_Boardwalk", (0, -420, 0))
    shoot("law", (-420, -1350, 190), (0, 0, 345), lens=24, size=(1000, 760), **SHARP)


@view
def sheriff():
    day(way=-150, height=45); put("SM_SheriffOffice"); put("SM_Boardwalk", (0, -420, 0))
    shoot("sheriff", (640, -1050, 190), (60, 0, 230), lens=24, size=(1000, 700), **SHARP)


@view
def shops():
    day(way=150, height=45); put("SM_SeatShopA", (-370, 0, 0)); put("SM_SeatShopB", (370, 0, 0)); put("SM_Boardwalk", (-400, -420, 0)); put("SM_Boardwalk", (400, -420, 0))
    shoot("shops", (-60, -1400, 190), (0, 0, 320), lens=20, size=(1100, 760), **SHARP)


@view
def court():
    day(way=150, height=45); put("SM_Courthouse")
    shoot("court", (-900, -2300, 190), (0, 0, 480), lens=26, size=(1000, 760), **SHARP)


@view
def road():
    day(way=140, height=40); street(); put("SM_Courthouse", (3200, -900, 0), 90)
    shoot("road", (-1300, -960, 175), (900, -420, 260), lens=20, size=(1200, 700), **SHARP)


@view
def backs():
    day(way=30, height=45); street(); put("SM_Courthouse", (-2100, 200, 0))
    shoot("backs", (-500, 1700, 420), (300, 0, 260), lens=17, size=(1200, 620), **SHARP)


@view
def cottage():
    day(way=145, height=42); put("SM_RentedCottage"); put("SM_Washtub", (-200, -190, 20)) if os.path.exists(os.path.join(paint.OUT, "meshes", "SM_Washtub_LOD0.fbx")) else None
    shoot("cottage", (-520, -900, 180), (0, 0, 190), lens=24, size=(1000, 700), **SHARP)


@view
def levels():
    day(way=150, height=42)
    for k in range(3):
        for j, name in enumerate(("SM_LawOffice", "SM_SheriffOffice", "SM_SeatShopA", "SM_SeatShopB", "SM_RentedCottage")):
            put(name, (-2000 + 1000 * j, 2200 - 1500 * k, 0), level=k)
        put("SM_Courthouse", (3600, 3200 - 1900 * k, 0), level=k)
    shoot("levels", (300, -3300, 2300), (500, 600, 0), lens=24, size=(1300, 900), **SHARP)


def inside():
    """Daylight from the windows, and a soft fill, as the game's interiors have."""
    import bpy
    from math import radians
    sky((0.70, 0.78, 0.86), 0.25)
    glow = bpy.data.lights.new("Window", "AREA"); glow.energy = 9.0e5; glow.color = (0.90, 0.95, 1.0); glow.shape = "RECTANGLE"; glow.size = 320; glow.size_y = 130
    thing = bpy.data.objects.new("Window", glow); thing.location = (285, 0, 160); thing.rotation_euler = (0, radians(90), 0); look.scene.collection.objects.link(thing)
    lamp((0, 60, 250), 9.0e5, (1.0, 0.97, 0.92), 60)


def dress_pike():
    put("SM_PikeRoom")
    if os.path.exists(os.path.join(paint.OUT, "meshes", "SM_LawDesk_LOD0.fbx")):
        put("SM_LawDesk", (0, 60, 0)); put("SM_ChairPlain", (0, 135, 0)); put("SM_ChairPlain", (-50, -60, 0), 175)


def dress_dane():
    put("SM_DaneRoom")
    if os.path.exists(os.path.join(paint.OUT, "meshes", "SM_SheriffDesk_LOD0.fbx")):
        put("SM_SheriffDesk", (60, 60, 0)); put("SM_ChairPlain", (60, 130, 0)); put("SM_ChairPlain", (20, -50, 0), 190)


@view
def pike_a():
    inside(); dress_pike(); shoot("pike_a", (40, -245, 165), (-40, 200, 120), lens=17, size=(1100, 720), **SHARP)


@view
def pike_b():
    inside(); dress_pike(); shoot("pike_b", (-190, 170, 165), (260, -140, 110), lens=17, size=(1100, 720), **SHARP)


@view
def dane_a():
    inside(); dress_dane(); shoot("dane_a", (40, -245, 165), (20, 200, 130), lens=17, size=(1100, 720), **SHARP)


@view
def dane_b():
    inside(); dress_dane(); shoot("dane_b", (190, 160, 165), (-260, -90, 110), lens=17, size=(1100, 720), **SHARP)


@view
def dane_c():
    inside(); dress_dane(); shoot("dane_c", (-190, 100, 165), (290, -110, 110), lens=17, size=(1100, 720), **SHARP)


@view
def rooms_low():
    inside(); put("SM_PikeRoom", level=1); shoot("rooms_low", (40, -245, 165), (-40, 200, 120), lens=17, size=(1100, 720), **SHARP)


@view
def furniture():
    day(way=35, height=48)
    put("SM_LawDesk", (-250, 60, 0), 25); put("SM_SheriffDesk", (-60, 40, 0), 205); put("SM_ChairPlain", (90, 30, 0), -25); put("SM_ChairPlain", (160, 60, 0), 150)
    put("SM_TypeCase", (265, 60, 0), 20); put("SM_Trunk", (-160, -90, 0), 18); put("SM_Washtub", (-40, -100, 0)); put("SM_RolledPlan", (55, -105, 0), 24); put("SM_PrintedSheet", (140, -100, 0.4), 10)
    shoot("furniture", (10, -420, 205), (10, 20, 40), lens=24, size=(1200, 680), **SHARP)


@view
def desks_near():
    day(way=35, height=48)
    put("SM_LawDesk", (-110, 0, 0), 200); put("SM_SheriffDesk", (90, 20, 0), 20)
    shoot("desks_near", (0, -290, 190), (0, 0, 50), lens=26, size=(1100, 640), **SHARP)


@view
def small_near():
    day(way=35, height=48)
    put("SM_TypeCase", (-95, 60, 0), 14); put("SM_Trunk", (40, 40, 0), -20); put("SM_RolledPlan", (0, -40, 0), 20); put("SM_PrintedSheet", (60, -45, 0.3), 8); put("SM_Washtub", (140, 30, 0))
    shoot("small_near", (20, -230, 185), (20, 10, 35), lens=26, size=(1100, 640), **SHARP)


@view
def press_near():
    day(way=35, height=48)
    put("SM_PressWhole", (-110, 0, 0), 25); put("SM_PressWhole", (110, 40, 0), -140)
    shoot("press_near", (0, -330, 170), (0, 0, 82), lens=28, size=(1200, 800), **SHARP)


@view
def press_parts():
    day(way=35, height=48)
    put("SM_PressFrame", (-150, 30, 0), 25); put("SM_PressPlaten", (0, 0, 0), 15); put("SM_PressRollers", (10, -80, 0), 10); put("SM_PressInkDisc", (90, -75, 0)); put("SM_WagonSpring", (120, 0, 0), 12)
    shoot("press_parts", (-10, -330, 190), (-10, 0, 45), lens=26, size=(1200, 700), **SHARP)


if __name__ == "__main__":
    os.makedirs(look.OUT, exist_ok=True)
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(VIEWS)
    for name in wanted:
        look.clear(); VIEWS[name]()
        print("looked at", name, flush=True)
