# Rendering and lighting stories

Owned by the `rendering-lighting` agent. The department makes one lighting system hit the colour script on Intel Iris Xe: the Atmosphere Director and `MPC_World`, the solar model and game clock, physical light units, exposure and the lamp preset library, the laptop global illumination path and sun-bounce fill, the grading stack and the look-override registry, nightly look-cam conformance in OKLab, and the Flash Governor. It co-owns fire light and hero readability with gameplay's Fire System (US-GPL-04).

## US-REN-01: Atmosphere Director and MPC_World

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-02, US-NAR-01
- **Traces to:** D-CH-07, D-CH-16, D-CH-17, D-WS-04, D-WS-06, CIN-01; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §3; WORLD_STREAMING_ARCHITECTURE.md §5; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; VISUAL_REQUIREMENTS.html, Colour rules for the world
- **Missions:** all

**Story.** As a lighting artist, I want one Atmosphere Director that alone sets the sun, moon, sky, clouds, fog, sky light, exposure and grade from the clock, the story date, the season, the weather, the place and the mission, so that every mission can hit its colour-script tile on the reference laptop and no preset, level or scene can quietly relight the game.

**Context.** WORLD_STREAMING_ARCHITECTURE.md §4 makes one system responsible for all light, with six inputs in a fixed order and one global material parameter collection. The colour script in `docs/VISUAL_REQUIREMENTS.html` gives 36 tiles; §4's lock table pins the clock and weather for fourteen of them. M1's first deliverable switches Mercy's yard between P01 (spring, 16:30 to 20:30, clear) and C4_04 (rain, full overcast, no direct sun), lit to those two tiles. World-streaming's Weather Controller (US-WLD-06) and Season Controller (US-WLD-05) feed the director and never set light themselves. Story scenes run in engine on live world state (D-CH-07, CIN-01), so cinematics are lit by the same director. The `MPC_World` asset and its ten parameter names are committed in M0 by US-REN-03 so the benchmark scene's rain can bind to them; this story makes the director their only writer.

**Scope.**
- `UTNWKAtmosphereDirector`, a `UWorldSubsystem` in `TNWKRender`, owning the sun and moon directional lights, `USkyAtmosphereComponent`, the cloud component (volumetric or the 2D layer), `UExponentialHeightFogComponent`, `USkyLightComponent` and one unbound post-process volume for exposure and grade.
- `FTNWKAtmosphereState`: every value the director outputs (sun and moon direction and illuminance, aerosol and scattering terms, cloud cover and type, fog density and height, sky-light intensity, exposure range, LUT weights, the ten `MPC_World` values), with a stable hash.
- The precedence stack: six `UTNWKAtmosphereLayer` slots evaluated in order Base, Season profile, Weather, Location volume, Mission lock, Look override. Each layer declares the fields it writes; a later layer wins only on those fields.
- Data assets: five `UTNWKSeasonProfile` assets (`SP_Spring`, `SP_Summer`, `SP_Autumn`, `SP_Winter`, `SP_LateSummer1910`) with aerosol haze, foliage hue, grass colour, snowline, ground albedo, grade LUT weight, ambient audio set and wardrobe set names; `ATNWKLocationVolume` with type valley, Mercy interior, county seat or contained map; `UTNWKMissionAtmosphereLock` assets for the fourteen rows of §4's lock table (P01, P02, C1_01, C2_02, C2_03, C2_05, C3_03, C4_02, C4_03, C4_04, C5_02, C5_04, C5_05, E04).
- The input half of the `MPC_World` contract: `SetWeatherState`, `SetSeasonProfile`, `SetSurfaceAccumulation`, `SetFireGlow`, `ApplyMissionLock`, `ReleaseMissionLock`, `RequestLookOverride`.
- Writes to `MPC_World`: `Wetness`, `SnowAmount`, `SnowLine`, `WindDir`, `WindStrength`, `Temperature`, `FoliageSeason`, `AspenGold`, `DustAmount`, `FireGlow`, once per frame, by the director only.
- Lint rule `REN.SoleAuthority` for the content lint, a runtime foreign-write guard, and the debug view `tnwk.atmo.stack`.

**Acceptance criteria.**
1. Given the M1 Mercy yard map in a packaged build on the reference laptop at the Laptop preset, when the beat picker sets P01 and the clock runs 16:30 to 20:30, then every sun, moon, sky, cloud, fog, sky-light, exposure and grade value comes from the director and the foreign-write guard records zero writes by any other object.
2. Given a map, Blueprint or Level Sequence that adds a second directional light, sky light, sky atmosphere, height fog or cloud component, or keys exposure, white balance or colour-grading properties, when content lint runs, then it fails `REN.SoleAuthority` with the asset path, the owning department and the fix.
3. Given the same beat, clock, weather, season and location, when the preset changes between Lowest, Laptop and High, then the `FTNWKAtmosphereState` hash and all ten `MPC_World` values are identical on each preset.
4. Given C4_04's lock is active, when free-roam weather requests Clear, then the lock wins: weather stays Rain with full overcast, the clock stays within 18:00 to 19:30, and direct sun at the ground is 0 lux in every frame.
5. Given P01's lock with `SP_Spring`, then C4_04's lock with the late-summer profile, when `tnwk.atmo.stack` is opened, then it names the layer that supplied every field, and an automation test proves each of the six layers overrides only the fields it declares.
6. Given a material reading `MPC_World`, when the Weather Controller changes wetness or the Fire System changes fire glow, then the new value shows in the next rendered frame, and any other code writing `MPC_World` triggers an ensure in Development builds and a logged error in Test builds.
7. Given P01 and C4_04 on the reference laptop plugged in after 15 minutes, when profiled with US-QA-01's harness, then the director costs at most 0.2 ms of game thread per frame and sky, clouds and fog together at most 2.1 ms of GPU.

