"""Pictures of what rail.py made, read back from its FBX files, to judge before Unreal.

blender -b --factory-startup -P art/blender/look_rail.py -- [view ...]      Writes Saved/Art/look-rail/<view>.png
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import look_buildings as look
from look_buildings import day, floor, lamp, put, shoot, sky
import paint

look.OUT = os.path.join(paint.ROOT, "Saved", "Art", "look-rail")
SHARP = dict(samples=24)
VIEWS = {}


def view(maker):
    VIEWS[maker.__name__] = maker
    return maker


def line(first=-3, last=3):
    for k in range(first, last + 1):
        put("SM_Track", (1000 * k, 0, 0))


@view
def engine_a():
    day(way=150, height=42); line(); put("SM_Locomotive"); put("SM_Tender", (-730, 0, 0))
    shoot("engine_a", (760, -760, 190), (-60, 0, 190), lens=28, size=(1300, 800), **SHARP)


@view
def engine_side():
    day(way=160, height=45); line(); put("SM_Locomotive"); put("SM_Tender", (-730, 0, 0))
    shoot("engine_side", (-180, -1300, 200), (-180, 0, 200), lens=30, size=(1500, 640), **SHARP)


@view
def engine_far_side():
    day(way=30, height=45); line(); put("SM_Locomotive"); put("SM_Tender", (-730, 0, 0))
    shoot("engine_far_side", (620, 900, 260), (-100, 0, 190), lens=28, size=(1300, 760), **SHARP)


@view
def engine_rods():
    day(way=155, height=42); line(); put("SM_Locomotive")
    shoot("engine_rods", (150, -470, 170), (30, 0, 140), lens=26, size=(1300, 760), **SHARP)


@view
def engine_front():
    day(way=140, height=40); line(); put("SM_Locomotive")
    shoot("engine_front", (820, -200, 175), (300, 0, 210), lens=30, size=(900, 900), **SHARP)


@view
def engine_cab():
    day(way=160, height=45); line(); put("SM_Locomotive")
    shoot("engine_cab", (-660, -190, 290), (-330, 20, 230), lens=26, size=(1100, 800), **SHARP)


@view
def tender_back():
    day(way=140, height=45); line(); put("SM_Tender")
    shoot("tender_back", (-560, -480, 380), (0, 0, 190), lens=28, size=(1100, 760), **SHARP)


@view
def train():
    day(way=150, height=42); line(-6, 2)
    put("SM_Locomotive"); put("SM_Tender", (-730, 0, 0)); put("SM_PayrollCar", (-1560, 0, 0)); put("SM_WorkersCar", (-2710, 0, 0)); put("SM_BoxCar", (-3810, 0, 0))
    shoot("train", (900, -1500, 260), (-1350, 0, 170), lens=24, size=(1500, 640), **SHARP)


@view
def pay():
    day(way=155, height=42); line(); put("SM_PayrollCar")
    shoot("pay", (-420, -880, 210), (30, 0, 200), lens=26, size=(1300, 760), **SHARP)


@view
def pay_open():
    day(way=155, height=42); line(); put("SM_PayrollCarOpen")
    shoot("pay_open", (-120, -560, 230), (20, 0, 210), lens=26, size=(1200, 760), **SHARP)


@view
def workers():
    day(way=155, height=42); line(); put("SM_WorkersCar")
    shoot("workers", (-430, -900, 210), (0, 0, 190), lens=24, size=(1300, 760), **SHARP)


@view
def box():
    day(way=155, height=42); line(); put("SM_BoxCar")
    shoot("box", (640, -820, 260), (40, 0, 190), lens=26, size=(1300, 760), **SHARP)


@view
def trackside():
    day(way=155, height=42); line()
    put("SM_SwitchStand", (-160, -200, 0)); put("SM_SwitchStandThrown", (40, -200, 0)); put("SM_SignalPost", (280, -240, 0))
    shoot("trackside", (-60, -720, 190), (70, 0, 190), lens=26, size=(1200, 800), **SHARP)


@view
def gate():
    day(way=155, height=42); put("SM_ServiceGate"); put("SM_ServiceGatePosts", (700, 0, 0)); put("SM_ServiceGateLeaf", (492, 0, 0), -70); put("SM_TrackShed", (-640, 200, 0), -15); put("SM_CashBox", (-60, -420, 0), 20)
    shoot("gate", (0, -900, 200), (0, 0, 120), lens=20, size=(1400, 700), **SHARP)


@view
def small():
    day(way=145, height=45); put("SM_CashBox", (0, 0, 0), 25)
    shoot("small", (0, -95, 60), (0, 0, 10), lens=34, size=(800, 600), **SHARP)


@view
def levels():
    day(way=150, height=42)
    for k in range(3):
        y = 1500 - 900 * k
        put("SM_Track", (0, y, 0), level=k); put("SM_Track", (-1000, y, 0), level=k); put("SM_Track", (-2000, y, 0), level=k)
        put("SM_Locomotive", (0, y, 0), level=k); put("SM_Tender", (-730, y, 0), level=k); put("SM_PayrollCar", (-1560, y, 0), level=k)
        put("SM_WorkersCar", (1500, y, 0), level=k); put("SM_SwitchStand", (560, y, 0), level=k); put("SM_SignalPost", (700, y, 0), level=k); put("SM_TrackShed", (2500, y, 0), level=k)
    shoot("levels", (300, -2600, 1300), (200, 500, 0), lens=22, size=(1500, 900), **SHARP)


if __name__ == "__main__":
    os.makedirs(look.OUT, exist_ok=True)
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(VIEWS)
    for name in wanted:
        look.clear(); VIEWS[name]()
        print("looked at", name, flush=True)
