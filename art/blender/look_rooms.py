"""Pictures of what rooms.py, homes.py and things.py made, read back from their FBX files, to judge before Unreal.

blender -b --factory-startup -P art/blender/look_rooms.py -- [view ...]      Writes Saved/Art/look-rooms/<view>.png
Rooms are dressed with the furniture they are meant for, where it has been made.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from math import radians
import look_buildings as look
from look_buildings import day, floor, lamp, put, shoot, sky
import paint

look.OUT = os.path.join(paint.ROOT, "Saved", "Art", "look-rooms")
SHARP = dict(samples=16)
WIDE = dict(lens=16, size=(960, 610), samples=10)
VIEWS = {}


def view(maker):
    VIEWS[maker.__name__] = maker
    return maker


def have(name, *how, **more):
    if os.path.exists(os.path.join(paint.OUT, "meshes", f"{name}_LOD0.fbx")):
        put(name, *how, **more)


def inside(size, low=1.0):
    """The game's one soft lamp, and a little of the sky."""
    sky((0.70, 0.78, 0.86), 0.30)
    lamp((size[0] * 0.22, -size[1] * 0.08, size[2] - 35), 1.1e6 * low * (size[0] / 620) ** 1.6, (0.96, 0.98, 1.0), 60)
    lamp((-size[0] * 0.2, size[1] * 0.1, size[2] * 0.6), 4e5 * low * (size[0] / 620) ** 1.6, (0.96, 0.98, 1.0), 90)


def dress_court():
    inside((1100, 900, 420)); put("SM_CourtRoom")
    have("SM_JudgeBench", (0, 330, 0)); have("SM_WitnessStand", (-285, 205, 0)); have("SM_OfficeTable", (260, 198, 0)); have("SM_OfficeTable", (250, -34, 0), 180); have("SM_StoveSmall", (480, 40, 0), 90)
    for y in (-216, -330):
        for x in (-345, -155, 155, 345):
            have("SM_Bench", (x, y, 0), 180)


@view
def court_a():
    dress_court(); shoot("court_a", (60, -420, 175), (-20, 300, 170), **WIDE)


@view
def court_b():
    dress_court(); shoot("court_b", (-420, 330, 175), (260, -250, 130), **WIDE)


@view
def court_c():
    dress_court(); shoot("court_c", (430, -60, 170), (-330, 330, 150), **WIDE)


def dress_cell():
    inside((420, 360, 280), 1.1); put("SM_JailCell"); have("SM_Cot", (-164, 34, 0), 90); have("SM_OfficeTable", (50, 40, 0)); have("SM_ChairPlain", (125, 40, 0), 90); have("SM_WaterJug", (42, 62, 76)); have("SM_FoodCloth", (62, 42, 76))


@view
def cell_a():
    dress_cell(); shoot("cell_a", (-90, -160, 160), (90, 120, 110), **WIDE)


@view
def cell_b():
    dress_cell(); shoot("cell_b", (180, 40, 160), (-190, -40, 90), **WIDE)


def dress_receiver():
    inside((620, 520, 290)); put("SM_ReceiverRoom"); have("SM_LawDesk", (0, 60, 0)); have("SM_ChairPlain", (0, 138, 0)); have("SM_ChairPlain", (-40, -40, 0), 180); have("SM_OfficeTable", (-225, -30, 0), 90); have("SM_RecordBox", (-225, -30, 76)); have("SM_LedgerShelf", (-262, 170, 0), 90)


@view
def receiver_a():
    dress_receiver(); shoot("receiver_a", (40, -245, 165), (-30, 200, 120), **WIDE)


@view
def receiver_b():
    dress_receiver(); shoot("receiver_b", (-200, 215, 165), (240, -170, 100), **WIDE)


def dress_clerk():
    sky((0.3, 0.36, 0.5), 0.12); lamp((62, 78, 110), 5e5, (1.0, 0.86, 0.64), 8); lamp((-60, -60, 220), 1.6e5, (1.0, 0.9, 0.75), 40); put("SM_ClerkRoom"); have("SM_OfficeTable", (20, 70, 0)); have("SM_ChairPlain", (20, 142, 0)); have("SM_CopyPress", (-24, 70, 76)); have("SM_WindowSash", (222, 60, 96), -90)


