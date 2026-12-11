# Engine and platform stories

Owned by the `engine-platform` agent. The department gives every other team a stable, laptop-first Unreal Engine 5.8.x project on Windows 10 and 11 with DirectX 12: the module layout and engine patch policy, the Lowest, Laptop and High presets, locked 30 fps pacing with XeSS, stutter-free startup, the M0 engine gate and the DualShock 4 and keyboard-and-mouse input layer.

## US-ENG-01: Project bootstrap and module architecture

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 3 / 4 / 6 engineer-weeks (low / likely / high)
- **Depends on:** none
- **Traces to:** D-CH-01, D-CH-16, D-CH-17, D-WS-07; WORLD_STREAMING_ARCHITECTURE.md, Decisions, Findings and Risks; CHARACTER_PIPELINE_REQUIREMENTS.md §11
- **Missions:** all

**Story.** As an engineer in any department, I want one Unreal Engine 5.8.x project with a fixed C++ module layout, a written coding standard and a documented engine patch set, so that thirteen departments can build in parallel on the reference laptop without stepping on each other and a later UE6 move is a port, not a rewrite.

**Context.** The owner confirmed Unreal Engine 5.8.x, locked to patch releases, on 9 December 2026 (D-CH-01), and Windows PC only with the Dell Latitude 5540 as the minimum machine (D-CH-17). The world architecture's findings say UE 5.8 is the last planned UE5 and that UE6 early access is targeted for late 2027 with a Verse-centred model, so systems must live in C++ and data assets with Blueprint only as thin glue. The repository holds documents and the Node reference build in `world-state/`; there is no engine project yet. Every other story starts here, and the contracts table names the preset and platform subsystems this story must provide.

**Scope.**
- The `TheNamesWeKeep.uproject` on UE 5.8.x, Win64 only, DirectX 12 only (`DefaultEngine.ini` sets the D3D12 RHI and removes D3D11 and Vulkan from the target platform list).
- Runtime modules, one owner each: `TNWKCore` (shared types, logging categories, subsystem base classes), `TNWKPlatform` (engine-platform), `TNWKInput` (engine-platform), `TNWKStory` (narrative-systems), `TNWKWorld` (world-streaming), `TNWKRender` (rendering-lighting), `TNWKAnimation` (character-animation), `TNWKHorses` (horses-wagons), `TNWKAI` (ai-behaviour), `TNWKMissions` (gameplay-missions), `TNWKAudio` (audio-dialogue), `TNWKCinematics` (cinematics), `TNWKUI` (ui-ux) and the primary game module `TNWKGame`.
- Editor and test modules: `TNWKEditor`, `TNWKDataImport` and `TNWKLint` (tools-pipeline), `TNWKTests` (functional and automation tests).
- A module dependency rule: every module may depend on `TNWKCore` and `TNWKPlatform`; cross-department use goes only through the interfaces in the contracts table; no cycles. A `Build.cs` checker runs in CI.
- Stub `UTNWKPresetSubsystem` (current preset, `OnPresetChanged`) and `UTNWKPlatformSubsystem` (power source, thermal state, driver version, input device in use), with the full behaviour delivered by US-ENG-02, US-ENG-03 and US-ENG-05.
- A coding standard, `CodingStandard.md` in the game repository: Epic's standard plus the project rules in the technical approach below.
- The engine patch policy and patch register (`EnginePatches.md` in the game repository).

**Acceptance criteria.**
1. Given a clean Windows 11 machine with the pinned 5.8.x engine, when an engineer syncs and builds `TheNamesWeKeepEditor` Development Win64, then it compiles with zero warnings in project modules and opens an empty test map.
2. Given the packaged Development Win64 DX12 build of the empty map, when it runs on the reference laptop plugged in after 15 minutes, then it holds 30 fps and the engine's low-level memory tracker attributes at most 1.02 GB to engine and code, 85% of that line in the memory plan.
3. Given any project module, when the CI `Build.cs` checker runs, then a dependency on another department's private headers or a cycle fails the change with the module names in the message.
4. Given a Blueprint asset in the project, when content lint runs, then a Blueprint graph containing a loop node or more than 40 nodes in one function fails with the rule name, owning department and fix.
5. Given the patch register, when the engine binaries are built, then every engine source difference from the stock 5.8.x tag appears in the register with its reason, owner and removal condition, and an unregistered difference fails the engine build.
6. Given any department's code, when it asks `UTNWKPresetSubsystem` and `UTNWKPlatformSubsystem` for state, then both return valid defaults from the first frame of the game instance.

**Technical approach.**
- Subsystems are `UGameInstanceSubsystem` classes in `TNWKPlatform`, so their lifetime matches the game and they need no singletons.
- Tunables live in `UPrimaryDataAsset` subclasses loaded through the Asset Manager; no tunable is hard-coded in C++ or set in a Blueprint.
- Blueprint is allowed for level glue, UI widget wiring and data-only subclasses. Game logic, ticking loops and story-state writes are C++ only.
- Actor ticking is off by default (`PrimaryActorTick.bCanEverTick = false` in project base classes); anything that ticks registers a named budget with `TNWKCore` stats so QA can see it.
- Patch policy: take a new 5.8.x patch only after one week on a branch with the nightly golden paths clean; a minor engine version (5.9, if Epic ships it) or UE6 needs the owner's decision.

**Budgets and headroom.**
- Budget: engine and code at or under 1.02 GB (85% of the 1.2 GB line); the empty packaged map at or under 2 ms game thread and 3 ms GPU on the reference laptop, so all later work starts from a clean floor.
- Capacity headroom: the layout takes twice today's thirteen department modules without restructuring, and the dependency checker has no module limit.
- Extension headroom: new departments add a module and a contracts row; a UE6 port touches C++ and data assets, not Blueprint logic; co-op authority can be added because subsystems never assume a single local player in their interfaces.
- Schedule headroom: the high estimate of 6 covers a 5.8.x patch landing mid-story and a second pass on the `Build.cs` checker.

**Test plan.**
- CI compiles the editor and a packaged build of the empty map per change (US-TLS-02) and runs the `Build.cs` checker.
- An automation test `TNWK.Platform.SubsystemDefaults` asserts both subsystems return valid defaults on the first frame.
- QA measures the empty-map build on the reference laptop with US-QA-01's harness and records memory and frame time on the story.
- A seeded failing Blueprint and an unregistered engine change prove the lint and the patch-register check fail as intended.

