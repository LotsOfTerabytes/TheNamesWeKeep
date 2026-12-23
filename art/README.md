# How the art is made

The plan is `docs/ART_OVERHAUL_PLAN.md`; the look is painterly (`AGENTS.md` D-ART-01). Everything here is built by scripts in Blender 5.2 (`Saved/Tools/blender/blender.exe -b --factory-startup -P art/blender/<script>.py -- [names]`).

| File | What it does |
|---|---|
| `SOURCES.md`, `fetch.js` | The public-domain scans used as raw material, and their download |
| `blender/paint.py` | The paint filter, palettes, saving textures |
| `blender/ground.py` | Tiling ground, rock, bark and board textures |
| `blender/leaves.py`, `nature.py`, `far.py` | Plants, rocks and distant trees |
| `blender/sculpt.py` | Sculpting by formula: blended shapes to a skinned, painted mesh |
| `blender/people.py`, `horse.py` | The cast and the horses |
| `blender/look.py` | Turnaround pictures of a finished figure |
| `blender/buildings.py`, `props.py`, `look_buildings.py` | Mercy, Riggs and the valley's buildings and things, and pictures of them |
| `blender/county.py` | The county seat's street, its two office interiors, the rented cottage, and their paints (`T_PaintGrey`, `T_PaintDark`, `T_Plaster`, `T_Office`) |
| `blender/press.py` | The hand press, whole and in parts, and office and press-room furniture (`T_PropsC`, `T_PropsD`) |
| `blender/look_county.py` | Pictures of what those two made, to `Saved/Art/look-county/` |
| `blender/rail.py` | The rail corridor: track, engine, tender, cars, switch, signal, gate, shed. Couplers end at half a vehicle's length; wheels stand on z 30, the top of `SM_Track`'s rails |
| `blender/rooms.py` | Courtroom, cell, receiver's and clerk's rooms, print shop, and the 1910 paints |
| `blender/homes.py` | Workers' and Lark Siding's houses, the freight office, the sawmill, and `SM_ReadingRoomDone`, a skin over the reading room |
| `blender/things.py` | Lumber, sawhorses and rafters for the yard; furniture, freight and table things for the later chapters (paused, see below) |
| `blender/look_rail.py`, `look_rooms.py` | Pictures of those, to `Saved/Art/look-rail/` and `look-rooms/` |
| `unreal/import_art.py` | Brings it all into `/Game/Art` |

## Hand-over to Unreal

Output goes to `Saved/Art/out/` (not in Git): textures as `T_<Name>.png`, static meshes as `meshes/SM_<Name>_LOD0.fbx` to `_LOD2.fbx`, skinned figures as `figures/SK_<Name>.fbx`.

Each script lists what it makes in `manifest/<topic>.json`:

```json
[ { "mesh": "SM_Table", "kind": "static", "surface": "painted", "texture": "T_Mercy", "origin": "floor, middle", "size": [180, 80, 76] },
  { "mesh": "SK_Amos", "kind": "skinned", "surface": "painted", "texture": "T_Amos" } ]
```

- `surface: "painted"`: the mesh has its own place on a painted texture. Light and wear are in the paint.
- `surface: "tiled"`: UV0 repeats a tiling texture such as `T_Planks`, 1 UV unit to a repeat. Vertex colour named `Light`: R is light reaching the point (0 to 1), B the piece's own shade (0.5 is neutral).
- `parts` (on `SM_PressWhole`): where each loose piece sits, from the origin of the first, in Unreal's axes with no turn.
- Units are centimetres, z up, x forward. Unreal turns y over: a thing on the figure's left has positive y in Blender.

## People still to be approved

Every person's look is a proposal until the owner approves it. Faces, colouring and any clothes `docs/VISUAL_REQUIREMENTS.html` doesn't state are new details. `blender/people.py` marks what the document does state with `*`; `manifest/people.json` has the height scale to use for each.

| Figures (`/Game/Art/Figures/SK_<name>`) | Told apart by |
|---|---|
| Bertha | Solid build, widow black, full bleached apron, red forearms, grey low knot, mourning brooch |
| Worker, WorkerB, WorkerWoman | Blue overalls and soft cap; watch cap and canvas jacket; tied head cloth, man's coat over a skirt |
| Hired | Long blue-black coat with gilt buttons, tall black hat, holster |
| Greta, Anders | Kerchief under the chin, shawl, sacking apron; field straw hat, long fair beard, braces |
| Moody, Tanner, Crane | Green eyeshade and sleeve guards; heavy heather frock coat; small, bald, pale grey |
| Walt, Ida, Lucy | Field coat over overalls; deep sunbonnet and shawl; pinafore and plait |
| Judge, Prosecutor | Black robe and white beard; narrow dark frock coat, hatless |
| Courier, Apprentice | Pale hat, short jacket, satchel; pressman's paper hat, inky apron |
| AmosPrison | Plain drab, no hat or belt, thinner and greyer, the burn on his right forearm |
| Nell1910, Rosa1910, Tom1910, June1910, Nathan1910, Archie1910, Silas1910, Bertha1910 | The same recipes as in 1903 (`later()` in `people.py`), older, in new clothes |

**Made and imported:** Bertha, Worker, WorkerB, WorkerWoman, Hired, Nell1910, Greta, Anders, Moody, Tanner, Crane, Walt, Ida, Lucy. **Paused, 22 December 2026, with recipes written and heads tried but no figure made:** Judge, Prosecutor, Courier, Apprentice, AmosPrison and the other seven of 1910. They join `manifest/people.json` when they are made; their height scales wait in `SCALES` in `blender/look.py`.

Two things to decide: Silas1910 is the courier he may have become (satchel, plain hat); the other ending, Amos's coat worn to rags, is not made. The Haddons, the workers, the apprentice and the courier have no described looks anywhere, so theirs are invented from nothing.

Figures from Bertha on are painted with `fine` faces: whiter eyes with a clear rim and lashes, fuller brows, a shaded mouth. The first twenty are as they were.

## Paused, 22 December 2026

The later chapters' art waits while the existing missions are polished. The look of everything from `rail.py`, `rooms.py`, `homes.py` and `things.py` is a proposal for the owner to approve.

- **Made, seen and imported:** everything in `rail.py`, `rooms.py` and `homes.py`; `SM_LumberStack`, `SM_Sawhorse` and `SM_RafterPile`.
- **Made, not imported:** the rest of `things.py`. Before importing it: cloth on `SM_WashLine`, `SM_SheetHung` and `SM_WagonCanvas` shows as patchwork (each face takes its own spot on the picture page; lay it whole instead); `SM_Cot`'s pillow is lumpy and too white; `SM_WindowSash`'s glints are too yellow; the boards show through the cloth's edge on `SM_Bier`; `SM_SewingBox`'s lid is mended in the script but not built. Sheets F and G have not been looked at closely.
