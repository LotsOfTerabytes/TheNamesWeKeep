"""Brings what art/blender made into the game as /Game/Art, and builds the materials that show it.

UnrealEditor-Cmd TheNamesWeKeep.uproject -run=pythonscript -EnablePlugins=PythonScriptPlugin -script=<this file>
Run it again after repainting: assets are replaced in place, so nothing that uses them breaks.
TNWK_ART=textures, materials, meshes or figures does only that part; TNWK_MESH=Pine,Door only meshes so named.
"""
import glob
import json
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OUT = os.path.join(ROOT, "Saved", "Art", "out")
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDIT = unreal.MaterialEditingLibrary
unreal.load_module("StaticMeshEditor")  # Not loaded by itself without an editor window.
MESHES = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
PLANTS = ("T_Plants", "T_FarTrees")
# What each mesh is made of, from the scripts that made them (art/README.md).
MADE = {row["mesh"]: row for file in glob.glob(os.path.join(ROOT, "art", "manifest", "*.json")) for row in json.load(open(file, encoding="utf-8"))}


def kept(path):
    """Committed art is write-protected by Git LFS, on purpose. Leave it, and say so."""
    file = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + path[len("/Game/"):] + ".uasset"
    held = os.path.exists(file) and not os.access(file, os.W_OK)
    if held:
        unreal.log(f"ART {path}: committed and protected, left as it is")
    return held


def current(file, path):
    """Already brought in since it was last painted. Several people paint at once; this leaves their work, and unfinished files, alone."""
    asset = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + path[len("/Game/"):] + ".uasset"
    return os.path.exists(asset) and os.path.getmtime(asset) > os.path.getmtime(file)


def chosen(name):
    return any(part in name for part in os.environ.get("TNWK_MESH", "").split(","))


def bring(file, folder, name, options=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = file, folder, name
    task.automated, task.replace_existing, task.save = True, True, False
    if options:
        task.options = options
    TOOLS.import_asset_tasks([task])
    asset = unreal.load_asset(f"{folder}/{name}")
    if not asset:
        raise RuntimeError(f"Could not import {file}")
    return asset


def textures():
    people = {"T_" + os.path.basename(f)[3:-4] for f in glob.glob(os.path.join(OUT, "figures", "SK_*.fbx"))}
    for file in sorted(glob.glob(os.path.join(OUT, "T_*.png"))):
        name = os.path.splitext(os.path.basename(file))[0]
        if name in people:
            continue  # Brought in with their figures.
        if kept(f"/Game/Art/Textures/{name}") or current(file, f"/Game/Art/Textures/{name}"):
            continue
        texture = bring(file, "/Game/Art/Textures", name)
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        if name in PLANTS:
            # Leaves keep their share of the picture as they get smaller, instead of thinning to nothing.
            texture.set_editor_property("do_scale_mips_for_alpha_coverage", True)
            texture.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.40))
        ASSETS.save_loaded_asset(texture, False)


def clothe(mesh, made):
    """A tiled piece names each of its surfaces after the texture on it; a painted one has a single texture."""
    for slot in range(len(mesh.static_materials)):
        called = str(mesh.static_materials[slot].material_slot_name)
        if made["surface"] == "own":
            mesh.set_material(slot, unreal.load_asset("/Game/Art/Materials/" + made["material"]))
        elif made["surface"] == "painted":
            mesh.set_material(slot, dress(made["texture"]))
        elif called.startswith("T_"):
            mesh.set_material(slot, dress(called, "MT_", "M_Surface"))
        else:
            raise RuntimeError(f"{mesh.get_name()}: slot {slot} is called {called}, not a texture")