**Out of scope.**
- Preset content and the benchmark (US-ENG-02); pacing, upscaling and shader preparation (US-ENG-03); the input layer (US-ENG-05).
- The CI system itself and the lint framework (US-TLS-02); this story supplies the Blueprint-as-glue and module rules to it.

**Risks and open questions.**
- Risk: a plugin needed by another department (XeSS 3.1, Wwise) lags a 5.8.x patch. Mitigation: plugins are pinned with the engine and upgraded together under the same one-week rule.
- Risk: the 40-node Blueprint limit blocks legitimate UI wiring. Mitigation: the limit is a lint setting owned here; widget Blueprints get their own limit after the first UI story lands.
- Open question for the owner: is source control Perforce or Git with large-file storage? The module layout works with either; CI and the patch register depend on it.

## US-ENG-02: Scalability presets and the first-launch benchmark

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 3 / 5 / 7 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-CH-17, D-WS-07; WORLD_STREAMING_ARCHITECTURE.md, Decisions (items 2 and 3); WORLD_STREAMING_ARCHITECTURE.md, Performance targets (Presets, Laptop rules, Memory plan); WORLD_STREAMING_ARCHITECTURE.md §4, §7 and §8; CHARACTER_PIPELINE_REQUIREMENTS.md §1
- **Missions:** all

**Story.** As a player on the reference laptop, a weaker laptop or a discrete-GPU PC, I want the game to choose the right preset on first launch, remember it, and offer Lowest when I unplug, so that I get a steady frame rate without opening a settings screen and the valley looks the same on every machine.

**Context.** The world architecture defines three presets: Lowest for the weakest supported laptop (about 540p internal, XeSS Performance or TSR, 30 fps), Laptop for the reference Dell Latitude 5540 (720p internal, XeSS Quality or TSR, 30 fps locked) and High for a discrete GPU with 8 GB of video memory (about 960p internal from 1440p output, 60 fps target). The game picks one on first launch from a short GPU benchmark, lets the player change it, and offers Lowest on battery with the same 30 fps cap. Presets change resolution, sample counts, distances and techniques only; sun, sky, weather, season and grade are identical on all three. Several departments put values into a preset: rendering-lighting the GI technique, shadow cascades and light counts (§4), world-streaming the 256, 384 and 512 m loading ranges (§8), particle counts at 35%, 60% and 100% (§7), and character-animation face and cloth detail (US-ANI-07). This story owns how presets are defined, chosen, stored and applied; each department owns the values in its own section. US-ENG-01 leaves a stub `UTNWKPresetSubsystem` with defaults.

**Scope.**
- `UTNWKPresetDefinition`, a `UPrimaryDataAsset` with one instance per preset (`DA_Preset_Lowest`, `DA_Preset_Laptop`, `DA_Preset_High`): output and internal resolution, upscaler mode, frame-rate target, texture streaming pool (1.0, 1.5 and 4.0 GB), engine scalability group levels, and one named section per department holding console variables from an allow-list that department registers.
- The look guard: a project deny-list covering exposure, tone curve, colour grading, LUTs, sun, sky-light and fog colour. The preset schema has no field for sun, sky, weather, season or grade.
- The full `UTNWKPresetSubsystem`: `GetCurrentPreset`, `RequestPreset(Preset, Reason)`, `OnPresetChanged(Old, New, Reason)` with reasons `Benchmark`, `Player`, `Battery` and `Restore`, and `OnPresetOffered(Preset, Reason)` for the interface to show.
- The apply pipeline: changes apply only while the front end or pause menu is open, in a fixed order (upscaler and resolution, scalability groups, department sections, texture pool); fields flagged `bRequiresRestart` are stored and applied at next launch.
- The first-launch benchmark: map `L_Bench_FirstLaunch` (a 150 m block-out of original geometry with the planned master materials, two lamps and a sky), a 20-second scripted camera run per tested preset, `FTNWKBenchmarkResult` (median and 95th-percentile GPU time, adapter vendor, dedicated and shared video memory, system memory, DP4a support) and the pure function `FTNWKPresetPicker::Choose`.
- Power source on `UTNWKPlatformSubsystem` (`GetPowerSource`, `OnPowerSourceChanged`), read from `GetSystemPowerStatus` every 2 s on a background thread.
- Persistence in `UTNWKGameUserSettings`, a `UGameUserSettings` subclass written to `GameUserSettings.ini` in the user's local application data folder, with a settings version for migration.

**Acceptance criteria.**
1. Given a fresh install of the packaged build on the reference laptop, plugged in, when the game first launches five times with settings deleted between runs, then the benchmark finishes in 45 s or less after shader preparation and picks Laptop every time.
2. Given the picker's fixture table (the reference laptop, an 80-EU Iris Xe laptop at 1.3 times the reference GPU time, a Gen11 adapter without DP4a, and an 8 GB discrete GPU), when `TNWK.Platform.PresetPicker` runs in CI, then the fixtures get Laptop with XeSS, Lowest with XeSS, Lowest with TSR and High respectively.
3. Given the test map `FT_PresetLookInvariance` at a fixed clock and weather, when it runs on Lowest, Laptop and High, then the sun direction and intensity, sky-light colour, fog colour, exposure settings and grading settings read back from the scene are bit-identical across the three.
4. Given a preset asset that sets a console variable on the deny-list or off its department's allow-list, when content lint runs, then the change fails with the variable, the preset, the owning department and the fix.
5. Given a player who picks Lowest on the reference laptop, when the game restarts, then Lowest is kept and the benchmark does not run; when the GPU adapter or its driver changes, then the benchmark runs again and its pick is offered, never applied over the player's choice.
6. Given the game on Laptop on the reference laptop, when the charger is pulled, then `OnPowerSourceChanged` fires within 3 s and Lowest is offered; accepting applies Lowest at the next pause with the 30 fps cap unchanged, and plugging back in offers the previous preset.
7. Given the pause menu open, when presets are switched between Lowest and Laptop ten times on the reference laptop and among all three ten times on a discrete-GPU PC, then each switch completes within 2 s, no rendering error is logged, and process memory returns to within 50 MB of its starting value.

