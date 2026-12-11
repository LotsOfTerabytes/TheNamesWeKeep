# World streaming, time of day, weather and seasons: plan and architecture

**Status:** v2, 10 December 2026. The five [decisions](#decisions-confirmed-9-december-2026-platform-revised-10-december-2026) were confirmed by the project owner on 9 December 2026; the platform and frame-rate decisions were revised on 10 December 2026 to Windows PC only, with the reference laptop as the minimum machine. The engine gate and the open questions at the end are still open.
**Scope:** Requirement 3 of the early architecture list: a streaming world with time of day, weather and seasons.
**Inputs:** [STORY_BIBLE.md](STORY_BIBLE.md) (missions, date windows, outcomes), [VISUAL_REQUIREMENTS.html](VISUAL_REQUIREMENTS.html) (colour script, light rules, places), [../DESIGN.md](../DESIGN.md) (interface tokens), `docs/MAP_DESIGN.html` (places and ride times), `world-state/` (story calendar, world-object variants).
**Depends on:** the world-state system (requirement 1, `world-state/`). This document only *consumes* story facts, outcomes and the calendar; that system owns their schema.

---

## Summary

Build one persistent valley on Unreal Engine 5.8.x World Partition, and never make a second copy of it. Every change to Mercy, from raw pine in spring to the 1910 cooperative, is a **span layer**: a set of actors that exists between two mission IDs, optionally gated by an outcome. A single **World State Director** turns the story state into the set of active layers, and applies changes only when the player can't see them happen.

The game is **Windows PC only, and it must run on a laptop.** The minimum machine is the owner's Dell Latitude 5540 with Intel Iris Xe integrated graphics, at 30 fps with 1080p output rendered at 720p and upscaled with XeSS. Everything is designed there first. Integrated graphics rule out Nanite, hardware ray tracing and full Lumen on the minimum machine, so the laptop path uses authored LODs, cascaded shadow maps and Lumen's low-end Irradiance Fields mode (or a distance-field fallback). Discrete-GPU PCs get a High preset with full Lumen, Nanite and MegaLights at a 60 fps target. **Higher presets add detail; they never change the look.**

All light comes from one **Atmosphere Director** that combines a real solar model, the story calendar, a season profile and a weather state, on every preset. The colour script is enforced by automated **look-cam captures** on the laptop preset. Only one authored override is allowed: the 1891 memory.

Fire, smoke, rain and snow are systems with gameplay state, not set dressing. A **Flash Governor** in the renderer limits flashing to broadcast photosensitivity thresholds.

The first deliverable is Mercy's yard switching at runtime between P01 (spring, late afternoon, unfinished) and C4_04 (early autumn, rain, aftermath), lit to match those two colour-script tiles, at 30 fps on the reference laptop. Before that, M0 runs an **engine gate**: a benchmark scene must hold 30 fps on the laptop, or the engine choice goes back to the owner.

---

## Findings that shaped this design

| Finding | What it means here | Source |
|---|---|---|
| Unreal Engine 5.8 shipped in June 2026 and is the last planned major UE5 release; Epic reserves the option of a 5.9. Patches 5.8.1 to 5.8.4 are out. | Lock the project to 5.8.x and take only patch releases. | [UE 5.8 announcement](https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available), [5.8 release thread](https://forums.unrealengine.com/t/unreal-engine-5-8-released/2729274) |
| UE6 early access is targeted for the end of 2027, full release around mid-2029. Coverage of Unreal Fest 2026 reports a Verse-centred model and a future deprecation of Blueprints. | Write systems in C++ with data assets; keep Blueprint to thin glue so a later UE6 move is a port, not a rewrite. Don't plan to ship on UE6. | [Lowyat](https://www.lowyat.net/2026/396170/unreal-engine-6-early-access-release-end-2027-full-release-by-mid-2029/), [Overclock3D](https://overclock3d.net/news/software/unreal-engine-6-gets-2027-early-access-launch-with-full-release-by-mid-2029/), [Automaton](https://automaton-media.com/articles/newsjp/20260618-450312/) |
| Community reports on Epic's forums say Nanite doesn't run on Iris Xe; no official Epic statement was found either way. | Nanite and virtual shadow maps are off on the laptop. Every mesh ships with authored LODs and HLOD. Nanite, virtual shadow maps and MegaLights are High-preset extras, and nothing in the look may depend on them. | [Nanite on Iris Xe thread](https://forums.unrealengine.com/t/does-intels-iris-xe-support-nanite-full-specs-in-text-body/522321), [Nanite for Intel graphics](https://forums.unrealengine.com/t/nanite-for-intel-graphics/271179) |
| Epic's current Lumen guide: the Medium global-illumination level uses **Lumen Irradiance Fields** (an irradiance final gather), "faster but lower quality" GI aimed at 60 fps on low-end PCs and Switch 2. Where it isn't supported, Medium falls back to screen-space AO plus distance-field AO; Low uses only an unshadowed sky light. Older versions of the guide say Low and Medium disable Lumen entirely. High targets 60 fps on consoles, Epic 30 fps. | The laptop's GI candidate is Irradiance Fields, with distance-field AO plus screen-space AO as the fallback. Both are benchmarked on the reference laptop in M0. Full Lumen is the High preset. | [Lumen performance guide](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine) |
| PC Gamer reports that UE 5.8 adds "Lumen Lite", a scalability setting aimed at ray-traced GI on Switch 2 and handheld PCs. | Evaluate Lumen Lite beside Irradiance Fields in the M0 benchmark. | [PC Gamer on Lumen Lite](https://www.pcgamer.com/hardware/my-quick-test-of-lumen-lite-shows-that-its-probably-good-news-for-ray-traced-gaming-on-handheld-pcs-but-i-suspect-that-it-will-be-used-everywhere-because-of-the-pressure-developers-are-now-under/) |
| Intel publishes a UE5 optimization guide that covers integrated-graphics issues, and its Xe-LP (Iris Xe) guide says DirectX 12 and Vulkan perform better than DirectX 11 on that hardware. | DirectX 12 only. Intel's guide is required reading for the rendering engineer before M0. | [Intel UE5 optimization guide, chapter 2](https://www.intel.com/content/www/us/en/developer/articles/technical/unreal-engine-optimization-chapter-2.html), [Intel Xe-LP developer guide](https://www.intel.com/content/www/us/en/developer/articles/guide/lp-api-developer-optimization-guide.html) |
| Intel says XeSS runs on Iris Xe through the DP4a instruction, and has shown a Core i7-1370P (the reference laptop's chip) running XeSS at 1080p in Balanced and Performance modes. Intel's XeSS plugin 3.1 supports UE 5.8. Older Gen11 and Gen9 Intel graphics lack DP4a, so XeSS doesn't run there. | Upscaling: XeSS on the laptop, Unreal's TSR where XeSS isn't available. | [Intel XeSS support article](https://www.intel.com/content/www/us/en/support/articles/000090040.html), [XeSS for developers](https://www.intel.com/content/www/us/en/developer/topic-technology/gamedev/xess.html), [PC Games Hardware on plugin 3.1](https://www.pcgameshardware.de/Grafikkarten-Grafikkarte-97980/News/XeSS-Plugin-3-1-Unreal-Engine-5-8-Support-1550221/), [PC Gamer on compatibility](https://www.pcgamer.com/intel-xess-compatibility-nvidia-amd) |
| Unity 6 can blend baked Adaptive Probe Volume "lighting scenarios" at runtime to change time of day, if probe positions stay fixed between bakes; Unity warns of some runtime overhead on lower-end platforms. | The prepared alternative if Unreal fails the engine gate: a laptop-first engine with baked, blendable time-of-day GI. | [Unity: changing lighting at runtime](https://docs.unity3d.com/Manual/urp/probevolumes-understand-changing-lighting-at-runtime.html), [Unity 6 GI blog](https://unity.com/blog/engine-platform/new-ways-of-applying-global-illumination-in-unity-6) |
| Data Layer runtime state is set through `UDataLayerManager::SetDataLayerRuntimeState` (the older `UDataLayerSubsystem` is deprecated). Standard runtime layers must be changed on the server and replicate to clients. | The World State Director runs with server authority even in single-player, so the same code works if co-op is ever added. | [SetDataLayerRuntimeState](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UDataLayerManager/SetDataLayerRuntimeState), [Data Layers guide](https://dev.epicgames.com/documentation/unreal-engine/world-partition-data-layers-in-unreal-engine) |
| A public bug report (UE-294749) describes Data Layer behaviour differing between editor and runtime. | Test layer switching in packaged builds from the first milestone, not only in the editor. | [UE-294749](https://issues.unrealengine.com/issue/UE-294749) |
| MegaLights is production-ready in 5.8. 5.8's Mesh Terrain is integrated with World Partition with distance-based streaming; Fog Screen Space Scattering is experimental. | MegaLights is High-only; the laptop lights Mercy with few shadowed lamps. Evaluate Mesh Terrain in M0 against the laptop budget. Don't depend on experimental fog features. | [UE 5.8 release notes](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-8-release-notes), [UE 5.8 announcement](https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available) |
| Rockstar presented its RDR2 atmosphere at SIGGRAPH 2019 as "a complete and integrated solution" (Fabian Bauer, Advances in Real-Time Rendering). | Sky, clouds, fog and light are one system with shared inputs. That is the Atmosphere Director's job, on every preset. | [Advances 2019 course page](https://advances.realtimerendering.com/s2019/index.htm) |
| Photosensitivity (ITU-R BT.1702, used by WCAG 2.3.1): a general flash is a luminance change of 20 cd/m² or more where the darker image is below 160 cd/m²; saturated red transitions count regardless of luminance; no more than three flashes in any one second; the flashing area limit is 25% of any 10° visual field (341×256 px at 1024×768, about 640×360 px at 1080p). BT.1702 is at revision 3 (2023), with HDR provisions. | Sets the Flash Governor's thresholds and the offline test. The ember colour (#F0702A, red share 0.61) stays below WCAG 2.2's saturated-red ratio of 0.8. | [ITU-R BT.1702-3](https://www.itu.int/dms_pubrec/itu-r/rec/bt/R-REC-BT.1702-3-202311-I!!PDF-E.pdf), [WCAG 2.2 Understanding 2.3.1](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html) |

---

## Decisions (confirmed 9 December 2026, platform revised 10 December 2026)

These are settled. Changing one means revisiting the presets, budgets, milestones and risks below.

1. **Engine:** Unreal Engine 5.8.x, locked; patch releases only. Systems in C++ with data assets; Blueprint only as glue.
   **Engine gate (proposed 10 December 2026):** M0's benchmark scene must hold the laptop budget below. If neither laptop GI path fits, the engine choice goes back to the owner, with Unity 6 (URP with blended Adaptive Probe Volume scenarios) as the prepared alternative.
2. **Platform (revised 10 December 2026):** Windows 10 and 11, 64-bit, DirectX 12, PC only; no consoles. The minimum machine is the owner's reference laptop: Dell Latitude 5540, Core i7-1370P (28 W), Intel Iris Xe integrated graphics, 32 GB memory shared with the GPU, 1920×1080 60 Hz screen, NVMe SSD. Weaker laptops run on a Lowest preset; how much weaker is an open question, with a proposal below. An SSD is required. Matches AGENTS.md D-CH-17.
3. **Frame rate (revised 10 December 2026):** 30 fps locked with even frame pacing on the reference laptop: 1080p output, 720p internal, upscaled with XeSS (TSR where XeSS isn't available). Measured plugged in, after 15 minutes of play. Discrete-GPU PCs get a High preset with a 60 fps target.
4. **World size:** one valley about 4 km × 3 km of playable space, with distant mountains as HLOD and impostors. The county seat, courthouse and jail, the mail-stop interior and the 1891 memory are contained maps, as the bible recommends.
5. **Clock:** one in-game day lasts 48 real minutes by default (2 minutes per game hour). Missions can lock or script the clock.

Input is designed around a PS4 DualShock 4 with full keyboard and mouse support (AGENTS.md D-CH-18, owned by the character pipeline). Nothing in this architecture depends on the input device.

---

## Architecture

```mermaid
flowchart LR
  SS[Story state<br/>facts, outcomes, beat, calendar<br/>owned by requirement 1]
  SS --> WSD[World State Director]
  SS --> SC[Season Controller]
  WSD --> DL[Data Layers<br/>span layers, tier 2]
  WSD --> SV[State Variant components<br/>tier 3]
  SC --> DL
  SC --> AD
  CLK[Time-of-day clock + solar model] --> AD[Atmosphere Director]
  WC[Weather Controller] --> AD
  ML[Mission locks<br/>weather, clock, override] --> WC
  ML --> AD
  AD --> MPC[MPC_World<br/>global material parameters]
  AD --> R[Sun, moon, sky, clouds, fog, exposure, grade]
  WC --> PRE[Precipitation + surface accumulation]
  FS[Fire System] --> LT[Local lights + Niagara + volumes]
  R --> FG[Flash Governor]
  LT --> FG
  FG --> OUT[Frame]
```

### 1. Story-state interface (consumed, not owned)

The world systems read only these from the world-state system, and never write to it:

| Query or event | Type | Used by |
|---|---|---|
| `CurrentBeat` | Mission ID from the bible's order (`P01` … `E04`), plus "between missions" | World State Director, Season Controller |
| `StoryDate` | Calendar date inside the current mission's date window (`world-state/data/calendar.json`) | Season Controller, solar model |
| `Fact(key)` | Immutable story facts (for example `BeaDead`, `NellSurname=Duarte`) | State Variants |
| `Outcome(key)` | Bounded outcome values and flags, keyed as in `world-state/data` (for example `WagePackets=Returned`, `c6_02.mercy_status=cooperative`) | Layer predicates, State Variants |
| `OnBeatChanged`, `OnOutcomeSet` | Events | Director re-resolve |

**Rule:** layers and variants are *derived* from story state and are never saved. The save file stores story state, the clock, weather and surface accumulation; everything else is recomputed on load.

### 2. World layers: four tiers

| Tier | What it is | Mechanism | Example |
|---|---|---|---|
| 1. Base | Terrain, roads, permanent building shells, rail spur, water tower | Always-loaded World Partition content (spatially streamed) | Mercy's street and the valley |
| 2. Span layers | Large state changes that exist from one mission to another | Runtime Data Layers, each actor in exactly **one** span layer | Unfinished reading room `[P01, C1_04+)` |
| 2s. Season layers | Content that exists only in some seasons | Runtime Data Layers chosen by the Season Controller | Bare aspens in winter |
| 3. State variants | Single objects that change with a fact or outcome | `UStateVariantComponent` on the actor: visibility, mesh swap, material parameter, transform | Card under the table leg; fund jar level |
| M. Mission sets | Dressing that exists only while a mission runs | Data Layers owned by the mission script, activated at mission start, unloaded at end | Bea's covered body in C4_04 |

**Span layers.** A span is `[fromMission, toMission)`, optionally with an outcome predicate. The director activates every layer whose span contains `CurrentBeat` and whose predicate is true. Because each actor belongs to exactly one span layer, things can appear *and* disappear without duplicating geometry.

**Beat positions.** Each required mission `M` has two positions on the story line: `M` while it runs, and `M+` once it is complete and before the next required mission starts. A span bound written `M` changes the layer at the mission's start fade; `M+` changes it at the mission's end fade. Use `M+` when the mission itself makes the change (the press is repaired in C1_04, so the press room starts at `C1_04+`), and `M` when the change has already happened off screen by the time the mission opens. `+` bounds keep the catalogue in step with `world-state/data/objects.json`, whose conditions read completed missions and established facts. Companion-arc missions never move the position.

**Exclusivity groups.** Layers in the same group must never overlap; the resolver asserts this, and a CI sweep checks every beat × outcome combination.

**Change policy.** Every layer or variant change uses one of three policies. This matches the world-state rule D-WS-04: places show story changes on arrival, never in view.

| Policy | When | Rule |
|---|---|---|
| Cover | Beat changes, chapter cards, mission start and end fades, sleeping, the C6_04 "months pass" cards | Apply all pending changes while the screen is covered. Maximum cover hold: 1.5 s on the reference laptop. |
| Out of sight | Outcome set during free roam | Apply when the object's bounds have been outside the view frustum, or more than 60 m away, for 2 s. |
| Prefetch | A known upcoming beat | Move target layers to `Loaded` (not `Activated`) one mission ahead, so the cover swap only flips activation. |

**Never in view:** no state change may pop inside the view frustum within 60 m. A debug overlay draws any violation in red.

#### Layer catalogue (first pass)

Mission IDs follow the bible's order: P01, P02, C1_01 … C1_05, C2_01 … C2_05, C3_01 … C3_05, C4_01 … C4_05, C5_01 … C5_05, C6_01 … C6_05, E01 … E04. `END` means the end of the game. The alternate site is Lark Siding on the map. `world-state/data/objects.json` is authoritative for which variant of Mercy shows when; this catalogue is how those variants are built and streamed.

| Layer | Group | Span | Predicate | Contents |
|---|---|---|---|---|
| `L_Mercy_Unfinished` | Mercy.Build | [P01, C1_04+) | | Open framing on the reading room, lumber stacks, sawhorses, the chalked press rectangle |
| `L_Mercy_PressRoom` | Mercy.Press | [C1_04+, C5_02+) | | Installed press, type cases, notice wall |
| `L_Mercy_OldWindows` | Mercy.Windows | [P01, C3_05+) | | Shuttered and boarded openings |
| `L_Mercy_NewWindows` | Mercy.Windows | [C3_05+, C5_02+) | | Glazed windows; changes interior light, so GI must be checked in both |
| `L_Mercy_Slate` | Mercy.Slate | [C3_03+, C5_02+) | | Mercy's slate (its chalk text is a tier 3 variant) |
| `L_Mercy_Scarcity` | Mercy.Mood | [C4_01, C4_03+) | | Folded empty sacks, the shuttered store with its notice |
| `L_Mercy_Aftermath` | Mercy.Mood | [C4_03+, C5_02+) | | Cots, the wash trough with equipment, Bea's peg and empty place |
| `L_Mercy_Evacuated` | Mercy.Build | [C5_02+, C6_05+) | | Empty houses, left-behind piles, open doors |
| `L_Mercy_1910_Coop` | Mercy.Build | [C6_05+, END) | `c6_02.mercy_status = cooperative` | Paint, the cooperative sign, the finished reading room |
| `L_Mercy_1910_Lease` | Mercy.Build | [C6_05+, END) | `c6_02.mercy_status = lease` | Patched roofs, half-painted fronts |
| `L_Mercy_1910_Lost` | Mercy.Build | [C6_05+, END) | `c6_02.mercy_status = elsewhere` | Abandoned and weathered; ghost lettering through whitewash |
| `L_AltSite_Claims` | AltSite | [C3_03+, C5_02) | | First claims, tents, the departing family's wagon |
| `L_AltSite_Refuge` | AltSite | [C5_02, C6_05+) | | Evacuation shelter |
| `L_AltSite_1910_Home` | AltSite | [C6_05+, END) | `c6_02.mercy_status = elsewhere` | The smaller reading room and press |
| `L_AltSite_1910_Village` | AltSite | [C6_05+, END) | `c6_02.mercy_status ≠ elsewhere` | Households that moved there |
| `L_Road_EscapeWagon` | Road | [C3_05+, C6_01) | | Rosa's packed wagon at the road edge |
| `L_Valley_1910_Growth` | Valley.Age | [C6_05+, END) | | Seven years of tree growth near Mercy and the Price cottage |

`L_Mercy_Unfinished` and `L_Mercy_Evacuated` share the `Mercy.Build` group with the 1910 layers because they replace the same façade dressing; the windows and press groups are independent.

**Why the bounds sit where they do.** Each `+` bound matches the mission or fact that `objects.json` reads: the press is repaired in C1_04, the windows and Rosa's wagon in C3_05, the Lark Siding claim is made in C3_03 (`altsite.established`, which also starts Mercy's slate), Bea dies in C4_03 (`bea.died`), the evacuation finishes in C5_02 (`mercy.evacuated`), and the 1910 layers follow the execution in C6_05 (`amos.executed`) under the epilogue's years-pass card. Mercy keeps its press room, windows, slate and aftermath while C5_02 runs, because the evacuation is played inside the occupied town; the C5_02 mission set carries the loading piles. The refuge starts at C5_02 because the shelter is already standing when the wagons arrive. Predicates use the world-state flag `c6_02.mercy_status` and its values `cooperative`, `lease` and `elsewhere` directly; there is no separate ending key.

**Layers carry their own lighting data.** Anything precomputed for GI on the laptop path (distance fields, any baked probe data) lives in the same layer as the geometry it describes, so the reading room with new windows brings its own lighting data with it.

#### State variants (tier 3), first pass

| Variant | Key | States |
|---|---|---|
| Card under the table leg | beat | rocking until P01+, the folded card from P01+, a fitted wooden shim from C6_05+ (`mercy.table.short_leg` in `objects.json`); the shim is first seen at E04 |
| Wage packets in the strongbox | `WagePackets` | present name-up (kept) until spent, or absent (returned) |
| Fund jar | `RestitutionFund` (number) | material parameter for fill level |
| Price wagon in Mercy's yard | `PriceWagonLent` + beat | absent from C1_02 until C2_03 if lent |
| Archie's drawing | `PriceFarewellHonoured` | pinned or absent |
| Reading-room calendar | `PressPromise` | promised day circled, or crossed through and rewritten |
| Amos's coat | beat | worn; on Nell (C2_03 to C2_05); on the hook after C2_05 |
| Bea's hat | `BeaDead` | on its peg |
| Amos's cup | beat | at his place; tagged (C6_04); holding pencils (E04) |
| Returned stove at the household | `C2_02_Returned` | installed, with smoke from its pipe |
| Slate chalk text | readiness counts | seats, days of food, routes, as text |
| Alternate-site cargo | C5_02 cargo choices | which tool and household piles exist |

### 3. Time of day and the solar model

- **Clock:** game time in minutes since midnight, advanced at the default rate of 2 real minutes per game hour. Missions can lock the clock, jump it behind cover, or script it (P01 runs from late afternoon into supper on a scripted curve).
- **Solar model:** real sun and moon positions from date, time and a fictional latitude of 40° N. Season changes sun height on its own: a noon sun near 60° in mid-April, above 70° in late June and near 29° in late November.
- **Sky:** Sky Atmosphere for scattering, clouds and fog by preset (see section 4), a real-time Sky Light capture updated in slices across frames on the laptop.
- **Units:** physical light units throughout. Directional light in lux, local lights in candela, exposure in EV with a clamped range per location type (exterior day, exterior night, interior lamplit), so exposure never swings far enough to read as a flash.
- **Lamp presets:** every local light uses a preset from one library: kerosene table lamp (about 1,900–2,000 K), barn lantern, stove glow, candle, county-seat electric bulb, and `FireSource` (only spawnable by the Fire System). A content check fails any light whose colour falls in the ember range outside the Fire System.

### 4. Atmosphere Director: one lighting system

The Atmosphere Director is the only thing allowed to set the sun, moon, sky, clouds, fog, sky light, exposure and colour grade, on every preset. Its inputs, in order of precedence:

1. **Base:** solar model and clock.
2. **Season profile:** a data asset per season (spring, summer, autumn, winter, and late summer 1910) setting aerosol haze, foliage hue parameters, grass colour, snowline, grade LUT weight, ambient audio set and NPC wardrobe set.
3. **Weather state:** cloud cover and type, precipitation, wind, fog density, wetness, temperature.
4. **Location volume:** valley, Mercy interior, county seat, contained map.
5. **Mission locks:** a mission can pin the clock range, weather and season profile (see the lock table below).
6. **Look overrides:** a named, approved override that blends on top, used only where listed.

Outputs go to the scene components and to one global material parameter collection, `MPC_World`: `Wetness`, `SnowAmount`, `SnowLine`, `WindDir`, `WindStrength`, `Temperature`, `FoliageSeason`, `AspenGold`, `DustAmount`, `FireGlow`.

**Presets change quality, never inputs.** The same sun, sky, weather, season and grade drive Lowest, Laptop and High. A preset may only change resolution, sample counts, distances and which technique computes a term.

#### Global illumination and atmosphere by preset

| Term | Lowest | Laptop (reference) | High |
|---|---|---|---|
| Diffuse GI | Sky light with distance-field AO and screen-space AO, plus a sun-bounce fill | Lumen Irradiance Fields if it passes the M0 benchmark; otherwise the Lowest method at higher quality | Lumen High (software, or hardware ray tracing where available) |
| Reflections | Screen-space, with reflection captures per interior | Screen-space, with reflection captures per interior | Lumen reflections |
| Shadows | Cascaded shadow maps, 2 cascades, far cascade cached | Cascaded shadow maps, 3 cascades, far cascade cached; distance-field shadows beyond | Virtual shadow maps |
| Clouds | 2D cloud layer with projected cloud shadows | Volumetric clouds at reduced resolution if they fit 2.5 ms for sky, clouds and fog together; otherwise the 2D layer | Volumetric clouds |
| Fog | Height fog | Height fog with local fog cards | Height fog with volumetric fog |
| Local lights | Up to 2 shadowed in view | Up to 4 shadowed and 48 total in view | MegaLights, up to 120 in view |

**Sun-bounce fill:** where Lumen isn't running, the Atmosphere Director places one low-intensity, unshadowed fill light opposite the sun, tinted by the season profile's ground albedo (green in summer, pale in snow). It is part of the director, not authored per scene, so it follows time, weather and season like everything else.

**Grading:** one base film response for the whole game, blended with a season LUT and a weather LUT. Nothing else grades the image.

**Override registry.** An override is an asset with a name, the mission IDs where it may run, blend-in and blend-out times, and what it changes. CI fails if an override runs anywhere not on its list.

| Override | Allowed in | Purpose |
|---|---|---|
| `LO_Memory1891` | P02, C2_01 (the reused insert) | Frost-blue 1891 night: fixed clock, fixed weather, fixed exposure. No blur, sepia or vignette. |

The flat, sunless grief of C4_04 and the blue snow against fire in C5_04 must come from weather and the clock, not from overrides.

#### Mission locks (from the colour script)

| Mission | Clock | Weather | Notes |
|---|---|---|---|
| P01 | 16:30 → 20:30 scripted | Clear | Spring profile; supper under lamps |
| P02 road | 11:00–14:00 | Bright overcast | Memory uses `LO_Memory1891` |
| C1_01 | 11:30–13:00 | Clear, dust | `DustAmount` high on the pass |
| C2_02 | 12:00 | Flat overcast | Deliberately shadowless |
| C2_03 | 18:00 → 23:00 scripted | Clear | Golden hour, then lamplit night |
| C2_05 | 19:30 → 22:00 scripted | Clear | One lamp; window darkens |
| C3_03 | 13:00 → 19:30 | Haze, then clear | Ambush at sunset |
| C4_02 | 05:30–07:00 | Mist | Dawn on steel |
| C4_03 | 15:00–17:00 | Thunderstorm breaking | Lightning governed by the Flash Governor |
| C4_04 | 18:00–19:30 | Rain, full overcast | No direct sun at all |
| C5_02 | 10:00–15:00 | First snow | Winter profile from this mission on |
| C5_04 | 22:00–02:00 | Light snow, calm | Fire is the only warm light |
| C5_05 | 05:00–06:30 | Clear, ash fall | Pre-dawn blue |
| E04 | 19:30 → 21:30 scripted | Clear | Mirrors P01's composition |

Missions not listed take free-roam weather and clock within their date window.

#### Look-cam conformance (the colour script as a test)

Each mission gets a **look cam**: a camera transform, clock time, weather state and beat. A nightly job loads each one in a packaged build **on the Laptop preset**, renders a 1080p SDR frame after tone mapping, and averages it in OKLab over three horizontal bands that match the colour-script tiles: sky (top 20%), key light (around 58%), ground (bottom 40%). Each band is compared to that mission's three target colours.

- Tolerance: OKLab distance ≤ 0.10 per band to start, tightened as lighting matures.
- **Preset consistency:** the same captures on High must land within OKLab 0.05 of the Laptop captures, band by band, so High adds detail without changing the look. Lowest is checked for readability (the hero-readability test in section 7 and the Flash Governor), not colour.
- A miss flags the mission for an art review; it doesn't break the build. The tiles are targets, not grades.
- The report shows all 36 tiles beside their captures, in mission order.

### 5. Weather Controller

**States:** Clear, Hazy/Dust, Fair cumulus, Overcast, Mist, Drizzle, Rain, Thunderstorm, Light snow, Heavy snow. Each chapter's allowed weather is listed in `world-state/data/calendar.json`; the climate tables choose within it.

**Climate tables:** one per season and region (valley floor, high pass, creek bottom). Each state has a minimum and maximum duration and transition weights per game hour. Contained maps take weather from mission data.

**Transitions:** 20–40 game minutes for most changes; storms build over at least 30. Clouds lead, then wind, then precipitation.

**Outputs:** cloud cover and type, precipitation type and rate, wind direction and strength (foliage, smoke, Niagara), fog density, temperature (breath vapour below 5 °C, snow on shoulders), lightning events.

**Surface accumulation** (saved with the game):

- `Wetness` rises with rain and dries over about two game hours in sun, slower under overcast. It drives material darkening, puddle masks and drips from eaves.
- `SnowAmount` builds with snowfall and melts above freezing. Slope- and normal-aware material blending for meshes; a runtime virtual texture for terrain.
- **Deformation:** footprints, hoofprints and wagon ruts in a heightfield render target around the player (512×512 on the laptop, 1024×1024 on High), kept long enough that the C5_02 evacuation leaves readable tracks.

**Precipitation occlusion:** a top-down depth capture around the player stops rain and snow under roofs and porches. On the laptop it is 256×256 and refreshes only when the player moves 8 m.

### 6. Season Controller

The season comes from `StoryDate`, never from play time. Free roam can't move the season past an unresolved required event; the world-state calendar guarantees this. Date windows below are `world-state/data/calendar.json`'s proposals until the writers confirm them.

| Chapter | Date window | Valley season profile |
|---|---|---|
| Prologue | 14–30 April 1903 | Spring |
| Chapter 1 | 1 May – 10 June 1903 | Spring |
| Chapter 2 | 11 June – 10 July 1903 | Summer |
| Chapter 3 | 11 July – 15 August 1903 | Summer, heat haze |
| Chapter 4 | 16 August – 30 September 1903 | Late summer into early autumn |
| C5_01 | October 1903 | Autumn (aspen gold) |
| C5_02 – C5_05 | November 1903 | Winter (first snow) |
| Chapter 6 | 15 January – 20 July 1904 | Contained maps only; season drives windows and street views |
| Epilogue | 1 August – 31 October 1910 | Late summer 1910, autumn for E03 |

- **Season changes happen only under cover:** a chapter card, a mission fade or a "time passes" card. C5_01 to C5_02 is the one change inside a chapter, so C5_02 starts behind a dated card.
- **Foliage:** PCG graphs generate the foliage for each season *at edit time* and bake it into partitioned actors in season layers. Nothing is generated at runtime. Conifers persist across seasons and take snow through `SnowAmount`; aspens use one mesh set for spring, summer and autumn (colour through `AspenGold`) and a leafless set in the `S_Bare` winter layer. Foliage density per preset: Lowest 40%, Laptop 60%, High 100% of the baked instances, chosen by a stable per-instance hash so the same trees stay at every preset.
- **Season layers:** `S_Leaf` (spring, summer, autumn), `S_Bare` (winter), `S_Snowpack` (winter drifts, icicles, frozen creek edges).

### 7. Fire, smoke and snow as systems

**Fire System** (for C5_04, and the P02 memory as a fixed playback):

- The archive is divided into **burn zones** with fuel, ignition time and spread links. C5_04 runs a deterministic authored timeline over that graph, because the rescue is mandatory; earlier preparation changes which routes allies open and how long zones stay passable.
- Each zone has a state: smouldering, burning, impassable, collapsed. Smoke density per zone drives visibility, coughing and the carry speed of rescued people.
- **Visuals:** Niagara flames and embers; fire light from at most one shadowed key light per burning zone in view on the laptop (four in total), the rest unshadowed; heat distortion near openings. Smoke is lit particle smoke rendered at half resolution on the laptop, with a cap of four full-screen layers of overdraw; High adds local volumetric fog volumes.
- **Read by light:** the fire is mainly seen as light leaking through door gaps, shutters and windows. Light-leak geometry is part of the door hardware kit, which keeps the read cheap on every preset.
- **Hero readability:** the barred door's strap hinges, stirrups and bar keep a luminance contrast of at least 3:1 against the door leaf in look-cam captures, **on every preset including Lowest** (borrowing the WCAG non-text contrast ratio as a measurable proxy). A dedicated fire-leak key light, budgeted inside the Fire System, guarantees it.

**Flash Governor** (renderer, always on, about 0.1 ms):

- Each frame, measure luminance on a coarse grid (16 × 9 tiles at 1080p output, so a 640 × 360 window spans about 5 × 3 tiles). Convert to display luminance using the SDR paper-white setting or the HDR output's real nits.
- Count general flashes (a change of 20 cd/m² or more where the darker state is below 160 cd/m²) and saturated-red transitions per window over a rolling one-second history.
- If any window would see a fourth flash within one second, damp the sources contributing to it: fire flicker amplitude, lightning intensity and exposure adaptation speed. Isolated single, double or triple flashes, such as one lightning strike, are allowed.
- **Authoring rules:** large-area fire light flicker stays below 3 Hz and below the 20 cd/m² swing; fast flicker is allowed only on small sources such as embers and lamp flames.
- **Offline test:** captures of P02, C4_03 and C5_04 in SDR and HDR, on the Laptop and High presets, run through a Harding-style analyser (the commercial Harding FPA, or the free PEAT tool; check licence terms) before each milestone. Any failure blocks the milestone.

**Snow and rain:** GPU Niagara around the camera, driven by wind, occluded by the top-down depth capture; splashes and drips on wet surfaces; ash fall in C5_05 shares the snow system with a different particle and colour. Particle counts scale by preset (Lowest 35%, Laptop 60%, High 100%).

### 8. Streaming and World Partition setup

- **Grid:** main runtime grid of 128 m cells. Loading range by preset: Lowest 256 m, Laptop 384 m, High 512 m. Everything beyond is HLOD.
- **HLOD:** two levels: merged and simplified meshes to about 2 km, then impostors and terrain-only distant mountains. On the laptop, HLOD does most of the visible work, so HLOD quality is reviewed on the laptop, not on a workstation.
- **Streaming sources:** the player, plus a **predictive source** placed ahead along the velocity vector at speeds above 10 m/s (galloping horse, trains), with the lead distance set to `speed × 2 s`.
- **Fast speed rule:** `loading range ≥ detail range + maximum speed × p99 cell load time + 64 m margin`. With 20 m/s trains and a p99 cell load of 1.5 s on the reference laptop, the predictive source covers 30 m plus margin; even the Lowest preset's 256 m range leaves room.
- **Decompression and I/O** run on the efficiency cores where the scheduler allows, leaving the performance cores for the game and render threads.
- **Golden paths:** recorded routes the perf job drives every night on the reference laptop: a gallop from Mercy over the pass to the mail-stop road, the C4 rail corridor at train speed, and a walk through Mercy at night with every lamp lit.

---

## Performance targets (set before content)

### Presets

| Preset | Machine | Output | Internal render | Upscaler | Frame rate | Geometry |
|---|---|---|---|---|---|---|
| Lowest | Weakest supported laptop (proposal: 11th-generation Core with 80-EU Iris Xe, 16 GB dual-channel memory, SSD) | 1080p | about 540p | XeSS Performance, or TSR | 30 fps | Authored LODs, Lowest distances |
| Laptop | **Reference laptop** (Dell Latitude 5540, Iris Xe) | 1080p | 720p | XeSS Quality, or TSR | **30 fps locked** | Authored LODs |
| High | Discrete GPU with 8 GB of video memory, 16 GB system memory | 1440p | about 960p | TSR, XeSS, FSR or DLSS | 60 fps target | Nanite, virtual shadow maps, MegaLights |

The game picks a preset on first launch from a short GPU benchmark and lets the player change it.

### Laptop rules

- **Measure plugged in, after 15 minutes of continuous play**, so the laptop is at its sustained, thermally limited speed, not its first-minute boost.
- **On battery,** the game detects it and offers the Lowest preset with the same 30 fps cap.
- **Frame cap and pacing:** a hard 30 fps cap with even 33.3 ms pacing on the 60 Hz screen; never an uncapped 31–59 fps that judders.
- **Shared power:** the CPU and the integrated GPU share one 28 W power budget, so CPU time is budgeted lower than a desktop would allow. Spare CPU time becomes GPU clock speed.
- **Shared memory:** the GPU's memory is system memory. Plan to 16 GB machines, not the reference laptop's 32 GB.
- **No shader-compilation hitches:** pipeline-state precaching is on, with a bundled cache recorded from the golden paths. First launch prepares shaders behind a progress screen.
- **Drivers:** a minimum Intel graphics driver version is pinned and checked at launch.
- **Single-channel memory** laptops run integrated graphics much slower; the Lowest preset must be measured on one before the floor is agreed.

### GPU budget on the reference laptop, Laptop preset, 30 fps (33.3 ms)

| Pass | Budget |
|---|---|
| Depth and base pass (authored LODs) | 7.0 ms |
| Shadows (cascaded maps and shadowed local lights) | 5.0 ms |
| Global illumination and AO | 5.0 ms |
| Sky atmosphere, clouds and fog | 2.5 ms |
| Translucency, Niagara, fire and precipitation | 3.0 ms |
| Local lights (unshadowed) | 1.5 ms |
| Post-processing, Flash Governor and XeSS upscale | 4.0 ms |
| Interface | 0.5 ms |
| Headroom | 4.8 ms |

### GPU budget on the High preset, 60 fps target (16.7 ms)

| Pass | Budget |
|---|---|
| Nanite and base pass | 3.5 ms |
| Lumen GI, reflections, volumetric fog | 4.0 ms |
| Virtual shadow maps | 2.5 ms |
| Sky atmosphere and volumetric clouds | 1.5 ms |
| Translucency, Niagara, fire and precipitation | 1.5 ms |
| MegaLights | 1.0 ms |
| Post-processing and upscale | 2.0 ms |
| Interface | 0.3 ms |
| Headroom | 0.4 ms |

### CPU on the reference laptop

- Game thread at most 20 ms and render thread at most 20 ms at 30 fps, measured on the golden paths; RHI thread at most 12 ms.
- Per frame: at most 2,500 draw calls and 2.5 million triangles after culling on the Laptop preset.
- No single frame over 66.7 ms during traversal; p99 frame time within 33.3 ms.
- Character, animation, cloth and dialogue budgets are set in `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` (D-CH-17) and must fit inside these thread budgets.

### CPU allocation on the reference laptop

**Proposed by technical-director, 10 December 2026; awaiting the owner.** Until the owner decides, stories cite these shares as proposals. Every share lands at or under 85% of its allocation. Shares that never run together may overlap, but all twelve game-thread shares at once total 19.35 ms (horses at their convoy figure), so even that worst case lands at or under 17 ms, the 85% line on the 20 ms game thread. In Test builds, US-QA-01's, US-QA-04's and US-ENG-04's collectors are measured inside the frame and come out of the 15% above 17 ms (and out of the 4.8 ms GPU headroom), never out of a department's share.

**Game thread, 20 ms at 30 fps**

| Share | Owner | Allocation | Inside it |
|---|---|---|---|
| Engine and unowned work: actor ticks, character movement, physics synchronisation, garbage collection | engine-platform | 4.0 ms | US-ENG-01's 2.0 ms empty-map floor |
| Platform: pacer, thermal sampling, input | engine-platform | 0.25 ms | US-ENG-03 0.1, US-ENG-05 0.15 |
| Story reads and runtime writes | narrative-systems | 0.1 ms | US-NAR-01 to US-NAR-05 |
| World streaming, change policy, variants, seasons, weather | world-streaming | 2.0 ms average; a 3.0 ms peak only under cover or for one frame in 30 | US-WLD-01 1.5, US-WLD-03 0.15, US-WLD-05 0.05, US-WLD-06 0.1, reserve 0.2 |
| Rendering control: Atmosphere Director, clock, Flash Governor | rendering-lighting | 0.3 ms | US-REN-01 0.2, US-REN-02 0.05, US-REN-06 0.05 |
| Animation and interaction | character-animation | 1.8 ms | US-ANI-02 0.2, US-ANI-03 0.5, US-ANI-05 0.5, US-ANI-06 0.3, US-ANI-08 0.3 |
| Horses and wagons | horses-wagons | 1.3 ms riding; 2.1 ms in the C5_02 convoy | US-HOR-01 1.0, US-HOR-02 0.3, US-HOR-03 0.8 in the convoy |
| AI, companions and wildlife included | ai-behaviour | 3.0 ms | residents (US-AI-01) or combat (US-AI-02) 2.0, never both at full; companions US-AI-03 0.5; wildlife US-AI-04 0.35, at its far tier within 150 m of combat; reserve 0.15 |
| Gameplay | gameplay-missions | 2.0 ms at any moment | US-GPL-01 0.6 (every mission script, US-GPL-09 to US-GPL-18, runs inside it), US-GPL-02 0.5, US-GPL-03 0.12, US-GPL-04 0.35, US-GPL-05 0.5, US-GPL-06 0.12, US-GPL-07 0.3, US-GPL-08 0.12, US-GPL-17 0.15; the worst mission (C4_03) needs 1.9 |
| Audio and dialogue | audio-dialogue | 1.0 ms | US-AUD-01 0.45 (US-AUD-05's 0.1 inside it), US-AUD-03 0.25, US-AUD-04 0.3 |
| Cinematics | cinematics | 1.8 ms | US-CIN-01 1.5 (US-CIN-03's 0.3 inside it), US-CIN-02 0.3 |
| Interface | ui-ux | 1.0 ms | US-UI-01 0.5, US-UI-02 0.3, US-UI-04 0.05, reserve 0.15 |

**Worker threads, other threads and the render side**

| Line | Owner | Allocation | Inside it |
|---|---|---|---|
| Worker threads, summed across cores per frame | character-animation and horses-wagons; engine-platform logs package power on every golden path, so worker time that lowers the GPU clock shows up | 10 ms | US-ANI-03 2.0, US-ANI-04 2.0, US-ANI-07 2.5 (cloth 1.5, faces 1.0), US-ANI-08 0.5, US-HOR-01 1.5, US-HOR-03 1.2 in the convoy, reserve 0.3 |
| Off the frame: audio thread, HID polling, async loading and decompression, save writes | audio-dialogue, engine-platform, world-streaming, narrative-systems | Their own limits | Audio thread at most 35% of each buffer (US-AUD-01); HID at most 0.2 ms per poll on an efficiency core (US-ENG-05); I/O on efficiency cores (US-WLD-01); 5 ms of one worker per save (US-NAR-03) |
| Render thread | engine-platform, reporting per golden path through US-QA-01 | 20 ms, landing at or under 17 ms | Departments drive it through the draw calls below |
| RHI thread | engine-platform, as above | 12 ms, landing at or under 10.2 ms | As above |

**Draw calls, Laptop preset (at most 2,500 per frame)**

| Share | Owner | Allocation |
|---|---|---|
| Environment and HLOD | world-streaming | 1,500 |
| Foliage | world-streaming (US-WLD-05) | 300 |
| Characters | character-animation | 200 |
| Horses, wagons and wildlife | horses-wagons 70, ai-behaviour 30 | 100 |
| Effects: weather, fire and ambient | world-streaming and gameplay-missions | 100 |
| Interface | ui-ux | 50 |
| Reserve | technical-director | 250 |

**Depth and base pass (7.0 ms) by scenario**

| Share | Owner | Gallop golden path | Supper (P01, C2_03) | C5_02 convoy |
|---|---|---|---|---|
| Environment: terrain, rocks, HLOD and buildings | world-streaming, with art | 3.0 ms | 3.0 ms | 3.0 ms |
| Foliage | world-streaming (US-WLD-05) | 2.0 ms | 0.8 ms | 1.0 ms (winter) |
| Human characters | character-animation (US-ANI-07) | 0.45 ms | 1.2 ms | 0.6 ms |
| Horses | horses-wagons (US-HOR-01) | 0.9 ms | none | 0.9 ms |
| Wagons | horses-wagons (US-HOR-03) | none | none | 0.6 ms |
| Wildlife | ai-behaviour (US-AI-04) | 0.45 ms | none | none |
| Camera fades | gameplay-missions (US-GPL-07) | 0.18 ms | 0.18 ms | 0.18 ms |
| Reserve | technical-director | 0.02 ms | 1.82 ms | 0.72 ms |

### Memory plan (Laptop preset, planned for a 16 GB laptop)

The process stays under 10 GB in total, so a 16 GB laptop keeps about 6 GB for Windows and background apps. The GPU's share comes out of the same system memory.

| Category | Plan |
|---|---|
| Texture streaming pool (GPU) | 1.5 GB |
| Geometry: LODs and HLOD (GPU) | 0.8 GB |
| Render targets at 720p internal plus 1080p output (GPU) | 0.5 GB |
| Shadow maps (GPU) | 0.2 GB |
| GI data: distance fields and radiance cache (GPU) | 0.4 GB |
| Particles and effects (GPU) | 0.1 GB |
| GPU reserve | 0.5 GB |
| World, actors and layers in memory | 1.5 GB |
| Animation | 0.5 GB |
| Audio | 0.5 GB |
| Physics and navigation | 0.4 GB |
| Gameplay, script and interface | 0.6 GB |
| Streaming and I/O buffers | 0.5 GB |
| Engine and code | 1.2 GB |
| CPU reserve | 0.8 GB |
| **Total** | **10.0 GB** (4.0 GB GPU, 6.0 GB CPU) |

The High preset raises the texture pool to 4 GB of video memory and adds Nanite and Lumen data; Lowest drops the texture pool to 1.0 GB.

### Shared-line splits on the reference laptop

**Proposed by technical-director, 10 December 2026; awaiting the owner.** These split the GPU and memory lines above where more than one department draws on them, so C5_04's snow against fire, combat and the supper fit. Each share lands at or under 85%; unallocated amounts stay with technical-director.

| Line | Share | Owner | Allocation | Landing |
|---|---|---|---|---|
| Translucency (3.0 ms), outside a Fire System lock | Weather: rain, snow, splashes, drips, occlusion | world-streaming (US-WLD-06) | 1.2 ms | 1.0 ms |
| Translucency, outside a Fire System lock | Hearth, stove and lamp flames | gameplay-missions (Fire System) | 0.3 ms | 0.25 ms |
| Translucency, outside a Fire System lock | Ambient effects: chimney smoke and dust motes; hoof and wheel dust driven by `DustAmount` | world-streaming 0.3, horses-wagons 0.2 | 0.5 ms | 0.42 ms |
| Translucency, outside a Fire System lock | Spare | technical-director | 1.0 ms | none |
| Translucency under the C5_04 Fire System lock | Fire, embers and smoke | gameplay-missions (US-GPL-04) | 2.5 ms | 2.1 ms |
| Translucency under the C5_04 Fire System lock | Weather (light snow, calm); nothing else runs | world-streaming (US-WLD-06) | 0.5 ms | 0.42 ms |
| Shadows (5.0 ms) | Cascades and distance-field shadows | rendering-lighting (US-REN-03) | 3.35 ms | 2.85 ms |
| Shadows | Shadowed local lights: the pool of four on the Laptop preset, Fire System keys included | rendering-lighting (US-REN-02), with gameplay-missions | 1.65 ms | 1.4 ms |
| Post, Flash Governor and XeSS (4.0 ms) | XeSS or TSR upscale | engine-platform (US-ENG-03) | 2.0 ms | 1.7 ms |
| Post | Tone mapping and LUT | rendering-lighting (US-REN-04) | 0.35 ms | 0.3 ms |
| Post | Flash Governor | rendering-lighting (US-REN-06) | 0.1 ms | 0.085 ms |
| Post | Engine post | engine-platform | 1.55 ms | 1.3 ms |
| Particles and effects memory (0.1 GB) | Weather particle buffers | world-streaming (US-WLD-06) | 24 MB | 20.4 MB |
| Particles and effects memory | Fire and smoke | gameplay-missions (US-GPL-04) | 60 MB | 51 MB |
| Particles and effects memory | Ambient effects | world-streaming and horses-wagons | 16 MB | 13.6 MB |
| Animation memory (0.5 GB) | Skeletons and grips | character-animation (US-ANI-01) | 24 MB | 20.4 MB |
| Animation memory | Locomotion databases | character-animation (US-ANI-03) | 110 MB | 93.5 MB |
| Animation memory | Injury and body carry | character-animation (US-ANI-06) | 32 MB | 27.2 MB |
| Animation memory | Small hand work | character-animation (US-ANI-08) | 40 MB | 34 MB |
| Animation memory | Two scene sets, US-CIN-03's caches inside | cinematics (US-CIN-01) | 120 MB | 102 MB |
| Animation memory | Combat moves | gameplay-missions (US-GPL-02) | 40 MB | 34 MB |
| Animation memory | Horses | horses-wagons (US-HOR-01) | 64 MB | 54.4 MB |
| Animation memory | Wildlife | ai-behaviour (US-AI-04) | 24 MB | 20.4 MB |
| Animation memory | Unallocated | technical-director | 46 MB | none |
| Geometry (0.8 GB) | HLOD | world-streaming (US-WLD-01) | 0.25 GB | 0.21 GB |
| Geometry | Wagons and harness | horses-wagons (US-HOR-03) | 40 MB | 34 MB |
| Geometry | Wildlife | ai-behaviour (US-AI-04) | 30 MB | 25.5 MB |
| World, actors and layers (1.5 GB) | Span layers, season layers, mission sets and prefetch resident together; US-WLD-02 lints it per beat and US-QA-02's sweep reports the worst beat | world-streaming | 700 MB | 595 MB |
| Physics and navigation (0.4 GB) | Skeleton physics assets | character-animation (US-ANI-01) | 16 MB | 13.6 MB |
| Physics and navigation | Active-ragdoll bodies | character-animation (US-ANI-04) | 40 MB | 34 MB |
| Physics and navigation | Navigation and Smart Objects | ai-behaviour (US-AI-01) | 120 MB | 102 MB |
| Gameplay, script and interface (0.6 GB) | Interface in play | ui-ux (US-UI-01, US-UI-02, US-UI-04, US-UI-05) | 150 MB | 127.5 MB |
| Gameplay, script and interface | Paper screens, resident only while one is open | ui-ux (US-UI-03) | 100 MB | 85 MB |
| Gameplay, script and interface | Gameplay | gameplay-missions: US-GPL-01 60 (every mission script inside it), US-GPL-03 18, US-GPL-05 48, US-GPL-06 24, US-GPL-07 8, US-GPL-08 14, US-GPL-17 8 | 180 MB | 153 MB |
| Gameplay, script and interface | AI data | ai-behaviour (US-AI-02 4, US-AI-03 4, US-AI-04 6) | 14 MB | 11.9 MB |
| Gameplay, script and interface | Narrative core, saves and runtime | narrative-systems | 16 MB | 13.6 MB |
| Gameplay, script and interface | Interactable data | character-animation (US-ANI-02) | 10 MB | 8.5 MB |
| Gameplay, script and interface | Input | engine-platform (US-ENG-05) | 8 MB | 6.8 MB |
| Gameplay, script and interface | World-state import | tools-pipeline (US-TLS-01) | 4 MB | 3.4 MB |
| Gameplay, script and interface | Reserve | technical-director | 118 MB | none |

Menus and paper screens get 5 ms of GPU while world rendering is frozen (ui-ux, US-UI-03 and US-UI-05). Test-build collectors and the playtest subsystem (US-QA-01, US-QA-04, US-QA-05) take their memory from the 0.8 GB CPU reserve in Test builds only.

### Content limits

- **Meshes:** every mesh ships with authored LODs (at least LOD0–LOD3) and takes part in HLOD. Nanite is enabled only on High; its fallback meshes are never what the laptop shows.
- **Textures:** 2K by default; 4K only for hero props (the table, the press, the door hardware kit, the duty roster) and only on High. The Laptop preset streams one mip lower.
- **Ray tracing:** on High only, under 100,000 instances after culling (Epic's guidance).
- **Local lights:** see the preset table in section 4.
- **Foliage:** world-position-offset animation only within 40 m on the laptop.
- **Translucency:** smoke and fire limited to four full-screen layers of overdraw on the laptop, rendered at half resolution.
- **Each span layer:** at most 3,000 actors and 150 MB of resident data, so a cover swap fits inside 1.5 s on the laptop.

### Load times (reference laptop)

| Event | Laptop | High |
|---|---|---|
| First launch, shader preparation (once per game or driver version) | 3 min, with progress | 2 min |
| Cold boot to playable | 35 s | 25 s |
| Load a save in the valley | 15 s | 10 s |
| Swap behind a cover fade | 1.5 s | 1.5 s |
| Chapter card season change | 8 s (the card shows meanwhile) | 6 s |
| Checkpoint restart behind a fade (proposed by technical-director, 10 December 2026) | 3 s | 3 s |

Measuring points, proposed by technical-director on 10 December 2026 and awaiting the owner: "cold boot to playable" runs from launch to the title menu being interactive, after shader preparation; a cover swap runs from the first fully opaque presented frame to the first reveal frame, reveal latency included, and lands at or under 1.275 s; a checkpoint restart runs from the failure to control returning and lands at or under 2.55 s; a valley save load lands at or under 12.75 s.

---

## First deliverable: Mercy's yard in two states

**Goal:** prove layers, season, weather, clock and look targets together on one small site, switching at runtime in a packaged build, **on the reference laptop**.

**Scope:**

- One World Partition map: Mercy's yard and reading room (about 250 m × 250 m in full detail) inside a 2 km × 2 km valley slice, with distant mountains as HLOD.
- Layers: `L_Mercy_Unfinished`, `L_Mercy_PressRoom`, `L_Mercy_OldWindows`, `L_Mercy_NewWindows`, `L_Mercy_Aftermath`, plus `S_Leaf`.
- Variants: the card under the table leg, Bea's hat on its peg, the fund jar level.
- A debug **beat picker** that sets `CurrentBeat` to P01 or C4_04 (and, for testing, any beat between) through the world-state reference build or a stub of it.
- The Laptop and High presets both working; Lowest optional.

**The two states:**

| | P01 | C4_04 |
|---|---|---|
| Beat | P01 | C4_04 |
| Season profile | Spring | Late summer into early autumn |
| Clock | 16:30 → 20:30 scripted | 18:00–19:30 |
| Weather | Clear | Rain, full overcast |
| Active layers | Unfinished, OldWindows, S_Leaf | PressRoom, NewWindows, Aftermath, S_Leaf (Slate is also in span at C4_04 but isn't built until M4) |
| Colour-script targets (sky, key, ground) | #B9CFDC, #E8B872, #6B4A2F | #7B8288, #9A8D7E, #3A3633 |
| Overrides | None | None |

**Acceptance criteria:**

1. Switching in either direction completes behind a fade in 1.5 s or less on the reference laptop, in a packaged build.
2. The never-in-view overlay records no violations during a scripted walk while switching.
3. On the Laptop preset, both look cams land within OKLab 0.10 of their targets in every band, with no look override active; the High preset lands within 0.05 of the Laptop captures.
4. P01's supper lamps all use the kerosene preset; no light outside the Fire System falls in the ember range; no more than four lamps cast shadows on the Laptop preset.
5. Rain builds wetness on the yard and it dries afterwards; puddles and eave drips appear and fade.
6. On the reference laptop, plugged in and after 15 minutes: 30 fps locked with p99 frame time within 33.3 ms, inside the Laptop GPU and CPU budgets, and the process under 10 GB.
7. Saving in one state and loading recomputes the same layers, variants, weather and wetness.

---

## Milestones

Sizes are relative (S, M, L) and rest on the decisions above.

| Milestone | Size | Delivers | Exit criteria |
|---|---|---|---|
| M0 Foundations and engine gate | M | Engine locked at 5.8.x; preset definitions; budgets enforced by a perf job on the reference laptop; World Partition map; `MPC_World`; beat picker on the world-state reference build; look-cam capture and report; **benchmark scene** (Mercy yard block-out, 40 lamps, rain, 2.5 million triangles, HLOD valley) testing Irradiance Fields, Lumen Lite and the distance-field fallback; Mesh Terrain evaluation | Benchmark scene holds the Laptop budget on the reference laptop with at least one GI path, or the engine choice goes back to the owner |
| M1 First deliverable | M | Mercy's yard in P01 and C4_04, as specified above | All seven acceptance criteria pass |
| M2 Valley and seasons | L | Full valley; four seasons with baked PCG foliage; full Weather Controller; snow accumulation and deformation; golden-path gallop; High preset at 60 fps trial | Golden paths within the Laptop budget; a go or no-go on High at 60 fps |
| M3 Fire and photosensitivity | M | Archive set; Fire System; Flash Governor; offline analyser in CI; door hardware readability test on every preset; `LO_Memory1891` and the 1891 memory map | P02, C4_03 and C5_04 captures pass in SDR and HDR on Laptop and High |
| M4 Full catalogue, corridor and floor | L | Every span layer and variant in the catalogue; 1910 outcomes; alternate site; rail corridor at 20 m/s with the predictive source; Lowest preset measured on the weakest agreed laptop | CI sweep of every beat × outcome is clean; Lowest holds 30 fps on the agreed floor machine |

---

## Risks

| Risk | Mitigation |
|---|---|
| Iris Xe can't hold 30 fps with any Unreal GI path | M0 engine gate on the real laptop before content; the sun-bounce fill keeps the fallback looking lit; Unity 6 with blended probe scenarios is the prepared alternative |
| Nanite, virtual shadow maps and MegaLights are unavailable on the minimum machine | Nothing in the look depends on them; authored LODs and HLOD from day one; consistency test between Laptop and High |
| Laptop thermal throttling makes short tests lie | All budgets measured after 15 minutes plugged in; nightly runs on the real reference laptop, not a workstation |
| Shader-compilation stutter on first play | Pipeline-state precaching, a bundled cache from the golden paths, first-launch preparation screen |
| Intel graphics driver regressions | Pinned minimum driver, checked at launch; nightly perf on the current driver |
| UE5 ends at 5.8 and UE6 changes the scripting model | Lock 5.8.x; systems in C++ and data assets; Blueprint only as glue; no engine source modifications outside a small, documented patch set |
| Data Layers behave differently in the editor and at runtime (UE-294749) | Every layer test runs in packaged builds from M0 |
| State combinations multiply | One span layer per actor; exclusivity groups; a CI sweep of every beat × outcome checks invariants and renders look cams |
| Photosensitivity in HDR | Governor uses real output nits; offline tests in SDR and HDR |
| Seasons and weather fight the authored colour script | Mission locks from the colour script; look-cam reports every night on the Laptop preset |

---

## Open questions

1. **How much weaker than the reference laptop must the game run?** The proposal is an 11th-generation Core laptop with 80-EU Iris Xe and 16 GB of dual-channel memory, on the Lowest preset. Older Gen11 graphics can't run XeSS and would need TSR.
2. Is the 48-minute game day right for a story that spends so much time at a table? A slower clock inside Mercy would keep suppers from racing into night.
3. Should free-roam weather ever be allowed to rain on a mission whose colour-script tile is clear, or do all missions lock weather?
4. Does the 1891 memory need its own contained map, or can it be a layer on the archive site? The map design treats it as one memory set built from the shared door hardware kit.
5. Is co-op or any multiplayer ever planned? It changes how strictly server authority must be tested now.
6. Fast travel: none, or by train and stagecoach with a covered load? It changes the predictive-source and load-time targets.