def meshes():
    names = sorted({os.path.basename(f).rsplit("_LOD", 1)[0] for f in glob.glob(os.path.join(OUT, "meshes", "*.fbx"))})
    for name in names:
        if not chosen(name):
            continue
        if kept(f"/Game/Art/Meshes/{name}"):
            continue
        parts = []
        for index, file in enumerate(sorted(glob.glob(os.path.join(OUT, "meshes", name + "_LOD*.fbx")))):
            ui = unreal.FbxImportUI()
            ui.set_editor_property("import_materials", False)
            ui.set_editor_property("import_textures", False)
            ui.set_editor_property("import_as_skeletal", False)
            ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
            data = ui.static_mesh_import_data
            data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
            data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
            data.set_editor_property("auto_generate_collision", False)
            data.set_editor_property("generate_lightmap_u_vs", False)
            data.set_editor_property("remove_degenerates", False)
            parts.append(bring(file, "/Game/Art/Meshes" if index == 0 else "/Game/Art/Import", name if index == 0 else f"{name}_{index}", ui))
        made = MADE.get(name)
        for part in parts if made else []:
            clothe(part, made)  # Before they are joined: levels share a slot by wearing the same thing.
        mesh = parts[0]
        for index, part in enumerate(parts[1:], 1):
            if MESHES.set_lod_from_static_mesh(mesh, index, part, 0, name in MADE) < 0:
                raise RuntimeError(f"{name}: level {index} was not added")
        far = len(parts) == 4
        sizes = [1.0, 0.42, 0.20, 0.10] if far else [1.0, 0.16, 0.06] if "Grass" in name or "Scrub" in name else [1.0, 0.25, 0.08]
        if made and made.get("screen"):
            sizes = made["screen"]
        MESHES.set_lod_screen_sizes(mesh, sizes[:len(parts)])
        plant = unreal.load_asset("/Game/Art/Materials/M_Plant")
        stone = unreal.load_asset("/Game/Art/Materials/M_Stone")
        for slot in range(0 if made else len(mesh.static_materials)):
            mesh.set_material(slot, unreal.load_asset("/Game/Art/Materials/M_Crag") if "Crag" in name else stone if "Rock" in name else plant)
        if far:
            slot = mesh.add_material(unreal.load_asset("/Game/Art/Materials/M_FarTree"))
            MESHES.set_lod_material_slot(mesh, mesh.get_material_index(slot), 3, 0)
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
        ASSETS.save_loaded_asset(mesh, False)
        size = mesh.get_bounding_box()
        if made:
            unreal.log(f"ART {name} wears {[str(m.material_interface.get_name()) for m in mesh.static_materials]}")
        unreal.log(f"ART {name}: {[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]} triangles, {size.min} to {size.max}")
    if ASSETS.does_directory_exist("/Game/Art/Import"):
        ASSETS.delete_directory("/Game/Art/Import")


_WORN = {}


def dress(texture, prefix="MI_", parent="M_Painted"):
    """A material wearing one texture: MI_<name> is painted on, MT_<name> repeats."""
    name = prefix + texture[2:]
    path = f"/Game/Art/Materials/{name}"
    if path not in _WORN:
        _WORN[path] = unreal.load_asset(path) if kept(path) else make_dress(name, path, texture, parent)
    return _WORN[path]


