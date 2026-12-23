"""The cast. Each person is a set of choices; the shapes, clothes and paint below do the rest.

blender -b --factory-startup -P art/blender/people.py -- amos nell ...     (no names: everyone)
TNWK_SKETCH=1 makes heads only, quickly, for looking at (nothing is exported).

Joints match FTNWKFigureProportions: hips 88 up and 9 out, knees 45 up, shoulders 136 up and 22.5 out, elbows 28 below,
the neck 144 up. Sculpted with the arms and legs held a little apart, then let down.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(__file__))
import bpy
import numpy as np
import paint
import sculpt as s
from sculpt import ball, blend, both, box, chain, cut, length, limb, loft, noise, step, vec

ARMS_OUT = 34.0  # Degrees, while sculpting.
SHOULDER = (0.0, 22.5, 136.0)

# Silhouettes, garments and the colours marked * come from docs/VISUAL_REQUIREMENTS.html (CAST and FIG). Faces, hair, colouring and
# everything about the last six people are new details for the owner to approve.
CAST = {
    # 43. Broad; canvas coat* to mid-shin, faded indigo*, flat hat worn soft.
    "amos": dict(build=1.10, arms_out=3.5, age=0.68, skin=(196, 150, 118), hair=(82, 62, 47), cut="short", vol=0.55, beard="stubble", eyes=(98, 92, 70),
                 face_w=1.00, jaw=1.10, chin_w=1.15, nose=1.12, nose_out=0.15, bump=0.45, brow=1.25, hood=0.55, lean=0.45, bags=0.75, lips=0.85, temple=0.5, brow_thick=0.55,
                 hat="flat", hat_colour=(112, 86, 60), outer="longcoat", outer_colour=(150, 129, 96), shirt=(196, 184, 156), legs=(62, 80, 104), scarf=(92, 104, 120), boots=(74, 52, 38), mended=True, worn=0.45, sideburn=1.0),
    # 22. Slim, upright; shirtwaist*, ink* split riding skirt, printer's oversleeves, card red* scarf (hers alone), pencil in her hair.
    "nell": dict(woman=True, build=0.90, age=0.05, skin=(204, 158, 125), hair=(52, 36, 28), cut="bun", vol=0.9, puff_hair=1.0, eyes=(84, 56, 36),
                 face_w=0.96, jaw=0.90, chin_w=0.82, chin_long=0.1, nose=0.86, tip=0.15, brow=0.62, eye=1.18, tilt=0.10, lips=1.15, mouth=0.98, smile=0.10, cheek=1.05, brow_thick=0.34, pencil=True,
                 shirt=(226, 224, 217), legs=(43, 40, 38), bottom="split", skirt_full=1.15, skirt_hem=12.0, split_at=52.0, scarf=(179, 25, 43), card_red=True, knot="ends", oversleeves=(46, 43, 41), puff=1.3, boots=(44, 34, 30), dust=0.35),
    # 53. Square, solid; the widest brim; long river oilskin*, navy wool*, brass*.
    "bea": dict(woman=True, build=1.24, age=0.72, skin=(152, 106, 80), hair=(48, 42, 40), grey=0.50, cut="low", vol=0.5, eyes=(62, 40, 28),
                face_w=1.08, jaw=1.16, chin_w=1.15, full=0.25, jowl=0.35, nose=1.32, nose_out=-0.05, brow=0.85, hood=0.45, bags=0.7, lips=1.28, mouth=1.06, cheek=1.15, brow_thick=0.34, smile=-0.02,
                hat="wide", hat_colour=(74, 62, 50), hat_back=-11.0, band_colour=(44, 36, 30), arms_out=5.5, outer="oilskin", outer_colour=(98, 94, 62), flare=0.97, stiff=0.35, arm=1.06, shirt=(50, 60, 77), collarband=(50, 60, 77), legs=(44, 52, 66), bottom="split", skirt_full=0.0, skirt_hem=11.0,
                keys=True, boots=(48, 40, 34), leather=(58, 42, 32), worn=0.35, buttons=(("outer", (168, 138, 74), 5.2, 13.0),)),
    # 35. Compact, strong; short ochre* driving jacket, oxblood* gauntlets, denim*, hat pushed back.
    "rosa": dict(woman=True, build=1.04, age=0.34, skin=(176, 122, 84), hair=(30, 25, 24), cut="braid", vol=0.6, eyes=(66, 42, 26),
                 face_w=1.06, jaw=1.04, chin_w=0.95, nose=1.00, nose_out=0.05, bump=0.30, brow=0.80, eye=1.10, tilt=0.16, lips=1.20, mouth=1.05, smile=0.20, cheek=1.35, brow_thick=0.42, full=-0.1,
                 hat="flat", hat_back=-24.0, hat_seat=(-2.6, 0, 22.6), hat_colour=(92, 62, 44), band_colour=(106, 44, 36), outer="jacket", outer_colour=(174, 130, 60), shirt=(222, 208, 180), legs=(68, 90, 116), bottom="split", skirt_full=0.55, skirt_hem=21.0,
                 gauntlets=True, gloves=(106, 44, 36), scarf=(206, 162, 84), knot="kerchief", boots=(84, 46, 36), leather=(92, 42, 34), worn=0.40, arm=1.05),
    # 61. Short, round; grey apron* over a mustard* waistcoat, no hat.
    "tom": dict(build=1.17, belly=1.15, arms_out=4.5, age=0.85, skin=(214, 166, 140), hair=(188, 182, 172), brow_colour=(150, 142, 132), cut="balding", vol=0.9, beard="walrus", beard_colour=(196, 190, 180), eyes=(92, 112, 128),
                face_w=1.12, jaw=1.12, full=0.75, jowl=0.55, chin_w=1.1, chin_long=-0.3, nose=1.32, nose_out=0.25, tip=0.1, brow=0.95, bags=0.9, hood=0.35, lips=0.95, smile=0.18, cheek=1.2, flush=1.7, brow_thick=0.62, brow_lift=0.15,
                outer="apron", apron=(150, 144, 133), vest=(179, 138, 58), shirt=(236, 230, 214), legs=(88, 80, 72), rolled=True, boots=(64, 50, 42), dust=0.30),
    # 26. A newer, showier copy of Amos: copied canvas*, black*, faded red* neckerchief, gun worn low.
    "silas": dict(build=0.98, age=0.10, skin=(212, 164, 134), hair=(120, 78, 44), cut="long", vol=0.85, beard="handlebar", beard_size=0.8, beard_colour=(126, 82, 48), shadow=0.10, eyes=(96, 122, 132),
                  face_w=0.94, jaw=0.98, chin_w=0.95, chin_long=0.35, chin_out=0.2, nose=0.92, nose_out=0.30, brow=0.95, lean=0.45, cheek=1.2, lips=0.95, tilt=0.08, brow_thick=0.40, brow_slant=0.06,
                  hat="tall", hat_colour=(45, 42, 40), band_colour=(96, 62, 44), outer="longcoat", outer_colour=(150, 126, 88), flare=1.14, open=1.5, collar=(62, 48, 38), collar_size=1.2, vest=(45, 42, 40), shirt=(214, 204, 182), legs=(45, 42, 40), scarf=(138, 64, 50), knot="kerchief", gunbelt=True, boots=(40, 34, 32), dust=0.25, leather=(88, 50, 32)),
    # 30. Neat, upright; starch white*, apron blue*, sleeves rolled off lye-red forearms.
    "june": dict(woman=True, build=0.95, age=0.22, skin=(224, 178, 150), hair=(134, 78, 48), cut="top", vol=0.55, puff_hair=0.5, eyes=(86, 108, 92), freckles=0.35,
                 face_w=0.98, jaw=0.94, chin_w=0.92, chin_long=0.25, nose=0.88, nose_out=0.10, bump=0.05, brow=0.65, eye=1.10, tilt=0.02, lips=0.95, mouth=0.94, cheek=0.95, lean=0.15, brow_thick=0.26, brow_lift=0.15,
                 shirt=(241, 239, 232), legs=(112, 112, 116), bottom="skirt", apron=(61, 90, 128), rolled=True, red_hands=0.45, boots=(50, 40, 36), dust=0.30),
    # 32. Tall, lanky; brakeman's cap, hickory stripe*.
    "nathan": dict(build=0.86, arm=0.98, leg=0.88, age=0.28, skin=(212, 160, 128), hair=(150, 112, 70), cut="short", vol=0.8, eyes=(92, 116, 138), shadow=0.14, freckles=0.3,
                   face_w=0.92, jaw=0.94, chin_w=1.0, chin_long=0.7, nose=1.02, nose_out=0.55, bump=0.35, tip=-0.15, brow=0.95, lean=0.55, lips=0.9, mouth=1.12, smile=0.28, cheek=1.05, brow_lift=0.25, brow_slant=-0.05, brow_thick=0.36,
                   hat="cap", hat_colour=(150, 156, 160), hat_back=-10.0, shirt=(204, 192, 166), legs=(158, 164, 168), bib=True, stripes=((("legs", "hat"), (76, 92, 114), 1.7, 0.75),), scarf=(74, 86, 104), knot="kerchief", boots=(58, 46, 40), dust=0.45),
    # 6. Hand-me-downs: a man's cap and shirt cut down, trousers turned up twice.
    "archie": dict(child=True, build=0.94, age=0.0, skin=(226, 176, 146), hair=(170, 118, 70), cut="boy", vol=1.0, eyes=(90, 112, 110), freckles=0.40,
                   face_w=1.10, jaw=0.92, chin_w=0.80, chin_long=-0.2, full=0.25, nose=0.70, nose_out=-0.75, tip=0.35, brow=0.25, eye=1.20, lips=0.95, mouth=0.82, smile=0.16, cheek=0.9, brow_thick=0.26, flush=1.8, brow_lift=0.25,
                   hat="cap", hat_colour=(112, 96, 74), hat_back=-16.0, hat_tilt=7.0, hat_seat=(-1.2, 0.2, 22.8), outer="waistcoat", vest=(104, 88, 66), shirt=(176, 184, 184), legs=(112, 98, 78), leg=1.12, turnup=19.0, rolled=True, roll_at=-39.0, arm=1.12, boots=(74, 56, 44), checks=((("vest",), (74, 62, 50), 4.4),), dust=0.6),
    # The toll men: ordinary, tired, not quite threatening.
    "road_man": dict(build=1.12, arms_out=3.0, age=0.62, skin=(188, 136, 106), hair=(74, 58, 46), grey=0.22, cut="long", vol=0.6, beard="beard", beard_size=1.35, beard_colour=(94, 70, 52), eyes=(88, 98, 96),
                     face_w=1.06, jaw=1.08, nose=1.25, nose_out=0.10, bump=0.15, brow=1.20, hood=0.8, bags=0.6, full=0.2, brow_thick=0.60, flush=1.4,
                     hat="slouch", hat_colour=(70, 62, 54), hat_back=-3.0, outer="sack", outer_colour=(86, 74, 60), shirt=(152, 138, 112), vest=(74, 72, 64), legs=(92, 82, 66), scarf=None, boots=(62, 48, 38), worn=0.6, dust=0.9, open=1.2),
    "road_man_2": dict(build=0.92, age=0.42, skin=(204, 152, 118), hair=(46, 38, 33), cut="short", vol=0.6, beard="moustache", beard_size=1.15, shadow=0.34, eyes=(74, 58, 42),
                       face_w=0.90, jaw=0.90, chin_w=0.85, chin_long=0.2, chin_out=-0.5, nose=1.05, nose_out=0.50, bump=0.60, tip=-0.25, brow=1.0, gap=-0.15, lean=0.8, bags=0.3, cheek=1.25, mouth=0.95, brow_thick=0.42, sideburn=1.4,
                       hat="gambler", hat_colour=(96, 88, 74), hat_back=-9.0, outer="waistcoat", vest=(82, 74, 60), shirt=(132, 128, 112), legs=(76, 74, 70), scarf=(116, 108, 84), knot="kerchief", braces=True, boots=(56, 44, 36), worn=0.5, dust=0.9, arm=0.95),
    # Riggs Station's post counter.
    "clerk": dict(build=0.94, age=0.40, skin=(142, 96, 68), hair=(32, 27, 26), grey=0.12, cut="short", vol=0.35, beard="moustache", beard_size=0.75, eyes=(58, 38, 26), temple=0.7, hairline=0.5,
                  face_w=0.97, jaw=0.95, chin_w=0.95, nose=1.28, nose_out=-0.10, brow=0.85, lips=1.20, cheek=1.1, eye=1.02, brow_thick=0.36, glasses=True,
                  outer="waistcoat", vest=(62, 66, 66), shirt=(224, 220, 206), stripes=((("sleeve", "shirt"), (118, 132, 146), 1.9, 0.45),), collarband=(238, 235, 226), tie="bow", tie_colour=(58, 48, 44), legs=(80, 78, 76), scarf=None, boots=(42, 34, 30), dust=0.10, puff=0.6),
    # Meridian's guard: company blue-black* and gilt*.
    "guard": dict(build=1.12, arms_out=3.0, age=0.36, skin=(214, 164, 136), hair=(150, 86, 48), cut="short", vol=0.4, beard="walrus", beard_colour=(158, 92, 52), eyes=(104, 126, 136),
                  face_w=1.04, jaw=1.20, chin_w=1.25, nose=1.10, nose_out=0.0, brow=1.20, hood=0.3, full=0.15, flush=1.5, brow_thick=0.46, freckles=0.25,
                  hat="uniform", hat_colour=(31, 42, 56), band_colour=(22, 24, 28), hat_back=-3.0, outer="tunic", outer_colour=(31, 42, 56), collar=(24, 32, 44), shirt=(31, 42, 56), legs=(38, 48, 62), scarf=None, badge=True, buttons=(("outer", (184, 146, 58), 4.4, 8.5),), boots=(32, 29, 28), leather=(38, 32, 30), dust=0.35),
    # The coach's driver: an old hand in a dust coat.
    "driver": dict(build=1.02, age=0.80, skin=(158, 108, 76), hair=(60, 54, 50), grey=0.80, cut="short", vol=0.55, beard="beard", beard_size=0.75, beard_colour=(84, 76, 70), eyes=(64, 44, 30),
                   face_w=1.0, jaw=1.0, nose=1.15, nose_out=0.35, bump=0.25, tip=-0.15, brow=1.05, hood=0.7, bags=0.7, lean=0.5, cheek=1.25, brow_thick=0.50, smile=0.08, temple=0.7,
                   hat="slouch", hat_colour=(132, 112, 84), hat_back=-5.0, outer="duster", outer_colour=(178, 164, 136), shirt=(122, 116, 104), legs=(74, 64, 54), scarf=(96, 110, 104), knot="ends", gauntlets=True, gloves=(134, 98, 62), boots=(58, 44, 36), dust=0.85, worn=0.4, flare=0.96),
    # 52. Tall, straight, spotless; frock coat in Meridian blue-black*, gilt* watch chain, linen*, hard felt hat.
    "harker": dict(build=0.99, age=0.60, skin=(214, 172, 148), hair=(112, 106, 102), grey=0.55, cut="short", vol=0.32, eyes=(116, 128, 136), shadow=0.05,
                   face_w=0.93, jaw=1.02, chin_w=1.0, chin_long=0.6, chin_out=0.3, nose=0.92, nose_out=0.35, bump=0.40, tip=-0.05, brow=1.10, hood=0.55, bags=0.35, lean=0.65, lips=0.66, mouth=1.02, smile=-0.10, cheek=1.2, brow_thick=0.34, flush=0.5, temple=0.6, hairline=0.3, sideburn=1.8,
                   hat="bowler", hat_colour=(28, 31, 37), band_colour=(20, 22, 27), hat_back=-3.0, outer="frock", outer_colour=(31, 42, 56), collar=(24, 32, 44), open=1.35, shirt=(244, 241, 234), collarband=(248, 246, 240), tie="cravat", tie_colour=(44, 56, 72), vest=(40, 52, 68), chain=True, legs=(58, 64, 72), scarf=None, neckband=150.0, boots=(24, 23, 24), dust=0.0),
    # The county seat, Harker's escort, and two people as they were in 1891. All proposals for the owner to approve.
    # 41, the residents' lawyer. Narrow; tailored walking suit in ink blue*, white collar*, straw boater*, spectacles*.
    "pike": dict(woman=True, build=0.90, age=0.42, skin=(214, 170, 142), hair=(96, 70, 52), grey=0.16, cut="low", vol=0.75, eyes=(92, 104, 112),
                 face_w=0.93, jaw=0.98, chin_w=0.90, chin_long=0.45, chin_out=0.15, nose=0.98, nose_out=0.35, bump=0.20, tip=-0.05, brow=0.78, eye=1.00, tilt=0.03, lips=0.82, mouth=0.98, smile=-0.02, cheek=1.15, lean=0.35, bags=0.25, brow_thick=0.32, brow_slant=0.04, flush=0.8, glasses=True,
                 hat="boater", hat_colour=(204, 184, 138), band_colour=(38, 50, 74), hat_back=-3.0, hat_tilt=3.0, hat_seat=(-0.3, 0.2, 22.8), outer="suit", outer_colour=(42, 54, 80), collar=(33, 43, 64), open=0.30, arm=0.96, puff=0.0, shirt=(244, 243, 239), collarband=(247, 246, 242), tie="bow", tie_colour=(40, 46, 60), legs=(40, 51, 76), bottom="skirt", neckband=150.4, boots=(34, 31, 32), dust=0.12),
    # 48, county sheriff. Heavy, tired; plain brown wool* town coat, charcoal*, a tin* badge and nothing else to say so.
    "dane": dict(build=1.18, belly=0.42, arms_out=5.0, age=0.74, skin=(202, 154, 126), hair=(92, 78, 66), grey=0.45, cut="short", vol=0.42, beard="moustache", beard_size=1.25, beard_colour=(112, 96, 82), shadow=0.16, eyes=(98, 104, 92),
                 face_w=1.08, jaw=1.12, chin_w=1.12, full=0.42, jowl=0.45, nose=1.18, nose_out=0.10, bump=0.10, tip=-0.10, brow=1.12, hood=0.75, bags=1.0, lips=0.82, mouth=1.04, smile=-0.12, cheek=0.95, brow_thick=0.52, brow_slant=-0.06, temple=0.6, hairline=0.3, flush=1.2,
                 hat="flat", hat_colour=(84, 70, 58), band_colour=(48, 42, 38), hat_back=-4.0, outer="sack", outer_colour=(106, 84, 64), collar=(88, 70, 54), open=0.95, vest=(60, 56, 53), shirt=(214, 207, 190), collarband=(222, 216, 201), tie="cravat", tie_colour=(52, 47, 45), legs=(62, 58, 55), scarf=None, badge="tin", boots=(48, 40, 35), worn=0.22, dust=0.30),
    # One of Harker's escort: a town man paid to stand near him. Meridian blue-black*, pressed, no gun showing.
    "suit": dict(build=1.06, arms_out=2.6, age=0.26, skin=(220, 172, 144), hair=(66, 50, 40), cut="short", vol=0.30, beard="moustache", beard_size=0.85, beard_colour=(70, 52, 42), shadow=0.08, eyes=(88, 92, 90),
                 face_w=1.02, jaw=1.14, chin_w=1.12, chin_long=0.15, nose=1.04, nose_out=0.05, bump=0.25, brow=1.08, hood=0.35, lean=0.2, lips=0.85, mouth=0.98, smile=-0.06, cheek=1.0, brow_thick=0.42, sideburn=0.4, flush=0.8,
                 hat="bowler", hat_colour=(38, 40, 45), band_colour=(26, 28, 33), hat_back=-2.0, outer="sack", outer_colour=(34, 45, 59), collar=(27, 36, 48), open=0.45, vest=(44, 54, 68), shirt=(240, 237, 230), collarband=(246, 244, 238), tie="cravat", tie_colour=(74, 78, 84), legs=(44, 51, 62), scarf=None, neckband=150.0, gloves=(66, 64, 64), boots=(26, 25, 26), dust=0.06),
    # Nell at ten, the night of the fire: a plain nightdress let down once, bare feet, her hair plaited for bed. The same colouring as the woman.
    "girl": dict(child=True, big_head=0.86, build=0.90, age=0.0, skin=(204, 158, 125), hair=(52, 36, 28), cut="braid", vol=0.65, eyes=(84, 56, 36),
                 face_w=1.02, jaw=0.90, chin_w=0.80, chin_long=0.0, full=0.14, nose=0.74, nose_out=-0.45, tip=0.25, brow=0.32, eye=1.22, tilt=0.10, lips=1.02, mouth=0.88, smile=-0.02, cheek=0.95, brow_thick=0.28, flush=1.2, brow_lift=0.15,
                 outer="gown", outer_colour=(208, 203, 190), shirt=(208, 203, 190), collarband=(216, 211, 198), legs=(208, 203, 190), bottom="bare", ribbon=(150, 146, 134), scarf=None, arm=0.96, puff=0.9, boots=(204, 158, 125), dust=0.22, neckband=149.4),
    # Harker at 40, the company's foreman: the same long bones before the money. A brown oilcloth slicker*, a hat that has been rained on.
    "foreman": dict(build=1.04, arms_out=3.0, age=0.40, skin=(200, 150, 120), hair=(88, 76, 66), grey=0.08, cut="short", vol=0.45, eyes=(116, 128, 136), shadow=0.34,
                    face_w=0.93, jaw=1.04, chin_w=1.0, chin_long=0.6, chin_out=0.3, nose=0.92, nose_out=0.35, bump=0.40, tip=-0.05, brow=1.12, hood=0.42, bags=0.45, lean=0.70, lips=0.66, mouth=1.02, smile=-0.12, cheek=1.2, brow_thick=0.40, flush=1.5, temple=0.35, hairline=0.1, sideburn=1.2,
                    hat="slouch", hat_colour=(66, 56, 48), band_colour=(42, 36, 32), hat_back=-2.0, outer="oilskin", outer_colour=(94, 76, 54), collar=(70, 57, 43), open=0.75, flare=0.96, stiff=0.6, shirt=(138, 128, 110), vest=(74, 64, 54), legs=(70, 66, 62), scarf=(98, 94, 86), knot="kerchief", gloves=(92, 68, 48), boots=(50, 40, 33), leather=(54, 40, 32), worn=0.55, dust=0.80),
}


def later(name, **changes):
    """The same person at another time: the same bones and colouring, with what the years and the day have changed."""
    return {**CAST[name], **changes}


# The people of chapters two to six and of 1910. Clothes and colours marked * are in docs/VISUAL_REQUIREMENTS.html; all else about them,
# faces and colouring above all, is a proposal for the owner to approve. `fine` gives them the second, clearer way of painting a face.
CAST.update({
    # 56, laundress, survivor. Strong, solid; widow black* rolled off lye-red* forearms, a full bleached apron*, a mourning brooch*.
    "bertha": dict(woman=True, build=1.20, arms_out=5.0, arm=1.08, age=0.78, skin=(206, 158, 130), hair=(92, 80, 70), grey=0.62, cut="low", vol=0.70, part=0.0, eyes=(96, 112, 118),
                   face_w=1.10, jaw=1.16, chin_w=1.10, chin_long=0.15, full=0.22, jowl=0.45, nose=1.12, nose_out=0.10, bump=0.15, tip=-0.05, brow=0.95, hood=0.60, bags=0.85, lips=0.80, mouth=1.04, smile=-0.10, cheek=1.15, brow_thick=0.36, brow_slant=-0.03, flush=1.5,
                   shirt=(46, 43, 45), collarband=(52, 49, 50), legs=(44, 41, 43), bottom="skirt", apron=(233, 229, 218), rolled=True, red_hands=0.42, brooch=True, buttons=(("shirt", (28, 26, 28), 0.0, 5.0),), boots=(40, 34, 32), dust=0.22),
    # Railway workers: overalls, bare hands, no gun. A gang foreman's build and a soft cap.
    "worker": dict(build=1.14, arms_out=3.5, age=0.46, skin=(206, 150, 120), hair=(98, 62, 40), cut="short", vol=0.55, beard="walrus", beard_colour=(112, 70, 44), shadow=0.22, eyes=(92, 112, 116),
                   face_w=1.05, jaw=1.12, chin_w=1.10, nose=1.18, nose_out=0.05, bump=0.35, tip=0.10, brow=1.10, hood=0.30, lips=0.95, cheek=1.05, brow_thick=0.55, flush=1.7, bags=0.35,
                   hat="cap", hat_colour=(74, 70, 66), hat_back=-6.0, hat_tilt=-5.0, shirt=(158, 118, 84), legs=(66, 82, 106), bib=True, rolled=True, red_hands=0.12, scarf=(196, 184, 156), knot="kerchief", boots=(62, 48, 38), dust=0.85, worn=0.3),
    # A track hand: watch cap, short canvas jacket, braces.
    "workerb": dict(title="WorkerB", build=1.02, age=0.30, skin=(116, 78, 56), hair=(30, 26, 25), cut="short", vol=0.25, beard="beard", beard_size=0.45, beard_colour=(34, 29, 27), eyes=(58, 38, 26),
                    face_w=0.99, jaw=1.04, chin_w=1.0, chin_long=0.2, nose=1.30, nose_out=-0.10, brow=0.98, lips=1.30, mouth=1.06, smile=0.06, cheek=1.15, brow_thick=0.46, lean=0.25,
                    hat="knit", hat_colour=(84, 96, 84), outer="jacket", outer_colour=(138, 116, 84), collar=(108, 88, 62), open=1.2, shirt=(126, 134, 140), legs=(92, 80, 66), braces=True, scarf=None, gloves=(128, 98, 66), boots=(54, 43, 36), leather=(60, 44, 34), dust=0.85, worn=0.55),
    # Railway security: a long coat in the company's blue-black*, a black hat, a gun on the hip.
    "hired": dict(build=1.10, arms_out=4.0, age=0.40, skin=(200, 150, 122), hair=(50, 42, 38), cut="short", vol=0.40, beard="moustache", beard_size=1.20, shadow=0.34, eyes=(104, 112, 112),
                  face_w=0.98, jaw=1.14, chin_w=1.15, chin_long=0.30, nose=1.06, nose_out=0.25, bump=0.55, tip=-0.10, brow=1.25, hood=0.65, lean=0.65, bags=0.40, lips=0.78, mouth=1.02, smile=-0.12, cheek=1.2, brow_thick=0.50, brow_slant=0.08, sideburn=1.2,
                  hat="tall", hat_colour=(38, 38, 42), band_colour=(22, 23, 27), hat_back=-3.0, outer="duster", outer_colour=(44, 55, 72), collar=(28, 36, 48), collar_size=1.15, flare=1.04, open=0.8, stiff=0.7, vest=(58, 58, 62), shirt=(170, 164, 150), legs=(56, 56, 60), scarf=(112, 110, 106), knot="kerchief", gunbelt=True, badge=True,
                  buttons=(("outer", (184, 146, 58), 5.6, 9.0),), gloves=(58, 50, 46), boots=(34, 31, 30), leather=(46, 36, 32), dust=0.55, worn=0.18),
    # 29, the newspaper's editor: her own press apron*, reading spectacles*, sleeves pinned for work*, card red* still hers.
    "nell1910": later("nell", age=0.30, build=0.93, chin_long=0.15, hood=0.08, bags=0.18, lean=0.12, smile=0.06, cheek=1.10, vol=0.85, brow_thick=0.36, glasses=True, pencil=True,
                      oversleeves=None, bottom="skirt", legs=(74, 82, 92), apron=(58, 52, 48), rolled=True, puff=0.0, ink=0.55, dust=0.05, boots=(44, 34, 30)),
    # Lindqvists, who had a stove taken in 1892 and never forgot whose hands took it. She ties a kerchief under her chin; he wears field straw.
    "greta": dict(woman=True, build=1.06, age=0.58, skin=(216, 168, 140), hair=(176, 150, 112), grey=0.40, cut="low", vol=0.45, eyes=(104, 128, 142),
                  face_w=1.02, jaw=1.06, chin_w=1.0, chin_long=0.35, chin_out=0.15, nose=0.98, nose_out=0.30, bump=0.10, brow=0.85, hood=0.40, bags=0.45, lean=0.35, lips=0.74, mouth=1.00, smile=-0.08, cheek=1.30, brow_thick=0.28, flush=1.5,
                  hat="kerchief", hat_colour=(92, 112, 124), shirt=(134, 126, 108), collarband=(150, 142, 122), legs=(98, 88, 76), bottom="skirt", apron=(186, 172, 142), shawl=(112, 98, 84), boots=(58, 46, 38), dust=0.55),
    "anders": dict(build=1.08, arms_out=3.0, age=0.70, skin=(208, 152, 122), hair=(186, 160, 118), grey=0.45, cut="long", vol=0.55, beard="beard", beard_size=1.75, beard_colour=(190, 168, 130), eyes=(108, 134, 150),
                   face_w=1.0, jaw=1.08, chin_long=0.3, nose=1.18, nose_out=0.40, bump=0.20, tip=-0.05, brow=1.12, hood=0.55, bags=0.60, lean=0.45, cheek=1.2, brow_thick=0.55, brow_colour=(170, 146, 108), flush=1.7,
                   hat="straw", hat_colour=(196, 172, 120), band_colour=(94, 78, 58), hat_back=-5.0, shirt=(176, 184, 186), legs=(94, 82, 68), braces=True, rolled=True, red_hands=0.12, scarf=None, collarband=(188, 194, 194), boots=(66, 50, 40), dust=0.75, worn=0.3),
    # An old accounting clerk in a rented room: eyeshade, sleeve guards, what is left of his hair.
    "moody": dict(build=0.84, age=0.95, skin=(218, 176, 152), hair=(196, 192, 184), brow_colour=(168, 162, 152), cut="balding", vol=0.85, beard="chops", beard_size=0.9, beard_colour=(202, 198, 190), eyes=(110, 120, 118),
                  face_w=0.92, jaw=0.90, chin_w=0.88, chin_long=0.2, chin_out=0.1, nose=1.22, nose_out=0.55, bump=0.45, tip=-0.30, brow=0.95, hood=0.75, bags=1.0, lean=0.85, lips=0.72, mouth=0.98, smile=0.16, cheek=1.15, brow_thick=0.62, brow_lift=0.20, flush=1.3, glasses=True,
                  hat="visor", hat_colour=(62, 92, 72), outer="waistcoat", vest=(112, 98, 84), shirt=(232, 226, 210), oversleeves=(56, 52, 50), collarband=(240, 236, 226), tie="bow", tie_colour=(70, 60, 74), legs=(92, 86, 80), leg=0.90, scarf=None, boots=(48, 39, 34), dust=0.05, ink=0.35, arm=0.95),
    # Amos's counsel: a big, careful, well-brushed man in heather brown.
    "tanner": dict(build=1.14, belly=0.35, arms_out=4.5, age=0.62, skin=(210, 162, 136), hair=(70, 56, 48), grey=0.42, cut="short", vol=0.60, part=1.0, beard="moustache", beard_size=1.05, beard_colour=(104, 90, 78), eyes=(82, 74, 52),
                   face_w=1.05, jaw=1.06, chin_w=1.05, chin_long=0.2, full=0.38, jowl=0.30, nose=1.14, nose_out=0.20, bump=0.05, brow=1.02, hood=0.50, bags=0.65, lips=0.92, mouth=1.02, smile=-0.02, cheek=1.0, brow_thick=0.50, brow_lift=0.10, sideburn=2.2, flush=1.1,
                   outer="frock", outer_colour=(104, 84, 78), collar=(78, 62, 58), open=1.5, vest=(142, 128, 100), shirt=(242, 239, 230), collarband=(247, 245, 238), tie="cravat", tie_colour=(66, 82, 74), neckband=150.0, legs=(84, 76, 72), scarf=None, boots=(38, 32, 30), dust=0.03),
    # The asset receiver: small, dry, pale grey, everything about him ruled in columns.
    "crane": dict(build=0.90, age=0.66, skin=(222, 180, 156), hair=(130, 124, 116), grey=0.55, cut="balding", vol=0.35, beard="goatee", beard_size=0.85, beard_colour=(150, 144, 136), eyes=(112, 122, 128),
                  face_w=0.96, jaw=0.90, chin_w=0.80, chin_long=0.35, nose=0.98, nose_out=0.40, bump=0.25, tip=-0.15, brow=0.92, gap=-0.10, hood=0.45, bags=0.55, lean=0.50, lips=0.70, mouth=0.90, smile=-0.03, cheek=1.0, brow_thick=0.30, brow_lift=0.15, flush=0.7, glasses=True,
                  outer="sack", outer_colour=(142, 142, 138), collar=(116, 116, 114), open=0.40, vest=(120, 118, 112), shirt=(243, 242, 237), collarband=(249, 248, 244), tie="bow", tie_colour=(48, 52, 60), neckband=150.2, legs=(122, 122, 120), stripes=((("legs",), (92, 94, 96), 2.4, 0.5),), scarf=None, boots=(34, 31, 30), dust=0.0, arm=0.96),
    # The Haddons, leaving for mill work: he in a field coat over overalls, she in a deep sunbonnet, their girl in a pinafore.
    "walt": dict(build=1.10, arms_out=4.0, age=0.44, skin=(134, 92, 66), hair=(34, 29, 27), grey=0.10, cut="short", vol=0.35, beard="moustache", beard_size=1.0, shadow=0.20, eyes=(60, 40, 28),
                 face_w=1.06, jaw=1.12, chin_w=1.12, nose=1.38, nose_out=-0.05, brow=1.02, hood=0.25, bags=0.35, lips=1.22, mouth=1.08, smile=0.04, cheek=1.12, brow_thick=0.48, full=0.12,
                 hat="slouch", hat_colour=(146, 126, 96), band_colour=(84, 66, 50), hat_back=-8.0, outer="sack", outer_colour=(112, 92, 68), collar=(90, 72, 54), open=2.0, bib=True, shirt=(196, 180, 146), legs=(88, 98, 112), scarf=None, boots=(66, 50, 40), dust=0.75, worn=0.6),
    "ida": dict(woman=True, build=1.00, age=0.36, skin=(146, 100, 72), hair=(36, 30, 28), cut="low", vol=0.50, eyes=(64, 42, 28),
                face_w=1.03, jaw=1.00, chin_w=0.92, chin_long=0.05, nose=1.16, nose_out=-0.10, brow=0.70, eye=1.08, tilt=0.10, lips=1.28, mouth=1.02, smile=0.08, cheek=1.25, brow_thick=0.34, bags=0.15,
                hat="bonnet", hat_colour=(214, 204, 178), band_colour=(196, 184, 156), shirt=(132, 98, 104), collarband=(222, 214, 196), legs=(124, 92, 98), bottom="skirt", checks=((("shirt", "sleeve", "legs"), (176, 146, 142), 3.0),), puff=1.0, shawl=(94, 106, 92), boots=(58, 45, 38), dust=0.55),
    "lucy": dict(child=True, big_head=0.84, build=0.90, age=0.0, skin=(150, 104, 74), hair=(34, 28, 26), cut="braid", vol=0.55, eyes=(66, 44, 30),
                 face_w=1.06, jaw=0.90, chin_w=0.82, chin_long=-0.05, full=0.20, nose=0.90, nose_out=-0.55, tip=0.20, brow=0.28, eye=1.24, tilt=0.09, lips=1.16, mouth=0.90, smile=0.12, cheek=1.0, brow_thick=0.28, brow_lift=0.20,
                 outer="gown", hem=40.0, outer_colour=(118, 128, 116), shirt=(118, 128, 116), collarband=(232, 226, 210), legs=(74, 66, 62), bottom="stockings", pinafore=(232, 224, 204), checks=((("outer",), (156, 158, 134), 2.6),), ribbon=(206, 176, 92), scarf=None, arm=0.96, puff=1.0, boots=(66, 48, 38), dust=0.35, neckband=149.2),
    # A woman of the section gang: a man's coat over a work skirt, her hair tied back in a cloth.
    "workerwoman": dict(title="WorkerWoman", woman=True, build=1.10, arms_out=4.0, age=0.40, skin=(182, 128, 92), hair=(44, 34, 30), cut="low", vol=0.45, eyes=(70, 48, 32),
                        face_w=1.08, jaw=1.08, chin_w=1.0, nose=1.10, nose_out=0.0, bump=0.10, brow=0.82, eye=1.02, tilt=0.09, lips=1.10, mouth=1.05, smile=0.0, cheek=1.30, brow_thick=0.42, bags=0.30, flush=1.2,
                        hat="kerchief", hat_knot="back", hat_colour=(188, 146, 84), outer="sack", outer_colour=(86, 90, 84), collar=(68, 72, 68), open=1.1, shirt=(196, 186, 162), legs=(104, 82, 66), bottom="skirt", gloves=(124, 94, 62), boots=(56, 44, 36), leather=(64, 46, 36), dust=0.85, worn=0.6),
    # The county judge, robed; and the prosecutor, narrow and exact.
    "judge": dict(build=1.12, arms_out=5.0, age=0.92, skin=(216, 170, 146), hair=(206, 202, 194), brow_colour=(176, 170, 160), cut="long", vol=0.85, beard="beard", beard_size=1.25, beard_colour=(212, 208, 200), eyes=(98, 108, 112),
                  face_w=1.06, jaw=1.06, chin_w=1.05, full=0.30, jowl=0.35, nose=1.26, nose_out=0.25, bump=0.20, tip=-0.10, brow=1.20, hood=0.80, bags=1.0, lips=0.80, mouth=1.0, smile=-0.08, cheek=1.05, brow_thick=0.75, brow_lift=0.10, temple=0.7, hairline=0.9, flush=1.2,
                  outer="robe", outer_colour=(38, 36, 40), shirt=(240, 237, 228), collarband=(246, 244, 236), tie="bow", tie_colour=(32, 31, 35), neckband=150.2, legs=(48, 46, 48), scarf=None, boots=(30, 28, 28), dust=0.0),
    "prosecutor": dict(build=0.93, age=0.48, skin=(210, 164, 138), hair=(46, 38, 34), grey=0.18, cut="short", vol=0.62, part=-1.0, shadow=0.16, eyes=(84, 96, 88),
                       face_w=0.92, jaw=1.00, chin_w=0.92, chin_long=0.55, chin_out=0.25, nose=1.06, nose_out=0.60, bump=0.50, tip=-0.20, brow=1.08, gap=-0.05, hood=0.30, bags=0.25, lean=0.75, lips=0.78, mouth=1.0, smile=-0.05, cheek=1.25, brow_thick=0.42, brow_slant=0.10, temple=1.0, hairline=0.4, sideburn=0.8, flush=0.6,
                       outer="frock", outer_colour=(66, 72, 68), collar=(48, 53, 50), open=0.9, vest=(166, 156, 134), shirt=(244, 242, 235), collarband=(249, 247, 242), tie="cravat", tie_colour=(42, 58, 54), neckband=150.4, legs=(98, 96, 92), stripes=((("legs",), (66, 66, 66), 2.2, 0.6),), scarf=None, boots=(28, 26, 26), dust=0.0),
    # A young rider with a mail satchel.
    "courier": dict(build=0.92, age=0.06, skin=(172, 120, 84), hair=(38, 30, 28), cut="long", vol=0.55, eyes=(72, 50, 34), shadow=0.05,
                    face_w=0.98, jaw=0.98, chin_w=0.92, chin_long=0.10, nose=1.04, nose_out=0.20, bump=0.20, brow=0.92, eye=1.08, tilt=0.08, lips=1.10, mouth=1.05, smile=0.14, cheek=1.20, brow_thick=0.44, lean=0.20,
                    hat="gambler", hat_colour=(182, 158, 116), band_colour=(92, 66, 48), hat_back=-12.0, outer="jacket", outer_colour=(112, 124, 104), collar=(86, 97, 82), open=1.0, shirt=(222, 212, 188), legs=(112, 90, 66), scarf=(208, 176, 104), knot="kerchief", gauntlets=True, gloves=(128, 90, 58), satchel=True, arms_out=4.5, boots=(70, 48, 36), leather=(98, 64, 42), dust=0.8, worn=0.2),
    # 16, in 1910: a printer's folded paper hat, a long inky apron, sleeves pushed up.
    "apprentice": dict(build=0.86, age=0.0, skin=(196, 146, 112), hair=(58, 42, 34), cut="boy", vol=0.80, eyes=(88, 74, 48), freckles=0.15,
                       face_w=1.00, jaw=0.92, chin_w=0.88, chin_long=0.05, nose=0.96, nose_out=0.10, tip=0.15, brow=0.62, eye=1.16, lips=1.05, mouth=0.98, smile=0.14, cheek=1.0, brow_thick=0.38, brow_lift=0.20, flush=1.3,
                       hat="paper", hat_colour=(222, 214, 192), hat_back=-10.0, hat_tilt=5.0, outer="apron", apron=(126, 114, 94), vest=(96, 104, 112), shirt=(206, 206, 196), collarband=(214, 213, 204), legs=(82, 76, 70), leg=0.92, rolled=True, ink=0.95, scarf=None, boots=(58, 45, 38), dust=0.08, arm=0.94),
    # Amos in the county's plain drab*: thinner, greyer, no hat, no belt, the old burn* on his right forearm.
    "amosprison": later("amos", title="AmosPrison", build=0.95, arms_out=2.0, arm=0.96, leg=0.92, age=0.86, grey=0.34, vol=0.32, lean=0.95, bags=1.0, hood=0.65, temple=0.7, cheek=1.12, lips=0.80, smile=-0.03, flush=0.6, hat=None, outer=None, mended=False, worn=0.0,
                        shirt=(172, 165, 146), collarband=(164, 157, 138), legs=(150, 143, 126), rolled=True, scar=True, no_belt=True, scarf=None, dust=0.0, boots=(66, 56, 48), buttons=(("shirt", (112, 104, 90), 0.0, 7.0),)),
    # Seven years on. 42: the company's coat, ochre on dark*, and the same way of wearing a hat.
    "rosa1910": later("rosa", age=0.56, build=1.07, grey=0.20, cut="low", vol=0.55, bags=0.30, hood=0.12, hat_back=-17.0, hat_seat=(-1.8, 0, 22.5), outer="suit", outer_colour=(74, 58, 46), collar=(178, 132, 62), collar_size=1.15, open=1.0, legs=(62, 74, 90), bottom="skirt", band_colour=(178, 132, 62), dust=0.25, worn=0.12),
    # 68: still the cook. White now, whiskered, in spectacles, and a clean apron.
    "tom1910": later("tom", age=1.0, build=1.12, belly=1.0, hair=(214, 210, 202), beard="beard", beard_size=0.95, beard_colour=(222, 218, 210), brow_colour=(190, 184, 174), hood=0.55, bags=1.1, glasses=True, apron=(226, 219, 202), shirt=(150, 162, 168), collarband=(158, 169, 174), legs=(98, 88, 78), dust=0.05),
    # 37: her own business. Striped blue shirtwaist, no apron, hair dressed low and full.
    "june1910": later("june", age=0.44, build=0.98, cut="bun", vol=0.75, puff_hair=0.8, bags=0.20, shirt=(214, 222, 230), collarband=(246, 244, 238), stripes=((("shirt", "sleeve"), (84, 112, 148), 1.9, 0.55),), apron=None, rolled=False, puff=1.25, tie="bow", tie_colour=(61, 90, 128), legs=(70, 82, 102), red_hands=0.2, boots=(44, 36, 34), dust=0.08),
    # 39: the same cap, a moustache, a good dark waistcoat.
    "nathan1910": later("nathan", age=0.46, build=0.93, beard="moustache", beard_size=1.0, beard_colour=(146, 108, 66), bags=0.30, bib=False, outer="waistcoat", vest=(70, 78, 90), shirt=(232, 226, 208), legs=(108, 104, 98), stripes=((("hat",), (76, 92, 114), 1.7, 0.75),), scarf=None, tie="cravat", tie_colour=(74, 86, 104), collarband=(240, 236, 224), dust=0.12),
    # 13: long in the leg, out of the hand-me-downs, the cap his own.
    "archie1910": later("archie", big_head=0.90, build=0.88, age=0.02, face_w=1.02, jaw=0.95, chin_long=0.10, full=0.05, nose=0.84, nose_out=-0.20, tip=0.20, brow=0.50, eye=1.12, mouth=0.92, flush=1.4, vol=0.85, hat_colour=(92, 104, 112), hat_seat=(-1.0, 0.2, 22.6), hat_back=-12.0,
                        outer=None, vest=None, braces=True, checks=(), shirt=(206, 198, 176), legs=(96, 88, 78), leg=0.98, turnup=None, roll_at=-29.0, arm=1.0, boots=(66, 50, 40), dust=0.2),
    # 33, the courier he may have become: satchel, short jacket, a plain hat*. No gun, and nothing of Amos's.
    "silas1910": later("silas", age=0.36, build=1.02, cut="short", vol=0.60, beard="moustache", beard_size=1.05, shadow=0.24, bags=0.25, hat="flat", hat_colour=(104, 84, 64), hat_back=-6.0, band_colour=(66, 50, 40), outer="jacket", outer_colour=(74, 80, 88), collar=(56, 61, 68), collar_size=1.0, open=0.9, vest=(110, 98, 78), shirt=(210, 202, 182),
                       legs=(96, 82, 66), scarf=(150, 138, 112), knot="kerchief", gunbelt=False, satchel=True, arms_out=4.5, leather=(84, 54, 36), dust=0.45, worn=0.25),
})
# 63: white-haired, in her good black, a grey shawl and the same brooch.
CAST["bertha1910"] = later("bertha", age=0.98, build=1.14, hair=(150, 146, 140), grey=1.0, hood=0.80, bags=1.0, jowl=0.55, cut="bun", vol=0.75, puff_hair=0.6, apron=None, rolled=False, puff=0.5, red_hands=0.2, shirt=(50, 47, 50), legs=(46, 43, 46), collarband=(226, 220, 206), shawl=(134, 130, 138), dust=0.0)
LEADS = ("amos", "nell", "rosa", "bea", "tom", "bertha", "nell1910", "amosprison", "rosa1910", "tom1910")  # Seen closest: a larger picture each.
for one in list(CAST)[list(CAST).index("bertha"):]:
    CAST[one]["fine"] = True


# --- head ----------------------------------------------------------------------------------------------------------------
# Head space: cm from the neck joint, chin near z 4, eyes at 15.5, crown near 28.

BIG_HEAD = 0.80  # A six-year-old's head is a much larger share of him.


def face_of(c):
    """Every face number, with the plain ones filled in."""
    f = dict(face_w=1.0, jaw=1.0, chin_w=1.0, chin_long=0.0, chin_out=0.0, cheek=1.0, lean=0.0, full=0.0, nose=1.0, nose_out=0.0, bump=0.0, tip=0.0, brow=1.0, gap=0.0, eye=1.0, tilt=0.05, hood=0.0, lips=1.0,
             mouth=1.0, smile=0.0, jowl=0.0, bags=0.0, hairline=0.0, temple=0.0, vol=0.6, age=0.3)
    f.update({k: c[k] for k in f if k in c})
    f["man"] = not c.get("woman") and not c.get("child")
    f["ey"] = 3.2 + f["gap"]
    return f


def head_size(c):
    return c.get("big_head", BIG_HEAD) if c.get("child") else 0.94 if c.get("woman") else 0.96  # A shade large, to read from a few metres off.


def in_head(p, c):
    q = (p - vec(0, 0, 144)) * head_size(c)
    if c.get("child"):  # Big, with the face set low in it.
        q[..., 2] = np.where(q[..., 2] < 16.5, 16.5 + (q[..., 2] - 16.5) / 0.84, q[..., 2])
    return q


def aperture(q, f):
    """The opening between the lids, seen from the front: below zero inside it."""
    y, z = np.abs(q[..., 1]) - f["ey"], q[..., 2] - 15.5
    z = z - f["tilt"] * y * 1.6
    w = 1.48 * f["eye"]
    t = np.clip(1 - (y / w) ** 2, 0, None)
    # The upper lid is highest a little towards the nose, the lower lid a little away from it.
    up = (0.50 * f["eye"] - 0.16 * f["hood"]) * t ** 0.62 * (1 - 0.10 * y)
    low = 0.44 * f["eye"] * t ** 0.75 * (1 + 0.12 * y)
    return np.maximum(np.maximum(z - up, -low - z), np.abs(y) - w)


def scalp(q):
    return blend(ball(q, (-0.9, 0, 19.3), (9.9, 7.75, 8.8)), ball(q, (2.6, 0, 15.6), (6.1, 6.4, 8.4)), 2.5)


def _ease(x, xs, ys, soft):
    return sum(np.interp(x + o * soft, xs, ys).astype(np.float32) for o in (-1, -0.33, 0.33, 1)) / 4


def hairline(q, c, f):
    """How far inside the hair a point is: zero along the line where hair starts."""
    x, z = q[..., 0], q[..., 2]
    up, back = f["hairline"] - (0 if f["man"] else 0.35), f["temple"]
    grows = _ease(z - up, [11.0, 15.5, 18.0, 20.3, 22.0, 23.3, 26.0], [0.9, 1.7, 2.2, 3.4 - back, 5.0 - back * 1.5, 7.4, 11.0], 0.9)
    if c["cut"] in ("bun", "top", "low", "braid"):
        under = _ease(x, [-11, -7, -4.0, -2.4, -1.5, 0.8, 1.8, 4], [8.8, 9.2, 11.4, 14.8, 17.0, 17.2, 15.4, 15.0], 0.4)
    else:
        nape = {"long": 5.4, "boy": 9.6}.get(c["cut"], 8.0)
        under = _ease(x, [-11, -7, -4.2, -2.7, -1.7, 0.5, 1.3, 4], [nape, nape + 0.4, 10.6, 14.2, 17.2, 17.2, 13.6 - c.get("sideburn", 0.0), 12.8 - c.get("sideburn", 0.0)], 0.3)
    s_ = np.minimum((grows - x) * 0.85, (z - under) * 0.9)
    if c["cut"] == "balding":
        s_ = np.minimum(s_, (20.4 - z + 0.10 * np.clip(-x, 0, None)) * 0.9)
    return s_


def strands(q, c, fine=0.42, long_=5.0, seed=2):
    """Noise drawn out along the way the hair is combed, from the brow to where it gathers."""
    pole = {"bun": (-6.0, 0, 13.0), "top": (-6.0, 0, 11.0), "low": (-8.5, 0, -6.0), "braid": (-8.0, 0, -8.5)}.get(c["cut"], (-5.5, c.get("part", 0.0) * 3.0, 7.0))
    u = np.array(pole, dtype=np.float32); u = u / np.linalg.norm(u)
    a = np.cross(u, np.array([0, 1, 0], dtype=np.float32)); a = a / np.linalg.norm(a); b = np.cross(u, a)
    v = q - vec(-0.9, 0, 18.5)
    r = np.maximum(length(v), 1e-3)
    across_a, across_b, along = v @ a, v @ b, np.arccos(np.clip((v @ u) / r, -1, 1))
    ring = np.maximum(np.hypot(across_a, across_b), 1e-3)
    return noise(np.stack([across_a / ring * 8 / fine, across_b / ring * 8 / fine, along * 9 / long_], axis=-1).astype(np.float32), 1.0, seed)


def braid_shape(p):
    """One plait down the back: laid over the left shoulder blade."""
    path = [(-10.2, 0.0, 154.0), (-12.6, 1.0, 147.0), (-14.6, 2.4, 138.0), (-15.6, 3.2, 126.0), (-14.4, 3.4, 114.0)]
    d = chain(p, path, [2.5, 2.4, 2.2, 1.8, 1.0], 1.0)
    turn = p[..., 2] * (2 * np.pi / 5.0)
    side_ = np.sign(p[..., 1] - 2.0 + (p[..., 2] - 130) * 0.09)
    return d + 0.30 * np.cos(turn + side_ * np.abs(p[..., 1] - 2.0) * 1.2) + 0.12 * noise(p, (0.5, 0.5, 1.6), 5)


def head_parts(c):
    f = face_of(c)
    man, woman, child = f["man"], c.get("woman", False), c.get("child", False)
    age, full, ey = f["age"], f["full"], f["ey"]
    scale = head_size(c)

    def h(p):
        return in_head(p, c)

    def base(q):
        """Skull, jaw and cheeks, before the features."""
        k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        fw, jaw = f["face_w"], f["jaw"] * (1.0 if man else 0.90)
        long_, out = f["chin_long"] - (0 if man else 0.35), f["chin_out"]
        d = ball(q, (-0.9, 0, 19.3), (9.9, 7.75, 8.8))
        d = blend(d, ball(q, (2.6, 0, 15.6), (6.1, 6.4 * fw, 8.4)), 2.5)
        d = blend(d, chain(k, [(0.0, 5.1 * jaw, 11.6), (1.7, 4.65 * jaw, 8.1), (6.4 + out, 1.7 * f["chin_w"], 5.9 - long_)], [1.4, 1.55, 1.75], 1.2), 2.4)
        d = blend(d, ball(q, (2.8, 0, 8.8), (5.4, 4.9 * jaw + full * 0.4, 3.4)), 2.0)
        d = blend(d, ball(q, (7.1 + out, 0, 5.9 - long_), (1.9, 2.0 * f["chin_w"], 1.75)), 1.6)
        d = blend(d, ball(q, (6.3, 0, 9.9), (2.9, 3.4, 3.1)), 1.8)
        d = blend(d, ball(k, (5.0, 4.7 * fw, 13.4), (2.5, 1.75 * f["cheek"] ** 0.5, 1.7), s.turn_z(28)), 2.4)
        d = blend(d, ball(k, (5.2, 3.7 * fw, 10.4), (2.5, 2.1 + full, 2.5 + full * 0.4)), 1.9)
        if f["lean"] > 0:
            d = cut(d, ball(k, (5.2, 7.5 * fw, 9.9), (2.9, 1.0 + f["lean"], 3.0)), 2.8)
        if f["jowl"] > 0:
            d = blend(d, ball(k, (4.0, 4.7 * jaw, 6.9), (2.4, 0.9 + f["jowl"], 1.7)), 1.6)
        if full > 0.4:
            d = blend(d, ball(q, (3.6, 0, 4.9), (4.4, 3.6, 1.6 + full * 0.7)), 1.8)
        return d

    def skin(p):
        q = h(p)
        k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        d = base(q)
        # The brow, then the hollows the eyes sit in.
        b = f["brow"]
        d = blend(d, chain(k, [(8.0, 0.6, 17.5), (8.0, 2.8, 17.9), (6.5, 5.0, 17.2)], [0.75 * b, 0.90 * b, 0.70 * b], 0.6), 1.3)
        d = cut(d, ball(k, (10.3, ey, 15.5), (2.9, 2.2, 1.45)), 1.1)
        # Nose: bridge, bump, tip and wings.
        n, out, tip = f["nose"], f["nose_out"], f["tip"]
        d = blend(d, chain(k, [(7.6, 0, 17.3), (8.7 + f["bump"] * 0.6, 0, 15.2), (9.9 + out * 0.8 + f["bump"] * 0.2, 0, 13.5 + tip * 0.4), (10.5 + out, 0, 12.55 + tip)], [0.66, 0.62 + 0.10 * n, 0.72 * n, 0.92 * n], 0.5), 0.9)
        d = blend(d, limb(q, (7.2, 0, 16.6), (8.3 + out * 0.4, 0, 12.4), 0.8, 1.05 * n), 0.7)  # Solid between bridge and cheek.
        d = blend(d, ball(k, (9.3 + out * 0.55, 1.18 * n, 12.1 + tip * 0.5), (1.10, 0.62 * n, 0.76)), 0.45)
        d = blend(d, ball(q, (9.1 + out * 0.4, 0, 11.8), (1.3, 0.95 * n, 0.55)), 0.4)
        d = cut(d, ball(k, (9.75 + out * 0.7, 0.70 * n, 11.22 + tip * 0.5), (0.48, 0.24 * n, 0.26)), 0.15)
        # Lids: a shell over the eyeball with an almond opening, and the soft fold that hangs over it.
        lid = ball(k, (6.80, ey, 15.5), 1.50)
        d = blend(d, lid, 0.35)
        fold = chain(k, [(8.0, ey - 1.7, 16.75), (8.05, ey, 17.0 - 0.25 * f["hood"]), (6.9, ey + 1.7, 16.45 - 0.5 * f["hood"])], [0.35, 0.50 + 0.12 * f["hood"], 0.45 + 0.15 * f["hood"]], 0.4)
        d = blend(d, fold, 0.55)
        if f["bags"] > 0:
            d = blend(d, chain(k, [(7.9, ey - 1.2, 14.15), (7.75, ey + 0.2, 13.85), (6.9, ey + 1.5, 14.15)], [0.28, 0.42 * f["bags"] + 0.15, 0.25], 0.3), 0.5)
        d = cut(d, np.maximum(aperture(k, f), 6.5 - k[..., 0]), 0.10)
        # Mouth: two soft lips on a rounded muzzle, corners turned by a hair.
        lip, w, s_ = f["lips"], f["mouth"], f["smile"]
        d = blend(d, chain(k, [(8.95, 0.0, 9.62), (8.90, 0.75, 9.80), (8.15, 2.0 * w, 9.42 + s_ * 0.5), (7.55, 2.6 * w, 9.18 + s_)], [0.42 * lip, 0.46 * lip, 0.30 * lip, 0.14], 0.3), 0.45)
        d = blend(d, chain(k, [(8.80, 0, 8.55), (8.60, 1.1, 8.60), (7.70, 2.3 * w, 9.02 + s_)], [0.58 * lip, 0.52 * lip, 0.18], 0.3), 0.45)
        d = cut(d, chain(k, [(9.65, 0, 9.16), (9.25, 1.2, 9.20), (8.05, 2.7 * w, 9.12 + s_)], [0.13, 0.12, 0.10], 0.1), 0.25)
        d = cut(d, ball(q, (9.7, 0, 7.35 - f["chin_long"] * 0.3), (0.95, 1.9, 0.5)), 0.9)
        if age > 0.35:  # From nose to mouth, soft and shallow.
            d = cut(d, chain(k, [(9.1, 2.0, 12.0), (8.6, 2.9, 10.8), (8.0, 3.35 * w, 9.2)], [0.10 + 0.18 * age, 0.12 + 0.16 * age, 0.08], 0.2), 0.8)
        # Ears: a dished shell with a rolled rim and a lobe.
        ear = ball(k, (-0.8, 7.45, 14.9), (1.75, 0.80, 2.55), s.turn_y(-12) @ s.turn_z(-16))
        ear = cut(ear, ball(k, (-0.45, 8.25, 15.2), (1.10, 0.75, 1.75), s.turn_y(-12)), 0.25)
        ear = blend(ear, ball(k, (0.05, 7.35, 12.9), (0.75, 0.48, 0.85)), 0.5)
        d = blend(d, ear, 0.55)
        # Neck, with the cords either side and a man's throat.
        thick = 5.5 if man else 4.0
        neck = limb(q, (-1.6, 0, 9), (-2.9, 0, -7), thick, thick + 0.9 + full * 0.4)
        if not (child and c.get("fine")):  # A child's neck is smooth.
            neck = blend(neck, limb(k, (-1.4, 4.9 if man else 4.0, 9.5), (2.8, 1.3, -2.5), 0.8, 0.8), 1.4)
        if man:
            neck = blend(neck, ball(q, (3.1, 0, 1.8), (1.1, 1.0, 1.5)), 0.9)
        return blend(d, neck, 1.8) / scale

    def eyes(p):
        q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        return ball(k, (6.80, ey, 15.5), 1.30) / scale

    def hair(p):
        q = h(p)
        style, vol = c["cut"], f["vol"]
        s_ = hairline(q, c, f)
        z = q[..., 2]
        wave = strands(q, c, 1.5, 9.0, 3)
        swept = style in ("bun", "top", "low", "braid")
        top = step(18.5, 24.0, z)
        lift = vol * (0.75 + 0.45 * top)
        if style in ("bun", "top"):  # Swept up soft and full off the face, as it was worn in 1903.
            lift = lift + c.get("puff_hair", 0.9) * step(16.0, 21.5, z) * step(-7.0, 3.0, q[..., 0])
        if c.get("hat"):
            lift = np.minimum(lift, 0.80 - 0.55 * step(20.5, 22.5, z))
        t = -1.0 + (lift + 1.0) * step(-0.9, 3.0 if swept else 1.5, s_)
        d = scalp(q) - t + (0.18 + 0.20 * vol) * wave + 0.13 * strands(q, c, 0.6, 6.0, 4) + 0.22 * vol * noise(q, 4.5, 12)
        if c.get("part"):  # A side parting.
            side_ = c["part"]
            d = cut(d, limb(q, (7.8, side_ * 2.6, 23.4), (-5.0, side_ * 3.6, 28.2), 0.30, 0.15), 0.8)
        k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        d = cut(d, ball(k, (-0.5, 8.2, 14.6), (2.2, 2.0, 3.2)), 0.3)  # Clear of the ear.
        if c.get("fine"):  # All of it, so no hair is painted on the ear's rim.
            d = cut(d, ball(k, (-0.9, 8.4, 14.8), (2.5, 2.1, 3.4), s.turn_y(-12)), 0.3)
        if style == "bun":  # A soft knot on top.
            d = blend(d, ball(q, (-5.4, 0, 28.9), (3.7, 3.9, 2.9), s.turn_y(-24)) + 0.28 * noise(q, (3.0, 1.0, 1.0), 4), 0.8)
        if style == "top":  # A tight coil, further back.
            o = (q - vec(-8.4, 0, 26.0)) @ s.turn_y(-50)
            r = length(o[..., :2])
            d = blend(d, ball(o, (0, 0, 0), (3.7, 3.7, 2.7)) + 0.20 * np.cos(r * 3.6 + np.arctan2(o[..., 1], o[..., 0])), 0.5)
        if style == "low":
            d = blend(d, ball(q, (-9.6, 0, 11.4), (3.0, 4.6, 3.4)) + 0.25 * noise(q, (1.0, 3.0, 1.0), 4), 1.0)
        if style == "braid":
            d = blend(d, ball(q, (-9.2, 0, 11.6), (2.8, 3.4, 3.6)), 1.2)
            d = blend(d, np.maximum(braid_shape(p) - 0.2, 146.0 - p[..., 2]), 0.8)
        return d / scale

    def bristle(q):
        """How far inside the beard a point is."""
        k = np.abs(q[..., 1])
        top = _ease(q[..., 0], [-1.0, 1.0, 3.0, 5.5, 7.4, 8.8], [15.5, 14.6, 12.0, 10.3, 9.8, 7.9], 0.5) - 0.10 * np.clip(1.6 - k, 0, None)
        return np.minimum((top + 0.25 * noise(q, 1.1, 13) - q[..., 2]) * 0.9, np.minimum(q[..., 2] - 2.6 + 0.30 * q[..., 0], q[..., 0] - 0.6))

    def beard(p):
        q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        kind, d = c["beard"], None
        size = c.get("beard_size", 1.0)
        down = noise(q, (0.55, 0.55, 3.0), 7)
        if kind in ("beard", "moustache", "walrus", "handlebar", "goatee"):
            if kind == "walrus":
                d = chain(k, [(9.75, 0.2, 10.55), (9.2, 1.9, 9.95), (7.9, 3.3, 8.5), (7.3, 3.5, 7.3)], [0.72, 0.86, 0.62, 0.25], 0.4)
            elif kind == "handlebar":
                d = chain(k, [(9.75, 0.15, 10.75), (9.2, 1.8, 10.30), (8.1, 3.4, 9.9), (7.6, 4.7, 10.7)], [0.50, 0.58, 0.38, 0.14], 0.3)
            else:
                d = chain(k, [(9.65, 0.2, 10.70), (9.1, 1.7, 10.30), (7.95, 3.0, 9.3)], [0.44 * size, 0.52 * size, 0.24], 0.3)
            d = d + 0.10 * noise(q, (0.35, 0.35, 1.4), 6)
        if kind == "beard":
            t = -0.6 + (0.6 + 0.30 + 0.65 * size * step(9.6, 6.0, q[..., 2])) * step(-0.8, 2.2, bristle(q))
            full_ = base(q) - t + 0.16 * down
            full_ = blend(full_, np.maximum(ball(q, (7.0 + f["chin_out"], 0, 4.9 - f["chin_long"]), (2.3 * size, 2.9 * size, 2.6 * size)) + 0.2 * down, q[..., 2] - 7.4), 1.0)
            d = blend(d, full_, 0.3)
        if kind == "goatee":
            tuft = np.maximum(ball(q, (7.4 + f["chin_out"], 0, 5.0 - f["chin_long"]), (2.0 * size, 1.9 * size, 3.1 * size)) + 0.2 * down, q[..., 2] - 7.7)
            d = blend(d, tuft, 0.3)
        if kind == "chops":  # Side whiskers, full at the jaw, the chin bare between them.
            t = -0.6 + (0.6 + 0.45 + 0.9 * size * step(12.5, 7.0, q[..., 2])) * step(-0.8, 2.2, bristle(q))
            d = cut(base(q) - t + 0.24 * down, ball(q, (9.0, 0, 7.4), (5.2, 3.9, 6.0)), 0.8)
        return d / scale

    def wire(p):
        q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        o = (k - vec(8.75, ey, 15.0)) @ s.turn_z(10)
        rim = length(np.stack([length(o[..., 1:]) - 1.95, o[..., 0]], axis=-1)) - 0.23
        return np.minimum(rim, chain(k, [(9.35, 0.0, 15.75), (9.0, 1.3, 15.45)], [0.23, 0.23], 0.1))

    def arms(p):
        q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
        return chain(k, [(8.4, ey + 1.95, 15.4), (5.0, 7.2, 15.9), (0.4, 7.9, 16.6)], [0.23, 0.23, 0.23], 0.1)

    parts = [("skin", skin, "skin"), ("eyes", eyes, "eye"), ("hair", hair, "hair")]
    if c.get("beard") in ("moustache", "beard", "walrus", "handlebar", "goatee", "chops"):
        parts.append(("beard", beard, "beard"))
    if c.get("glasses"):
        parts += [("glasses", wire, "wire"), ("glass arms", arms, "wire")]
    if c.get("pencil"):
        parts.append(("pencil", lambda p: limb(h(p), (-1.6, 6.4, 27.2), (-8.6, -7.0, 30.6), 0.36, 0.36), "pencil"))
    return parts + hat_parts(c, h)


def hat_parts(c, h):
    kind = c.get("hat")
    if not kind:
        return []
    turn = s.turn_y(c.get("hat_back", -7.0)) @ s.turn_x(c.get("hat_tilt", 0.0))
    seat = c.get("hat_seat", (-0.6, 0, 22.4))

    def local(p):
        return (h(p) - vec(*seat)) @ turn

    def brim(q, wide, curl, droop, thick=0.34):
        r = np.sqrt((q[..., 0] / 1.06) ** 2 + q[..., 1] ** 2)
        lift = curl * np.clip(np.abs(q[..., 1]) - 8, 0, None) ** 2 * 0.012 - droop * np.clip(np.abs(q[..., 0]) - 8, 0, None) ** 2 * 0.010
        flat = np.abs(q[..., 2] - lift + 0.10 * noise(q, 9.0, 8)) - thick
        return np.maximum(np.maximum(flat, r - wide), 6.6 - r) * 0.92

    if kind in ("flat", "wide", "gambler", "slouch", "tall", "straw"):
        wide, curl, droop, tall = {"flat": (17.0, 1.0, 1.0, 10.0), "wide": (22.5, -0.3, 0.9, 9.0), "gambler": (15.5, 1.5, 0.8, 10.4), "slouch": (17.5, -0.5, 1.9, 9.2), "tall": (18.0, 1.9, 1.2, 12.0), "straw": (20.5, 0.25, 0.9, 9.4)}[kind]
        dome = kind in ("slouch", "wide", "straw")

        def felt(p):
            q = local(p)
            crown = loft(q, [(-0.4, 8.8, 10.7, 0), (3.0, 8.6, 10.4, 0), (tall - 1.5, 7.7 - 0.6 * dome, 9.5 - 0.6 * dome, 0), (tall, 7.2 - 1.2 * dome, 9.0 - 1.4 * dome, 0)], 2.1, 1.4 + 2.0 * dome)
            if kind == "straw":  # Plaited, a little bashed, never creased.
                crown = crown + 0.25 * noise(q, 6.0, 11) + 0.07 * np.cos(q[..., 2] * 5.0)
            elif kind == "slouch":
                crown = cut(crown + 0.35 * noise(q, 6.0, 11), ball(q, (1.0, 0.6, tall + 1.2), (5.0, 4.0, 2.2)), 2.0)
            else:
                crown = cut(crown, ball(q, (0, 0, tall + 1.3), (7.6, 4.6, 2.2)), 1.6)                          # Creased along the top.
                crown = cut(crown, both(q, lambda k: ball(k, (6.8, 5.9, tall - 1.4), (4.2, 2.1, 3.2))), 1.8)    # And pinched in front.
            return blend(crown + 0.12 * noise(q, 5.0, 9), brim(q, wide, curl, droop), 0.9)

        def band(p):
            return loft(local(p), [(0.8, 9.3, 11.2, 0), (3.0, 9.05, 10.9, 0)], 2.1, 0.2)
        return [("hat", felt, "hat"), ("band", band, "band")]
    if kind == "cap":  # A soft brakeman's cap: a gathered crown on a band, and a short peak.
        def cloth(p):
            q = local(p)
            top = ball(q, (-0.6, 0, 4.0), (10.6, 9.6, 4.2)) + 0.30 * noise(q, 4.0, 9)
            wall = loft(q, [(-0.6, 8.7, 10.5, 0), (4.0, 9.0, 10.8, -0.2)], 2.05, 0.4)
            return np.minimum(blend(top, wall, 1.2), peak(q))

        def peak(q):
            r = np.sqrt((q[..., 0] - 5.0) ** 2 * 0.72 + q[..., 1] ** 2)
            dip = 0.2 - 0.16 * (q[..., 0] - 9.5) - 0.030 * q[..., 1] ** 2
            return np.maximum(np.maximum(np.abs(q[..., 2] - dip) - 0.36, r - 9.0), 7.5 - q[..., 0]) * 0.85
        return [("hat", cloth, "hat")]
    if kind == "uniform":  # The company's stiff cap: straight sides, a black peak, a gilt badge.
        def wall(p):
            q = local(p)
            return loft(q, [(-0.6, 8.8, 10.6, 0), (5.5, 8.9, 10.7, -0.3), (7.4, 8.5, 10.3, -0.5)], 2.05, 0.8)

        def peak(p):
            q = local(p)
            r = np.sqrt((q[..., 0] - 5.0) ** 2 * 0.72 + q[..., 1] ** 2)
            dip = 0.1 - 0.26 * (q[..., 0] - 9.5) - 0.045 * q[..., 1] ** 2
            return np.maximum(np.maximum(np.abs(q[..., 2] - dip) - 0.34, r - 9.0), 7.5 - q[..., 0]) * 0.85
        band = lambda p: loft(local(p), [(0.2, 9.2, 11.05, 0), (2.3, 9.25, 11.1, 0)], 2.05, 0.2)
        badge = lambda p: ball(local(p), (10.6, 0, 4.2), (0.65, 1.5, 1.5))
        return [("hat", wall, "hat"), ("peak", peak, "band"), ("hatband", band, "gilt"), ("badge", badge, "gilt")]
    if kind == "boater":  # Stiff straw: a flat crown, a flat brim, a ribbon.
        def straw(p):
            q = local(p)
            crown = loft(q, [(-0.4, 8.7, 10.5, 0), (7.6, 8.6, 10.4, 0)], 2.05, 0.5)
            return blend(crown, brim(q, 15.6, 0.0, 0.0, 0.42), 0.35) + 0.05 * np.cos(np.hypot(q[..., 0], q[..., 1]) * 4.6) * (np.abs(q[..., 2]) < 1.2)

        def ribbon(p):
            return loft(local(p), [(0.6, 9.15, 10.95, 0), (4.4, 9.12, 10.9, 0)], 2.05, 0.15)
        return [("hat", straw, "hat"), ("band", ribbon, "band")]
    if kind == "bowler":
        def hard(p):
            q = local(p)
            crown = blend(ball(q, (0, 0, 3.6), (10.5, 8.9, 8.2)), loft(q, [(-0.2, 8.75, 10.6, 0), (4.0, 8.8, 10.5, 0)], 2.05, 0.3), 0.8)
            crown = np.maximum(crown, -q[..., 2] - 0.3)
            return blend(crown, brim(q, 14.2, 3.2, 0.2, 0.38), 0.8)

        def band(p):
            return loft(local(p), [(0.5, 9.25, 11.1, 0), (3.2, 9.25, 11.05, 0)], 2.05, 0.2)
        return [("hat", hard, "hat"), ("band", band, "band")]
    if kind == "kerchief":  # A square of cloth over the hair, tied under the chin or behind.
        behind = c.get("hat_knot") == "back"

        def cloth(p):
            q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
            d = scalp(q) - 1.25
            d = blend(d, ball(q, (-9.3, 0, 11.9), (4.9, 5.8, 5.0)), 2.0)  # Over the knot of hair.
            if behind:  # Round behind the ears.
                edge = _ease(q[..., 2], [8.0, 12.0, 16.0, 18.5, 21.0, 24.0, 28.0], [-4.0, -3.6, -2.4, 0.6, 5.6, 8.2, 9.5], 0.7)
                low_ = 8.2 - q[..., 2]
            else:  # Forward of the ears and down to the chin.
                d = blend(d, ball(k, (-0.6, 6.6, 14.0), (3.4, 2.4, 5.6)), 1.6)
                d = blend(d, chain(k, [(1.0, 6.9, 11.5), (2.8, 5.6, 7.0), (5.0, 2.2, 3.0), (5.4, 0, 2.4)], [1.5, 1.4, 1.2, 1.2], 1.0), 1.2)
                edge = _ease(q[..., 2], [0.0, 6.0, 9.0, 13.0, 17.0, 20.0, 23.0, 28.0], [9.0, 4.6, 3.4, 2.4, 3.2, 5.4, 7.6, 9.5], 0.7)
                low_ = np.where(q[..., 0] < 0, 5.0, 0.0) - q[..., 2]
            d = d + 0.30 * noise(q, (5.0, 2.2, 5.0), 9) + 0.12 * noise(q, 1.6, 10)
            d = cut(d, np.minimum(edge - q[..., 0], -low_) * 0.8, 0.5)
            if behind:
                ends = blend(ball(q, (-9.8, 0, 9.0), (1.9, 2.4, 1.6)), both(q, lambda j: chain(j, [(-10.2, 0.8, 8.6), (-11.6, 2.2, 5.0), (-11.4, 3.0, 1.2)], [0.9, 1.3, 0.6], 0.6)), 0.6)
            else:
                ends = blend(ball(q, (6.0, 0, 1.9), (1.4, 1.7, 1.2)), both(q, lambda j: chain(j, [(6.4, 0.6, 1.6), (8.0, 1.7, -1.6), (9.2, 2.4, -5.0)], [0.8, 1.15, 0.5], 0.6)), 0.5)
            return blend(d, ends, 0.5) / head_size(c)
        return [("hat", cloth, "hat")]
    if kind == "bonnet":  # A slatted sunbonnet: a deep stiff poke round the face and a curtain on the neck.
        def cloth(p):
            q = h(p)
            r = np.sqrt((q[..., 1] / 10.6) ** 2 + ((q[..., 2] - 16.0) / 12.6) ** 2)
            reach = 13.0 + 0.16 * (q[..., 2] - 16.0)
            poke = np.maximum(np.maximum(np.abs(r - 1.0 - 0.012 * (q[..., 0] - 4.0)) * 10.6 - 0.42, np.maximum(q[..., 0] - reach, -1.5 - q[..., 0])), 7.4 - q[..., 2])
            poke = poke + 0.10 * np.cos(np.arctan2(q[..., 1], q[..., 2] - 16.0) * 15.0)
            puffed = np.maximum(blend(ball(q, (-3.4, 0, 18.6), (9.2, 9.8, 10.4)), ball(q, (-8.4, 0, 12.4), (4.2, 5.4, 5.0)), 2.0) + 0.35 * noise(q, (2.0, 2.0, 5.0), 9), q[..., 0] - 0.6)
            puffed = np.maximum(puffed, 8.6 - q[..., 2])
            t = np.clip((10.5 - q[..., 2]) / 11.0, 0, 1)
            round_ = np.arctan2(q[..., 1], -q[..., 0])
            ring = np.hypot(q[..., 1] / 1.12, q[..., 0] + 2.6)
            curtain = np.maximum(np.maximum(np.abs(ring - (8.2 + 3.2 * t + 0.5 * np.cos(round_ * 11) * t)) - 0.45, np.maximum(q[..., 2] - 10.5, -0.5 - q[..., 2])), q[..., 0] - 0.5)
            return blend(blend(puffed, poke, 0.8), curtain, 0.8) / head_size(c) * 0.9

        def ribbon(p):
            q = h(p); k = q.copy(); k[..., 1] = np.abs(k[..., 1])
            tied = chain(k, [(1.5, 9.6, 9.0), (3.0, 6.4, 4.4), (5.6, 1.4, 1.9), (5.8, 0, 1.8)], [0.45, 0.55, 0.6, 0.8], 0.4)
            return blend(tied, chain(k, [(6.0, 0.4, 1.6), (8.2, 2.6, 0.4), (8.8, 2.2, -3.6)], [0.7, 1.0, 0.5], 0.5), 0.4) / head_size(c)
        return [("hat", cloth, "hat"), ("band", ribbon, "band")]
    if kind == "knit":  # A knitted watch cap, its edge rolled up.
        def wool(p):
            q = local(p)
            round_ = np.arctan2(q[..., 1], q[..., 0])
            crown = np.maximum(blend(ball(q, (-0.6, 0, 1.6), (10.6, 8.9, 8.6)), loft(q, [(-1.0, 8.7, 10.5, 0), (3.0, 8.7, 10.4, 0)], 2.05, 0.4), 1.0), -1.0 - q[..., 2])
            cuff = loft(q, [(-1.6, 9.2, 11.0, 0), (2.4, 9.35, 11.15, 0)], 2.05, 0.9)
            return np.minimum(crown + 0.10 * np.cos(round_ * 34), cuff + 0.13 * np.cos(round_ * 34))
        return [("hat", wool, "hat")]
    if kind == "visor":  # A clerk's eyeshade: a strap round the head and a green peak.
        def strap(p):
            q = h(p)
            return np.maximum(scalp(q) - 0.95, np.abs(local(p)[..., 2] + 0.2) - 1.0) / head_size(c)

        def shade_(p):
            q = local(p)
            r = np.sqrt((q[..., 0] - 3.6) ** 2 * 0.62 + q[..., 1] ** 2)
            dip = 0.3 - 0.30 * (q[..., 0] - 8.5) - 0.050 * q[..., 1] ** 2
            return np.maximum(np.maximum(np.abs(q[..., 2] - dip) - 0.34, r - 10.2), np.maximum(5.0 - q[..., 0], -(scalp(h(p)) + 0.6))) * 0.8
        return [("peak", shade_, "hat"), ("hatband", strap, "band")]
    if kind == "paper":  # The square hat a pressman folds from a spoiled sheet.
        def folded(p):
            q = local(p)
            d = loft(q, [(-0.8, 8.9, 10.7, 0), (7.6, 8.5, 10.1, 0)], 3.6, 0.35)
            d = cut(d, ball(q, (0, 0, 9.6), (9.0, 7.4, 3.0)), 0.5)
            d = np.minimum(d, loft(q, [(-0.9, 9.15, 10.95, 0), (2.5, 9.10, 10.9, 0)], 3.4, 0.2))
            return d + 0.10 * noise(q, 4.0, 9)
        return [("hat", folded, "hat")]
    raise ValueError(kind)


# --- body ----------------------------------------------------------------------------------------------------------------

LONG = {"longcoat": 34.0, "oilskin": 18.0, "duster": 30.0, "frock": 50.0}  # Hems that hang past the hips.
SHORT = {"jacket": 86.0, "sack": 76.0, "tunic": 76.0, "suit": 78.0}


def arm_space(q):
    """The left arm hanging straight down from the origin."""
    return (q - vec(*SHOULDER)) @ s.turn_x(-ARMS_OUT).T


def body_parts(c):
    woman, child, build = c.get("woman", False), c.get("child", False), c.get("build", 1.0)
    belly, outer, bottom = c.get("belly", 0.0), c.get("outer"), c.get("bottom", "skirt" if c.get("woman") else "trousers")
    arms_out = c.get("arms_out", 2.0)

    def arm_space(q):  # The hands of a broad person hang a little wider, clear of the coat.
        a = globals()["arm_space"](q)
        a[..., 1] -= arms_out * step(-6, -48, a[..., 2])
        return a
    arm_w = (0.80 if woman else 0.88) * c.get("arm", 1.0) * (0.5 + 0.5 * build)
    rolled = c.get("rolled", False)
    leg_w = c.get("leg", 1.0)

    def trunk(extra=0.0, low=86.0):
        """The clothed trunk, `extra` cm thicker than the shirt."""
        e, floor = extra, min(low, 86.0)
        if woman:  # A shirtwaist falls full in front over the belt.
            keys = [(floor, 16.5 + e, 12.0 + e, -0.8), (100, 13.6 + e, 10.2 + e, 0.0), (105, 13.4 + e, 10.4 + e, 0.5), (110, 14.2 + e, 11.9 + e, 1.5), (119, 15.5 + e, 12.5 + e, 1.9), (127, 16.6 + e, 12.0 + e, 1.2), (135.5, 17.0 + e, 9.6 + e, -0.7), (142, 10.0 + e, 7.2 + e, -1.6), (149, 6.0 + e, 6.0 + e, -2.0)]
        elif child:
            keys = [(floor, 16.2 + e, 12.4 + e, 0.4), (100, 16.0 + e, 13.0 + e, 1.2), (114, 16.2 + e, 12.8 + e, 0.8), (128, 17.4 + e, 11.8 + e, 0), (135, 16.6 + e, 10.0 + e, -0.6), (141, 11.0 + e, 8.0 + e, -1.4), (149, 6.6 + e, 6.4 + e, -2.0)]
        else:
            keys = [(floor, 16.8 + e, 12.0 + e, 0), (98, 16.0 + e, 11.2 + e, 0.3), (112, 17.6 + e, 12.2 + e, 0.8), (126, 19.0 + e, 13.2 + e, 1.0), (134, 18.4 + e, 11.4 + e, -0.2), (140, 13.6 + e, 8.8 + e, -1.2), (145, 7.8 + e, 7.0 + e, -1.8), (149, 6.9 + e, 6.8 + e, -2.0)]
        round_ = lambda z: np.exp(-((z - 104) / 12.0) ** 2)
        lean_ = 1 - 0.75 * step(134, 146, np.array([k[0] for k in keys], dtype=np.float32))  # Build widens the body, not the collar.
        keys = [(z, w * (1 + (build - 1) * l) + belly * 3.2 * round_(z), d * (1 + (build - 1) * l) + belly * 6.0 * round_(z), x + belly * 4.8 * round_(z)) for (z, w, d, x), l in zip(keys, lean_)]
        if low > 86.0:  # Cut off at `low`, so a waist keeps its line under whatever is worn over it.
            return lambda p: cut(loft(p, keys, 2.35, 1.0), p[..., 2] - low, 1.0)
        return lambda p: loft(p, keys, 2.35, 1.0)

    def sleeve(p, wide, seed, upto=-50.0, puff=0.0):
        def one(q):
            a = arm_space(q)
            w, slope = wide, -2.2 if woman else -20.0 * max(0.0, 1.0 - build)
            if puff:  # A bishop sleeve: soft at the shoulder, full above the cuff.
                over = 0.0 if c.get("oversleeves") else puff
                pts, rs = [(-0.2, slope - 3.6, -1.6 + slope * 0.3), (0, slope * 0.4 - 0.8, -12), (-0.4, 0, -27), (0.2, 0, -41), (0.3, 0, upto)], [6.5 * w + puff * 0.4, 6.3 * w + puff * 0.5, 5.7 * w + over * 0.6, 5.0 * w + over, 3.9]
            else:
                pts, rs = [(-0.2, slope - 3.6, -1.6 + slope * 0.3), (0, slope * 0.4 - 0.8, -13), (-0.4, 0, -28), (0.3, 0, upto)], [6.5 * w, 6.1 * w, 5.3 * w, 4.6 * w if upto < -40 else 5.2 * w]
            d = chain(a, pts, rs, 3.0)
            bend = np.exp(-((a[..., 2] + 28) / 7.0) ** 2)
            d = d + (0.35 + 0.5 * bend) * 0.8 * noise(a, (6.0, 6.0, 2.6), seed) + 0.25 * noise(a, 3.0, seed + 1)
            return np.maximum(d, upto - a[..., 2])
        return both(p, one)

    def rolls(p):
        """A sleeve turned back above the elbow, or a child's over the wrist."""
        z = c.get("roll_at", -27.0)

        def one(q):
            a = arm_space(q)
            r = 6.5 * arm_w * (1.0 if z > -35 else 0.86)
            return blend(limb(a, (-0.3, 0, z), (-0.3, 0, z + 1.4), r, r), limb(a, (-0.3, 0, z + 3.4), (-0.3, 0, z + 4.4), r - 0.4, r - 0.4), 0.5) + 0.25 * noise(a, (3, 3, 1.5), 27)
        return both(p, lambda q: np.maximum(one(q), z - 1.3 - arm_space(q)[..., 2]))

    def forearms(p):
        def one(q):
            a = arm_space(q)
            m = 0.88 if woman else 1.0
            return np.maximum(chain(a, [(0, 0, -22), (0.2, 0.2, -31), (0.2, 0, -40), (0.1, 0, -50)], [4.6 * m, 4.6 * m, 3.6 * m, 2.8 * m], 3.0), a[..., 2] - c.get("roll_at", -27.0))
        return both(p, one)

    glove = 1.10 if c.get("gloves") else 1.0

    def hands(p):
        def one(q):
            a = arm_space(q)
            m = (0.88 if woman else 0.90 if child else 1.0) * glove
            # Seen from the side the palm faces in: x runs from the little finger behind to the thumb in front.
            d = limb(a, (0, 0, -46), (0.2, 0, -52.0), 2.75 * m, 2.45 * m)
            d = blend(d, box(a, (0.2, -0.1, -56.2), (3.5 * m, 1.25 * m, 3.9 * m), 1.2), 1.7)
            d = blend(d, ball(a, (2.6 * m, -0.9, -55.0), (1.5, 1.3, 2.8)), 1.0)  # The ball of the thumb.
            for x, drop, r in ((-2.75, -65.4, 0.74), (-0.95, -67.4, 0.84), (0.95, -68.0, 0.87), (2.80, -66.6, 0.84)):
                mid = (-59.0 + drop) / 2
                d = blend(d, chain(a, [(x * m, 0.15, -58.6), (x * 1.06 * m, -0.35, mid), (x * 1.02 * m, -1.7, (mid + drop) / 2 - 0.5), (x * 0.96 * m, -3.2, drop + 0.6)], [r * 1.08 * m, r * m, r * 0.94 * m, r * 0.80 * m], 0.25), 0.30)
            return blend(d, chain(a, [(2.9 * m, -0.9, -53.8), (4.9 * m, -1.7, -57.4), (5.3 * m, -2.5, -60.8)], [1.30 * m, 1.05 * m, 0.86 * m], 0.4), 0.8)
        return both(p, one)

    def gauntlets(p):
        def one(q):
            a = arm_space(q)
            t = np.clip((a[..., 2] + 51.5) / 13.0, 0, 1)
            r = np.hypot(a[..., 0], a[..., 1])
            return np.maximum(np.abs(r - (3.7 + 2.9 * t ** 0.8) + 0.5) - 0.55, np.maximum(a[..., 2] + 38.5, -52.0 - a[..., 2])) * 0.9
        return both(p, one)

    def cuffs(p):
        def one(q):
            a = arm_space(q)
            r = 4.1 if not woman else 3.7
            return np.maximum(limb(a, (0.2, 0, -46), (0.2, 0, -51.8), r + 0.2, r - 0.1), np.maximum(-51.6 - a[..., 2], a[..., 2] + 45.0))
        return both(p, one)

    def oversleeves(p):
        def one(q):
            a = arm_space(q)
            d = chain(a, [(-0.3, 0, -26), (0, 0, -37), (0.3, 0, -49.5)], [5.75 * arm_w + 1.0, 5.5 * arm_w + 1.5, 4.1], 2.0) + 0.30 * noise(a, (4.0, 4.0, 2.2), 26)
            return np.maximum(d, np.maximum(a[..., 2] + 26.0, -49.8 - a[..., 2]))
        return both(p, one)

    def trousers(p):
        def one(q):
            w = leg_w
            d = chain(q, [(0.0, 8.8, 88), (0.6, 9.4, 66), (0.5, 9.4, 45), (-1.2, 9.6, 18)], [9.6 * (0.5 + 0.5 * w), 8.4 * w, 6.7 * w, max(6.9 * w, 6.7)], 4.0)
            bend = np.exp(-((q[..., 2] - 44) / 8.0) ** 2) + 0.8 * np.exp(-((q[..., 2] - 20) / 6.0) ** 2)
            return d + (0.25 + 0.24 * bend) * noise(q, (6.5, 6.5, 3.0), 11)
        seat = loft(p, [(82, 16.4 * build + belly * 1.5, 11.8 * build + belly * 2, belly * 0.6), (92, 16.9 * build + belly * 3.0, 12.0 * build + belly * 5, belly * 2.6), (100, 16.6 * build + belly * 3.4, 11.7 * build + belly * 6, belly * 4.2)], 2.3, 2.0)
        d = blend(both(p, one), seat, 3.0)
        return np.maximum(d, 14.0 - p[..., 2])

    def turnups(p):
        def one(q):
            z = c["turnup"]
            return np.maximum(np.abs(length((q - vec(-0.9, 9.6, 0))[..., :2]) - 6.6 * leg_w) - 1.0, np.abs(q[..., 2] - z) - 3.0) + 0.25 * noise(q, (4, 4, 2), 28)
        return both(p, one)

    def boots(p):
        def one(q):
            top = 30 if bottom != "short" else 24
            d = chain(q, [(-1.2, 9.6, top), (-1.4, 9.6, 17), (-2.2, 9.6, 8)], [5.6, 5.3 if not woman else 4.9, 5.0 if not woman else 4.6], 2.5)
            d = blend(d, chain(q, [(-2.8, 9.6, 5.2), (6.0, 9.9, 5.0), (14.0, 10.3, 3.4)], [4.5, 4.4, 3.2] if not woman else [4.0, 3.9, 2.8], 2.0), 2.5)
            d = np.maximum(d, -(q[..., 2] - 1.0)) + 0.25 * noise(q, (3.0, 4.0, 2.0), 12) * step(8, 13, q[..., 2])
            wide = 1.0 if not woman else 0.88
            sole = np.maximum(box(q, (5.4, 10.0, 0.8), (13.2, 4.1 * wide, 0.8), 0.7), ball(q, (5.2, 10.0, 0.8), (13.6, 5.0 * wide, 9.0)))
            return np.minimum(d, np.minimum(sole, box(q, (-4.6, 9.7, 1.4), (3.2, 3.6 * wide, 1.6), 0.6)))
        return both(p, one)

    def bare(p):
        """Bare shins and feet, under a nightdress."""
        def one(q):
            d = chain(q, [(0.2, 9.2, 60), (0.0, 9.4, 45), (-1.6, 9.6, 30), (-2.0, 9.6, 14), (-2.0, 9.6, 6.5)], [6.0, 5.0, 4.8, 3.7, 3.6], 3.0)
            d = blend(d, chain(q, [(-3.8, 9.6, 3.4), (2.0, 9.8, 4.6), (9.0, 10.2, 2.4)], [3.2, 3.3, 2.5], 2.0), 3.4)
            for y, x, r in ((7.6, 13.4, 1.55), (9.9, 13.8, 1.15), (11.7, 13.0, 1.05), (13.2, 11.8, 0.95)):
                d = blend(d, limb(q, (8.4, 9.9 + (y - 9.9) * 0.75, 2.2), (x, y, 1.45), r * 1.1, r), 0.5)
            return np.maximum(d, -(q[..., 2] - 0.2))
        return both(p, one)

    def gown(p):
        """A nightdress: gathered at a yoke, hanging straight, longer behind."""
        hem = c.get("hem", 17.0) + 0.10 * p[..., 0]
        d = loft(p, [(10.0, 21.5, 18.0, -1.2), (45, 20.0, 16.4, -0.6), (90, 18.0, 14.6, 0.2), (112, 17.2, 13.6, 0.5), (127, 17.6, 12.4, 0.0), (135, 16.9, 10.6, -0.6), (141, 11.4, 8.4, -1.4), (148, 7.2, 7.0, -2.0)], 2.2, 0.8)
        round_ = np.arctan2(p[..., 1], p[..., 0])
        d = d + step(124, 60, p[..., 2]) * (0.85 * np.cos(round_ * 12 + 1.6 * noise(p, 26.0, 14)) + 0.5 * noise(p, (6, 6, 22), 15)) + 0.3 * noise(p, (7, 7, 4), 13)
        d = d - 0.45 * np.exp(-((p[..., 2] - 125.0) / 0.9) ** 2)  # The seam under the yoke.
        d = d - 0.40 * step(1.6, 0.6, np.abs(p[..., 2] - hem - 5.0))  # Where the hem was let down.
        return np.maximum(blend(d, sleeve(p, arm_w * 1.04, 20, puff=c.get("puff", 0.8)), 3.0), hem - p[..., 2])

    def robe(p):
        """A judge's robe: gathered at a yoke, full to the ankle, its sleeves open."""
        b = build
        d = loft(p, [(9.0, 27.0, 23.0, -1.6), (45, 24.4 * b, 19.6 * b, -0.6), (90, 20.6 * b, 16.2 * b, 0.4), (112, 20.0 * b, 15.0 * b, 0.9), (126, 20.8 * b, 14.8 * b, 0.6), (134, 20.0, 13.0, -0.4), (140, 14.6, 10.0, -1.4), (147, 8.8, 8.2, -2.0)], 2.25, 0.8)
        round_ = np.arctan2(p[..., 1], p[..., 0])
        d = d + step(126, 60, p[..., 2]) * (0.95 * np.cos(round_ * 13 + 1.5 * noise(p, 28.0, 14)) + 0.5 * noise(p, (6, 6, 24), 15)) + 0.3 * noise(p, (7, 7, 4), 13)

        def one(q):
            a = arm_space(q)
            return np.maximum(chain(a, [(-0.2, -5.6, -4.0), (0, -1.2, -13), (-0.6, 0.2, -29), (-1.6, 0.4, -44)], [7.0 * b, 6.9 * b, 7.4 * b, 8.8 * b], 3.0) + 0.7 * noise(a, (4.0, 4.0, 16.0), 20), -47.0 - a[..., 2] + 0.12 * a[..., 0])
        d = blend(d, both(p, one), 4.0)
        d = cut(d, np.maximum(opening(p, 147, 124, 5.2, 0.5), 122 - p[..., 2]), 0.5)
        return np.maximum(d, 9.0 - p[..., 2])

    waist = (13.9 * build, 10.7 * build)

    def skirt(p):
        """An ankle skirt: flat in front, full behind."""
        d = loft(p, [(5.0, 24.5, 23.0, -5.0), (30, 21.5, 19.5, -4.4), (62, 18.6, 15.4, -3.2), (88, 16.8, 12.8, -1.6), (102, 13.2 * build, 10.0 * build, 0.0)], 2.1, 0.8)
        round_ = np.arctan2(p[..., 1], p[..., 0] + 2.0)
        hang, behind = step(98, 20, p[..., 2]), 0.45 + 0.55 * step(6, -10, p[..., 0])
        return d + hang * behind * (1.5 * np.cos(round_ * 11 + 1.2 * noise(p, 24.0, 14)) + 0.5 * noise(p, (5, 5, 18), 15))

    def split_skirt(p):
        """Cut like very full trousers, so it hangs as a skirt and rides astride."""
        full, hem, split_at = c.get("skirt_full", 1.0), c.get("skirt_hem", 17.0), c.get("split_at", 66.0)

        def one(q):
            t = np.clip((88 - q[..., 2]) / (88 - hem), 0, 1)
            middle = 8.4 + 3.2 * full * t
            half_y, half_x = 9.4 + 3.2 * full * t, 11.0 + 5.2 * full * t
            r = (np.abs((q[..., 1] - middle) / half_y) ** 2.4 + np.abs((q[..., 0] + 0.6 + 1.6 * t) / half_x) ** 2.4) ** (1 / 2.4)
            d = (r - 1) * half_y
            turn = np.arctan2(q[..., 1] - middle, q[..., 0])
            d = d + step(0.1, 0.8, t) * (0.9 * np.cos(turn * 6 + 1.4 * noise(q, 22.0, 14)) + 0.45 * noise(q, (5, 5, 16), 15))
            d = np.maximum(np.maximum(d, hem - q[..., 2]), q[..., 2] - 91)
            return np.maximum(d, (0.45 + 0.25 * step(50, 20, q[..., 2])) * step(split_at + 8, split_at, q[..., 2]) - q[..., 1])
        hips = max(build, 1.04)
        seat = loft(p, [(76, 18.4, 13.2, -1.0), (90, 16.6 * hips, 12.2 * hips, -0.8), (102, 13.2 * build, 10.0 * build, 0.0)], 2.2, 1.0)
        middle_ = loft(p, [(split_at - 10, 7.0, 5.0, -1.8), (split_at + 4, 11.0, 10.4 + 2.4 * full, -1.6), (80, 14.0, 11.6 + 1.4 * full, -1.2), (92, 13.5, 11.2, -0.8)], 2.3, 2.0)
        return blend(blend(both(p, one), middle_, 6.0), seat, 5.0)

    def swept(p):
        """Where a coat is pushed back behind the holster."""
        return np.maximum(np.maximum(p[..., 1] + 3.5, 4.5 - p[..., 0]), p[..., 2] - 93 - 0.3 * p[..., 1])

    parts = [("hands", hands, "glove" if c.get("gloves") else "skin")]
    shirt = trunk(0.0, low=100.5 if woman else 97.0)
    loose = outer is None or outer in ("waistcoat", "apron")
    upto = c.get("roll_at", -27.0) if rolled else -50.0

    def shirt_(p):
        d = shirt(p) + 0.35 * noise(p, (7, 7, 4), 13)
        return blend(d, sleeve(p, arm_w, 16, upto=upto, puff=0.0 if rolled else c.get("puff", 0.0)), 3.0) if loose else d
    parts.append(("shirt", shirt_, "shirt"))

    if bottom == "skirt":
        parts.append(("skirt", skirt, "legs"))
    elif bottom == "split":
        parts.append(("skirt", split_skirt, "legs"))
    elif bottom in ("bare", "stockings"):
        parts.append(("bare", bare, "skin" if bottom == "bare" else "legs"))
    else:
        parts.append(("trousers", trousers, "legs"))
        if c.get("turnup"):
            parts.append(("turnups", turnups, "turnup"))
    if loose:
        if rolled:
            parts += [("rolls", rolls, "sleeve"), ("forearms", forearms, "skin")]
        else:
            parts.append(("cuffs", cuffs, "sleeve"))
        if c.get("oversleeves"):
            parts.append(("oversleeves", oversleeves, "oversleeve"))
    if bottom != "bare":
        parts.append(("boots", boots, "boots"))
    if outer == "gown":
        parts += [("gown", gown, "outer"), ("cuffs", cuffs, "collarband")]
    if outer == "robe":
        parts += [("robe", robe, "outer"), ("cuffs", cuffs, "shirt")]
    if c.get("pinafore"):  # Bib, straps and a full front over the dress.
        def pinafore(p):
            y, z = np.abs(p[..., 1]), p[..., 2]
            low_ = np.maximum(np.maximum(z - 111.5, c.get("hem", 17.0) + 5.0 - z), np.maximum(y - 24.0, -9.0 - p[..., 0]))
            bib_ = np.maximum(np.maximum(y - 8.6, z - 129.0), np.maximum(110.0 - z, -p[..., 0]))
            straps = np.maximum(np.abs(y - 8.2) - 1.9, np.maximum(109.0 - z, z - 147.0))
            return np.maximum(gown(p) - 1.0, np.minimum(np.minimum(low_, bib_), straps))
        parts.append(("pinafore", pinafore, "apron"))
    if c.get("gauntlets"):
        parts.append(("gauntlets", gauntlets, "glove"))

    def opening(p, top, low, wide_top, wide_low):
        """The gap down the front of a coat."""
        t = np.clip((p[..., 2] - low) / (top - low), 0, 1)
        return np.maximum(np.abs(p[..., 1]) - (wide_low + (wide_top - wide_low) * t), 2.0 - p[..., 0])

    if outer in LONG or outer in SHORT:
        long_ = outer in LONG
        hem = {**LONG, **SHORT}[outer]
        body = trunk(1.7, low=80.0 if long_ else hem + 8.0)
        shut = outer == "tunic" or c.get("shut")

        def coat(p):
            d = body(p) + 0.45 * noise(p, (8, 8, 5), 17)
            if long_:
                d = d + 6.0 * step(101, 84, p[..., 2])  # Fades into the skirts of the coat, with no ledge between.
                flare = c.get("flare", 1.0)
                # The front hangs close to the thighs, so it lies on them when sitting; the fullness is behind.
                lowk = [(hem, 25.0 * flare, 18.5 * flare, -3.0), (62, 22.0 * flare, 16.0 * flare, -1.8), (84, 19.6 * build, 14.4 * build + belly * 3, belly * 1.5), (104, 16.8 * build + belly * 2, 12.4 * build + belly * 5, 0.5 + belly * 4)]
                if outer == "frock":  # Cut close at the waist, straight below it.
                    lowk = [(hem, 21.5, 16.0, -1.8), (72, 20.4 * build, 15.0 * build, -0.8), (90, 18.7 * build, 13.8 * build, 0.0), (104, 17.4 * build, 12.9 * build, 0.5)]
                round_ = np.arctan2(p[..., 1], p[..., 0])
                still = 0.35 if outer == "frock" else c.get("stiff", 1.0)
                tails = loft(p, lowk, 2.25, 0.6) + still * step(96, 50, p[..., 2]) * (0.9 * np.cos(round_ * 7 + 1.5 * noise(p, 30.0, 18)) + 0.8 * noise(p, (9, 9, 26), 19))
                d = blend(d, tails, 6.0)
                d = cut(d, np.maximum(np.maximum(np.abs(p[..., 1]) - 0.9 - np.clip(74 - p[..., 2], 0, None) * 0.045, p[..., 0] + 3.0), p[..., 2] - 74), 0.5)  # Slit behind, to ride.
            if shut:
                d = cut(d, np.maximum(opening(p, 146, 136, 3.4, 0.2), 136 - p[..., 2]), 0.5)
                if long_:
                    d = cut(d, np.maximum(np.maximum(np.abs(p[..., 1]) - 0.8 - np.clip(84 - p[..., 2], 0, None) * 0.05, 1.0 - p[..., 0]), p[..., 2] - 84), 0.7)
            elif long_:
                wide = c.get("open", 1.0)
                d = cut(d, opening(p, 140, 98, 7.4 * wide, 1.7 * wide), 0.7)
                d = cut(d, np.maximum(np.maximum(np.abs(p[..., 1]) - 1.7 * wide - np.clip(98 - p[..., 2], 0, None) * 0.085, 1.0 - p[..., 0]), p[..., 2] - 99), 0.7)
            else:
                d = cut(d, opening(p, 140, hem, 7.4, c.get("open", 1.0) * 3.2), 0.7)
            if c.get("gunbelt"):
                d = cut(d, swept(p), 2.0)
            return blend(d, sleeve(p, (1.0 if not woman else 0.92) * c.get("arm", 1.0) * (0.5 + 0.5 * build), 20), 3.4)

        def collar(p):
            size = c.get("collar_size", 1.0)

            def one(q):
                # The points lie on the coat, whatever the chest under it.
                fold = chain(q, [(-7.6, 1.0, 147.6), (-5.6, 6.6, 147.2), (1.6, 8.8, 144.6), (9.2, 7.6, 136.5), (13.0 * build, 3.9, 121.0)], [2.0, 2.1, 1.9 * size, 2.0 * size, 0.8], 1.4)
                if shut:
                    fold = chain(q, [(-8.0, 0.6, 147.8), (-5.6, 6.2, 147.4), (1.4, 7.4, 145.0), (6.4, 3.0, 142.6)], [1.7, 1.8, 1.7, 1.4], 1.2)
                return np.maximum(np.maximum(fold, -(body(q) + 0.8)), body(q) - 1.7)
            return both(p, one)

        def pockets(p):
            def one(q):
                near = coat(q)
                flap = box(q, (13.0 * build, 12.0 * build, 88.0), (9.0, 6.4, 2.2), 0.4, s.turn_z(38))
                bag = box(q, (13.0 * build, 12.0 * build, 80.5), (9.0, 5.8, 6.4), 0.6, s.turn_z(38))
                return np.minimum(np.maximum(flap, near - 0.95), np.maximum(bag, near - 0.50))
            d = both(p, one)
            return np.maximum(d, -swept(p)) if c.get("gunbelt") else d
        parts += [("coat", coat, "outer"), ("collar", collar, "collar")]
        if outer in ("longcoat", "oilskin", "duster"):
            parts.append(("pockets", pockets, "collar"))
        if not c.get("gauntlets"):
            parts.append(("cuffs", cuffs, "shirt"))
    if outer in ("waistcoat", "apron") or c.get("vest"):
        vest = trunk(1.0, low=93.0)
        parts.append(("vest", lambda p: cut(np.maximum(vest(p) + 0.25 * noise(p, (7, 7, 4), 21), np.where(p[..., 2] > 117, np.abs(p[..., 1]) - 15.5 * build - np.clip(122 - p[..., 2], 0, None) * 1.5, -9.0)), np.maximum(opening(p, 141, 118, 7.0, 0.3), 116 - p[..., 2]), 0.5), "vest"))
    if c.get("bib"):  # Overalls: a bib and two straps over the shirt.
        over = trunk(1.0, low=88.0)

        def bib(p):
            d, y, z = over(p), np.abs(p[..., 1]), p[..., 2]
            front = np.maximum(np.maximum(z - 125, y - 9.0 - np.clip(112 - z, 0, None) * 0.9), 1.0 - p[..., 0])
            low_ = z - 101
            strap = np.maximum(np.maximum(np.abs(y - 8.0 + 0.10 * np.clip(-p[..., 0], 0, None) * (z > 110)) - 1.6, np.where(p[..., 0] < 0, 98, 112) - z), z - 146)
            return np.maximum(d + 0.2 * noise(p, (6, 6, 4), 24), np.minimum(np.minimum(front, low_), strap))
        parts.append(("bib", bib, "legs"))
    if c.get("braces"):
        brace = trunk(0.7, low=88.0)
        parts.append(("braces", lambda p: np.maximum(brace(p), np.maximum(np.abs(np.abs(p[..., 1]) - 8.2) - 1.3, np.maximum(98 - p[..., 2], p[..., 2] - 146))), "belt"))
    if c.get("apron"):
        sheet_, wide = trunk(1.9 if not woman else 0.9, low=60 if not woman else 96), 9.5 if not woman else 7.6

        def apron(p):
            if woman:
                long_ = loft(p, [(17, 25.2, 23.4, -4.4), (40, 22.8, 20.6, -3.6), (62, 20.4, 17.2, -3.0), (88, 17.9, 14.0, -1.5), (103, 14.0 * build, 10.9 * build, 0.1)], 2.1, 0.4) + 0.45 * noise(p, (6, 6, 22), 22) + 0.6 * step(80, 30, p[..., 2]) * np.cos(np.arctan2(p[..., 1], p[..., 0] + 2) * 9)
            else:
                long_ = loft(p, [(42, 20.0, 15.5, 0.4), (70, 19.6, 14.6 + belly * 3.4, 0.4 + belly * 2.4), (88, 18.6 * build + belly * 3, 13.4 * build + belly * 6, 0.4 + belly * 3.9), (99, 17.6 * build + belly * 3, 12.8 * build + belly * 6, 0.5 + belly * 4.6)], 2.3, 2.0)
                long_ = blend(long_, np.maximum(sheet_(p), np.maximum(p[..., 2] - 106, 90 - p[..., 2])), 4.0) 
            y, z = np.abs(p[..., 1]), p[..., 2]
            bib_ = np.maximum(np.maximum(sheet_(p), y - wide), np.maximum((101 if woman else 106) - z, z - (128 if woman else 129)))
            straps = np.maximum(np.maximum(sheet_(p), np.abs(y - wide + 1.4 + np.clip(z - 128, 0, None) * 0.05) - 1.2), np.maximum(np.where(p[..., 0] < 0, 103, 120) - z, z - 146))
            back = np.maximum(3.0 - p[..., 0], 0) - np.clip(100 - z, 0, None) * (0.10 if woman else 0.0)
            d = np.minimum(np.maximum(long_, np.maximum(3.0 - np.clip(100 - z, 0, None) * (0.09 if woman else 0.02) - p[..., 0], -3)), np.maximum(bib_, 0 - p[..., 0]))
            return np.minimum(d, straps)
        parts.append(("apron", apron, "apron"))
        parts.append(("ties", lambda p: np.maximum(trunk(1.5 if not woman else 0.9, low=90)(p), np.abs(p[..., 2] - (103 if woman else 105)) - 1.2), "apron"))
    if c.get("scarf"):
        knot = c.get("knot", "ends")

        def scarf(p):
            ring = chain(p, [(-7.8, 0, 148.0), (-4.5, 6.6, 147.2), (2.4, 5.8, 145.4), (6.6, 0, 143.4), (2.4, -5.8, 145.4), (-4.5, -6.6, 147.2), (-7.8, 0, 148.0)], [2.0, 2.0, 2.1, 2.3, 2.1, 2.0, 2.0], 1.2)
            front = 13.2 * build
            if knot == "ends":
                ends = blend(chain(p, [(7.4, 0.4, 142.6), (11.2, 2.0, 136.5), (front, 2.6, 129)], [1.7, 1.9, 1.2], 0.8), chain(p, [(7.4, -0.4, 142.6), (11.4, -1.8, 137.5), (front - 0.2, -2.0, 132)], [1.6, 1.7, 1.1], 0.8), 0.6)
            elif knot == "long":  # A long scarf, both ends down the front.
                ends = blend(chain(p, [(7.4, 0.6, 143.0), (11.6, 2.6, 135), (15.2 * build, 3.4, 122), (14.6 * build, 3.6, 109)], [1.9, 2.1, 2.2, 2.0], 0.8), chain(p, [(7.4, -0.6, 143.0), (11.8, -2.0, 136), (15.2 * build, -2.4, 125), (15.0 * build, -2.8, 117)], [1.8, 1.9, 2.0, 1.8], 0.8), 0.6)
            else:  # A kerchief: its point on the chest.
                chest = trunk(1.5 if not c.get("vest") else 2.0, low=100)(p)
                ends = np.maximum(np.maximum(np.maximum(chest, -chest - 2.4), np.abs(p[..., 1]) - (p[..., 2] - 126.5) * 0.62), np.maximum(p[..., 2] - 145, 1.0 - p[..., 0]))
            return blend(ring, ends, 0.8) + 0.4 * noise(p, (3, 3, 2), 23)
        parts.append(("scarf", scarf, "scarf"))
    if c.get("scarf") is None or woman:
        stand = c.get("neckband", 149.6 if woman else 148.6)
        parts.append(("band", lambda p: loft(p, [(141.5, 7.4 if woman else 8.0, 7.2 if woman else 8.1, -1.5), (stand, 5.5 if woman else 6.8, 5.7 if woman else 7.0, -2.2)], 2.0, 0.5), "collarband"))
    if c.get("tie"):
        def tie(p):
            if c["tie"] == "bow":
                return blend(both(p, lambda k: ball(k, (6.6, 2.5, 143.2), (1.3, 2.4, 1.5))), ball(p, (7.1, 0, 143.2), (1.2, 0.9, 1.0)), 0.4)
            return blend(ball(p, (6.2, 0, 143.0), (1.7, 2.0, 2.0)), chain(p, [(7.4, 0, 141.5), (11.6, 0, 135.5), (14.0 * build, 0, 127)], [1.5, 2.3, 2.2], 1.0), 1.0)
        parts.append(("tie", tie, "tie"))
    if woman:
        parts.append(("belt", lambda p: loft(p, [(101.0, waist[0] + 0.2, waist[1] + 0.3, 0.1), (104.6, waist[0] + 0.1, waist[1] + 0.2, 0.3)], 2.3, 0.3), "belt"))
        if not c.get("apron"):
            parts.append(("buckle", lambda p: box(p, (waist[1] + 0.3, 0, 102.8), (0.8, 2.2, 1.9), 0.3), "metal"))
    elif not c.get("bib") and outer not in ("gown", "robe") and not c.get("no_belt"):
        b_ = belly * 5.4
        parts.append(("belt", lambda p: loft(p, [(95.0, 17.2 * build + belly * 3, 12.4 * build + b_, 0.3 + belly * 4), (99.0, 17.0 * build + belly * 3, 12.3 * build + b_, 0.3 + belly * 4.3)], 2.35, 0.4), "belt"))
        if outer != "apron":
            parts.append(("buckle", lambda p: box(p, (12.7 * build + belly * 9.6, 0, 97), (0.8, 2.5, 2.0), 0.3), "metal"))
    if c.get("gunbelt"):
        def slung(p):
            drop = 94.0 + p[..., 1] * 0.20
            ring = loft(p, [(74, 18.2 * build, 13.4 * build, 0.2), (106, 18.2 * build, 13.4 * build, 0.2)], 2.3, 0.2)
            return np.maximum(ring, np.abs(p[..., 2] - drop) - 2.3)

        def holster(p):
            q = (p - vec(6.5, -19.6 * build, 76)) @ s.turn_y(-10)
            return blend(box(q, (0, 0, 3), (3.4, 1.7, 7.0), 1.2), limb(q, (0.6, 0, -2), (1.4, 0, -10), 2.0, 1.5), 1.5)

        def grip(p):
            q = (p - vec(6.5, -19.6 * build, 76)) @ s.turn_y(-10)
            return chain(q, [(0.6, 0, 9.5), (-0.8, 0, 12.5), (-3.2, 0, 15.0)], [1.4, 1.25, 1.35], 0.5)
        parts += [("gunbelt", slung, "belt"), ("holster", holster, "belt"), ("grip", grip, "wood")]
    if c.get("chain"):  # A watch chain in two swags across the waistcoat.
        def watch(p):
            front = trunk(1.35, low=93.0)
            y = np.abs(p[..., 1])
            drop = 111.5 + 0.045 * y ** 2
            return np.maximum(np.maximum(np.hypot(front(p), (p[..., 2] - drop) * 0.8) - 0.55, y - 8.6), 2.0 - p[..., 0])
        parts.append(("chain", watch, "gilt"))
    if c.get("keys"):  # Bea's keys, and the tally book on its chain.
        out_ = 14.6 * build
        parts.append(("keys", lambda p: np.minimum(np.abs(length((p - vec(out_, 8.6, 92.0)) * vec(2.2, 1, 1)) - 2.6) - 0.5, np.minimum(limb(p, (out_, 8.0, 89.6), (out_ + 0.4, 7.4, 82.0), 0.75, 0.75), limb(p, (out_, 9.6, 89.6), (out_ + 0.2, 10.6, 83.0), 0.7, 0.7))), "brass"))
        parts.append(("tally", lambda p: box(p, (out_ - 0.4, -8.2, 90.0), (1.0, 3.6, 5.0), 0.3, s.turn_z(-26)), "book"))
    if c.get("badge") == "tin":  # A plain tin disc, pinned to the coat and lying as it lies.
        parts.append(("badge", lambda p: np.maximum(np.maximum(coat(p) - 0.75, -coat(p) - 1.5), np.maximum(np.hypot(p[..., 1] - 11.2, p[..., 2] - 124.0) - 2.9, 2.0 - p[..., 0])), "tin"))
    elif c.get("badge"):
        parts.append(("badge", lambda p: np.maximum(ball(p, (11.6 * build, 8.4, 127.5), (3.2, 1.9, 2.1)), -5.0 - p[..., 0]), "gilt"))
    if c.get("shawl"):
        about = trunk(2.3, low=88.0)

        def shawl(p):
            y, z = np.abs(p[..., 1]), p[..., 2]
            d = blend(about(p), sleeve(p, arm_w * 1.0 + 0.36, 20, upto=-25.0, puff=0.0), 4.0)
            d = d + 0.45 * noise(p, (9.0, 3.0, 9.0), 53) + 0.25 * noise(p, (3, 3, 8), 54)
            back = step(3.0, -5.0, p[..., 0])
            floor = 119.0 - 0.10 * y + back * (-17.0 + 0.9 * y)  # A point down the back.
            d = np.maximum(d, floor - z)
            return cut(d, np.maximum(np.maximum(y - 1.2 - 0.36 * np.clip(z - 121.0, 0, None), 2.0 - p[..., 0]), 100.0 - z), 0.7)
        parts.append(("shawl", shawl, "shawl"))
    if c.get("brooch"):
        parts.append(("brooch", lambda p: ball(p, (6.9, 0, 144.2), (1.0, 1.75, 1.35)), "tin"))
        parts.append(("brooch stone", lambda p: ball(p, (7.5, 0, 144.2), (0.75, 1.20, 0.85)), "tie"))
    if c.get("satchel"):  # Slung from the right shoulder to the left hip, a little behind the arm.
        near = trunk(2.9 if outer else 1.2, low=86.0)

        def strap(p):
            off = np.abs((p[..., 1] + 9.0) * 0.904 + (p[..., 2] - 147.0) * 0.427) - 1.5
            return np.maximum(np.maximum(near(p), -near(p) - 3.0), np.maximum(off, 88.0 - p[..., 2]))

        def bag(p):
            q = (p - vec(-6.0, 17.6 * build, 86.5)) @ s.turn_z(-14)
            body_ = box(q, (0, 0, 0), (9.6, 2.7, 7.0), 1.4)
            flap = np.maximum(box(q, (0, 0.55, 2.2), (9.9, 2.9, 5.6), 1.2), -q[..., 1] - 0.5)
            return np.minimum(body_, flap) + 0.2 * noise(p, 4.0, 55)
        parts += [("satchel strap", strap, "belt"), ("satchel", bag, "bag"), ("satchel buckle", lambda p: box((p - vec(-6.0, 17.6 * build, 86.5)) @ s.turn_z(-14), (0, 3.3, -2.6), (1.3, 0.5, 1.5), 0.2), "metal")]
    if c.get("cut") == "braid":
        parts.append(("braid", lambda p: np.maximum(braid_shape(p), p[..., 2] - 148.0), "hair"))
        parts.append(("braid tie", lambda p: ball(p, (-14.5, 3.4, 116.5), (1.7, 1.7, 1.2)), "scarf"))
    return parts