@view
def clerk_a():
    dress_clerk(); shoot("clerk_a", (-60, -185, 160), (60, 140, 110), **WIDE)


@view
def clerk_b():
    dress_clerk(); shoot("clerk_b", (150, 160, 165), (-60, -190, 100), **WIDE)


def dress_shop():
    inside((700, 560, 300)); put("SM_PrintShop"); have("SM_PressWhole", (40, 110, 0)); have("SM_TypeCase", (-275, 215, 0)); have("SM_TypeCase", (-135, 215, 0)); have("SM_OfficeTable", (235, 150, 0)); have("SM_OfficeTable", (-300, -70, 0), 90)
    have("SM_StoveSmall", (300, -215, 0)); have("SM_NewspaperStack", (130, 236, 0), 12); have("SM_PencilCup", (215, 136, 76)); have("SM_LedgerOpen", (-296, -100, 76), 80)


@view
def shop_a():
    dress_shop(); shoot("shop_a", (60, -260, 170), (-40, 200, 130), **WIDE)


@view
def shop_b():
    dress_shop(); shoot("shop_b", (-220, 130, 170), (260, -170, 120), **WIDE)


@view
def shop_c():
    dress_shop(); shoot("shop_c", (260, 20, 170), (-300, 60, 140), **WIDE)


# --- buildings ---------------------------------------------------------------------------------------------------------------

@view
def reading_front():
    day(way=140, height=42); at = (0, 0, 0)
    put("SM_ReadingRoom", at); put("SM_ReadingRoomRoof", at); put("SM_ReadingRoomFloor", at); put("SM_ReadingRoomDone", at); put("SM_Door", (-42, -302, 0)); shoot("reading_front", (560, -1000, 190), (30, 0, 210), lens=24, size=(1200, 780), **SHARP)


@view
def reading_back():
    day(way=40, height=42); at = (0, 0, 0)
    put("SM_ReadingRoom", at); put("SM_ReadingRoomRoof", at); put("SM_ReadingRoomDone", at); shoot("reading_back", (-900, 850, 330), (0, 0, 220), lens=24, size=(1200, 780), **SHARP)


@view
def reading_in():
    inside((780, 580, 300)); at = (0, 0, 0)
    put("SM_ReadingRoom", at); put("SM_ReadingRoomRoof", at); put("SM_ReadingRoomFloor", at); put("SM_ReadingRoomDone", at); put("SM_Table", (0, 40, 1)); shoot("reading_in", (-330, -240, 165), (240, 160, 130), **WIDE)


def show_house(name, eye, to=(0, 0, 170), way=145, size=(1200, 760)):
    day(way=way, height=42); put(name); shoot(name[3:].lower(), eye, to, lens=24, size=size, **SHARP)


@view
def workerhouse():
    show_house("SM_WorkerHouse", (-480, -820, 180))


@view
def larkhouse():
    show_house("SM_LarkHouse", (520, -860, 180))


@view
def larkhall():
    show_house("SM_LarkHall", (-640, -1100, 190), (0, 0, 200))


@view
def freightoffice():
    show_house("SM_FreightOffice", (560, -1050, 185), (0, 0, 200))


@view
def guestcottage():
    show_house("SM_GuestCottage", (-520, -900, 185))


@view
def sawmill():
    show_house("SM_Sawmill", (-900, -1200, 260), (0, 0, 150))


@view
def house_levels():
    day(way=145, height=42)
    for k in range(3):
        for j, name in enumerate(("SM_WorkerHouse", "SM_LarkHouse", "SM_LarkHall", "SM_FreightOffice", "SM_GuestCottage")):
            have(name, (-2000 + 1000 * j, 2200 - 1400 * k, 0), level=k)
    shoot("house_levels", (100, -2500, 1700), (0, 700, 0), lens=24, size=(1300, 900), **SHARP)