def make_dress(name, path, texture, parent):
    made = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(name, "/Game/Art/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    EDIT.set_material_instance_parent(made, unreal.load_asset("/Game/Art/Materials/" + parent))
    EDIT.set_material_instance_texture_parameter_value(made, "Paint", unreal.load_asset(f"/Game/Art/Textures/{texture}"))
    EDIT.update_material_instance(made)
    ASSETS.save_loaded_asset(made, False)
    return made


def figures():
    unreal.load_module("SkeletalMeshEditor")
    bodies = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for file in sorted(glob.glob(os.path.join(OUT, "figures", "SK_*.fbx"))):
        name = os.path.splitext(os.path.basename(file))[0]
        if not chosen(name):
            continue
        if kept(f"/Game/Art/Figures/{name}"):
            continue
        paint = "T_" + name[3:]
        texture = bring(os.path.join(OUT, paint + ".png"), "/Game/Art/Textures", paint)
        ASSETS.save_loaded_asset(texture, False)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("create_physics_asset", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.skeletal_mesh_import_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        mesh = bring(file, "/Game/Art/Figures", name, ui)
        coat = dress(paint)
        slots = []
        for old in mesh.get_editor_property("materials"):  # Copies: a slot has to be made anew to take.
            slot = unreal.SkeletalMaterial()
            slot.set_editor_property("material_slot_name", old.get_editor_property("material_slot_name"))
            slot.set_editor_property("material_interface", coat)
            slots.append(slot)
        mesh.set_editor_property("materials", slots)
        if bodies and not bodies.regenerate_lod(mesh, 4, True, False):
            unreal.log_warning(f"ART {name}: no lower levels of detail were made")
        frame = mesh.get_editor_property("skeleton")
        if not frame:
            raise RuntimeError(f"{name}: no skeleton")
        ASSETS.save_loaded_asset(frame, False)
        ASSETS.save_loaded_asset(mesh, False)
        unreal.log(f"ART {name}: wears {[str(m.get_editor_property('material_interface').get_name()) for m in mesh.get_editor_property('materials')]}, {bodies.get_lod_count(mesh) if bodies else 1} levels, {[bodies.get_num_verts(mesh, i) for i in range(bodies.get_lod_count(mesh))] if bodies else 0} points, {mesh.get_bounds().box_extent}")


# ---------------------------------------------------------------------------------------------------------------
# Materials: a few written nodes each, so the whole look can be read here.

class Paint:
    def __init__(self, name, usage=()):
        path = f"/Game/Art/Materials/{name}"
        self.material = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(name, "/Game/Art/Materials", unreal.Material, unreal.MaterialFactoryNew())
        EDIT.delete_all_material_expressions(self.material)
        for use in usage:
            EDIT.set_material_usage(self.material, use)
        self.row = 0

    def node(self, kind, **values):
        self.row += 1
        made = EDIT.create_material_expression(self.material, kind, -900, self.row * 120)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def colour(self, name, r, g, b):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1))

    def picture(self, name, asset):
        return self.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=unreal.load_asset(f"/Game/Art/Textures/{asset}"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    def weather(self, name):
        return self.node(unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset("/Game/Rendering/Atmosphere/MPC_World"), parameter_name=name)

    def code(self, text, size, **inputs):
        made = self.node(unreal.MaterialExpressionCustom, code=text, output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{size}"))
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        for name, source in inputs.items():
            source, out = source if isinstance(source, tuple) else (source, "")
            if not EDIT.connect_material_expressions(source, out, made, name):
                raise RuntimeError(f"{self.material.get_name()}: {name} would not connect")
        return made

    def part(self, source, mask):
        made = self.node(unreal.MaterialExpressionComponentMask, r="r" in mask, g="g" in mask, b="b" in mask, a="a" in mask)
        EDIT.connect_material_expressions(source, "", made, "")
        return made

    def out(self, source, name, pin=""):
        if not EDIT.connect_material_property(source, pin, getattr(unreal.MaterialProperty, "MP_" + name)):
            raise RuntimeError(f"{self.material.get_name()}: {name} would not connect")

    def done(self):
        EDIT.recompile_material(self.material)
        ASSETS.save_loaded_asset(self.material, False)
        unreal.log(f"ART {self.material.get_name()} built")


INSTANCED = (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,)
FIXED = "float3 P = WSDemote(GetWorldPosition(Parameters)); float3 N = normalize(Parameters.TangentToWorld[2]);\n"


def plant(name, picture, sway):
    m = Paint(name, INSTANCED)
    m.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.material.set_editor_property("two_sided", True)
    m.material.set_editor_property("opacity_mask_clip_value", 0.36)
    sheet = m.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Sheet", texture=unreal.load_asset(f"/Game/Art/Textures/{picture}"))
    light = m.node(unreal.MaterialExpressionVertexColor)
    chance = m.node(unreal.MaterialExpressionPerInstanceRandom)
    # Light reaches the outside of a crown; inside goes cool and dim, never black. No two plants quite the same green.
    colour = m.code("float3 Shade = lerp(float3(0.36, 0.45, 0.50), float3(1.04, 1.02, 0.94), saturate(Light.r));\n"
                    "float3 Own = lerp(float3(0.86, 0.96, 0.94), float3(1.10, 1.04, 0.90), frac(Chance * 7.31)) * lerp(0.88, 1.12, Light.b);\n"
                    "float3 C = Sheet * Shade * Own * Tint.rgb * lerp(1.0, 0.72, Wet);\n"
                    "return lerp(C, float3(0.72, 0.76, 0.82), saturate(Snow * (Light.r * 1.6 - 0.5)));", 3,
                    Sheet=(sheet, "RGB"), Light=light, Chance=chance, Tint=m.colour("Tint", 1, 1, 1), Wet=m.weather("Wetness"), Snow=m.weather("SnowAmount"))
    m.out(colour, "BASE_COLOR")
    m.out(m.code("return C * Through;", 3, C=colour, Through=m.scalar("Through", 0.20)), "SUBSURFACE_COLOR")
    m.out(sheet, "OPACITY_MASK", "A")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.92), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.12), "SPECULAR")
    # A card's two faces are lit alike, by the crown's own roundness: the turn the engine makes for a back face is undone.
    m.out(m.code("return float3(0, 0, Side);", 3, Side=m.node(unreal.MaterialExpressionTwoSidedSign)), "NORMAL")
    if sway:
        place = m.node(unreal.MaterialExpressionWorldPosition)
        middle = m.node(unreal.MaterialExpressionTransformPosition, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
        EDIT.connect_material_expressions(m.node(unreal.MaterialExpressionConstant3Vector), "", middle, "")
        blow = m.code("float2 Way = normalize(Wind.xy + 0.001); float T = Time;\n"
                      "float Phase = dot(P.xy, float2(0.0013, 0.0017)) + Chance * 6.28;\n"
                      "float Slow = sin(T * 0.9 + Phase) * 0.6 + sin(T * 1.7 + Phase * 1.9) * 0.4;\n"
                      "float Quick = sin(T * 4.3 + P.z * 0.021 + Phase * 5.0);\n"
                      "float Far = saturate((distance(P, Eye) - Near * 0.72) / (Near * 0.28));\n"
                      "float3 Move = float3(Way * (0.55 + Slow) + float2(-Way.y, Way.x) * Quick * 0.22, 0.0) * Light.g * Reach * (0.35 + Hard);\n"
                      "return Move + (Near > 0.0 ? (Middle - P) * Far : float3(0, 0, 0));", 3,
                      P=place, Light=light, Chance=chance, Time=m.node(unreal.MaterialExpressionTime), Wind=m.weather("WindDir"), Hard=m.weather("WindStrength"), Reach=m.scalar("Reach", 9.0),
                      Near=m.scalar("Near", 0.0), Eye=m.node(unreal.MaterialExpressionCameraPositionWS), Middle=middle)
        m.out(blow, "WORLD_POSITION_OFFSET")
    m.done()


def stone():
    m = Paint("M_Stone", INSTANCED)
    colour = m.code(FIXED +
        "float3 A = pow(abs(N), 4.0); A /= A.x + A.y + A.z;\n"
        "float3 C = Texture2DSample(Map, MapSampler, P.yz / Tile).rgb * A.x + Texture2DSample(Map, MapSampler, P.xz / Tile).rgb * A.y + Texture2DSample(Map, MapSampler, P.xy / Tile).rgb * A.z;\n"
        "C *= lerp(float3(0.50, 0.53, 0.58), float3(1.0, 1.0, 1.0), saturate(Light.r));\n"
        "C *= lerp(0.74, 1.30, saturate(Light.b)) * Tint.rgb;\n"
        "C = lerp(C, C * float3(0.80, 0.92, 0.62) * 1.05, saturate(N.z * 1.6 - 0.75) * 0.55);\n"
        "C *= lerp(1.0, 0.60, Wet);\n"
        "return lerp(C, float3(0.78, 0.82, 0.88), saturate(Snow * (N.z * 2.4 - 0.6)));", 3,
        Map=m.picture("Map", "T_Rock"), Light=m.node(unreal.MaterialExpressionVertexColor), Tile=m.scalar("Tile", 260.0), Tint=m.colour("Tint", 1, 1, 1),
        Wet=m.weather("Wetness"), Snow=m.weather("SnowAmount"))
    m.out(colour, "BASE_COLOR")
    m.out(m.code("return lerp(0.90, 0.45, Wet);", 1, Wet=m.weather("Wetness")), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.22), "SPECULAR")
    m.done()