# --- paint ---------------------------------------------------------------------------------------------------------------

def rgb(t):
    return np.array(t, dtype=np.float32) / 255.0


HATS = ("hat", "band", "gilt")
CLOTH = ("shirt", "sleeve", "legs", "turnup", "outer", "collar", "collarband", "scarf", "vest", "apron", "oversleeve", "tie", "shawl")


def around(p):
    """Distance round the limb or trunk a point is on, for stripes that run its length."""
    y = np.abs(p[:, 1])
    a = arm_space(np.stack([p[:, 0], y, p[:, 2]], axis=1))
    on_arm = (-a[:, 2] + 0.55 * a[:, 1] > 1.0) & (a[:, 1] > -10.0)
    arm = np.arctan2(a[:, 1], a[:, 0]) * 5.4
    leg = np.arctan2(y - 9.4, p[:, 0]) * 7.6
    trunk = np.arctan2(p[:, 1], p[:, 0]) * 15.5
    return np.where(on_arm & (p[:, 2] > 88), arm, np.where(p[:, 2] < 84, leg, trunk))


def painter(c, sculpture, is_head):
    f = face_of(c)
    outer, shirt = rgb(c.get("outer_colour", (120, 100, 80))), rgb(c["shirt"])
    leather = rgb(c.get("leather", (66, 46, 34)))
    colours = dict(skin=rgb(c["skin"]), hair=rgb(c["hair"]), beard=rgb(c.get("beard_colour", c["hair"])), eye=rgb((190, 180, 166)), shirt=shirt, sleeve=rgb(c.get("sleeve", c["shirt"])), collarband=rgb(c.get("collarband", c["shirt"])),
                   legs=rgb(c["legs"]), turnup=rgb(c["legs"]) * 1.25, boots=rgb(c.get("boots", (70, 50, 38))), outer=outer, collar=rgb(c["collar"]) if "collar" in c else outer * 0.86, scarf=rgb(c.get("scarf") or c.get("ribbon") or (0, 0, 0)),
                   hat=rgb(c.get("hat_colour", (90, 70, 52))), band=rgb(c.get("band_colour", (52, 40, 32))), vest=rgb(c.get("vest") or (90, 80, 64)), apron=rgb(c.get("apron") or c.get("pinafore") or (214, 206, 188)), shawl=rgb(c.get("shawl") or (0, 0, 0)), bag=leather * 1.22 + 0.02, belt=leather, glove=rgb(c.get("gloves") or (120, 90, 60)),
                   metal=rgb((168, 140, 88)), gilt=rgb((184, 146, 58)), tin=rgb((201, 194, 176)), brass=rgb((168, 138, 74)), wire=rgb((146, 124, 82)), wood=rgb((92, 60, 40)), book=rgb((92, 44, 34)), pencil=rgb((196, 148, 62)), oversleeve=rgb(c.get("oversleeves") or (40, 38, 36)), tie=rgb(c.get("tie_colour", (44, 42, 46))))
    names = np.array([m for _, _, m in sculpture.parts])
    table = np.stack([colours[m] for m in names])
    is_cloth = np.isin(names, CLOTH)
    woman, age = c.get("woman", False), f["age"]
    grey = c.get("grey", 0.0)
    bare = s.Sculpture([part for part in sculpture.parts if part[2] not in HATS])

    def colour_of(p):
        far = sculpture.distances(p)
        order = np.argsort(far, axis=0)
        which, other = order[0], order[1]
        kind = names[which]
        base = table[which].copy()
        own = np.take_along_axis(far, order[:2], axis=0)
        # Where two things meet the brush runs one a little into the other, so no edge is a staircase.
        run = 0.5 * step(0.22, 0.0, own[1] - own[0]) * (names[other] != "eye") * (kind != "eye") * ~(np.isin(kind, ("hair", "skin")) & np.isin(names[other], ("hair", "skin")))
        base += (table[other] - base) * run[:, None]
        # Every surface has its own hand: cloth in long strokes, hair in fine ones, leather and felt in patches.
        broad, mid = noise(p, 13.0, 31), noise(p, (3.6, 3.6, 7.0), 32)
        fine = noise(p, (0.8, 0.8, 2.6), 33)
        cloth = is_cloth[which]
        tone = np.where(cloth, 1 + 0.07 * broad + 0.07 * mid + 0.035 * fine, 1 + 0.06 * broad + 0.06 * mid)
        tone = np.where(kind == "skin", 1 + 0.025 * broad + 0.035 * noise(p, 2.4, 45), tone)
        hairy = (kind == "hair") | (kind == "beard")
        q = in_head(p, c)
        lock = strands(q, c, 0.42, 5.0, 34) if is_head else noise(p, (0.45, 0.45, 3.2), 34)
        lock = np.where(kind == "beard", noise(p, (0.38, 0.38, 2.4), 46), lock)
        sheen = strands(q, c, 1.3, 9.0, 3) if is_head else mid
        tone = np.where(hairy, 1 + 0.08 * mid + 0.24 * lock + 0.26 * sheen, tone)
        base *= tone[:, None]
        if grey:
            silver = rgb((176, 172, 166)) - base
            base += silver * (hairy * np.clip(grey * (0.55 + 0.9 * lock) + (0.25 * grey * step(3.0, 7.0, np.abs(q[:, 1])) if is_head else 0), 0, 1))[:, None]
        base += (np.array([0.030, 0.006, -0.026], dtype=np.float32) * noise(p, 9.0, 35)[:, None]) * cloth[:, None]
        for stuff, colour, period, width in c.get("stripes", ()):
            round_ = around(p) if not is_head else np.arctan2(q[:, 1], q[:, 0]) * 9.5
            t = np.abs(np.mod(round_ + 0.10 * noise(p, 5.0, 47), period) - period / 2)
            base += (rgb(colour) - base) * (np.isin(kind, stuff) * step(width / 2 + 0.12, width / 2 - 0.08, t) * 0.80)[:, None]
        for stuff, colour, period in c.get("checks", ()):
            a_, b_ = np.mod(around(p) if not is_head else p[:, 1], period) < period * 0.42, np.mod(p[:, 2], period) < period * 0.42
            base += (rgb(colour) - base) * (np.isin(kind, stuff) * (0.38 * a_ + 0.38 * b_))[:, None]
        # The road: dust climbs from the boots, and long wear pales the shoulders.
        dust = (np.isin(kind, ("legs", "turnup", "outer", "apron", "collar")) + 0.45 * (kind == "boots")) * step(46, 4, p[:, 2] + 7 * noise(p, 8.0, 36)) * c.get("dust", 0.55)
        base += (rgb((158, 136, 108)) - base) * dust[:, None]
        if c.get("worn"):  # Pale at the shoulders and creases, dark with handling at the cuffs and pockets.
            wear = np.isin(kind, ("outer", "collar", "hat", "vest")) * step(0.1, 0.8, noise(p, (5.0, 5.0, 8.0), 48) + 0.5 * step(126, 140, p[:, 2]))
            base += (base * 1.22 + 0.03 - base) * (wear * c["worn"])[:, None]
        if c.get("mended"):  # Pockets and elbows darned over and over.
            cell = np.floor(p / np.array([60.0, 11.0, 13.0], dtype=np.float32)); own_ = np.mod(np.abs(np.sin(cell @ np.array([12.9, 78.2, 37.7])) * 43758.5), 1.0)
            inside = p / np.array([60.0, 11.0, 13.0], dtype=np.float32) - cell - 0.5
            far_ = np.maximum(np.abs(inside[:, 1]) * 1.1, np.abs(inside[:, 2])) + 0.03 * noise(p, 2.0, 37)
            on = np.isin(kind, ("outer", "collar")) * (own_ < 0.10)
            base *= (1 - on * (0.10 * step(0.34, 0.31, far_) + 0.26 * step(0.035, 0.012, np.abs(far_ - 0.32)) * (np.mod(p[:, 1] + p[:, 2], 1.6) < 1.0)))[:, None]
        if c.get("hat") == "paper" and is_head:  # Old news, too small to read.
            line_ = np.mod(p[:, 2] + 0.12 * p[:, 1], 0.95) < 0.42
            base *= (1 - 0.30 * (kind == "hat") * line_ * step(-0.35, 0.1, noise(p, (2.6, 2.6, 0.5), 56)))[:, None]
        if c.get("ink") and not is_head:  # On the fingers first, then wherever the fingers go.
            a = arm_space(np.stack([p[:, 0], np.abs(p[:, 1]), p[:, 2]], axis=1))
            tips = (kind == "skin") * step(-56.0, -66.0, a[:, 2]) * step(-0.25, 0.45, noise(p, 1.5, 57))
            smear = np.isin(kind, ("apron", "oversleeve", "vest", "sleeve")) * (p[:, 0] > 2) * step(0.36, 0.62, 0.75 * noise(p, (5.0, 4.0, 5.0), 58) + 0.40 * noise(p, (1.6, 1.6, 2.6), 59)) * step(134.0, 118.0, p[:, 2])
            stain = np.clip(0.80 * tips + 0.60 * smear, 0, 1) * min(1.0, 0.35 + c["ink"] * 0.75)
            base += (rgb((38, 38, 46)) - base) * stain[:, None]
        skin = kind == "skin"
        own_skin = rgb(c["skin"])
        deep = float(1.0 - np.clip((own_skin.mean() - 0.25) / 0.4, 0, 1))  # 1 for dark skin: redness and shadow must move with it.
        warm = own_skin * np.array([0.98, 0.62, 0.56], dtype=np.float32) + np.array([0.05, 0.0, 0.0], dtype=np.float32)
        fine = bool(c.get("fine"))
        if is_head:
            y = np.abs(q[:, 1])
            front = step(3.0, 6.5, q[:, 0])
            ey = f["ey"]
            spot = lambda x0, y0, z0, r: np.exp(-(((q[:, 0] - x0) ** 2 + (y - y0) ** 2 + (q[:, 2] - z0) ** 2) / (r * r)))
            mix = lambda colour, how: base + (colour - base) * np.clip(how, 0, 1)[:, None]
            # Three bands, as a portrait is laid in: gold forehead, red middle, cooler jaw.
            base = mix(own_skin * np.array([1.08, 1.03, 0.92], dtype=np.float32), 0.5 * skin * step(17.5, 20.5, q[:, 2]))
            base = mix(own_skin * np.array([0.90, 0.92, 0.94], dtype=np.float32), (0.45 if f["man"] else 0.15) * skin * step(10.5, 7.5, q[:, 2]) * step(-1, 4, q[:, 0]))
            flush = c.get("flush", 1.0) * (0.24 * spot(7.4, 4.5, 12.4, 2.6) + 0.15 * spot(4.0, 6.6, 12.4, 2.6)) + 0.32 * spot(11.0 + f["nose_out"], 0, 12.3, 1.7) + 0.22 * spot(-0.6, 8.2, 14.5, 2.4) + 0.20 * spot(8.6, 0, 5.6, 1.6)
            base = mix(warm, skin * flush * 0.8)
            if c.get("freckles"):
                base = mix(own_skin * np.array([0.78, 0.60, 0.48], dtype=np.float32), skin * c["freckles"] * step(0.36, 0.62, noise(p, 0.42, 49)) * (spot(8.0, 3.6, 13.2, 3.4) + 0.5 * spot(9.0, 0, 13.4, 2.2)))
            # Mouth.
            w, s_ = f["mouth"], f["smile"]
            line = 9.16 + (0.02 + s_) * np.clip(y / (2.6 * w), 0, 1.2) ** 1.6
            top = line + (0.92 * f["lips"] - 0.16 * np.exp(-(y / 0.45) ** 2)) * np.clip(1 - (y / (2.75 * w)) ** 2, 0, None) ** 0.75
            low = line - 1.12 * f["lips"] * np.clip(1 - (y / (2.45 * w)) ** 2, 0, None) ** 0.8
            z = q[:, 2] + 0.05 * noise(p, 0.8, 40)
            lips = skin * front * step(-0.10, 0.12, np.minimum(top - z, z - low)) * (y < 2.8 * w)
            lip_colour = rgb(c["lip_colour"]) if "lip_colour" in c else own_skin * np.array([0.86, 0.64, 0.60], dtype=np.float32) + np.array([0.02, 0, 0], dtype=np.float32)
            base = mix(lip_colour, lips * (0.85 if woman else 0.62))
            base = mix(lip_colour * 0.72, lips * step(-0.05, 0.25, z - line) * 0.35)
            base = mix(base * 1.22 + 0.03, lips * np.exp(-((z - line + 0.55) / 0.22) ** 2) * step(1.4, 0.4, y) * 0.5)
            seam = skin * front * np.exp(-((q[:, 2] - line) / 0.15) ** 2) * step(2.85 * w, 2.2 * w, y)
            base *= (1 - 0.68 * seam)[:, None]
            if fine:  # A shaded upper lip, a lit lower one, corners that turn, light down the nose and along the cheekbone.
                base = mix(lip_colour * 0.80, lips * step(-0.02, 0.18, z - line) * 0.40)
                base = mix(own_skin * np.array([0.58, 0.40, 0.38], dtype=np.float32), skin * 0.50 * np.exp(-(((y - 2.72 * w) / 0.42) ** 2 + ((q[:, 2] - 9.16 - s_) / 0.30) ** 2)) * front)
                base = mix(np.clip(own_skin * np.array([1.16, 1.10, 1.02], dtype=np.float32) + 0.02, 0, 1), skin * (0.34 * step(0.62, 0.15, y) * step(12.4, 13.2, q[:, 2]) * step(17.0, 15.6, q[:, 2]) * front + 0.24 * spot(7.6, 4.6, 13.9, 1.5) + 0.16 * spot(8.9, 0, 5.9, 0.9)))
            # Shade where a painter would glaze it: sockets, under the nose, under the lip.
            under = own_skin * np.array([0.60, 0.42, 0.40], dtype=np.float32)
            base = mix(under, skin * (0.32 * spot(8.2, ey - 1.6, 15.9, 1.0) + 0.24 * spot(8.2, ey, 16.6, 1.4) + (0.10 + 0.24 * age + 0.2 * f["bags"]) * spot(8.0, ey - 0.3, 14.1, 0.95)))
            base = mix(under, skin * ((0.18 if fine else 0.30) * spot(9.2, 0, 11.1, 0.9) + 0.26 * spot(9.3, 0, 7.5, 0.9) + 0.35 * spot(10.0 + f["nose_out"] * 0.7, 0.62 * f["nose"], 11.3 + f["tip"] * 0.5, 0.42)))
            hole = skin * np.exp(-(((q[:, 0] - 9.85 - f["nose_out"] * 0.7) / 0.62) ** 2 + ((y - 0.66 * f["nose"]) / 0.34) ** 2 + ((q[:, 2] - 11.45 - f["tip"] * 0.5) / 0.32) ** 2))
            base *= (1 - (0.58 if fine else 0.70) * np.clip(hole * 1.2, 0, 1))[:, None]
            base = mix(under, skin * 0.35 * spot(-0.3, 8.0, 15.1, 0.8))  # The bowl of the ear.
            # Hair thins out over the scalp's edge instead of stopping at a line.
            if c["cut"] != "none":
                start = hairline(q, c, f) + 0.45 * lock
                tress = rgb(c["hair"]) * (1 + 0.24 * lock + 0.26 * sheen)[:, None]
                tress = tress + (rgb((176, 172, 166)) - tress) * np.clip(grey * (0.55 + 0.9 * lock) + 0.25 * grey * step(3.0, 7.0, y), 0, 1)[:, None]
                base = mix(tress, skin * step(-0.35, 0.45, start) * 0.85 * (q[:, 2] > 6) * ((1 - step(1.15, 0.85, length((np.stack([q[:, 0], y, q[:, 2]], axis=1) - vec(-0.8, 8.0, 14.8)) / vec(2.3, 1.5, 3.1)))) if fine else 1.0))
            # Brows in short strokes that follow their own arch.
            brow_z = 17.55 + c.get("brow_lift", 0.0) + 0.62 * np.sin(np.clip((y - 1.0) / 4.6, 0, 1) * np.pi * 0.72) - 0.16 * np.clip(y - 3.9, 0, None) ** 2 + c.get("brow_slant", 0.0) * (y - 3.2)
            thick = c.get("brow_thick", 0.30 if woman else 0.46) * (1 - 0.55 * step(3.0, 5.6, y))
            hairs = 0.72 + 0.42 * noise(np.stack([q[:, 0], (y - (q[:, 2] - brow_z) * 0.9) / 0.32, (q[:, 2] - brow_z) / 1.2], axis=1), 1.0, 41)
            brow = skin * front * step(1.25, 0.55, np.abs(q[:, 2] - brow_z) / thick) * step(0.85, 1.5, y) * step(5.6, 4.7, y) * hairs
            brow_colour = rgb(c.get("brow_colour", c["hair"])) * 0.80
            if fine:  # A soft mass first, so the brow holds from across a room; then its hairs.
                mass = skin * front * step(1.45, 0.35, np.abs(q[:, 2] - brow_z) / thick) * step(0.75, 1.7, y) * step(5.7, 4.3, y)
                base = mix((brow_colour + (rgb((150, 146, 140)) - brow_colour) * grey * 0.55) * 0.6 + own_skin * 0.32, mass * 0.62)
            base = mix(brow_colour + (rgb((150, 146, 140)) - brow_colour) * grey * 0.55, brow * 0.90)
            # Eyes are painted by their own outline, so the lids stay clean at any size of mesh.
            hole = aperture(q, f)
            near_eye = (q[:, 0] > 6.0) & (np.abs(y - ey) < 2.1) & (np.abs(q[:, 2] - 15.5) < 1.4) & ~hairy & (kind != "wire")
            ball_ = near_eye * step(0.05, -0.05, hole)
            dy, dz = q[:, 1] - np.sign(q[:, 1]) * ey, q[:, 2] - 15.50
            r = np.hypot(dy, dz)
            iris = rgb(c.get("eyes", (104, 88, 62)))
            white = rgb((196, 184, 170)) * (0.98 - 0.20 * step(0.7, 1.5, np.abs(dy)))[:, None]
            size = 0.66 * f["eye"]
            if fine:  # Whiter whites, a fuller iris with a dark edge.
                white = rgb((216, 207, 194)) * (1.0 - 0.26 * step(0.75, 1.5, np.abs(dy)))[:, None]
                size = 0.71 * f["eye"]
                iris = iris * 1.03
            look = white + (iris * (0.62 + 0.62 * step(0.18, 0.56, r) - 0.50 * step(size - 0.14, size, r) + 0.25 * step(0.1, -0.4, dz))[:, None] - white) * step(size + 0.04, size - 0.05, r)[:, None]
            look = look + (rgb((20, 16, 16)) - look) * step(0.31, 0.23, r)[:, None]
            look = look * (1 - 0.50 * step(0.02, 0.42, dz - f["tilt"] * (y - ey) * 1.6))[:, None]  # The upper lid's shadow.
            inner = step(-1.05, -1.40, y - ey)
            look = look + (rgb((176, 104, 92)) - look) * (inner * 0.7)[:, None]
            glint = near_eye & (hole < -0.03) & (np.hypot(q[:, 1] - np.sign(q[:, 1]) * ey - 0.24, dz - 0.20) < (0.155 if fine else 0.115))
            rim = near_eye * step(0.24, 0.02, np.abs(hole - 0.05))
            if fine:  # Lashes thicken towards the outer corner.
                rim = np.maximum(rim, near_eye * step(0.22 + 0.16 * step(-0.2, 1.4, y - ey), 0.04, np.abs(hole - 0.08)))
            above = q[:, 2] - 15.5 - f["tilt"] * (y - ey) * 1.6 > 0.02
            base = mix(rgb((40, 27, 23)), rim * np.where(above, 0.92 if woman else 0.80, 0.30))
            base = mix(own_skin * np.array([0.66, 0.46, 0.42], dtype=np.float32), near_eye * np.exp(-((hole - 0.52 + 0.12 * f["hood"]) / 0.12) ** 2) * above * 0.55)  # The crease above.
            eye = ball_ > 0.5
            base = base + (look - base) * ball_[:, None]
            if c.get("beard") or c.get("shadow"):
                low_ = step(12.0, 9.8, q[:, 2] - 0.42 * np.clip(y - 3.2, 0, None)) * step(3.6, 6.2, q[:, 2] + 0.5 * q[:, 0]) * step(-0.5, 1.2, q[:, 0]) * (1 - np.clip(lips * 1.3, 0, 1))
                grain = 0.74 + 0.20 * noise(p, 0.42, 42) + 0.12 * noise(p, 1.6, 50)
                stub = {"stubble": 0.46, "beard": 0.40, "goatee": 0.20, "chops": 0.12}.get(c.get("beard"), c.get("shadow", 0.16))
                base = mix(rgb(c.get("beard_colour", c["hair"])) * 0.85 + rgb((150, 146, 142)) * 0.35 * grey, skin * low_ * grain * stub)
            if age > 0.4:
                much = (age - 0.3) * 1.3
                wave = q[:, 2] + 0.10 * y + 0.55 * noise(p, 3.4, 43)
                lines = skin * front * step(18.6, 19.4, q[:, 2]) * step(23.0, 21.4, q[:, 2]) * step(5.4, 2.6, y + 1.6 * noise(p, 2.6, 51)) * np.exp(-((np.mod(wave, 1.35) - 0.65) / 0.11) ** 2)
                feet = skin * step(ey + 1.6, ey + 2.1, y) * step(ey + 3.8, ey + 2.6, y) * (np.abs(q[:, 2] - 15.3) < 1.3) * np.exp(-((np.mod((q[:, 2] - 15.4) / (0.4 + 0.3 * (y - ey)), 1.0) - 0.5) / 0.16) ** 2)
                fold = 9.4 + (y - 2.0) * 0.4
                laugh = skin * front * np.exp(-((y - (1.95 + (11.9 - q[:, 2]) * 0.42)) / (0.30 if fine else 0.16)) ** 2) * step(8.6, 9.6, q[:, 2]) * step(12.2, 11.4, q[:, 2])
                base *= (1 - np.clip(0.13 * much * lines + 0.24 * much * feet + (0.24 if fine else 0.34) * much * laugh, 0, 0.5))[:, None]
        else:
            base = np.where(skin[:, None], base + (warm - base) * (c.get("red_hands", 0.0) + 0.22 + 0.14 * noise(p, 1.6, 44))[:, None], base)
            a = arm_space(np.stack([p[:, 0], np.abs(p[:, 1]), p[:, 2]], axis=1))
            if c.get("scar"):  # The burn: pale and puckered, on the right forearm.
                burnt = skin * (p[:, 1] < 0) * step(-28.0, -31.0, a[:, 2]) * step(-49.0, -43.0, a[:, 2]) * step(-0.25, 0.15, noise(p, (3.0, 3.0, 5.0), 60) + 0.4 * noise(p, 1.1, 61))
                base += (own_skin * np.array([1.08, 0.80, 0.76], dtype=np.float32) * (1 + 0.16 * noise(p, (0.7, 0.7, 1.8), 62))[:, None] - base) * (0.75 * burnt)[:, None]
            nail = skin * step(-65.2, -65.6, a[:, 2]) * step(-1.6, -1.2, a[:, 1] + 0.0)
            base *= (1 - 0.06 * nail)[:, None]
            centre = np.abs(p[:, 1]) < 0.62
            for stuff, colour, off, period in c.get("buttons", (("shirt vest", (92, 74, 56), 0.0, 7.0),)):
                ring = np.hypot(np.abs(p[:, 1]) - off, np.mod(p[:, 2], period) - period / 2)
                on = np.isin(kind, stuff.split()) & (p[:, 0] > 5) & (p[:, 2] < 141)
                big = 0.62 if off == 0 else 1.0
                base = base + (rgb(colour) - base) * (on * step(big + 0.1, big - 0.15, ring))[:, None]
                base *= (1 - 0.35 * on * np.exp(-((ring - big - 0.15) / 0.16) ** 2))[:, None]
            if c.get("shut") or c.get("outer") == "tunic":
                base *= (1 - 0.45 * (kind == "outer") * (p[:, 0] > 4) * np.exp(-((p[:, 1] + (0.0 if len(c.get("buttons", ())) < 1 else 1.6)) / 0.25) ** 2) * (p[:, 2] > 84))[:, None]
        # A hat's shadow is the sun's business: painted on the face as well it would be there twice.
        light = s.shade if not is_head else lambda _, *a, **k: np.where(np.isin(kind, HATS)[:, None], s.shade(sculpture, *a, **k), 0.35 * s.shade(sculpture, *a, **k) + 0.65 * s.shade(bare, *a, **k))
        out = light(sculpture, p, base, edge=np.where(hairy | skin, 0.03, 0.16) if is_head else 0.24, cool=(0.88, 0.86, 0.93) if is_head else (0.80, 0.86, 1.0), dark=0.58 if is_head else 0.44)
        if is_head:
            out = out + (look * 0.90 - out) * (ball_ * 0.92)[:, None]
            out = np.where(glint[:, None], rgb((232, 228, 218)), out)
        # The game's light is richer and warmer than Blender's: painted a little greyer and cooler to meet it.
        rich = np.where((kind == "scarf") & bool(c.get("card_red")), 1.0, np.where(cloth, 0.88, 0.80))[:, None]
        grey_ = (out @ paint.LUMA)[:, None]
        out = (grey_ + (out - grey_) * rich) * np.array([0.975, 1.0, 1.035], dtype=np.float32)
        return np.clip(out, 0, 1).astype(np.float32)
    return colour_of