**Technical approach.**
- The director evaluates once per frame on the game thread after the clock and the Weather Controller, and pushes a component value only when its field changed, so render-thread proxy updates stay rare.
- The Base layer comes from the solar model in US-REN-02; until that lands in the same milestone, a fixed-sun stand-in named `TEMP_BaseLayer` is used (D-CH-16).
- US-WLD-05 decides when the season profile changes, always under cover (D-WS-04); until it lands in M2, a fallback picks the profile from `StoryDate` with the season months in `world-state/data/calendar.json`. A profile change is applied as a cut, because it only happens under cover.
- Weather changes blend over the Weather Controller's 20 to 40 game minutes; colours interpolate in OKLab, scalars linearly.
- Gameplay calls `ApplyMissionLock` at mission start behind the start fade. Locks are data, so new missions add assets, not code.
- `FTNWKAtmosphereState` has no preset input. The preset subsystem (US-ENG-02) only chooses techniques; the director reads the preset only to pick which component receives a value, for example volumetric clouds or the 2D layer.
- Saves hold the clock, weather and surface accumulation (D-WS-06), never the director's state; on load it recomputes from its inputs.

**Budgets and headroom.**
- Budget: sky, atmosphere, clouds and fog at or under 2.1 ms, 85% of the 2.5 ms line; the director at or under 0.2 ms of the 20 ms game thread, inside rendering's 0.3 ms share (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director); atmosphere data assets under 1 MB.
- Capacity headroom: the stack handles 12 layers; `MPC_World` reserves 20 parameter slots; lock data is sized for 72 missions, 10 season profiles, 20 weather states and 8 location types, twice today's content.
- Extension headroom: new weather states, location types, season profiles and mission locks are data; nothing depends on the preset, so more presets cost nothing; state derives from replicated inputs (clock, weather), so co-op clients would compute the same light; a UE6 port touches only C++.
- Schedule headroom: the high estimate of 10 covers integrating US-WLD-06 mid-story, Level Sequence coverage in the lint, and one rework of the `MPC_World` update path if Iris Xe makes per-frame updates costly.

**Test plan.**
- Automation tests `TNWK.Render.Atmosphere.Precedence`, `TNWK.Render.Atmosphere.PresetInvariance` (hash across presets on all fourteen lock states) and `TNWK.Render.Atmosphere.MPCWriteGuard`.
- Lint fixtures: a map with a second directional light and a Level Sequence keying exposure; both must fail.
- Functional map `FT_Atmosphere_MercyYard` loops P01 and C4_04; QA records costs with US-QA-01's harness and reads the guard log from a 15-minute packaged run for criterion 1.

**Out of scope.**
- Solar model, clock, units, exposure clamps and lamps (US-REN-02); GI and shadows (US-REN-03); LUTs and the override registry (US-REN-04); look-cam comparison (US-REN-05); the Flash Governor (US-REN-06).
- Weather simulation and accumulation (US-WLD-06); choosing seasons and swapping season layers (US-WLD-05); mission start fades (US-GPL-01).

**Risks and open questions.**
- Risk: engine features write the same components behind our back (auto-exposure in sublevel post-process volumes, Sequencer lighting tracks). Mitigation: the lint plus the runtime guard; cinematics review the rule.
- Open question for the owner (architecture open question 3): may free-roam weather rain on a mission whose tile is clear, or do all missions lock weather? The lock data supports both; until answered, only the fourteen listed missions lock.

## US-REN-02: Solar model, light units, exposure and the lamp library

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-01
- **Traces to:** D-CH-16, D-CH-17, D-WS-06; WORLD_STREAMING_ARCHITECTURE.md §3; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §7; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; VISUAL_REQUIREMENTS.html, Colour rules for the world; DESIGN.md, colour tokens
- **Missions:** all

**Story.** As a lighting artist, I want the sun and moon placed by real astronomy at 40° N, every light in physical units with clamped exposure, and every lamp chosen from one preset library, so that spring noon, November dusk and P01's supper under two kerosene lamps read true on the laptop while ember stays the fire's alone.

**Context.** WORLD_STREAMING_ARCHITECTURE.md §3 sets the clock, solar model, units, exposure clamps and lamp presets. The owner fixed the clock at 48 real minutes per game day (2 minutes per game hour); missions can lock it, jump it behind cover or script it, as P01 does from 16:30 to 20:30. Lamplit beats run through the game: P01, C2_03, C2_05's single lamp, C4_05's press at night, C5_03's lanterns and E04; the county seat has electric light (C1_03), Mercy has none. The colour rule says ember appears only in the 1891 memory and at the archive, and lamplight and sunsets stay well below its saturation. In OKLCh, ember #F0702A has chroma 0.176 at hue 45°, while the warmest non-fire tiles (C2_03's key, C5_01's key) stop at 0.134. A raw 1,900 to 2,000 K blackbody colour sits at chroma 0.18, so the ember check must judge colour as rendered, not as typed.