# Bare rock, laid in tall strokes: the same on the mountainsides and on the crags that stand out of them.
CLIFF = """
float2 Side = abs(N.x) > abs(N.y) ? P.yz : P.xz;
float4 Face = Texture2DSample(Cliff, CliffSampler, Side / float2(1500.0, 2100.0));
float4 Face2 = Texture2DSample(Cliff, CliffSampler, Side / float2(5200.0, 7400.0) + 0.23);
float3 Stone = lerp(Face.rgb, Face2.rgb, 0.45) * lerp(0.60, 1.22, Face2.a);
float Bed = 0.5 + 0.5 * sin(P.z / 210.0 + Face2.a * 5.0 + P.x * 0.0004);
Stone *= lerp(0.84, 1.08, smoothstep(0.35, 0.65, Bed));
"""

GROUND = FIXED + CLIFF + """
// Where: how far to the road and the creek, in metres, and how wooded. Painted by the game from the valley's own shape,
// or, on the ride maps, a straight road along one line.
float4 Where = Texture2DSampleLevel(Splat, SplatSampler, (P.xy - Area.xy) / Area.zw, 0);
float Road = lerp(Where.r * 16.0, abs(P.x - Strip.x) / 100.0, Strip.y);
float Creek = lerp(Where.g * 24.0, 24.0, Strip.y);
float Wood = lerp(Where.b, 0.12, Strip.y);
float Yard = lerp(Where.a, 0.0, Strip.y);
float2 U = P.xy / 420.0;
float2 Turned = float2(U.x * 0.80 - U.y * 0.60, U.x * 0.60 + U.y * 0.80) * 0.31;
float Broad = Texture2DSample(Dry, DrySampler, U * 0.031 + 0.37).a;
float Mid = Texture2DSample(Dry, DrySampler, U * 0.173 + 0.11).a;

float4 Green = Texture2DSample(Grass, GrassSampler, U);
float4 Straw = Texture2DSample(Dry, DrySampler, Turned * 2.3);
float DryHere = smoothstep(0.30, 0.70, Broad * 0.7 + Mid * 0.3 + (Straw.a - 0.5) * 0.35 - Moist * 0.2);
float4 Land = lerp(Green, Straw, DryHere);

float4 Under = Texture2DSample(Forest, ForestSampler, U * 0.8);
Land = lerp(Land, Under, smoothstep(0.35, 0.75, Wood + (Under.a - 0.5) * 0.4));

// Beaten earth: two wheel ruts with a grassy crown between, ragged at the edge.
float4 Bare = Texture2DSample(Dirt, DirtSampler, U * 0.62);
float Ragged = (Bare.a - 0.5) * 1.1 + (Mid - 0.5) * 1.6;
float OnRoad = 1.0 - smoothstep(1.35, 2.05, Road + Ragged * 0.55);
float Crown = (1.0 - smoothstep(0.10, 0.42, Road + (Green.a - 0.5) * 0.5)) * (1.0 - Yard);
float Rut = exp(-pow((Road - 0.78) / 0.24, 2.0)) * (1.0 - Yard);
float Worn = saturate(max(OnRoad * (1.0 - Crown * 0.65), Yard * smoothstep(0.16, 0.46, Yard + Ragged * 0.22)));
Bare.rgb *= lerp(1.0, 0.80, Rut) * lerp(0.90, 1.10, Broad);
Land = lerp(Land, Bare, Worn);

float4 Shore = Texture2DSample(Bank, BankSampler, U * 0.7);
float Wet1 = 1.0 - smoothstep(6.4, 9.6, Creek + (Shore.a - 0.5) * 2.4);
Shore.rgb *= lerp(0.55, 1.0, smoothstep(5.8, 7.6, Creek));
Land = lerp(Land, Shore, Wet1 * (1.0 - Worn));

// Rock where it is steep, laid in tall strokes, with turf holding on the ledges.
float Steep = 1.0 - N.z;
float Rocky = smoothstep(0.17, 0.33, Steep + (Face2.a - 0.5) * 0.16 + (Face.a - 0.5) * 0.10);
float3 C = lerp(Land.rgb, Stone, Rocky);

// Broad washes of warm and cool, so no hillside is one colour.
C *= lerp(float3(0.84, 0.92, 0.98), float3(1.04, 1.00, 0.93), smoothstep(0.25, 0.75, Broad));
C *= lerp(1.0, 0.62, Moist);
C = lerp(C, float3(0.80, 0.84, 0.90), saturate(Snow * (N.z * 2.2 - 0.7 + (Land.a - 0.5) * 0.6)));
return float4(C, Worn);
"""