# --- one person ------------------------------------------------------------------------------------------------------------

def skeleton_weights(p, c):
    """How much each joint carries each point, in the sculpting pose."""
    woman = c.get("woman", False)
    y = np.abs(p[:, 1])
    a = (np.stack([p[:, 0], y, p[:, 2]], axis=1) - vec(*SHOULDER)) @ s.turn_x(-ARMS_OUT).T
    # The arm: past the shoulder's plane, eased over the seam.
    beyond = -a[:, 2] + 0.55 * a[:, 1]
    arm = step(-5.5, 5.5, beyond) * step(-14.0, -7.0, a[:, 1]) * step(90, 104, p[:, 2] + 2.0 * np.clip(y - 24, 0, None))
    fore = arm * step(-24.0, -32.0, a[:, 2])
    neck = step(144.5, 151.0, p[:, 2] + 0.25 * np.clip(p[:, 0], 0, None))
    trunk = step(84.0, 99.0, p[:, 2])
    left = step(-7.5, 7.5, p[:, 1])
    if c.get("outer") in LONG or c.get("outer") in ("gown", "robe") or woman:
        # A skirt or coat follows its own side's leg, more loosely across the middle.
        left = step(-11.0, 11.0, p[:, 1])
    legs = (1 - trunk) * (1 - arm)
    shin = step(51.0, 39.0, p[:, 2])
    body = trunk * (1 - arm) * (1 - neck)
    side = p[:, 1] >= 0
    out = {"spine": body, "neck": neck * (1 - arm)}
    for name, share, on in (("l", left, side), ("r", 1 - left, ~side)):
        out["hip_" + name] = legs * share * (1 - shin)
        out["knee_" + name] = legs * share * shin
        out["shoulder_" + name] = arm * (1 - fore / np.maximum(arm, 1e-6)) * on
        out["elbow_" + name] = fore * on
    return out, arm