**Scope.**
- `UTNWKGameClock` (game-instance subsystem): game minutes since midnight at 2 real minutes per game hour, with `LockRange`, `JumpUnderCover`, `PlayCurve` (curve assets such as `TC_P01_Supper`) and `GetSaveState` and `RestoreSaveState` for US-NAR-03's snapshot.
- `FTNWKSolarModel`: sun and moon positions and moon phase from date, time and 40° N; feeds the director's Base layer.
- Physical units: sun and moon in lux, local lights in candela, sky light from the captured sky; `UTNWKExposureProfile` with EV100 clamps per location type, as starting values for art review: exterior day 9 to 15, exterior night −3 to 5, interior lamplit 0 to 8; adaptation at most 1.5 EV per second brightening and 1.0 darkening.
- Sky-light slices: the real-time capture time-sliced so a full refresh completes every 12 frames (0.4 s) on the laptop, with a forced full capture under cover.
- The lamp library, `UTNWKLampPreset` assets: `LP_KeroseneTable` (1,950 K, 12 cd), `LP_BarnLantern` (1,900 K, 4 cd), `LP_StoveGlow` (2,000 K, 3 cd, slow breathing under 1.5 Hz), `LP_Candle` (1,850 K, 1 cd), `LP_CountySeatBulb` (carbon filament, 2,100 K, 16 cd, steady) and `LP_FireSource` (spawnable only by the Fire System). Each sets radius, source size, flicker curve, specular scale and shadow priority.
- `LP_SpeakerFill`: an unshadowed, non-flickering fill preset that cinematics requests through the Scene API for lamp-lit faces; only this department sets its values, and it counts inside the unshadowed local-light share.
- `UTNWKLampComponent`, the only local light allowed in content; a raw point or spot light fails lint `REN.LampPreset`.
- Lint rule `REN.EmberRange` and `UTNWKLocalLightBudget`, which arbitrates shadowed and total local lights per preset: Lowest 2 shadowed (24 total, a proposal), Laptop 4 shadowed and 48 total, High MegaLights up to 120.

**Acceptance criteria.**
1. Given the solar model at 40° N, when queried at solar noon on 15 April, 21 June and 25 November 1903, then sun elevation matches the NOAA solar calculator within 0.2° (about 60°, above 73° and about 29°), and direction matches within 0.2° at 24 sampled hours on each date.
2. Given the clock with no lock, when 48 real minutes pass in a packaged build, then 24 game hours pass within one frame; P01's curve runs 16:30 to 20:30 as authored; a jump under cover lands with no visible sun blend.
3. Given a walk from Mercy's sunlit yard at 17:00 into the lamplit reading room and back, when exposure is logged per frame, then it stays inside each location type's clamp and never changes faster than 1.5 EV per second.
4. Given P01's supper on the Laptop preset, when every light in view is inspected, then all use library presets, the table lamps use `LP_KeroseneTable`, at most four cast shadows and at most 48 are active.
5. Given every light in the project, when the nightly content lint renders it onto an 18% grey card at its location type's exposure through the base film response, then any light landing within OKLCh hue 35° to 60° at chroma 0.14 or above that is not a Fire System `LP_FireSource` fails `REN.EmberRange`; a seeded ember point light fails and the five other presets pass.
6. Given the golden path through Mercy at night with every lamp lit, on the reference laptop plugged in after 15 minutes, when profiled, then unshadowed local lights cost at most 1.27 ms, shadowed local lights at most 1.4 ms of the shadow pass, and sky-light slices at most 0.3 ms per frame.

**Technical approach.**
- Sun position uses the NOAA algorithm (Julian date, declination, equation of time); the moon uses a low-precision Meeus model (about 0.3°), with illuminance scaled by phase. The clock is local mean solar time, so 12:00 sits within the equation of time of solar noon; this is a proposal and needs no longitude.
- Sun illuminance follows elevation through Sky Atmosphere transmittance; the director zeroes direct sun under full overcast.
- `UTNWKLocalLightBudget` ranks candidates each frame: Fire System key lights first, then lamps a mission flags as hero, then screen size. A light changes shadow state at most once per 0.5 s with a 0.25 s fade, so shadows never pop.
- The `REN.EmberRange` lint renders each light in a 64 × 64 grey-card capture in an editor commandlet and converts the result to OKLCh; it plugs into US-TLS-02's lint framework.
- Flicker curves are data on the preset; the photosensitivity limits on them are checked by US-REN-06's lint.

**Budgets and headroom.**
- Budget: unshadowed local lights at or under 1.27 ms (85% of 1.5 ms); shadowed local lights at or under 1.4 ms, which with US-REN-03's 2.85 ms for cascades keeps shadows at 4.25 ms, 85% of 5.0; Fire System `LP_FireSource` shadow casters take slots from the same pool of four on the Laptop preset and are costed inside this 1.4 ms shadowed share (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits); `LP_SpeakerFill` is unshadowed and counts inside the 1.27 ms; sky-light slices inside US-REN-01's 2.1 ms sky share; clock and solar model under 0.05 ms of game thread, inside rendering's 0.3 ms share.
- Capacity headroom: the library is built for 24 presets against today's six; arbitration is tested with 96 candidate lights in view, twice the Laptop cap; the clock and solar model accept any date from 1891 to 1910 and any latitude.
- Extension headroom: new presets such as railway signal lamps for C4_02 are data; new location types (an interior-daylight clamp) are data; a slower clock inside Mercy is a rate change in the clock asset.
- Schedule headroom: the high estimate of 9 covers calibrating the grey-card lint against art review and two rounds of exposure-range tuning.