def painted():
    """People, horses and props: their own painted texture, matt, a little darker when wet."""
    m = Paint("M_Painted", INSTANCED + (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH,))
    sheet = m.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Paint", texture=unreal.load_asset("/Game/Art/Textures/T_Rock"))
    m.out(m.code("C = lerp(dot(C, float3(0.30, 0.59, 0.11)), C, 0.78) * 0.94;  // The film response adds richness of its own.\n"
                 "return C * lerp(1.0, 0.72, Wet) * Tint.rgb;", 3, C=(sheet, "RGB"), Wet=m.weather("Wetness"), Tint=m.colour("Tint", 1, 1, 1)), "BASE_COLOR")
    m.out(m.code("return lerp(0.86, 0.50, Wet);", 1, Wet=m.weather("Wetness")), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.22), "SPECULAR")
    m.done()


def surface():
    """Buildings: a texture that repeats, shaded by the light painted into the mesh. Damp and dust gather low down."""
    m = Paint("M_Surface", INSTANCED)
    sheet = m.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Paint", texture=unreal.load_asset("/Game/Art/Textures/T_Planks"))
    colour = m.code("float3 C = Sheet * lerp(float3(0.42, 0.46, 0.54), float3(1.06, 1.02, 0.96), saturate(Light.r)) * lerp(0.80, 1.20, Light.b) * Tint.rgb;\n"
                    "float3 N = normalize(Parameters.TangentToWorld[2]);\n"
                    "C *= lerp(1.0, 0.66, Wet);\n"
                    "return lerp(C, float3(0.80, 0.84, 0.90), saturate(Snow * (N.z * 2.4 - 0.8)));", 3,
                    Sheet=(sheet, "RGB"), Light=m.node(unreal.MaterialExpressionVertexColor), Tint=m.colour("Tint", 1, 1, 1), Wet=m.weather("Wetness"), Snow=m.weather("SnowAmount"))
    m.out(colour, "BASE_COLOR")
    m.out(m.code("return lerp(0.88, 0.48, Wet);", 1, Wet=m.weather("Wetness")), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.18), "SPECULAR")
    m.done()


