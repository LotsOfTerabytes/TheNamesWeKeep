"""Author M_CloudSheet, the painted clouds and stars of US-REN-02, in the Unreal Editor.

UnrealEditor-Cmd TheNamesWeKeep.uproject -run=pythonscript -script=<this file>

The noise is computed in the shader, so there is no texture to load and nothing borrowed. The Atmosphere Director
sets every parameter; light values are in cd/m2. It is one transparent layer on an unlit dome.
"""

import unreal


FOLDER = "/Game/Rendering/Atmosphere"
NAME = "M_CloudSheet"
PATH = f"{FOLDER}/{NAME}"

CODE = """
struct FSheet
{
    float Hash(float2 P)
    {
        float3 Q = frac(P.xyx * 0.1031);
        Q += dot(Q, Q.yzx + 33.33);
        return frac((Q.x + Q.y) * Q.z);
    }
    float3 Hash3(float3 P)
    {
        P = frac(P * float3(0.1031, 0.1030, 0.0973));
        P += dot(P, P.yxz + 33.33);
        return frac((P.xxy + P.yxx) * P.zyx);
    }
    float Noise(float2 P)
    {
        float2 Cell = floor(P);
        float2 In = frac(P);
        In = In * In * (3.0 - 2.0 * In);
        return lerp(lerp(Hash(Cell), Hash(Cell + float2(1, 0)), In.x),
                    lerp(Hash(Cell + float2(0, 1)), Hash(Cell + float2(1, 1)), In.x), In.y);
    }
    float Cloud(float2 P, int Octaves)
    {
        float Sum = 0.0;
        float Size = 0.5;
        float Total = 0.0;
        for (int Octave = 0; Octave < Octaves; ++Octave)
        {
            Sum += Size * Noise(P);
            Total += Size;
            P = float2(0.8 * P.x - 0.6 * P.y, 0.6 * P.x + 0.8 * P.y) * 2.03 + 17.1;
            Size *= 0.5;
        }
        return Sum / Total;
    }
};
FSheet Sheet;

float3 Look = -Parameters.CameraVector;
if (Look.z < 0.015) { return float4(0, 0, 0, 0); }

// A flat sheet of cloud seen from below, bent down a little so it never races to infinity at the horizon.
float2 At = Look.xy / (Look.z + 0.13) * 1.7 + Offset.xy;
float Edge = lerp(0.74, 0.16, saturate(Cover));
float Shape = Sheet.Cloud(At, 5);
float Alpha = smoothstep(Edge, Edge + 0.2, Shape);

// One look toward the light tells the bright side from the dark one.
float2 Toward = normalize(Light.xy + 0.0001) * 0.16;
float Between = smoothstep(Edge - 0.05, Edge + 0.35, Sheet.Cloud(At + Toward, 3));
float Bright = exp(-2.2 * Between) * lerp(1.0, 0.75, Alpha);
float Rim = pow(saturate(dot(Look, Light.xyz)), 12.0) * (1.0 - Alpha);
float3 Colour = lerp(Shade.rgb, Lit.rgb, saturate(Bright + Rim));

// Far cloud sinks into the haze; a covered sky stays covered nearly to the hills.
Alpha *= smoothstep(0.015, lerp(0.24, 0.09, saturate(Cover)), Look.z) * 0.94;

float3 Star = 0.0;
if (StarGlow > 0.0)
{
    float3 Where = Look * 140.0;
    float3 Cell = floor(Where);
    float3 Roll = Sheet.Hash3(Cell);
    float Chosen = step(0.988, Roll.x);
    float Apart = length(frac(Where) - 0.5 - (Roll.yzx - 0.5) * 0.5);
    float Power = lerp(0.15, 1.0, pow(Roll.y, 4.0)) * smoothstep(0.05, 0.3, Look.z);
    Star = Chosen * smoothstep(0.17, 0.02, Apart) * Power * StarGlow * lerp(float3(0.78, 0.88, 1.0), float3(1.0, 0.92, 0.8), Roll.z);
}
return float4(Colour * Alpha + Star * (1.0 - Alpha), Alpha);
"""

VECTORS = (
    ("Lit", "CloudLit", (9000.0, 8800.0, 8400.0)),
    ("Shade", "CloudShade", (3200.0, 3500.0, 4000.0)),
    ("Light", "LightDirection", (0.4, 0.3, 0.85)),
    ("Offset", "CloudOffset", (0.0, 0.0, 0.0)),
)
SCALARS = (("Cover", "Cover", 0.35), ("StarGlow", "StarGlow", 0.0))


def main():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    graph = unreal.MaterialEditingLibrary
    if assets.does_asset_exist(PATH):
        material = assets.load_asset(PATH)
        graph.delete_all_material_expressions(material)
    else:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        material = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"Could not create {PATH}")

    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    material.set_editor_property("two_sided", True)
    # Height fog would swallow a dome 20 km away; the sheet fades itself into the haze.
    material.set_editor_property("use_translucency_vertex_fog", False)

    custom = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property("description", "Cloud sheet")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("code", CODE)
    inputs = []
    for name in [entry[0] for entry in VECTORS] + [entry[0] for entry in SCALARS]:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    custom.set_editor_property("inputs", inputs)

    def join(source, pin):
        if not graph.connect_material_expressions(source, "", custom, pin):
            raise RuntimeError(f"Could not connect {pin}")

    height = -300
    for pin, parameter, default in VECTORS:
        node = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, height)
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("default_value", unreal.LinearColor(*default, 1.0))
        join(node, pin)
        height += 200
    for pin, parameter, default in SCALARS:
        node = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, height)
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("default_value", default)
        join(node, pin)
        height += 100

    def mask(channels, output, y):
        node = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask, -200, y)
        for channel in "rgba":
            node.set_editor_property(channel, channel in channels)
        if not graph.connect_material_expressions(custom, "", node, ""):
            raise RuntimeError(f"Could not mask {channels}")
        if not graph.connect_material_property(node, "", output):
            raise RuntimeError(f"Could not connect {output}")

    mask("rgb", unreal.MaterialProperty.MP_EMISSIVE_COLOR, 0)
    mask("a", unreal.MaterialProperty.MP_OPACITY, 150)

    graph.recompile_material(material)
    if not assets.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {PATH}")
    unreal.log(f"Authored {PATH}")


main()