# --- things ------------------------------------------------------------------------------------------------------------------

def table_of(name, items, eye, to, lens=26, size=(1300, 720)):
    day(way=145, height=48)
    for piece, at, yaw in items:
        have("SM_" + piece, at, yaw)
    shoot(name, eye, to, lens=lens, size=size, **SHARP)


@view
def things_court():
    table_of("things_court", [("JudgeBench", (0, 60, 0), 0), ("WitnessStand", (-260, 40, 0), 0), ("Bench", (240, 40, 0), 0), ("OfficeTable", (240, -110, 0), 0), ("Cot", (-250, -160, 0), 10), ("StoveSmall", (40, -140, 0), 0), ("RecordBox", (-60, -170, 0), 14)], (0, -560, 230), (0, 0, 50))


@view
def things_yard():
    table_of("things_yard", [("LumberStack", (-200, 120, 0), 0), ("RafterPile", (220, 160, 0), 0), ("Sawhorse", (-60, -60, 0), 12), ("Sawhorse", (60, -40, 0), 0), ("WashLine", (-160, -220, 0), 0), ("WindowSash", (170, -60, 0), 20), ("Headstone", (300, -80, 0), -10), ("Bier", (290, -240, 0), 20)], (0, -760, 260), (0, -20, 50))


@view
def things_cargo():
    table_of("things_cargo", [("CargoTools", (-150, 20, 0), 0), ("CargoGoods", (0, 20, 0), 0), ("CargoFood", (150, 20, 0), 0), ("NewspaperStack", (-100, -90, 0), 10), ("WorkCoat", (-30, -95, 0), 0), ("Creel", (40, -95, 0), 0), ("FishingRod", (110, -95, 0), 10)], (0, -330, 175), (0, -10, 25))


@view
def yard_near():
    table_of("yard_near", [("LumberStack", (-170, 90, 0), 0), ("RafterPile", (150, 170, 0), 0), ("Sawhorse", (-20, -70, 0), 14), ("Sawhorse", (120, -40, 0), -5)], (40, -430, 175), (0, 40, 30))


@view
def things_small():
    table_of("things_small", [("PaperBundle", (-70, 0, 0), 5), ("FoodCloth", (-10, 0, 0), 9), ("FoodClothFolded", (45, 8, 0), 9), ("Cards", (76, -6, 0), 0), ("PencilCup", (-44, -34, 0), 0), ("LedgerOpen", (24, -46, 0), 0), ("SewingBox", (76, -44, 0), -12), ("RecordBox", (-110, 20, 0), 12), ("Cup", (-20, -40, 0), 0)], (0, -165, 105), (0, -8, 5))


@view
def things_extra():
    table_of("things_extra", [("FoodBundle", (-80, 0, 0), 5), ("WaterJug", (-52, 0, 0), 0), ("CourtBook", (-24, 0, 0), 14), ("FundJar", (4, 0, 0), 0), ("FryingPan", (44, 0, 0), 0), ("LetterFolded", (-60, -36, 0), 0), ("Pencil", (-34, -36, 0), 20), ("FoldingRule", (0, -36, 0), 0), ("CopyPress", (90, 0, 0), 0)], (0, -165, 105), (0, -8, 5))


@view
def things_big_extra():
    table_of("things_big_extra", [("Bedstead", (-230, 40, 0), 20), ("Plough", (0, 20, 0), 20), ("LedgerShelf", (170, 60, 0), 0), ("DoorStep", (300, 40, 0), 0), ("SheetHung", (-60, 200, 0), 0), ("WorkCoatHung", (240, 140, 60), 0), ("WagonCanvas", (420, 300, 0), 0)], (60, -560, 230), (40, 20, 60))


if __name__ == "__main__":
    os.makedirs(look.OUT, exist_ok=True)
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(VIEWS)
    for name in wanted:
        look.clear(); VIEWS[name]()
        print("looked at", name, flush=True)