def flame():
    """Fire in layers, as it is painted: a pale heart, gold, then deep orange at the ragged tips. Only the Fire System uses it."""
    m = Paint("M_Flame")
    m.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.material.set_editor_property("two_sided", True)
    burn = m.code(
        "float T = Time; float H = UV.y;\n"
        "float A = Texture2DSample(Map, MapSampler, float2(UV.x * 0.5 + Own * 3.1, H * 0.42 - T * 0.62 + Own)).a;\n"
        "float B = Texture2DSample(Map, MapSampler, float2(UV.x * 1.0 - Own, H * 0.80 - T * 0.95)).a;\n"
        "float Lick = A * 0.6 + B * 0.4;\n"
        "float Face = saturate(abs(dot(normalize(Parameters.TangentToWorld[2]), Parameters.CameraVector)));\n"
        "float Body = Face * 0.9 + (1.0 - H) * 0.55 + (Lick - 0.5) * 1.5 - H * 0.35;\n"
        "float3 C = lerp(float3(0.95, 0.16, 0.02), float3(1.0, 0.42, 0.06), smoothstep(0.30, 0.62, Body));\n"
        "C = lerp(C, float3(1.0, 0.80, 0.42), smoothstep(0.72, 1.12, Body));\n"
        "return float4(C * Glow, Body - 0.02);", 4,
        UV=m.node(unreal.MaterialExpressionTextureCoordinate), Time=m.node(unreal.MaterialExpressionTime), Map=m.picture("Map", "T_Cliff"), Own=m.scalar("Own", 0.0), Glow=m.scalar("Glow", 1.0))
    m.out(m.part(burn, "rgb"), "EMISSIVE_COLOR")
    m.out(m.part(burn, "a"), "OPACITY_MASK")
    m.done()