**Test plan.**
- Unit tests compare the solar model with a NOAA table at 12 dates and 24 hours; clock tests cover rate, locks, curves and save round-trips.
- Functional map `FT_Exposure_Walk` logs exposure per frame for criterion 3; lint fixtures prove criterion 5.
- QA runs US-QA-01's Mercy-at-night golden path on the reference laptop for criterion 6 and inspects P01 for criterion 4.

**Out of scope.**
- Fire System lights, `LP_FireSource` behaviour and the fire-leak key light (US-GPL-04, co-owned); flicker limits (US-REN-06); cascades and GI (US-REN-03); white balance and grading (US-REN-04); storing the clock in the save (US-NAR-03, which calls this story's save hooks).

**Risks and open questions.**
- Risk: a physically correct 1,950 K kerosene light may land in the ember range even as rendered. Mitigation: art direction chooses between a lamp colour filter and the interior grade; the lamp keeps its 1,950 K temperature either way.
- Answered: the owner fixed 48 real minutes per game day (CLAUDE.md, decided item 5); missions lock or script the clock, as P01 does.
- Open question for `engine-platform`: the Lowest total-light cap of 24 is a proposal.

## US-REN-03: Laptop global illumination path and sun-bounce fill

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-02, US-WLD-01
- **Traces to:** D-CH-01, D-CH-17; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md, Findings that shaped this design; WORLD_STREAMING_ARCHITECTURE.md, Performance targets; WORLD_STREAMING_ARCHITECTURE.md, Milestones; WORLD_STREAMING_ARCHITECTURE.md, Risks
- **Missions:** all

**Story.** As the technical director, I want the three laptop GI candidates measured on the reference laptop with shadows and the sun-bounce fill in place, so that the M0 engine gate (US-ENG-04) decides on real numbers, and whichever path wins still lights Mercy the way the colour script asks.

**Context.** Integrated graphics rule out full Lumen on the laptop. The architecture's findings name three candidates: Lumen Irradiance Fields (Epic's Medium GI level), Lumen Lite (reported by PC Gamer for 5.8, not yet in Epic's documentation), and distance-field AO plus screen-space AO under a sky light, which Lowest uses anyway. §4's preset table sets 3 shadow cascades with the far cascade cached and distance-field shadows beyond on Laptop, 2 cascades on Lowest, and virtual shadow maps on High. Where Lumen isn't running, the director adds one unshadowed sun-bounce fill. §2 requires GI data to travel in the same span layer as its geometry, so `L_Mercy_NewWindows` brings its own interior light. US-ENG-04's benchmark scene (Mercy yard block-out, 40 lamps, rain, 2.5 million triangles, HLOD valley) is where this is measured. The architecture's M0 list includes `MPC_World`, so this story commits the asset.

**Scope.**
- Three GI profiles, `GI_IrradianceFields`, `GI_LumenLite` and `GI_DFAOSSAO`, switchable at runtime in the benchmark scene through US-ENG-02's scalability groups.
- Shadows: cascaded shadow maps with 3 cascades, split at 10 m, 40 m and 140 m as starting values; the far cascade rendered into a persistent atlas and re-rendered only when the sun moves more than 0.5° or a layer swap changes its contents; distance-field shadows to 600 m; Lowest uses 2 cascades; High uses virtual shadow maps.
- `UTNWKSunBounceFill`: one unshadowed directional light opposite the sun and raised 30° above the horizon, its intensity a set fraction of sun illuminance times the season profile's ground albedo, tinted by that albedo; active only where Lumen isn't computing bounce.
- High: full Lumen GI and reflections, virtual shadow maps and MegaLights, as detail only.
- `MPC_World` asset with its ten parameters at default values, committed as the contract stub so materials and the benchmark rain bind to it from M0; US-REN-01 makes the director its only writer.
- Lint rule `REN.GIDataLayer`: every reflection capture, local fog card and precomputed GI actor sits in the same span layer as the meshes inside its bounds.
- `GIBenchmarkReport`: per candidate, GI and AO time, shadow time, GI memory and captures at P01 17:00 and C4_04 18:30 beside full Lumen on High.

**Acceptance criteria.**
1. Given the benchmark scene in a packaged build on the reference laptop at the Laptop preset, plugged in after 15 minutes, when each candidate runs the scripted camera path, then the report records GI and AO GPU time (p50, p95, p99), shadow time and GI memory, and either at least one candidate holds GI and AO at or under 4.25 ms p95 with GI data at or under 0.34 GB, or the report states that none does.
2. Given the Laptop preset with the sun at P01's 17:00 position over the Mercy yard, when profiled, then cascades plus distance-field shadows cost at most 2.85 ms p95, and at the default clock rate the far cascade re-renders at most once every 4 s.
3. Given the DFAO plus SSAO candidate with the fill on, when P01 and C4_04 captures are compared with full Lumen on High, then every look-cam band lands within OKLab 0.10 in M0; the Laptop path chosen at the gate reaches 0.05 by M1.
4. Given `L_Mercy_OldWindows` and `L_Mercy_NewWindows` swapped behind a fade in the test map, when the reading room is captured and memory is inspected, then the interior light changes with the windows and no GI data from the inactive layer stays resident.
5. Given a map with a reflection capture in a different span layer from the meshes inside its bounds, when content lint runs, then it fails `REN.GIDataLayer`, naming the actor and both layers.
6. Given the High preset on the discrete-GPU test PC, when the same path runs, then Lumen GI, reflections and volumetric fog cost at most 3.4 ms, and a configuration diff shows only scalability values changed from Laptop.
7. Given the report, when US-ENG-04 reviews it, then it names the recommended Laptop path, its fallback and the measured margin to the 4.8 ms headroom line.

**Technical approach.**
- Intel's UE5 optimization guide and Xe-LP guide are read before work starts; DirectX 12 only.
- Irradiance Fields come from Epic's Medium GI scalability level; Lumen Lite from its 5.8 scalability setting; DFAO plus SSAO from the sky light with distance-field AO. Mesh distance fields use a reduced resolution scale on Laptop to fit memory.
- If the engine's own cascade caching can't hold the far cascade between sun moves, a small far-cascade cache is added in `TNWKRender` and entered in the engine patch register.
- The fill is a component the director drives in M1; in M0 it reads a fixed benchmark sun. It is never authored per scene.
- Distance fields are generated per mesh and travel with their actor; the lint covers everything else that carries lighting data.

**Budgets and headroom.**
- Budget: GI and AO at or under 4.25 ms and cascades at or under 2.85 ms (with US-REN-02's 1.4 ms of shadowed lamps, shadows land at 4.25 ms, 85% of 5.0); GI data at or under 0.34 GB of 0.4 GB; shadow maps at or under 0.17 GB of 0.2 GB.
- Capacity headroom: the lint and resident-memory checks are sized for 40 span and season layers against today's 20; the benchmark runs at the full 2.5 million triangles and 40 lamps.
- Extension headroom: a fourth candidate, such as a later 5.8.x GI change, slots in as another profile; hardware ray tracing on High is a scalability value; a UE6 port reuses the profiles.
- Schedule headroom: the high estimate of 9 covers Lumen Lite behaving unlike the press reports, an Intel driver regression forcing a rerun, and the far-cascade cache.

**Test plan.**
- Nightly benchmark runs through US-QA-01's harness for the last two weeks of M0, three candidates each night; QA signs criteria 1, 2 and 7 from the report.
- Capture comparison for criterion 3 uses US-REN-05's OKLab code once it lands, and a simple band-average script before then.
- Layer-swap functional test `FT_GI_Windows` for criterion 4; lint fixtures for criterion 5.

**Out of scope.**
- The benchmark scene and the gate decision (US-ENG-04); scalability plumbing and the presets (US-ENG-02); the director driving the fill (US-REN-01); formal nightly look cams (US-REN-05).

**Risks and open questions.**
- Risk: Irradiance Fields unsupported on Iris Xe. Mitigation: the DFAO path with the fill is measured in parallel; Unity 6 stays the owner's alternative.
- Open question for the owner: which discrete GPU defines the High test PC for criterion 6 and the 0.05 consistency check?

## US-REN-04: Grading stack and the look-override registry

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 3 / 4 / 6 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-01
- **Traces to:** D-CH-07, D-CH-17, CIN-01, CIN-06; WORLD_STREAMING_ARCHITECTURE.md §4; VISUAL_REQUIREMENTS.html, Colour rules for the world; VISUAL_REQUIREMENTS.html, Colour script
- **Missions:** all; `LO_Memory1891` only in P02 and C2_01

**Story.** As an art director, I want one film response with blended season and weather LUTs, and a registry that refuses any look override not approved for the mission it runs in, so that the whole game grades the same way on every preset and the 1891 memory is the only authored exception.

**Context.** WORLD_STREAMING_ARCHITECTURE.md §4 allows one base film response for the whole game, blended with a season LUT and a weather LUT, and nothing else grades the image. Its override registry holds one entry, `LO_Memory1891`, allowed in P02 and the C2_01 insert, which reuses P02's frames exactly: a frost-blue 1891 night with fixed clock, weather and exposure and no blur, sepia or vignette. The colour rules say the memory is sharp with no film grain, that grief is flat light (C4_04 has no direct sun, C2_02 is shadowless), and that C4_04's grief and C5_04's blue snow against fire come from weather and the clock, never an override. The cinematics brief forbids scenes to grade or relight outside the registry (CIN-01, CIN-06). The mechanism lands in M1; `LO_Memory1891`'s final values are tuned with the 1891 memory set in M3.

**Scope.**
- `DA_FilmResponse`: the single base tone curve, white point and fixed post settings, with vignette, film grain, chromatic aberration, motion blur and depth of field off.
- Five season LUTs (one per season profile) and ten weather LUTs (one per weather state), 32³ each, authored from the colour-script tiles.
- `UTNWKGradeBlender`: composes the base, season and weather weights into one 32³ LUT on the GPU whenever weights change; post samples that one LUT.
- `UTNWKLookOverride` asset: name, allowed mission IDs, blend-in and blend-out seconds, approver and date, and the only fields it may change: clock, weather, season profile, fixed exposure and LUT. The schema has no field for blur, sepia, vignette or grain.
- `DA_LookOverrideRegistry` with one entry, `LO_Memory1891` (P02, C2_01), and an M1 placeholder asset with a test LUT on a test map.
- Runtime enforcement in `RequestLookOverride`, and lint rule `REN.OverrideRegistry`.

**Acceptance criteria.**
1. Given the same inputs on Lowest, Laptop and High, when the grade is composed, then the composed LUT is identical bit for bit: same 32³ size, same weights, same values.
2. Given weather moving from Clear to Rain over 30 game minutes in the Mercy yard, when the LUT weights are logged every game minute, then they change monotonically with no step larger than one twentieth of the total change, and no other post-process volume contributes grading.
3. Given `LO_Memory1891` requested in P02 or C2_01, when it blends in, then it fixes clock, weather and exposure as authored within its blend-in time; vignette, grain, blur and depth of field are zero in the frame's post settings; and neutral greys stay within OKLab chroma 0.02 of neutral, so there is no sepia cast.
4. Given a request for `LO_Memory1891` in C4_04, C5_04 or any mission not on its list, when it is made at runtime, then it is refused, logged with the mission and caller, and the frame is unchanged.
5. Given a map, Level Sequence or mission data asset that references an override outside its listed missions, or a registry entry without approver and date, when CI lint runs, then the change fails `REN.OverrideRegistry`.
6. Given the C4_04 and C5_04 look-cam states, when the nightly capture runs, then the override slot of the precedence stack is empty in both and the grade comes only from base, season and weather.
7. Given the Laptop preset on the reference laptop plugged in after 15 minutes, when profiled, then tone mapping and LUT sampling cost at most 0.3 ms per frame and LUT composition at most 0.05 ms in frames where weights change.

**Technical approach.**
- The director's unbound post-process volume carries the composed LUT and the film response; no other volume may set grading (`REN.SoleAuthority` in US-REN-01).
- Composition is a render-graph compute pass writing a 32³ volume texture, cached until weights change. LUT size and precision never vary by preset.
- Overrides enter the precedence stack's top slot through US-REN-01; the slot checks the current mission from `IStoryState` against the registry before blending.
- The film response and LUTs are authored by the team from the colour script and the place and light notes in `docs/VISUAL_REQUIREMENTS.html`, never matched to another game's grade or captures; review checks each LUT's source notes.
- HDR output takes the same LUT before the output transform, so SDR and HDR share one grade.

**Budgets and headroom.**
- Budget: tone mapping and LUT allocated 0.35 ms of the 4.0 ms post line, landing at or under 0.3 ms (the rest belongs to XeSS, the Flash Governor and engine post; WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits); composition at or under 0.05 ms when it runs; all LUTs about 2 MB inside the render-target line.
- Capacity headroom: the blender takes 10 season and 20 weather LUTs, twice today's; the registry accepts any number of entries and mission lists covering all 52 mission records, though policy allows only one today.
- Extension headroom: a newly approved override is a registry entry with an approved mission list and art-direction sign-off, no code; an accessibility colour filter would sit after the grade as a setting, not an override; a UE6 port keeps the assets.
- Schedule headroom: the high estimate of 6 covers an engine patch if UE's post path won't accept a runtime-composed LUT texture.

**Test plan.**
- Automation tests `TNWK.Render.Grade.PresetInvariance`, `TNWK.Render.Grade.BlendMonotonic` and `TNWK.Render.Override.Refusal`.
- Lint fixtures: a Level Sequence in C4_04 that requests `LO_Memory1891`, and a registry entry without approver; both fail.
- Captures of the placeholder override on the test map measure grey chroma for criterion 3; QA reads US-REN-05's nightly report for criterion 6.

**Out of scope.**
- Interim `LO_Memory1891` values approved by art direction for the M2 slice (US-GPL-18); final values and the 1891 memory set in M3 (owner to be named by the producer); the memory's camera lock at Amos's height (US-CIN-03, CIN-06); look-cam comparison (US-REN-05); the HDR output mode itself.

**Risks and open questions.**
- Risk: the C2_01 insert drifts from P02's frames if either mission's state differs. Mitigation: the override fixes clock, weather and exposure, so both render the same values.
- Open question for the producer: US-GPL-18 now runs the M2 slice on interim values, but no M3 story owns tuning `LO_Memory1891`'s final values; should it join US-CIN-03 or a new rendering story?

## US-REN-05: Look-cam conformance and the colour-script report

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 5 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-01, US-TLS-02, US-QA-01
- **Traces to:** D-CH-17, D-WS-04; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §7; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; WORLD_STREAMING_ARCHITECTURE.md, Milestones; VISUAL_REQUIREMENTS.html, Colour script
- **Missions:** all

**Story.** As an art director, I want every mission's look cam captured each night on the Laptop preset and compared in OKLab with its three colour-script targets, so that drift from the colour script shows up the morning after it happens, on the machine players actually have.

**Context.** WORLD_STREAMING_ARCHITECTURE.md §4 turns the colour script into a test. A look cam is a camera transform, clock time, weather state and beat. A nightly job loads each one in a packaged build on the Laptop preset, renders a 1080p SDR frame after tone mapping, and averages it in OKLab over three bands: sky (top 20%), key light (around 58%) and ground (bottom 40%). Tolerance is 0.10 per band at first; High must land within 0.05 of Laptop; Lowest is checked for readability, not colour. A miss flags an art review and never breaks the build, and the report shows all 36 tiles beside their captures in mission order. The targets are the three colours per mission in the script data of `docs/VISUAL_REQUIREMENTS.html`. M1's exit needs P01 and C4_04 to pass with no override. US-QA-02's beat × outcome sweep consumes these captures; US-TLS-02 builds and schedules; US-QA-01 runs the laptop.

**Scope.**
- `UTNWKLookCam` data assets, one per mission (36): map, camera transform and field of view, clock time, weather state, beat, outcome set, and the expected season profile; `ATNWKLookCamMarker` for placing them in the editor.
- `TNWKColourScriptImport`, an editor commandlet that reads `docs/VISUAL_REQUIREMENTS.html` as text, extracts each mission's three targets and writes `DA_ColourScriptTargets`. It never edits the page.
- `UTNWKLookCamRunner` in Test builds: loads the map, sets the beat through US-NAR-01's debug picker and the clock and weather through the director's debug inputs, hides the interface, waits for convergence, and captures the 1920 × 1080 SDR output after tone mapping.
- The comparison: sRGB decoded to linear, converted to OKLab per pixel, averaged over sky rows 0 to 215, key rows 572 to 679 (a 10% band centred at 58%) and ground rows 648 to 1079, then the Euclidean distance to each target; tolerance is data, default 0.10.
- High consistency: the same cams on the High test PC, compared band by band with that night's Laptop captures.
- `MeasureContrast`, a region-of-interest luminance contrast check for Lowest readability, used by US-GPL-04's 3:1 hinge, stirrup and bar test.
- The report, built as a CI artefact: 36 tiles beside captures in mission order, distance per band, state (pass, miss, no content yet) and a 30-night trend.

**Acceptance criteria.**
1. Given the nightly packaged Test build on the reference laptop at the Laptop preset, when the job runs, then it captures every look cam whose map exists (P01 and C4_04 in M1) at 1920 × 1080 SDR after tone mapping with the interface hidden, marks the rest not built, and publishes the report with 36 tiles in the bible's order from P01 to E04.
2. Given P01's cam at 17:00 clear in spring and C4_04's at 18:30 in rain under full overcast, when compared, then every band of both captures is within OKLab 0.10 of its target and the override slot is empty.
3. Given the same built cams on the High test PC, when compared band by band with that night's Laptop captures, then any band farther than 0.05 is flagged as a preset-consistency miss naming the mission and band.
4. Given a capture that misses a target, when the report is built, then the mission is flagged for art review with capture, target and distance per band and the build stays green; a crash, a black frame or a missing cam in a map that exists turns the nightly red.
5. Given a change to a mission's colours in `docs/VISUAL_REQUIREMENTS.html`, when CI runs, then the import detects the difference and fails until `DA_ColourScriptTargets` is regenerated.
6. Given a synthetic frame of three flat bands in known sRGB colours, when the comparison runs, then its OKLab averages match a reference implementation within 0.001 per channel; two captures of the same build differ by at most 0.005 per band.
7. Given the job on the reference laptop, when it runs nightly, then each built cam's capture and comparison finishes within 85 s, so all 36 Laptop captures will fit within 51 minutes once their maps exist.

**Technical approach.**
- Convergence: wait until exposure changes by less than 0.02 EV over 30 frames and 60 frames of upscaler history have accumulated, with a 15 s ceiling; a cam that never converges is logged as a failed capture.
- Missions without built content render as "no content yet", not as misses, so M1's report is honest about the 34 tiles still in block-out.
- Cams for contained maps (the county seat, courthouse and jail, the mail-stop interior, the 1891 memory) live in those maps.
- Captures use the director's normal inputs; the runner never sets a light directly, so a pass proves the system and not the test.
- The runner and `MeasureContrast` are compiled out of Shipping builds.

**Budgets and headroom.**
- Budget: zero frame cost in Shipping; at or under 51 minutes of a proposed 60-minute nightly slot from US-TLS-02, 85%; about 110 MB of captures a night, 30 nights kept.
- Capacity headroom: built for 72 cams (more than one per mission, outcome variants such as E01's three Mercy states, companion missions), twice today's 36.
- Extension headroom: more bands or per-region targets, HDR captures for US-REN-06 and US-QA-03, per-mission tolerances as lighting matures, and colour checks on Lowest are all data or new comparators.
- Schedule headroom: the high estimate of 8 covers non-deterministic captures from XeSS history and exposure, and standing up the High test PC.

**Test plan.**
- Unit test on the synthetic frame against a reference implementation; a determinism run captures one build twice.
- A seeded miss (C4_04 forced to Clear weather) must flag art review without failing the build; a seeded missing cam must fail it.
- QA signs criteria 1, 2 and 7 from the nightly report on the reference laptop, and criterion 3 from the High test PC's run.

**Out of scope.**
- Passing the other 34 cams: each joins the nightly run with no code change as its map is built, P02 and C1_01 with US-GPL-18 in M2 and the chapter and epilogue missions with US-GPL-09 to US-GPL-15 in M5, and its pass is signed in that story.
- The nightly scheduler and packaged builds (US-TLS-02); the laptop harness (US-QA-01); the beat × outcome sweep (US-QA-02); the hero-readability content and fire-leak key light (US-GPL-04, co-owned); photosensitivity captures and certification (US-REN-06, US-QA-03).

**Risks and open questions.**
- Risk: a band average can be right while the image is wrong. Mitigation: the report shows each capture beside its tile for the art review, which decides.
- Open question for art direction: is a 10% key band centred at 58% the right reading of the tiles' gradient?

## US-REN-06: Flash Governor

- **Department:** Rendering and lighting (`rendering-lighting`)
- **Epic:** EP-04 Light and look
- **Milestone:** M3
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-01, US-REN-04
- **Traces to:** D-CH-17; WORLD_STREAMING_ARCHITECTURE.md §7; WORLD_STREAMING_ARCHITECTURE.md, Findings that shaped this design; WORLD_STREAMING_ARCHITECTURE.md, Milestones; VISUAL_REQUIREMENTS.html, Accessibility; DESIGN.md, colour tokens
- **Missions:** all; certified on P02, C4_03 and C5_04

**Story.** As a player with photosensitive epilepsy, I want the renderer itself to stop any part of the screen flashing more than three times a second, so that the 1891 fire, the C4_03 storm and the C5_04 archive are safe to play in SDR and HDR on every preset.

**Context.** WORLD_STREAMING_ARCHITECTURE.md §7 specifies an always-on governor of about 0.1 ms, following ITU-R BT.1702-3 as WCAG 2.3.1 does. A general flash is a change of 20 cd/m² or more where the darker state is below 160 cd/m²; saturated-red transitions count regardless of luminance; the limit is three flashes in any one second over 25% of any 10° field, about 640 × 360 px at 1080p. Ember #F0702A has a red share of 0.61, below WCAG 2.2's 0.8 saturated-red ratio. The governor damps fire flicker, lightning and exposure speed, and allows isolated single, double or triple flashes such as one lightning strike. M3's exit requires P02, C4_03 and C5_04 to pass in SDR and HDR on Laptop and High. Offline certification with a Harding-style analyser is US-QA-03. Fire light and hero readability live in US-GPL-04, where this department co-owns the fire-leak key light and the light-leak geometry in the door hardware kit.

**Scope.**
- `FTNWKFlashGovernorPass`: a render-graph compute pass after tone mapping on the output image, reducing it to 16 × 9 tiles of mean display luminance and red share, at any output resolution.
- Display luminance: SDR decoded to linear and scaled by the SDR paper-white setting; HDR decoded from PQ to absolute nits.
- A rolling one-second history per tile, by time not frame count, so 30 and 60 fps behave alike.
- Window logic: every 5 × 3-tile window (84 positions); a window flashes when at least 4 of its 15 tiles (over 25%) make an opposing pair of qualifying transitions, or saturated-red transitions at a red share of 0.8 or more.
- Damping: `GetDamping` returns factors from 0 to 1 for `FireFlicker`, `Lightning` and `ExposureSpeed`. The Fire System (US-GPL-04) scales flicker amplitude; the director scales lightning intensity and exposure adaptation speed (US-REN-01, US-REN-02).
- Lint rule `REN.FlickerRules`: lights with a radius over 3 m, and every Fire System key light, flicker below 3 Hz with a swing under 20 cd/m² on a lit grey card; fast flicker only on small sources such as embers and lamp flames.
- Debug overlay `tnwk.flash.overlay` and a per-frame log for QA. No setting turns the governor off.

**Acceptance criteria.**
1. Given a test map where a full-screen light is driven through the fire-flicker channel at 10 Hz between 0 and 100 cd/m², when run in SDR on the reference laptop at the Laptop preset, then no window logs a fourth flash in any one-second span and damping engages within 2 frames.
2. Given C4_03's storm lock, when one maximum-intensity lightning strike fires, then it passes undamped; when five strikes fire within one second, then damping engages after the third.
3. Given HDR output at 1,000 nits peak, when criteria 1 and 2 are rerun, then thresholds apply in real nits and every pass or fail matches the SDR result.
4. Given saturated red alternating with black over 25% of a window at 5 Hz, when run, then the transitions are counted and damped; ember-coloured flicker with a red share of 0.61 is not counted as saturated red.
5. Given play-throughs of P02's memory, C4_03 and C5_04 in SDR and HDR on Laptop and High, when the governor log is read, then no window exceeds three flashes in any second, and the captures go to US-QA-03.
6. Given a light over 3 m in radius flickering above 3 Hz or swinging over 20 cd/m², when lint runs, then it fails `REN.FlickerRules`; ember and lamp-flame sources under the size limit pass.
7. Given C5_04's fire on the reference laptop plugged in after 15 minutes, when profiled, then the governor costs at most 0.085 ms of GPU and 0.05 ms of CPU per frame.

**Technical approach.**
- Reduction and detection run on the GPU; the history ring is a small structured buffer of 144 tiles by 64 entries. The damping vector reaches the CPU through a staging buffer two frames late, without a stall.
- Because of that latency, damping engages when a window reaches its third flash in the current second, so the fourth never reaches the screen.
- Damping eases in within 2 frames and releases over 1 s, so the fire's read never snaps.
- The tile grid is a fixed fraction of the screen, matching the standard's screen-fraction method, so a 1440p High image uses the same windows.

**Budgets and headroom.**
- Budget: at or under 0.085 ms of GPU (85% of the 0.1 ms allocation inside the 4.0 ms post line) and 0.05 ms of CPU; under 64 KB of memory.
- Capacity headroom: built for 8 damping channels against today's three, and a 32 × 18 grid for 4K output without changing the logic.
- Extension headroom: a stricter player setting from US-UI-05, new channels (combat muzzle flashes from US-GPL-02) and new HDR display types are data; the pass ports to UE6's render graph.
- Schedule headroom: the high estimate of 9 covers checking the thresholds against the BT.1702-3 text, readback latency on Iris Xe, and HDR calibration.

**Test plan.**
- Synthetic pattern maps for criteria 1 to 4 run in CI on every change to `TNWKRender`.
- QA plays P02, C4_03 and C5_04 in SDR and HDR on both presets for criterion 5 and profiles criterion 7 with US-QA-01's harness; lint fixtures prove criterion 6.

**Out of scope.**
- Offline certification with Harding FPA or PEAT (US-QA-03); the Fire System, fire light, light-leak geometry and the 3:1 hero-readability test (US-GPL-04, co-owned); lightning event generation (US-WLD-06); the HDR output mode and photosensitivity warning screens.

**Risks and open questions.**
- Risk: tile averages miss fine patterns inside one tile. Mitigation: the offline analyser in US-QA-03 checks full frames before each milestone.
- Question for `technical-director`: `GetDamping` extends the `MPC_World` contract; it needs review and a note to gameplay-missions.
- Open question: the SDR paper-white default must be confirmed against BT.1702-3's SDR assumptions.