**Technical approach.**
- The picker runs the Laptop pass first and multiplies its GPU times by a thermal derate factor in `DA_PresetPickerTuning` (1.25 to start, calibrated here from the reference laptop's first-minute and 15-minute times). A derated median at or under 28.3 ms with a 95th percentile at or under 33.3 ms picks Laptop; otherwise Lowest. Only an adapter with at least 8 GB of dedicated video memory, 16 GB of system memory and support for Nanite and virtual shadow maps runs the High pass, and a derated median at or under 14.2 ms picks High. Both thresholds are 85% of the frame.
- High is not selectable on an adapter that fails that feature check; `RequestPreset` returns `Unsupported`.
- Without DP4a the picker records TSR at the same internal resolution; US-ENG-03 owns the upscaler runtime.
- Departments register sections at module start-up with `RegisterPresetSection(Name, AllowList)`, so `TNWKPlatform` never includes another department's headers.
- The battery offer goes through `OnPresetOffered`; US-UI-05 shows it as a short notice and the player decides. Only a benchmark run changes the preset without the player, and only when the player has never chosen one.
- Settings never enter a story save. Writes go to a temporary file and a rename, so a crash cannot corrupt them; an unreadable file is replaced by defaults and the benchmark runs again.
- The subsystem does not tick; it is event-driven.

**Budgets and headroom.**
- Budget: no per-frame cost when idle and at most 0.05 ms of game thread on the frame a preset applies; under 1 MB inside the 1.2 GB engine and code line; the benchmark at most 45 s and a switch at most 2 s, each 85% of the 53 s and 2.4 s limits proposed here to technical-director.
- Capacity headroom: the schema holds eight presets and 32 department sections (today three and nine); the allow-lists and fixture table have no size limit; settings migrate through any number of versions one step at a time.
- Extension headroom: a fourth preset such as a single-channel-memory floor, a custom preset where the player overrides single fields, new department sections and new upscalers all add data, not code paths; the data assets carry to a UE6 port unchanged.
- Schedule headroom: the high estimate of 7 covers calibrating the derate factor over several 15-minute runs, restart-only fields that surface late, and borrowing a second discrete GPU for the High fixture.

**Test plan.**
- Unit tests `TNWK.Platform.PresetPicker` (the fixture table and the exact 28.3 ms and 14.2 ms boundaries) and `TNWK.Platform.SettingsMigration` (version 1 to current, a truncated file, a file from a different GPU).
- Functional test `FT_PresetLookInvariance` reads back the scene's light, fog and post-process settings on each preset and compares them.
- A seeded preset that sets an exposure variable proves the lint rule fails.
- QA runs criteria 1, 5 and 6 on the reference laptop in a packaged build with US-QA-01's harness, and criterion 7 on the reference laptop and a discrete-GPU PC, recording times and memory on the story.

**Out of scope.**
- The settings, preset and battery-notice screens (US-UI-05).
- The values inside each department's section: GI and shadows (US-REN-03), loading ranges (US-WLD-01), character detail (US-ANI-07).
- Frame pacing, the upscaler runtime, thermal state, shader preparation and the driver check (US-ENG-03).
- Measuring Lowest on the agreed floor machine (M4).

**Risks and open questions.**
- Risk: the benchmark runs at boost clocks and overstates sustained speed. Mitigation: the calibrated derate factor and the 85% thresholds.
- Risk: a single-channel-memory laptop passes the 20-second run but fails after warm-up. Mitigation: memory configuration is read from SMBIOS and a single-channel machine is held to Lowest; QA measures one before the floor is agreed.
- Open question for the owner: how much weaker than the reference laptop must Lowest support? The proposal is an 11th-generation Core laptop with 80-EU Iris Xe and 16 GB of dual-channel memory; the fixture table and thresholds follow the answer.

## US-ENG-03: Locked 30 fps on the laptop: pacing, upscaling, power and shader precache

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01, US-ENG-02
- **Traces to:** D-CH-17, D-WS-07; WORLD_STREAMING_ARCHITECTURE.md, Decisions (item 3), Findings and Risks; WORLD_STREAMING_ARCHITECTURE.md, Performance targets (Laptop rules, GPU budget, CPU, Load times); CHARACTER_PIPELINE_REQUIREMENTS.md §9 (P01 test T10)
- **Missions:** all

**Story.** As a player on the reference laptop, I want every frame to arrive on time, at an even 33.3 ms, from the first minute of the first launch to the end of a long session, so that riding, carrying and story scenes feel steady at 30 fps and the game never stutters on a shader it has not seen.

**Context.** The frame-rate decision is 30 fps locked with even pacing on the reference laptop: 1080p output, 720p internal, XeSS with TSR where XeSS is not available, measured plugged in after 15 minutes. The laptop rules forbid an uncapped 31 to 59 fps that judders on the 60 Hz screen, and require pipeline-state precaching with a bundled cache recorded from the golden paths, a first-launch preparation screen, and a pinned minimum Intel driver checked at launch. The load-time table gives shader preparation 3 minutes on the laptop and cold boot to playable 35 s. The findings say XeSS runs on Iris Xe through DP4a and Intel's plugin 3.1 supports UE 5.8, while Gen11 and Gen9 graphics lack DP4a. P01 test T10 asks for 30 fps throughout, including the supper handoff, and a check on battery. US-ENG-02 supplies presets, the upscaler choice and the power source; this story makes them run.

**Scope.**
- `UTNWKFramePacer`: a hard cap at the preset's target, presented through the DXGI flip model at sync interval 2 on a 60 Hz display and interval 1 for High's 60 fps; interval 4 at 120 Hz; on other refresh rates a frame-time limiter, logged.
- The upscaler runtime: Intel's XeSS plugin 3.1, pinned with the engine under US-ENG-01's patch policy, in Quality mode for Laptop and Performance for Lowest; TSR at the same internal resolution when the adapter lacks DP4a, the plugin fails to start, or `-tnwknoxess` is given; `GetActiveUpscaler` on `UTNWKPlatformSubsystem`.
- Thermal state on `UTNWKPlatformSubsystem` (`Nominal`, `Warm`, `Throttled`) with `OnThermalStateChanged`, plus Windows power mode and battery percentage.
- Measurement hooks for QA: `-tnwksoak=<minutes>` holds the current scene before measuring; CSV profiler events `TNWK_SoakStart`, `TNWK_MeasureStart` and `TNWK_BootPhase`; a CSV header with preset, upscaler, power source, thermal state, driver version and build.
- Pipeline-state precaching on, plus a bundled pipeline cache: the `-tnwkrecordpso` run mode that logs pipeline states along a recorded route, the merge into one stable cache per build, and loading at start-up.
- `UTNWKShaderPrepFlow`: compiles the bundled cache at full speed behind a progress screen built from `DESIGN.md` tokens (a bar and one plain line of text saying shaders are being prepared for this graphics driver), resumable if quit, and run again only when the game build or driver version changes.
- `DA_DriverPolicy`: the minimum Intel graphics driver and a list of known-bad versions, checked at launch through the engine's GPU driver information, with a notice naming the version to install.

**Acceptance criteria.**
1. Given the packaged build on the Laptop preset on the reference laptop, plugged in after 15 minutes, when the stress map `FT_PacingStress` swings GPU load between 18 and 30 ms for 10 minutes under PresentMon, then at least 99% of present-to-present intervals are 33.3 ms within 1 ms, none is 16.7 ms, and none exceeds 66.7 ms.
2. Given the same build with XeSS available, when the platform subsystem is queried, then it reports XeSS Quality at 1280×720 internal and 1920×1080 output and the upscale pass takes at most 1.7 ms of GPU time; when started with `-tnwknoxess`, then TSR runs at the same resolutions with no error and is reported.
3. Given a fresh install with the driver's shader cache and the game's pipeline library cleared, when the game first launches on the reference laptop, then shader preparation finishes in 2 min 33 s or less (85% of 3 minutes) with progress updating at least once a second; quitting half way and relaunching resumes; a second launch shows no preparation screen.
4. Given a fresh install after preparation, when QA drives every recorded route in the M0 test maps, then precache validation reports zero misses on those routes and no frame exceeds 66.7 ms because of pipeline creation.
5. Given the reference laptop, when the charger is pulled and replugged during a 15-minute soak, then `OnPowerSourceChanged` and `OnThermalStateChanged` changes appear in the CSV with timestamps, and on battery on the Lowest preset the cap and pacing of criterion 1 hold.
6. Given a reported driver older than the pinned minimum (simulated with `-tnwkfakedriver=<version>`), when the game launches, then a notice names the minimum version before the front end and `IsDriverBelowMinimum` returns true; with the pinned driver no notice appears.
7. Given a second launch on the reference laptop, when the boot-phase events are read, then process start to the first controllable frame of the M0 test map takes 29.7 s or less (85% of the 35 s cold-boot budget).

**Technical approach.**
- Pacing uses `r.VSync` with `rhi.SyncInterval` set from the display's refresh rate, so frames are presented on vertical blanks and never torn; `t.MaxFPS` is only a backstop. A late frame waits for the next blank (50 ms). The game thread's wait sits before input is sampled, so the cap adds as little latency as possible.
- The 1.7 ms upscaler figure is 85% of a 2.0 ms share of the 4.0 ms post-processing, Flash Governor and upscale line, proposed to rendering-lighting and technical-director. If XeSS on DP4a costs more, the engine gate (US-ENG-04) compares XeSS and TSR at equal internal resolution and the Laptop preset takes the cheaper.
- Thermal state needs no vendor driver or kernel component: it compares the processor's sustained clock (`CallNtPowerInformation`) with its first-minute clock, `Warm` below 80% for 60 s and `Throttled` below 60%, thresholds in `DA_PlatformTuning`. It is a signal for QA and the preset offer, never a reason to change quality by itself.
- The bundled cache is recorded from the golden paths as they exist: in M0 the test maps and the engine-gate scene; from M2 the gallop from Mercy over the pass, the rail corridor at train speed, and Mercy at night with every lamp lit. tools-pipeline runs recording and merge in the nightly build (US-TLS-02); this story supplies the run mode, merge settings and runtime.
- Compiled pipelines persist in the D3D12 pipeline library on disk, keyed by driver version, so preparation runs once per game or driver version, compiling on all worker threads while the game idles behind the screen.
- The driver check warns and never blocks play; it logs and reports through the platform subsystem so every nightly CSV names its driver.
- Start-up order: driver check, shader preparation if needed, first-launch benchmark (US-ENG-02), front end.

**Budgets and headroom.**
- Budget: pacer, thermal sampling and hooks at most 0.1 ms of the 20 ms game thread; the upscaler at most 1.7 ms of GPU; shader preparation at most 2 min 33 s of 3 min; second-launch boot at most 29.7 s of 35 s; bundled cache metadata at most 64 MB inside the 1.2 GB engine and code line.
- Capacity headroom: the cache tooling merges any number of routes, and the preparation flow is sized for twice the pipeline count recorded at M0 inside the 3-minute budget, rechecked when the M2 golden paths arrive.
- Extension headroom: FSR and DLSS on High, a 40 fps mode for 120 Hz screens, variable-refresh displays, AMD and NVIDIA minimum drivers in the same policy asset, and new boot phases all fit the existing interfaces.
- Schedule headroom: the high estimate of 10 covers an XeSS plugin or 5.8.x patch fix, an Intel driver regression during M0, and a second recording pass if precaching misses on Iris Xe.

**Test plan.**
- Automation tests `TNWK.Platform.Pacing.SyncInterval` (60, 120, 144 and 165 Hz), `TNWK.Platform.UpscalerFallback` and `TNWK.Platform.DriverPolicy` (below, at and above the minimum, and a known-bad version).
- `FT_PacingStress` and the M0 recorded routes run in US-QA-01's harness with PresentMon on the reference laptop, plugged in after 15 minutes and on battery.
- A scripted fresh-install procedure (clear the driver's shader cache, the pipeline library and settings) lets QA repeat criterion 3 three times and record the median.
- A seeded unrecorded material proves precache validation reports a miss.

**Out of scope.**
- Preset definitions, the benchmark and the battery offer (US-ENG-02).
- The nightly runs and their thresholds (US-QA-01); the CI recording job (US-TLS-02).
- GPU pass costs other than the upscaler (US-REN-03 and each owning department).
- Restyling the preparation screen beyond `DESIGN.md` tokens (US-UI-05).

**Risks and open questions.**
- Risk: XeSS on DP4a costs more than 1.7 ms on Iris Xe. Mitigation: the TSR comparison in the engine gate; the preset carries whichever is cheaper.
- Risk: sync interval 2 adds input latency that the DualShock 4 makes noticeable. Mitigation: QA measures press-to-screen latency with a high-speed camera; the target proposed here is at most 100 ms at 30 fps.
- Risk: Intel driver updates trigger preparation more often than players expect. Mitigation: the screen says why it is running; nightly runs track driver changes.
- Open question for the owner: should a driver below the pinned minimum block launch or only warn? The proposal is to warn.

## US-ENG-04: The M0 engine gate

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-02, US-ENG-03, US-WLD-01, US-REN-03, US-TLS-02, US-QA-01
- **Traces to:** D-CH-01, D-CH-17, D-WS-07; WORLD_STREAMING_ARCHITECTURE.md, Decisions (item 1, engine gate) and Findings; WORLD_STREAMING_ARCHITECTURE.md §4 and §8; WORLD_STREAMING_ARCHITECTURE.md, Performance targets, Milestones (M0) and Risks
- **Missions:** all

**Story.** As the producer, I want a measured go or no-go for Unreal Engine 5.8.x on the reference laptop before content is built, so that the owner decides the engine on numbers and the team does not spend M1 on a path that cannot hold 30 fps.

**Context.** The engine is Unreal Engine 5.8.x (D-CH-01), but the engine gate is still proposed: if no Unreal global-illumination path holds the Laptop budget on the reference laptop, the engine choice goes back to the owner, with Unity 6 (URP with blended Adaptive Probe Volume scenarios) as the prepared alternative. The architecture's M0 row names the benchmark: a Mercy yard block-out, 40 lamps, rain, 2.5 million triangles and an HLOD valley, testing Lumen Irradiance Fields, Lumen Lite and the distance-field fallback, with Mesh Terrain evaluated against the laptop budget. Integrated graphics rule out Nanite, virtual shadow maps and full Lumen on the laptop, and the 48-minute day means GI must follow a moving sun. The parts come from other stories: World Partition and HLOD (US-WLD-01), the GI candidates and sun-bounce fill (US-REN-03), presets and pacing (US-ENG-02, US-ENG-03), nightly packaged builds (US-TLS-02) and the measurement harness (US-QA-01). This story builds the scene, runs the matrix and writes the report. It decides nothing; the verdict goes to the owner.

**Scope.**
- Map `L_Gate_MercyYard`: the Mercy yard and reading room block-out, about 250 m by 250 m, from the map design's grey-box and original geometry only, inside a 2 km by 2 km valley slice with US-WLD-01's two HLOD levels and distant mountains.
- Content in `DA_EngineGateScene` so it can scale: 40 `TEMP_` kerosene-style point lights at about 1,900 K, at most 4 shadowed in view on Laptop; `TEMP_` GPU Niagara rain at the Laptop preset's 60% count with a fixed wetness value; block-out meshes with LOD0 to LOD3 and the planned master materials with 2K `TEMP_` textures; 2.5 million triangles and at most 2,500 draw calls after culling in the main yard view.
- Measurement: three fixed views (the yard at dusk with every lamp lit, the yard in rain, the ridge over the HLOD valley), a 5-minute scripted walk, a 60-second camera run at 15 m/s across the valley slice, and a sun sweep from 06:00 to 20:00 game time over 2 minutes.
- The matrix: three GI paths (Lumen Irradiance Fields, Lumen Lite, and distance-field AO with screen-space AO and the sun-bounce fill) on two terrains (Landscape and Mesh Terrain): six configurations, three runs each.
- `TNWKGateReport`, a commandlet that turns US-QA-01's CSVs into the report: per-pass GPU time against the Laptop GPU table; game, render and RHI thread times; p99 and maximum frame time; memory by category against the memory plan; GI data against 0.4 GB; GI settle time after a sun step or a lamp switching on; streaming hitches at 15 m/s; a capture of each fixed view.
- `EngineGate_M0.md` in the game repository: method, results, verdict, the recommended Laptop GI path and terrain, and the prepared-alternative section.

**Acceptance criteria.**
1. Given the benchmark scene in a packaged Test build on the reference laptop, when content statistics are captured in the main yard view, then 40 lamps are present with at most 4 shadowed in view, rain is running, triangles after culling are 2.5 million within 5%, and draw calls are at most 2,500.
2. Given the six configurations, when the nightly job runs the matrix with 15 minutes of plugged-in soak before each, then every report metric is filled from three runs in under 5 hours, and any configuration whose median GPU time varies by more than 5% between runs is rerun before the report is issued.
3. Given the thresholds in `DA_EngineGateThresholds`, when the commandlet computes the verdict, then a configuration passes only if it holds 30 fps locked with p99 frame time within 33.3 ms, no frame over 66.7 ms, every GPU pass within its Laptop allocation with the 4.8 ms headroom unspent, game and render threads at most 20 ms, RHI at most 12 ms, and the process under 10 GB.
4. Given CSVs where the GI path runs over its 5.0 ms allocation, when the commandlet runs, then that configuration fails and the report names the failing pass.
5. Given the sun sweep and a lamp switched on in each fixed view, when settle time is measured, then the report records how long each GI path takes to reach 90% of its settled indirect light at three probe points, and marks any path slower than 2 s for rendering-lighting review.
6. Given the 15 m/s run on both terrains, when the report compares them, then it states GPU cost, memory and the count of frames over 66.7 ms for Landscape and Mesh Terrain, with a recommendation.
7. Given the finished report, when technical-director and qa-performance have reviewed it, then it reaches the owner with a verdict of go, go with named conditions, or no-go, and on no-go its Unity 6 section gives the scope, cost and milestone impact of the alternative.

**Technical approach.**
- The scene reads the preset from `UTNWKPresetSubsystem` and switches GI path and terrain through console variables and data layers, so all six configurations are one build.
- Lamps, rain and the sun are `TEMP_` stand-ins because the lamp library (US-REN-02) and the Atmosphere Director (US-REN-01) arrive in M1; the GI paths are US-REN-03's, unchanged. `TEMP_` content never leaves this map (D-CH-16).
- Planned master materials keep shader cost representative under block-out textures; this is the main guard against a pass that holds only on grey boxes.
- "Go with named conditions" lists which of §4's Laptop fallbacks the passing path needed, such as the 2D cloud layer in place of volumetric clouds, so rendering-lighting knows what the look must survive.
- The Unity 6 section maps the same scene to URP with two baked Adaptive Probe Volume lighting scenarios blended at runtime, lists what carries over (world-state data and its Node reference, art source, the design documents) and what does not (every C++ system), and estimates the cost. No Unity build is made unless the owner asks.
- After M0 the scene stays in the nightly job as a regression scene, rerun on every 5.8.x patch and every new pinned driver.

**Budgets and headroom.**
- Budget: the go line is the Laptop GPU table with its 4.8 ms headroom untouched, a 28.5 ms frame, about 85% of 33.3 ms; the report's instrumentation costs at most 0.1 ms GPU and 0.2 ms game thread, measured with it on and off.
- Capacity headroom: the scene asset scales lamps, triangles and rain, and the report adds a sweep at 1.5 and 2 times today's content (60 and 80 lamps, 3.75 and 5 million triangles) so the owner sees where each path breaks.
- Extension headroom: a later GI path or 5.8.x patch, the High preset's 60 fps trial in M2, the Lowest preset on the floor machine in M4, and a UE6 early-access comparison become new rows in the same matrix.
- Schedule headroom: the high estimate of 9 covers a rerun after a driver or patch change, a second scene pass if reviewers find the block-out unrepresentative, and drafting the Unity 6 estimate.

**Test plan.**
- Unit tests for the commandlet on synthetic CSVs: a clean pass, a GI overrun, a single 70 ms frame, memory at 10.1 GB, and each threshold hit exactly.
- QA runs the matrix through US-QA-01's harness on US-TLS-02's nightly packaged build three nights running before the report is issued.
- technical-director checks the thresholds asset against the architecture's tables; rendering-lighting reviews the captures and settle times.

**Out of scope.**
- Building the GI paths and sun-bounce fill (US-REN-03); World Partition and HLOD (US-WLD-01); the harness (US-QA-01) and the nightly job (US-TLS-02).
- Look-cam conformance against the colour script (US-REN-05, M1).
- A Unity 6 build, and the engine decision itself, which belongs to the owner.

**Risks and open questions.**
- Risk: Lumen Lite is known only from press coverage and may differ in 5.8.x or be missing. Mitigation: the report states what was found; the gate needs only one passing path.
- Risk: block-out content flatters the GPU. Mitigation: planned master materials, 2K textures and the 2 times sweep.
- Open question for the owner: the gate is still proposed. Do you confirm it, and its go line as written?
- Open question for the owner: on a no-go, do you want a measured Unity 6 benchmark (about 3 engineer-weeks, proposed) before deciding, or a narrower Unreal look tried first?

## US-ENG-05: Input platform layer: DualShock 4, keyboard and mouse, remapping

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-CH-08, D-CH-10, D-CH-18, INP-01, INP-02, INP-03, INP-04, INP-05, INP-06, INP-07, INP-08, INP-09; CHARACTER_PIPELINE_REQUIREMENTS.md §4 (Controller and input), §9 (P01 test T8), §11 and §12
- **Missions:** all (P01 first)

**Story.** As a player with a PS4 DualShock 4 plugged into or paired with the laptop, or with only its keyboard, touchpad and a mouse, I want every action to work, remap and hold the way I set it, so that carrying the table in P01 or lifting the bar in C5_04 feels right on either and no hold ever asks me to mash.

**Context.** The owner decided that input is designed around the DualShock 4 on the laptop, with full keyboard and mouse support (D-CH-18). Unreal's default controller path on Windows is XInput, which does not read a DualShock 4 (INP-06), so the game needs Steam Input where it ships on Steam and a project layer for the controller's HID protocol elsewhere, chosen in P01 week one. INP-01 to INP-09 belong to the character pipeline; this story is the platform layer under them: devices, Enhanced Input, remapping and toggles, rumble, the light bar, and the device-changed event the prompts read. US-UI-01 draws the symbols and US-UI-05 the remapping screens on top of it. INP-04 and INP-05 keep the controller honest: rumble is physical feedback only, and the light bar holds one steady colour per playable character and never shows state (D-CH-10). P01 test T8 needs holds from 0.3 to 2.0 s, toggles, and T1 to T7 passing on both devices.

**Scope.**
- `FTNWKDualShock4Device`, an `IInputDevice` from an `IInputDeviceModule` in `TNWKInput`, reading Windows HID on its own thread: Sony vendor 0x054C, products 0x05C4 (first model), 0x09CC (second model) and 0x0BA0 (USB wireless adaptor); USB input report 0x01 and Bluetooth report 0x11 with its CRC-32; output reports for the two rumble motors and the light bar.
- Key mapping onto Unreal's standard gamepad keys (Cross to `Gamepad_FaceButton_Bottom`, and the rest likewise), plus project keys for the touchpad click and the Share button.
- The Steam path: with Steam Input active, `ISteamInput` reports the controller type and the HID layer stands down so no press arrives twice; the week-one spike chooses pass-through or an action manifest mirroring the Enhanced Input actions, and records the choice.
- Enhanced Input set-up: mapping contexts `IMC_Gameplay_DS4`, `IMC_Gameplay_KBM`, `IMC_Menu` and `IMC_Riding`, and `DA_InputLayout_Default` holding INP-02's roles (Cross holds the primary verb, Circle sets down or backs out, Square turns or adjusts, Triangle mounts, dismounts and works doors, Options pauses, the touchpad opens the journal and map) and a keyboard and mouse layout of its own (INP-08). Character-animation fixes the final layout in the P01 prototype.
- `UTNWKRemapService` over Enhanced Input's player-mappable key settings: every action rebindable per device, conflict reporting, reset to default, stored with US-ENG-02's settings.
- `UTNWKHoldOrToggleTrigger`, one trigger for every hold, reading the player's hold time (0.3 to 2.0 s) and toggle choice; radial dead zones, response curve, stick and mouse sensitivity and invert as settings-driven modifiers (INP-07).
- `UTNWKRumbleService` with data patterns `DA_Rumble_DoorframeContact`, `DA_Rumble_PinFree`, `DA_Rumble_BarLeavesStirrups`, `DA_Rumble_Stumble` and one per gait (walk, trot, canter, gallop), with a global scale from 0 to 100% and off.
- `UTNWKLightBarService` with one steady colour per playable character from `DA_LightBarColours`.
- The laptop's precision touchpad arrives as mouse input; two-finger scroll passes as the wheel and a tap as a click, so menus, the journal, the map and documents work with it alone (INP-09).
- `OnInputDeviceChanged` (DualShock 4 or keyboard and mouse) on `UTNWKPlatformSubsystem`, completing US-ENG-01's stub.

**Acceptance criteria.**
1. Given a non-Steam packaged build on the reference laptop with no keyboard input, when a first-model and a second-model DualShock 4 are each used over USB and then Bluetooth on the test map `FT_InputMatrix`, then every action fires, and unplugging or switching the controller off and on resumes input within 2 s without a restart.
2. Given a Steam build with Steam Input on (a Steamworks test app until the owner decides the store), when the same controllers are used, then each is reported as a DualShock 4 and every press produces exactly one action event.
3. Given no controller connected, when `FT_InputMatrix` and the P01 prototype map are played on keyboard, mouse and the laptop touchpad, then every action is reachable, every hold uses a held key, and the journal, map and a document open, scroll and close with the touchpad alone.
4. Given any action on either device, when it is rebound, saved and the game restarted, then the new binding holds, a conflicting binding is reported with both actions named, and reset to default restores the default layout exactly.
5. Given hold time set anywhere from 0.3 to 2.0 s or toggle mode on, when every held action in `FT_InputMatrix` is used, then it completes at the set time or toggles on one press and off on the next, and content lint rejects any input action whose trigger needs more than one press within 1 s (D-CH-08).
6. Given input on the device not in use, when the switch happens, then `OnInputDeviceChanged` fires in the same frame, while stick movement inside the dead zone or mouse movement under 4 px in 100 ms does not fire it.
7. Given a scripted run that drives combat, injury, conversation choices and horse fear through test hooks, when light bar output and rumble calls are logged, then the light bar colour changes only when the playable character changes, each of the eight rumble patterns is distinct and plays over USB and Bluetooth, and scale 0 sends no motor output.
8. Given the reference laptop on the Laptop preset, when input is measured over a 15-minute soak, then the input layer costs at most 0.12 ms of game thread per frame and the HID thread at most 0.2 ms per poll.

**Technical approach.**
- The HID thread polls at the controller's report rate (about 250 Hz over USB) and hands the latest state to the game thread once per frame; button edges are latched, so a press shorter than a 33.3 ms frame still registers.
- Over Bluetooth the controller starts in a reduced report mode; the layer reads feature report 0x02 to switch it to full reports, as the public protocol notes describe.
- The rumble API is `Play(PatternName, ETNWKRumbleSource)` with sources `Contact`, `Release`, `Footfall` and `Impact`. There is no source for choices, success or failure, so rumble cannot say whether a choice was right (INP-04); a compile-time test keeps it that way.
- The light bar API is `SetPlayableCharacter(CharacterId)` only. No call takes a colour at runtime, so no system can turn the light bar into a meter (INP-05). ui-ux chooses the colours from `DESIGN.md`; until then one `TEMP_` warm white.
- The device-changed event is the only device signal the interface reads; symbols switch the moment the other device is used (INP-03).
- Bindings and input settings live in `UTNWKGameUserSettings` beside the preset; story saves never hold them.

**Budgets and headroom.**
- Budget: at most 0.12 ms of the 20 ms game thread (85% of a 0.15 ms allocation inside platform's 0.25 ms share, WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); the HID thread on an efficiency core at most 0.2 ms per poll; under 8 MB of the 0.6 GB gameplay, script and interface line; no more than one frame between a report arriving and its action firing.
- Capacity headroom: built for 128 actions, 16 mapping contexts and 32 rumble patterns, at least twice what P01 to C5_04 need today; remap profiles per device have no fixed count.
- Extension headroom: a PS5 DualSense or Xbox controller adds a device class behind the same interface; the DualShock 4 touch surface can be exposed to menus later; a second local player needs no interface change because the services are per local player; the Enhanced Input data carries to a UE6 port.
- Schedule headroom: the high estimate of 9 covers both Steam paths in the week-one spike, Bluetooth differences between the two controller models, and third-party tools that hide or wrap the controller.

**Test plan.**
- Unit tests parse captured USB and Bluetooth reports from both models, including a bad CRC, and check output reports byte by byte.
- `FTNWKHidReplay` plays recorded HID traffic into the layer so `FT_InputMatrix` runs in CI without a controller; the compile-time rumble test and a light-bar watcher run there too.
- QA runs the input matrix on the reference laptop in packaged builds: both models over USB and Bluetooth, Steam and non-Steam, keyboard and mouse only, touchpad only, and P01 test T8 once the prototype map exists.

**Out of scope.**
- On-screen button and key symbols (US-UI-01); the remapping, accessibility and rumble settings screens (US-UI-05).
- Which verbs exist, their hold timings and the final layout (character-animation, in the P01 prototype); where each rumble pattern fires (the owning departments).
- DualSense and Xbox controllers until the owner decides.

**Risks and open questions.**
- Risk: Steam Input and the HID layer both read the controller and double every press. Mitigation: detect Steam Input at start and stand the HID layer down; criterion 2 tests it.
- Risk: players running DS4Windows or HidHide see no controller or an Xbox one. Mitigation: detect the wrapped device and show a notice naming the tool.
- Open question for the owner: does the game ship on Steam, another store, or both? It decides which INP-06 path is primary.
- Open question for the owner: are PS5 DualSense and Xbox controllers supported too, or the DualShock 4 only?

## US-ENG-06: Release builds: installer, crash reporting and patches

- **Department:** Engine and platform (`engine-platform`)
- **Epic:** EP-13 Release
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-04, US-TLS-02, US-UI-05, US-NAR-03
- **Traces to:** D-CH-16, D-CH-17, D-WS-06, INP-06; WORLD_STREAMING_ARCHITECTURE.md, Performance targets (Laptop rules, Memory plan, Load times); HANDOFF.md §6 (items 3 and 4); docs/backlog/README.md, Milestones (M5)
- **Missions:** all

**Story.** As a playtester on a Windows laptop, I want to install the game from one signed package, get small patches that keep my saves, and send a crash report only if I agree, so that P01 to E04 can be played outside the studio without exposing anything about me.

**Context.** M5 closes only when the release build installs, updates and reports crashes. The game is an unofficial fan concept and cannot be sold, so this build is for internal and playtest distribution unless the owner decides otherwise after legal advice. Whether it ships on Steam is open (HANDOFF.md §6 item 4, which also decides INP-06), so both branches are designed here. Pins: UE 5.8.4, Visual Studio 2022 17.14 with MSVC 14.44.35211 or later, SDK 10.0.26100.0, Intel driver 32.0.101.7077 for measurement and 32.0.101.5989 minimum.

**Scope.**
- Shipping strips the console, cheat manager, automation modules, the debug beat picker, stat commands, every `-tnwk` switch, PDBs, `FT_` maps and `L_Gate_MercyYard`; the Test target keeps US-ENG-03's CSV hooks so QA measures the same code. `TNWKReleaseAudit` proves the strip list.
- IoStore chunks from `UPrimaryAssetLabel`: 0 boot, front end, `L_Bench_FirstLaunch` and the bundled pipeline cache; 1 valley; 2 characters and horses; 3 audio; 10 to 18 one per chapter and companion stories; one shader library per chunk.
- `TNWKReleaseManifest.json`: build ID, save format, SHA-256 per file, bundled-cache hash.
- `TNWKPreflight` at `PostConfigInit`, before the RHI: Windows 10 22H2 or 11, 64-bit; a D3D12 adapter; the driver against `DA_DriverPolicy`; 16 GB of memory; an SSD install drive.
- `UTNWKCrashConsent`, default off, asked in US-UI-05's first-run flow; reports carry a small minidump, build, preset, driver, GPU, mission ID and a scrubbed log tail.
- Shared installer work: folder layout, prerequisites, signing, and an uninstall that keeps saves. Branch A, not Steam: a signed WiX bundle and signed patch packages checked against the manifest. Branch B, Steam: a depot per chunk group, a private playtest branch, Steam Input.

**Acceptance criteria.**
1. Given the staged Shipping build, when `TNWKReleaseAudit` runs, then nothing on the strip list is present, and PresentMon frame times on the gallop from Mercy over the pass match the Test build within 2% at the median on the reference laptop.
2. Given a restored reference laptop and a Windows 10 22H2 laptop, when a tester installs the chosen branch, plays P01 and uninstalls, then install takes at most 10 minutes offline and saves remain.
3. Given each failing condition simulated in a Test build (Windows build 19044, no D3D12 adapter, driver 32.0.101.5900, 8 GB of memory, a hard disk), when the game starts, then a plain message names the requirement before the game window opens and hard limits exit without a crash report; on 32.0.101.7077 no message appears.
4. Given releases N and N+1 differing by a C3_02 dialogue fix, when the patch is built, then it downloads at most 425 MB (255 MB for a code-only fix), the patched folder matches a fresh N+1 hash for hash, and a code-only patch does not rerun shader preparation.
5. Given the release save corpus (golden saves plus chapter-card saves from every earlier release), when N+1 loads each, then all load through one-step migrations, and N refuses a newer-format save with the plain message.
6. Given consent off, when the crash-test build crashes, then a network capture shows nothing sent; given consent on, the report arrives within 60 s with no user name, machine name, user path or stored IP, and the symbol store resolves every frame.
7. Given the release folder, when `signtool verify /pa /all` runs, then every executable, library and installer has a SHA-256 signature with an RFC 3161 timestamp.
8. Given a fresh install on the reference laptop, then shader preparation takes at most 2 min 33 s, the footprint is at most 42.5 GB, and the process stays under 10 GB on the golden paths after 15 minutes plugged in.

**Technical approach.**
- Chapter content never references another chapter's chunk; a `ChunkReferences` rule joins US-TLS-02's lint.
- Patches use UAT's `-basedonreleaseversion` and `-generatepatch` with 1 MiB padding, so SteamPipe and Branch A see unchanged blocks as unchanged.
- Preparation is keyed to the bundled-cache hash, not the build ID.
- Below 32.0.101.5989 the engine refuses D3D12 on Iris Xe, so preflight explains and quits. A hard disk or under 16 GB gets a notice; Branch A's installer refuses a hard-disk target.
- Identifying crash fields are blanked in configuration; a source change goes in US-ENG-01's patch register.
- Signing runs in a `Release` BuildGraph node supplied to tools-pipeline, the key held in hardware.

**Budgets and headroom.**
- Budget: no per-frame cost; preflight at most 0.4 s of the 35 s cold boot; crash reserve 16 MB of engine and code; footprint 42.5 GB and patches 255 and 425 MB, 85% of 50 GB, 300 MB and 500 MB proposed to technical-director.
- Capacity headroom: chunk IDs to 63, over twice today's 13 chunks; manifest and corpus unbounded; the receiver takes ten times the playtest group.
- Extension headroom: a second store is a depot mapping, a new chapter a chunk, a new minimum a preflight field; all carry to a UE6 port.
- Schedule headroom: the high estimate of 10 covers both branches if the owner decides late, a hardware-key certificate, and a 5.8.x patch changing patch generation.

**Test plan.**
- Automation tests `TNWK.Release.Manifest`, `TNWK.Release.Preflight` and `TNWK.Release.CrashScrub`.
- Every M5 nightly builds a patch against the last release candidate and records its size.
- QA runs criteria 2, 3, 6 and 8 on restored images.

**Out of scope.**
- Consent and first-run screens (US-UI-05); save migrations (US-NAR-03); CI and symbol store (US-TLS-02); release sign-off (US-QA-05).
- Legal clearance and any public or paid release.

**Risks and open questions.**
- Open questions for the owner: Steam or not (if undecided at M5 start, Branch A ships first)? Who holds the signing certificate, whose publisher name is public? Which crash receiver, with 90-day retention proposed?
- Risk: minidumps can hold memory fragments. Mitigation: the smallest dump type and consent text saying so.
- Risk: Windows 10 is past end of support. Mitigation: QA keeps one 22H2 machine while D-CH-17 stands.