def smoke():
    """A soft dark billow on a card that faces the eye, lit from below by the fire it comes from. For the Fire System."""
    m = Paint("M_Smoke")
    m.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.material.set_editor_property("two_sided", True)
    m.material.set_editor_property("use_translucency_vertex_fog", False)  # Else the night's blue haze shows as a stain on the wall.
    billow = m.code(
        "float2 P = UV * 2.0 - 1.0; float T = Time * 0.05;\n"
        "float A = Texture2DSample(Map, MapSampler, UV * 0.55 + float2(Own * 2.7, Own + T)).a;\n"
        "float B = Texture2DSample(Map, MapSampler, UV * 1.3 + float2(-Own, T * 1.6)).a;\n"
        "float Cloud = A * 0.65 + B * 0.35;\n"
        "float Edge = saturate(1.0 - dot(P, P) - (Cloud - 0.38) * 2.2);\n"
        "float Thick = smoothstep(0.0, 0.9, Edge) * lerp(0.6, 1.0, Cloud) * Fade;\n"
        "float3 C = lerp(float3(0.0034, 0.0030, 0.0028), float3(0.040, 0.014, 0.005), saturate(Lit * (0.35 + 0.65 * UV.y)) * Cloud);\n"
        "return float4(C, Thick);", 4,
        UV=m.node(unreal.MaterialExpressionTextureCoordinate), Time=m.node(unreal.MaterialExpressionTime), Map=m.picture("Map", "T_Cliff"),
        Own=m.scalar("Own", 0.0), Fade=m.scalar("Fade", 1.0), Lit=m.scalar("Lit", 0.0))
    m.out(m.part(billow, "rgb"), "EMISSIVE_COLOR")
    m.out(m.part(billow, "a"), "OPACITY")
    m.done()


def crag():
    m = Paint("M_Crag", INSTANCED)
    colour = m.code(FIXED + CLIFF +
        "Stone *= lerp(0.72, 1.12, saturate(Light.b)) * lerp(0.80, 1.0, saturate(Light.r));\n"
        "Stone = lerp(Stone, Stone * float3(0.78, 0.88, 0.62), saturate(N.z * 2.0 - 1.1) * 0.7) * lerp(1.0, 0.62, Wet);\n"
        "return lerp(Stone, float3(0.80, 0.84, 0.90), saturate(Snow * (N.z * 2.2 - 0.7)));", 3,
        Cliff=m.picture("Cliff", "T_Cliff"), Light=m.node(unreal.MaterialExpressionVertexColor), Wet=m.weather("Wetness"), Snow=m.weather("SnowAmount"))
    m.out(colour, "BASE_COLOR")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.92), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.15), "SPECULAR")
    m.done()