def thin(name, points, triangles, target, keep=None):
    """As sculpt.build, but `keep` (0 to 1 a point) says where detail matters most: a face gets more triangles than a hat."""
    if keep is None or len(triangles) <= target:
        return s.build(name, points, triangles, target)
    thing = s.build(name, points, triangles, len(triangles) + 1)
    group = thing.vertex_groups.new(name="Keep")
    share = keep(s.points_of(thing.data))
    for level in np.unique(np.round(share, 1)):
        group.add(np.nonzero(np.round(share, 1) == level)[0].tolist(), float(level), "REPLACE")
    s.only(thing)
    less = thing.modifiers.new("Thin", "DECIMATE"); less.ratio = target / len(thing.data.polygons)
    less.vertex_group, less.vertex_group_factor, less.invert_vertex_group = "Keep", 1.0, True
    bpy.ops.object.modifier_apply(modifier=less.name)
    thing.vertex_groups.clear()
    return thing


def face_first(c):
    fine = [shape for _, shape, stuff in head_parts(c) if stuff in ("wire", "pencil")]

    def keep(p):
        q = in_head(p, c)
        near = step(4.5, 7.0, q[:, 0]) * step(3.0, 4.5, q[:, 2]) * step(20.0, 18.5, q[:, 2]) * step(7.0, 5.5, np.abs(q[:, 1]))
        eyes = np.exp(-((np.abs(q[:, 1]) - 3.2) ** 2 + (q[:, 2] - 15.4) ** 2) / 4.0) * (q[:, 0] > 5)
        share = np.clip(0.55 * near + 0.45 * eyes, 0, 1)
        for shape in fine:
            share = np.maximum(share, shape(p) < 0.15)
        return share
    return keep


