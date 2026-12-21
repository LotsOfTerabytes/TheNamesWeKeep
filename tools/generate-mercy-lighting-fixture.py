"""Author the US-REN-03 fixed-sun test level in the Unreal Editor."""

import unreal


MAP = "/Game/Tests/Lighting/FT_MercyFixedSun"
EXPOSURE_LABEL = "Fixed exposure"
SUN_LABEL = "Fixed benchmark sun"
SHADOW_CASTERS = (
    ("Track-side shed at 33 m", (3500, -360, 185), (450, 370, 370)),
    ("Far timber tower at 82 m", (8400, 1800, 430), (620, 620, 860)),
    ("Distance-field tower at 185 m", (18700, -2200, 700), (800, 800, 1400)),
    ("Distant shadow receiver", (9600, 0, -90), (19000, 15000, 70)),
)


def apply_fixed_exposure(volume):
    settings = volume.get_editor_property("settings")
    exposure = {
        "auto_exposure_method": unreal.AutoExposureMethod.AEM_MANUAL,
        "auto_exposure_apply_physical_camera_exposure": True,
        "camera_shutter_speed": 125.0,
        "camera_iso": 100.0,
        "depth_of_field_fstop": 5.6,
    }
    for name, value in exposure.items():
        settings.set_editor_property(f"override_{name}", True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)


def main():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if assets.does_asset_exist(MAP):
        unreal.log(f"Preserved existing {MAP}")
        return

    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    rig_class = unreal.load_class(None, "/Script/TNWKRender.TNWKFixedSunBounceRig")
    if not cube or not rig_class:
        raise RuntimeError("Build the Editor target and check the engine BasicShapes content")
    if not levels.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")

    def spawn(actor_class, label, position, rotation=None):
        actor = actors.spawn_actor_from_class(
            actor_class, unreal.Vector(*position), rotation or unreal.Rotator()
        )
        if actor is None:
            raise RuntimeError(f"Could not spawn {label}")
        actor.set_actor_label(label)
        return actor

    def box(label, position, size):
        actor = spawn(unreal.StaticMeshActor, label, position)
        actor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(cube)
        actor.set_actor_scale3d(unreal.Vector(*(value / 100 for value in size)))

    box("Yard ground", (700, 0, -30), (1800, 1200, 60))
    box("Reading room back wall", (1400, 0, 190), (40, 860, 380))
    box("Reading room return", (1200, 410, 190), (440, 40, 380))
    box("Reading room header", (1190, 30, 335), (460, 800, 65))
    box("Table", (790, 75, 108), (180, 210, 18))
    for x in (722, 858):
        for y in (-10, 160):
            box("Table leg", (x, y, 53), (16, 16, 106))
    box("Porch pier", (980, -250, 152), (65, 65, 304))
    box("Yard timber stack", (580, -350, 65), (195, 138, 130))

    for label, position, size in SHADOW_CASTERS:
        box(label, position, size)

    sun = spawn(unreal.DirectionalLight, SUN_LABEL, (0, 0, 600),
                unreal.Rotator(pitch=-35.0, yaw=-30.0))
    sunlight = sun.get_component_by_class(unreal.DirectionalLightComponent)
    sunlight.set_mobility(unreal.ComponentMobility.MOVABLE)
    sunlight.set_editor_property("intensity", 6000.0)
    sunlight.set_editor_property("atmosphere_sun_light", True)
    sunlight.set_editor_property("use_ray_traced_distance_field_shadows", True)
    sunlight.set_editor_property("distance_field_shadow_distance", 60000.0)
    spawn(unreal.SkyAtmosphere, "Sky atmosphere", (0, 0, 0))
    sky = spawn(unreal.SkyLight, "Movable skylight", (0, 0, 420))
    skylight = sky.get_component_by_class(unreal.SkyLightComponent)
    skylight.set_mobility(unreal.ComponentMobility.MOVABLE)
    skylight.set_editor_property("intensity", 0.3)
    skylight.set_editor_property("cast_shadows", True)

    rig = spawn(rig_class, "Fixed sun bounce driver", (0, 0, 0))
    rig.set_editor_property("benchmark_sun", sun)
    camera = spawn(unreal.CameraActor, "Fixed yard view", (170, -20, 265),
                   unreal.Rotator(pitch=-10.0))
    camera.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
    post_process = spawn(unreal.PostProcessVolume, EXPOSURE_LABEL, (0, 0, 0))
    post_process.set_editor_property("unbound", True)
    apply_fixed_exposure(post_process)

    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    unreal.log(f"Authored {MAP} with fixed-sun fallback lighting")


if __name__ == "__main__":
    main()