def ground():
    m = Paint("M_Valley")
    area = m.node(unreal.MaterialExpressionVectorParameter, parameter_name="Area", default_value=unreal.LinearColor(-80000, -57600, 172800, 153600))
    whole = m.node(unreal.MaterialExpressionAppendVector)
    EDIT.connect_material_expressions(area, "", whole, "A")
    EDIT.connect_material_expressions(area, "A", whole, "B")
    splat = m.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Splat", texture=unreal.load_asset("/Engine/EngineResources/Black"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    maps = {k: m.picture(k, v) for k, v in dict(Grass="T_Grass", Dry="T_DryGrass", Dirt="T_Dirt", Forest="T_Forest", Bank="T_Bank", Cliff="T_Cliff").items()}
    colour = m.code(GROUND, 4, Splat=splat, Area=whole, Strip=m.colour("Strip", 0, 0, 0), Moist=m.weather("Wetness"), Snow=m.weather("SnowAmount"), **maps)
    m.out(m.part(colour, "rgb"), "BASE_COLOR")
    m.out(m.code("return lerp(0.94, 0.50, Moist * lerp(0.5, 1.0, C.a));", 1, C=colour, Moist=m.weather("Wetness")), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.15), "SPECULAR")
    m.done()


def water():
    m = Paint("M_Water")
    uv = m.node(unreal.MaterialExpressionTextureCoordinate)
    colour = m.code(
        "float3 P = WSDemote(GetWorldPosition(Parameters)); float T = Time;\n"
        "float Edge = saturate(min(UV.x, 1.0 - UV.x) * 2.0 + Still);\n"
        "float2 A = P.xy / 620.0; float2 Flow = lerp(float2(0.0, 0.0), float2(0.02, 0.013), 1.0 - Still);\n"
        "float S1 = Texture2DSample(Map, MapSampler, A * float2(1.0, 0.55) + Flow * T).a;\n"
        "float S2 = Texture2DSample(Map, MapSampler, A.yx * float2(0.62, 1.1) - Flow.yx * T * 0.8 + 0.4).a;\n"
        "float Stroke = smoothstep(0.52, 0.80, S1 * 0.55 + S2 * 0.55);\n"
        "float3 Deep = float3(0.030, 0.062, 0.070); float3 Shallow = float3(0.115, 0.125, 0.088);\n"
        "float3 C = lerp(Shallow, Deep, smoothstep(0.10, 0.62, Edge + (S2 - 0.5) * 0.25));\n"
        "return C + Stroke * float3(0.045, 0.062, 0.066);", 3,
        UV=uv, Time=m.node(unreal.MaterialExpressionTime), Map=m.picture("Map", "T_Cliff"), Still=m.scalar("Still", 0.0))
    m.out(colour, "BASE_COLOR")
    ripple = m.code(
        "float3 P = WSDemote(GetWorldPosition(Parameters)); float T = Time;\n"
        "float2 A = P.xy / 300.0; float2 F = float2(0.05, 0.03) * T;\n"
        "float2 G = float2(Texture2DSample(Map, MapSampler, A + F).a - Texture2DSample(Map, MapSampler, A + F + float2(0.02, 0)).a,\n"
        "                  Texture2DSample(Map, MapSampler, A - F.yx).a - Texture2DSample(Map, MapSampler, A - F.yx + float2(0, 0.02)).a);\n"
        "return normalize(float3(G * 0.9, 1.0));", 3, Time=m.node(unreal.MaterialExpressionTime), Map=m.picture("Map", "T_Cliff"))
    m.out(ripple, "NORMAL")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.16), "ROUGHNESS")
    m.out(m.node(unreal.MaterialExpressionConstant, r=0.55), "SPECULAR")
    m.done()


ONLY = os.environ.get("TNWK_ART", "textures materials meshes figures")
if "textures" in ONLY:
    textures()
if "materials" in ONLY:
    for name, make in (("M_Plant", lambda: plant("M_Plant", "T_Plants", True)), ("M_FarTree", lambda: plant("M_FarTree", "T_FarTrees", False)), ("M_Painted", painted), ("M_Surface", surface), ("M_Flame", flame), ("M_Smoke", smoke),
                       ("M_Stone", stone), ("M_Crag", crag), ("M_Valley", ground), ("M_Water", water)):
        if not kept(f"/Game/Art/Materials/{name}"):
            make()
if "meshes" in ONLY:
    meshes()
if "figures" in ONLY:
    figures()
unreal.log("ART all done")