def finish(whole, n):
    whole.data.materials.clear(); whole.data.materials.append(bpy.data.materials.get("Figure") or bpy.data.materials.new("Figure"))
    whole.data.polygons.foreach_set("material_index", np.zeros(len(whole.data.polygons), dtype=np.int32))
    whole.data.polygons.foreach_set("use_smooth", np.ones(len(whole.data.polygons), dtype=bool))
    whole.data.normals_split_custom_set_from_vertices(n.tolist())
    whole.data.update()


def make(name, c):
    s.fresh()
    sketch = os.environ.get("TNWK_SKETCH") == "1"
    head, body = s.Sculpture(head_parts(c)), s.Sculpture(body_parts(c))
    title = c.get("title", name.capitalize())
    big = 1 / head_size(c)
    points, triangles = head.mesh((-27 * big, -25 * big, 142.5), (27 * big, 25 * big, 144 + 45 * big), (0.30 if sketch else 0.24) * big)
    top = thin("head", points, triangles, c.get("head_triangles", 6500), face_first(c))
    groups = None
    if c.get("hat") in ("bonnet", "kerchief"):  # Cloth stands in front of the face.
        mesh = top.data
        middle = np.empty(len(mesh.polygons) * 3, dtype=np.float32); mesh.polygons.foreach_get("center", middle)
        nearest = head.distances(middle.reshape(-1, 3)).argmin(axis=0)
        groups = np.isin(np.array([m for _, _, m in head.parts])[nearest], HATS).astype(int)
    s.unwrap(top, (0.0, 0.0), (0.5, 1.0), 70, groups)
    side = int(os.environ.get("TNWK_TEXTURE", "2048" if name in LEADS else "1024"))
    if sketch:
        side = 1024
        paint.save("../sketch/T_" + title, s.paint_texture(top, side, painter(c, head, True)))
        p = s.points_of(top.data)
        finish(top, s.spread(lambda q: head.normal(q, 0.30), p))
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(paint.ROOT, "Saved", "Art", "sketch", f"figure_{name}.blend"))
        return
    points, triangles = body.mesh((-36, -72, -0.4), (36, 72, 152), 0.62)
    under = s.build("body", points, triangles, c.get("body_triangles", 9000))
    s.unwrap(under, (0.5, 0.0), (0.5, 1.0), 70)
    picture = s.paint_texture(top, side, painter(c, head, True))
    other = s.paint_texture(under, side, painter(c, body, False))
    picture[:, side // 2:] = other[:, side // 2:]
    paint.save("T_" + title, picture)

    normals = []
    for thing, shape, e in ((top, head, 0.30), (under, body, 0.35)):
        normals.append(s.spread(lambda q: shape.normal(q, e), s.points_of(thing.data)))
    s.only(top); under.select_set(True)
    count = len(top.data.vertices)
    bpy.ops.object.join()
    whole = bpy.context.object
    p = s.points_of(whole.data)
    n = np.concatenate(normals)
    weights, arm = skeleton_weights(p, c)
    weights["neck"][:count] = np.maximum(weights["neck"][:count], step(143.0, 149.0, p[:count, 2])); weights["spine"][:count] *= 1 - weights["neck"][:count]
    # Let the arms down.
    for on, degrees in ((p[:, 1] >= 0, ARMS_OUT), (p[:, 1] < 0, -ARMS_OUT)):
        # Turned by its share of the angle, not drawn straight across: a shoulder keeps its roundness.
        for i in np.nonzero(on & (arm > 0.001))[0]:
            r = s.turn_x(-degrees * arm[i])
            pivot = vec(0, np.sign(degrees) * SHOULDER[1], SHOULDER[2])
            p[i] = r @ (p[i] - pivot) + pivot
            n[i] = r @ n[i]
    whole.data.vertices.foreach_set("co", p.ravel())
    finish(whole, n)
    bones = {"root": ((0, 0, 0), (0, 0, 10), None), "spine": ((0, 0, 92), (0, 0, 120), "root"), "neck": ((0, 0, 144), (0, 0, 164), "spine")}
    for side_, sign in (("l", 1), ("r", -1)):
        bones["hip_" + side_] = ((0, 9 * sign, 88), (0, 9 * sign, 50), "root")
        bones["knee_" + side_] = ((0, 9 * sign, 45), (0, 9 * sign, 10), "hip_" + side_)
        bones["shoulder_" + side_] = ((0, 22.5 * sign, 136), (0, 22.5 * sign, 112), "spine")
        bones["elbow_" + side_] = ((0, 22.5 * sign, 108), (0, 22.5 * sign, 84), "shoulder_" + side_)
    frame = s.rig("SK_" + title, bones, whole, weights)
    whole.data.calc_loop_triangles()
    s.export("SK_" + title, frame, whole)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(paint.ROOT, "Saved", "Art", f"figure_{name}.blend"))


if __name__ == "__main__":
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(CAST)
    for person in wanted:
        make(person, CAST[person])
