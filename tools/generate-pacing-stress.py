"""Author the opt-in US-ENG-03 Development pacing map and its GPU workload."""

from pathlib import Path
import runpy

import unreal


helpers = runpy.run_path(str(Path(__file__).with_name("generate-preset-benchmark.py")))
ASSETS = helpers["ASSETS"]
LEVELS = helpers["LEVELS"]
ASSET_TOOLS = helpers["ASSET_TOOLS"]
PACKAGE = "/Game/Tests/Performance"
MAP = f"{PACKAGE}/FT_PacingStress"
MATERIAL = "TEMP_M_PacingStress"


def create_workload():
    path = f"{PACKAGE}/{MATERIAL}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)

    material = ASSET_TOOLS.create_asset(MATERIAL, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"Could not create {path}")
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    edit = unreal.MaterialEditingLibrary
    scene = edit.create_material_expression(material, unreal.MaterialExpressionSceneTexture, -620, -100)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    uv = edit.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -620, 100)
    steps = edit.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -620, 280)
    steps.set_editor_property("parameter_name", "WorkloadSteps")
    steps.set_editor_property("default_value", 16.0)
    workload = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -280, -60)
    inputs = []
    for name in ("SceneColor", "UV", "Steps"):
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        inputs.append(entry)
    workload.set_editor_property("inputs", inputs)
    workload.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    workload.set_editor_property("description", "Fixed dependent iterations for the Development pacing run")
    workload.set_editor_property("code", """
        float2 work = UV + float2(0.31, 0.57);
        int count = (int) clamp(Steps, 1.0, 256.0);
        [loop] for (int i = 0; i < count; ++i)
        {
            work = frac(sin(work.yx * float2(3.17, 2.39) + float2(0.61, 0.89)) * 4.23);
        }
        return SceneColor.rgb + (work.x - 0.5) * 0.001;
    """)
    for node, output, target in ((scene, "Color", "SceneColor"), (uv, "", "UV"), (steps, "", "Steps")):
        if not edit.connect_material_expressions(node, output, workload, target):
            raise RuntimeError(f"Could not connect workload input {target}")
    if not edit.connect_material_property(workload, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Could not connect workload output")
    edit.recompile_material(material)
    helpers["save"](material)
    return material


def main():
    if ASSETS.does_asset_exist(MAP):
        unreal.log(f"Preserved existing {MAP}")
        return
    camera_class = helpers["project_class"]("TNWKPacingStressCamera")
    workload = create_workload()
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    materials = [unreal.load_asset(f"/Game/Performance/M_Bench{name}") for name in ("Earth", "Timber", "Stone")]
    if not all((workload, cube, *materials)):
        raise RuntimeError("Generate the existing first-launch benchmark assets before this fixture")
    if not LEVELS.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")
    box = helpers["box"]
    soil, wood, stone = materials
    box(cube, soil, "Earth cut", (3000, 0, -100), (6000, 3200, 200))
    for index in range(5):
        x = 700 + 760 * index
        box(cube, wood, f"Timber {index}", (x, -550, 130), (220, 150, 260), 9)
        box(cube, stone, f"Cut stone {index}", (x, 540, 65), (180, 230, 130), -15)
    sun = helpers["spawn"](unreal.DirectionalLight, "Fixed sun", (0, 0, 1000),
                           unreal.Rotator(pitch=-41.0, yaw=-35.0))
    sunlight = helpers["set_light"](sun, unreal.DirectionalLightComponent, 2.1, (255, 240, 220))
    sunlight.set_editor_property("atmosphere_sun_light", True)
    helpers["spawn"](unreal.SkyAtmosphere, "Sky atmosphere", (0, 0, 0))
    camera = helpers["spawn"](camera_class, "Fixed pacing stress camera", (10, 0, 235))
    camera.set_editor_property("stress_material", workload)
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    unreal.log(f"Created {MAP} with an opt-in GPU workload")


if __name__ == "__main__":
    main()
