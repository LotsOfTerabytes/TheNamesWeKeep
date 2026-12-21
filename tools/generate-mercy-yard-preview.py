"""Generate the original walkable Mercy yard debug fixture in an editor build.

Run UnrealEditor-Cmd with -run=PythonScript -EnablePlugins=PythonScriptPlugin
and -script=<this file>. The editor build must include both preview modules.
"""

import unreal


PACKAGE = "/Game/World/Debug"
MAP = f"{PACKAGE}/L_MercyYardPreview"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
READING_ROOM_FILL = "Reading room preview fill"
PLAYER_START = "Yard entry facing reading room"
FILL_INTENSITY = 12.0
START_LOCATION = (-780, 0, 93)


def material(name, rgb):
    path = f"{PACKAGE}/{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)
    surface = ASSET_TOOLS.create_asset(name, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())
    if surface is None:
        raise RuntimeError(f"Could not create {path}")
    graph = unreal.MaterialEditingLibrary
    color = graph.create_material_expression(surface, unreal.MaterialExpressionConstant3Vector, -260, 0)
    color.set_editor_property("constant", unreal.LinearColor(*rgb, 1.0))
    if not graph.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not connect color for {path}")
    graph.recompile_material(surface)
    if not ASSETS.save_loaded_asset(surface, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    return surface


def spawn(cls, name, location, pitch=0.0, yaw=0.0, roll=0.0):
    actor = ACTORS.spawn_actor_from_class(
        cls, unreal.Vector(*location), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll)
    )
    if actor is None:
        raise RuntimeError(f"Could not place {name}")
    actor.set_actor_label(name)
    return actor


def piece(mesh, surface, label, location, size, tag=None, yaw=0.0):
    actor = spawn(unreal.StaticMeshActor, label, location, yaw=yaw)
    actor.set_actor_scale3d(unreal.Vector(*(dimension / 100.0 for dimension in size)))
    component = actor.get_component_by_class(unreal.StaticMeshComponent)
    component.set_static_mesh(mesh)
    component.set_material(0, surface)
    if tag:
        actor.set_editor_property("tags", [unreal.Name(tag)])
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        actor.set_actor_hidden_in_game(tag != "TNWK.Yard.JarHalf")
    return actor


def main():
    if ASSETS.does_asset_exist(MAP):
        if not LEVELS.load_level(MAP):
            raise RuntimeError(f"Could not open {MAP}")
        preview_actors = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
        preview_actors[READING_ROOM_FILL].get_component_by_class(unreal.PointLightComponent).set_editor_property(
            "intensity", FILL_INTENSITY
        )
        preview_actors[PLAYER_START].set_actor_location(unreal.Vector(*START_LOCATION), False, False)
        if not LEVELS.save_current_level():
            raise RuntimeError(f"Could not save {MAP}")
        return
    mode = unreal.load_class(None, "/Script/TNWKGame.TNWKMercyPreviewGameMode")
    if mode is None:
        raise RuntimeError("Build TNWKGame with TNWKMercyPreviewGameMode before generating Mercy preview")
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    if not cube or not cylinder:
        raise RuntimeError("Required Unreal primitives are missing")
    if not LEVELS.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")
    EDITOR.get_editor_world().get_world_settings().set_editor_property("default_game_mode", mode)

    soil = material("M_YardClay", (0.30, 0.17, 0.086))
    path = material("M_YardDust", (0.41, 0.28, 0.16))
    wood = material("M_YardCedar", (0.34, 0.15, 0.065))
    trim = material("M_YardDarkTimber", (0.13, 0.072, 0.038))
    paint = material("M_YardOchre", (0.62, 0.36, 0.11))
    paper = material("M_YardPaper", (0.79, 0.77, 0.54))
    jar = material("M_YardPottery", (0.23, 0.44, 0.40))
    brown = material("M_YardHat", (0.28, 0.125, 0.051))
    fill = material("M_YardCopper", (0.71, 0.40, 0.14))

    def box(surface, name, location, size, yaw=0.0):
        return piece(cube, surface, name, location, size, yaw=yaw)

    box(soil, "Yard ground", (0, 0, -22), (4100, 3300, 44))
    box(path, "Hard-packed approach", (-1010, 0, 1), (1920, 305, 2))
    box(wood, "Reading room floor", (460, 0, 4), (910, 810, 8))
    box(wood, "Reading room north wall", (450, -405, 167), (920, 24, 334))
    box(wood, "Reading room south wall", (450, 405, 167), (920, 24, 334))
    box(wood, "Reading room rear wall", (909, 0, 167), (24, 810, 334))
    for side in (-1, 1):
        box(wood, f"Reading room front wing {side}", (0, side * 272, 166), (25, 265, 332))
        box(trim, f"Door post {side}", (-10, side * 135, 119), (44, 30, 238))
        box(trim, f"Porch post {side}", (-228, side * 340, 138), (40, 40, 276))
    box(trim, "Door header", (-10, 0, 253), (44, 299, 34))
    box(wood, "Front upper wall", (0, 0, 301), (26, 811, 62))
    box(trim, "Reading room roof", (450, 0, 342), (1000, 915, 19))
    box(trim, "Yard porch roof", (-115, 0, 278), (265, 808, 18))
    box(paint, "Reading room sign board", (-29, 0, 253), (8, 175, 24))

    # Table stays in both views. Its pale card is visible under the near leg.
    box(wood, "Supper table top", (350, -133, 85), (195, 105, 11))
    for x in (270, 430):
        for y in (-174, -92):
            box(trim, f"Table leg {x} {y}", (x, y, 45), (10, 10, 79))
    box(paper, "Folded card under near table leg", (266, -90, 12), (17, 13, 5), yaw=8)
    box(wood, "Table bench", (337, -259, 43), (170, 31, 12))
    box(trim, "Bench block west", (269, -259, 24), (18, 21, 39))
    box(trim, "Bench block east", (405, -259, 24), (18, 21, 39))
    box(paper, "Reading paper", (365, -136, 92), (31, 39, 2), yaw=-12)

    box(wood, "Peg backing", (804, -382, 164), (122, 8, 13))
    piece(cylinder, trim, "Hat peg", (801, -358, 165), (11, 11, 22))
    piece(cylinder, brown, "TNWK.Yard.Hat brim", (799, -354, 160), (49, 39, 5), "TNWK.Yard.Hat")
    piece(cylinder, brown, "TNWK.Yard.Hat crown", (799, -354, 172), (31, 29, 20), "TNWK.Yard.Hat")

    box(wood, "Fund shelf top", (784, 269, 107), (153, 95, 12))
    for y in (227, 311):
        box(trim, f"Shelf support {y}", (787, y, 56), (12, 11, 105))
    # Open rim and sideboards keep the two fill heights readable from the aisle.
    for side in (-1, 1):
        box(jar, f"Fund jar side {side}", (780, 269 + side * 24, 134), (49, 6, 42))
    box(jar, "Fund jar back", (801, 269, 134), (7, 47, 42))
    piece(cylinder, fill, "TNWK.Yard.JarLow", (780, 269, 121), (43, 43, 14), "TNWK.Yard.JarLow")
    piece(cylinder, fill, "TNWK.Yard.JarHalf", (780, 269, 129), (43, 43, 30), "TNWK.Yard.JarHalf")

    # An open yard gate marks the entrance without obstructing the path.
    for side in (-1, 1):
        box(trim, f"Gate upright {side}", (-1240, side * 171, 104), (43, 42, 208))
        for index in range(4):
            y = side * (365 + 387 * index)
            box(trim, f"Yard fence upright {side} {index}", (-1240, y, 60), (25, 29, 120))
            for z in (56, 92):
                box(wood, f"Yard fence rail {side} {index} at {z}", (-1240, y + side * 162, z), (18, 355, 13))
    box(trim, "Gate crosspiece", (-1240, 0, 220), (41, 383, 28))

    # A small open-sided workshop gives the yard a second walkable landmark.
    for x in (-650, -246):
        for y in (620, 970):
            box(trim, f"Workshop post {x} {y}", (x, y, 130), (35, 38, 260))
    box(wood, "Workshop platform", (-446, 794, 11), (471, 401, 22))
    box(trim, "Workshop canopy", (-446, 794, 260), (505, 450, 19))
    box(wood, "Workshop bench", (-354, 915, 86), (253, 69, 17))
    box(trim, "Workshop bench supports", (-354, 915, 46), (159, 27, 74))
    box(paint, "Workshop crate", (-426, 684, 46), (65, 62, 50), yaw=11)

    sun = spawn(unreal.DirectionalLight, "Yard preview sun", (0, 0, 1200), pitch=-45, yaw=135)
    light = sun.get_component_by_class(unreal.DirectionalLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property("intensity", 3.5)
    light.set_editor_property("atmosphere_sun_light", True)
    spawn(unreal.SkyAtmosphere, "Yard preview sky", (0, 0, 0))
    sky = spawn(unreal.SkyLight, "Yard preview sky fill", (0, 0, 1000))
    sky_light = sky.get_component_by_class(unreal.SkyLightComponent)
    sky_light.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_light.set_editor_property("intensity", 0.7)
    sky_light.set_editor_property("real_time_capture", True)
    interior = spawn(unreal.PointLight, READING_ROOM_FILL, (406, 28, 265))
    lamp = interior.get_component_by_class(unreal.PointLightComponent)
    lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
    lamp.set_editor_property("intensity", FILL_INTENSITY)
    lamp.set_editor_property("attenuation_radius", 750.0)

    spawn(unreal.PlayerStart, PLAYER_START, START_LOCATION)
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    unreal.log(f"Mercy yard fixture generated at {MAP}")


if __name__ == "__main__":
    main()
