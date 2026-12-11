# World and streaming stories

Owned by the `world-streaming` agent. The department builds the one persistent valley, about 4 km × 3 km of playable space with HLOD mountains beyond, on World Partition, and makes every story change to Mercy and the valley a derived span layer, season layer, state variant or mission set that is applied under cover or out of sight and never saved. It also owns the predictive streaming source for gallops and 20 m/s trains, the never-in-view guarantee (D-WS-04), the Season Controller with baked PCG foliage, and the Weather Controller with wetness, snow and deformation, which feeds the Atmosphere Director but never sets light itself.

## US-WLD-01: World Partition, HLOD and predictive streaming

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-CH-01, D-CH-16, D-CH-17, HRS-10, CIN-05; WORLD_STREAMING_ARCHITECTURE.md §8; WORLD_STREAMING_ARCHITECTURE.md, Content limits; WORLD_STREAMING_ARCHITECTURE.md, Memory plan; WORLD_STREAMING_ARCHITECTURE.md, Load times; WORLD_STREAMING_ARCHITECTURE.md, Risks; MAP_DESIGN.html, ride-time targets
- **Missions:** all

**Story.** As an engineer in any department, I want the valley on one World Partition map with a 128 m runtime grid, per-preset loading ranges, two HLOD levels and a predictive streaming source, so that a gallop or a 20 m/s train never outruns streaming on the reference laptop and every later layer, variant and season sits on a measured base.

**Context.** The owner settled one valley of about 4 km × 3 km, with the county seat, courthouse and jail, the mail-stop interior and the 1891 memory as contained maps (decision 4). Section 8 of the architecture fixes the grid, loading ranges, HLOD levels, predictive source and fast-speed rule. The map design's ride times from Mercy (Black Creek archive 3 minutes at a canter, Riggs Station 8) set the valley's scale. The M0 engine gate (US-ENG-04) needs this story's HLOD valley, and HRS-10 needs a P02 gallop at 30 fps. UE-294749 reports Data Layers behaving differently in the editor and at runtime, so layers are proven in packaged builds from M0.

**Scope.**
- `WP_MercyValley`, with world bounds for the valley plus an HLOD mountain ring out to 10 km × 9 km, and runtime grid `Grid_Main` of 128 m cells authored at a 512 m loading range.
- A full-size grey-box proxy valley of `TEMP_` block-out meshes (D-CH-16) at twice the expected actor density, containing the 2 km × 2 km M1 slice around Mercy's 250 m × 250 m yard; art replaces `TEMP_` cells in M1 and M2 without re-gridding.
- HLOD layers `HLOD0_Merged` (merged, simplified meshes to about 2 km) and `HLOD1_Distant` (impostors and terrain-only mountains), built in CI.
- `UTNWKStreamingSourceComponent`, implementing `IWorldPartitionStreamingSourceProvider` for the player and predictive sources, with `LoadingRangeScale` per preset (Lowest 0.5, Laptop 0.75, High 1.0) from `DA_StreamingSettings`.
- `UTNWKFastSpeedRuleCommandlet`; E-core placement for I/O and decompression; streaming telemetry (cell load times, resident cells, LLM memory) in the US-QA-01 CSV.
- A packaged-build smoke test with one runtime Data Layer, `L_Test_Toggle`, and a one-page Mesh Terrain evaluation for US-ENG-04.

**Acceptance criteria.**
1. Given the packaged Development build of the proxy valley on the reference laptop, plugged in after 15 minutes, when the player stands at Mercy on each preset, then telemetry reports loading ranges of 256 m, 384 m and 512 m, and a 360° capture shows HLOD beyond with no holes or missing cells.
2. Given a scripted pawn at 20 m/s on a 3 km straight and a 2.5 km curved route on the Lowest preset, when each runs ten times, then no cell inside the detail range is missing on arrival, p99 cell load is at most 1.5 s, and no frame exceeds 66.7 ms.
3. Given the pawn accelerating through 10 m/s, when it holds 12 m/s, then the predictive source sits 24 m (±1 m) ahead along the smoothed velocity within 0.5 s, and it is removed only below 9 m/s.
4. Given the HLOD build, when rendering and art review 12 fixed vantage points on the Laptop preset on the laptop itself, then all 12 are signed off and HLOD geometry is at most 0.25 GB of the 0.8 GB geometry line.
5. Given the densest proxy location on the Laptop preset, when LLM reads the world, actor and layer categories, then they total at most 1.275 GB, 85% of the 1.5 GB line.
6. Given a Windows Performance Recorder trace of the 20 m/s run, when CPU time is attributed by core class, then at least 90% of async loading and decompression time runs on efficiency cores.
7. Given the packaged build in CI, when `L_Test_Toggle` is toggled 100 times, then the loaded actor list after each toggle matches the editor's list exactly.

**Technical approach.**
- Loading range is scaled on the streaming source shape, not by re-authoring the grid, so one cooked map serves every preset and a preset change only re-scales the source.
- The predictive source uses velocity smoothed over 0.5 s, a lead of `speed × 2 s`, and High streaming priority.
- The commandlet checks `loading range ≥ detail range + maximum speed × p99 cell load + 64 m` per preset. At 20 m/s and 1.5 s that permits detail ranges up to 162 m (Lowest), 290 m (Laptop) and 418 m (High); the p99 figure comes from the nightly run, so a regression fails CI.
- E-core placement reads core efficiency classes with `GetSystemCpuSetInformation` and assigns threads with `SetThreadSelectedCpuSets`, through `UTNWKPlatformSubsystem`; any engine hook goes in the US-ENG-01 patch register.

**Budgets and headroom.**
- Budget: world, actors and layers at most 1.275 GB of 1.5 GB; streaming work on the game thread at most 1.5 ms average and 3 ms peak of the 20 ms line; I/O buffers at most 0.425 GB of the 0.5 GB line; p99 cell load targeted at 1.275 s against the 1.5 s rule. This department also owns the environment share of the base pass (terrain, rocks, HLOD and buildings, 3.0 ms of the 7.0 ms, landing at or under 2.55 ms) and 1,500 of the 2,500 draw calls, landing at or under 1,275 (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director).
- Capacity headroom: the proxy carries twice the expected actor density, and the world bounds and grid cover the HLOD ring, so M2's full valley adds content, not cells.
- Extension headroom: a new preset adds one `LoadingRangeScale` row; fast travel behind a covered load (architecture open question 6) reuses the player source; a co-op second player adds a second source; only public World Partition interfaces are used, which eases a UE6 port.
- Schedule headroom: the high estimate of 9 covers two HLOD rebuild passes after laptop review and an engine patch if thread placement can't be done from game code.

**Test plan.**
- Nightly packaged runs on the reference laptop via US-QA-01: the 20 m/s routes, a walk through Mercy and an HLOD capture ring.
- Automation `TNWK.World.PredictiveSource` asserts lead distance and hysteresis.
- CI runs the HLOD build, the fast-speed commandlet and the `L_Test_Toggle` comparison per change (US-TLS-02); QA reads the WPR trace for criterion 6.

**Out of scope.**
- Span layers (US-WLD-02); the rail corridor (US-GPL-05); horse locomotion (US-HOR-01); laptop GI (US-REN-03) and the engine-gate verdict (US-ENG-04).

**Risks and open questions.**
- Risk: too many HLOD draw calls at 2 km on Iris Xe. Mitigation: `HLOD1_Distant` starts earlier; the 2,500 draw-call limit is checked at every vantage point.
- Open question for the owner: architecture open question 6 (fast travel) changes the load-time target; the default here is none.
- Open question for the producer: this story needs US-TLS-02 (packaged builds) and US-ENG-02 (presets) in practice, both M0.

## US-WLD-02: World State Director and span layers

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-01, US-WLD-01
- **Traces to:** D-WS-01, D-WS-02, D-WS-04, CIN-01; WORLD_STREAMING_ARCHITECTURE.md §1; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; WORLD_STATE.html, world-object variants
- **Missions:** all

**Story.** As a designer, I want one World State Director that turns the story state into the exact set of active span and season layers, so that Mercy shows the right state for every mission and outcome from one valley, with nothing saved and nothing duplicated.

**Context.** Section 2 of the architecture defines span layers `L_<Area>_<State>` with spans `[fromMission, toMission)`, optional outcome predicates and exclusivity groups, and a first-pass catalogue of 17 layers. Section 1 says layers are derived from `IStoryState` and never saved (D-WS-01, D-WS-02). Data Layer state is set with `UDataLayerManager::SetDataLayerRuntimeState` on the server, so the Director runs with authority even in single player. M1's first deliverable is Mercy's yard switching between P01 (`L_Mercy_Unfinished`, `L_Mercy_OldWindows`, `S_Leaf`) and C4_04 (`L_Mercy_PressRoom`, `L_Mercy_NewWindows`, `L_Mercy_Aftermath`, `S_Leaf`). `world-state/data/objects.json` is authoritative for which Mercy state shows; its `mercy.layer` object names the catalogue's own layers (`L_Mercy_Unfinished` … `L_Mercy_1910_Lost`) and reads the 1910 outcome from the flag `c6_02.mercy_status`. The catalogue's span bounds use beat positions: `M` while mission `M` runs and `M+` once it is complete, so a layer that a mission itself builds (the press in C1_04, the windows in C3_05) switches at that mission's end fade, exactly when `objects.json` switches.

**Scope.**
- `UWorldStateDirector`, a world subsystem in `TNWKWorld` that acts only where the world has authority.
- `DA_SpanLayerCatalogue` with all 17 catalogue rows: name, `UDataLayerAsset`, group, from, to and predicate. M1 builds five layers; the rest are rows without assets until M4, logged as "not built".
- Predicates in the same condition form as `objects.json` (`fact`, `flag` with `eq`, `mission` with `is`, `all`, `any`, `not`), evaluated only through `IStoryState`. The 1910 Mercy layers read `c6_02.mercy_status` as `cooperative`, `lease` or `elsewhere`, exactly as `mercy.layer` does.
- Exclusivity groups `Mercy.Build`, `Mercy.Press`, `Mercy.Windows`, `Mercy.Slate`, `Mercy.Mood`, `AltSite`, `Road`, `Valley.Age`, plus `Season.Foliage` and `Season.Snow`.
- A pure resolver, `FWorldStateResolver::Resolve(beat, story)`, returning `FResolvedWorldState` (span layers and season layers) with no world access.
- A diff-and-apply step that hands changes to the change policy (US-WLD-03); until that lands, changes apply only at load and from the beat picker behind a debug fade.
- `ISeasonLayerSource`, with an M1 implementation returning `S_Leaf`; US-WLD-05 replaces it.
- Content lint rules for US-TLS-02, a parity check between the catalogue and `mercy.layer`, the `tnwk.World.Layers` overlay and `tnwk.World.Beat` picker, and the resolver contract calls `GetActiveSpanLayers`, `GetActiveSeasonLayers`, `ResolveAt` and `OnWorldStateApplied`.

**Acceptance criteria.**
1. Given the catalogue, when automation walks every beat from P01 to E04, each between-missions beat, and each value of `c6_02.mercy_status`, then the resolved sets match a golden table generated from the architecture catalogue, and no exclusivity group ever has two active layers.
2. Given a seeded catalogue with two overlapping `Mercy.Build` layers, when it is resolved, then the assertion fires with both layer names and the overlapping beats.
3. Given the beat picker in a packaged Development build on the reference laptop, when the beat moves from P01 to C4_04 and back 20 times, then the layer states read back from `UDataLayerManager`, not the Director's own records, are exactly the three and four layers listed above each time.
4. Given a layer-state write from any object other than the Director in a Development build, when it runs, then an `ensure` fires naming the caller, and the layer state is unchanged.
5. Given content lint, when an actor sits in two runtime Data Layers, or a span layer exceeds 3,000 actors or 150 MB of cooked resident data, then the change fails with the layer, actor and count.
6. Given a save at C4_04, when it is loaded, then the same layers are active before the load screen ends and the save contains no layer state.
7. Given every completed-mission position (`M+`) in the golden playthroughs, when the parity check runs, then the layer named by the `mercy.layer` variant that the C++ core resolves is in the active set.

**Technical approach.**
- **Beat positions.** `FBeatPosition` is one ordinal: `2 × index` while required mission `index` runs and `2 × index + 1` once it is complete, with the index taken from the bible order in `IStoryState`. `END` is `2 × 36`. Catalogue strings (`C1_04`, `C1_04+`, `END`) are parsed once when the catalogue loads; an unknown mission ID fails asset validation. A span contains a position when `from ≤ position < to`. Companion-arc missions never move the position.
- **Data.** `UTNWKSpanLayerCatalogue` (`DA_SpanLayerCatalogue`) is a primary data asset of `FTNWKSpanLayerRow { FName Name; TSoftObjectPtr<UDataLayerAsset> Layer; FGameplayTag Group; FBeatPosition From, To; FTNWKCondition Predicate; }`, sorted by `From`. Groups are tags under `World.Layer.Group` (`World.Layer.Group.Mercy.Build` …). The predicate is the same flat `FTNWKConditionNode` array that US-TLS-01 imports for `objects.json`, so a layer predicate and a variant condition are written and evaluated one way.
- **Resolver.** `FWorldStateResolver::Resolve(FBeatPosition, const IStoryState&)` binary-searches the rows by `From`, keeps those whose span contains the position, evaluates each predicate through the narrative core's condition evaluator behind `IStoryState` (US-NAR-02; there is no second evaluator), adds the season layers from `ISeasonLayerSource::GetSeasonLayers(StoryDate)`, and returns `FResolvedWorldState { TArray<FName, TInlineAllocator<32>> SpanLayers; TArray<FName, TInlineAllocator<4>> SeasonLayers; uint32 Hash; }` sorted by name. It allocates nothing on the heap at today's size and touches no world, so `ResolveAt` serves US-QA-02's sweep headless.
- **Exclusivity.** Outcome values are a bounded domain (`world-state/data/outcomes.json`, imported by US-TLS-01), so the check is exhaustive rather than sampled: at cook and in `TNWK.World.Resolver.Exclusivity`, for every pair of rows in one group whose spans intersect, every combination of the flags their predicates read is enumerated, and any combination where both are true fails with both names and the shared positions. The runtime assertion repeats the check on each resolve in Development builds.
- **Director.** `UWorldStateDirector` is a `UWorldSubsystem` created only for game worlds. It subscribes to `IStoryState`'s `OnBeatChanged`, `OnOutcomeSet` and `OnDateChanged`, resolves, compares the hash with the last applied state and, when it differs, builds `FWorldStateChangeSet { Added, Removed, Reason }` with reason Beat (Cover), Outcome (Out of sight), Date (season source) or Load, and submits it to `IWorldChangePolicy` (US-WLD-03). Until US-WLD-03 lands, an M1 stub policy applies at load or behind the beat picker's debug fade. The last applied state is a cache rebuilt on load, never saved.
- **Apply.** Removed layers go to `Unloaded` first, so memory falls before it rises; added layers go to `Activated`, or `Loaded` when US-WLD-03 prefetches one position ahead. Every call is `UDataLayerManager::SetDataLayerRuntimeState` from the authority; on a client the call fails an `ensure` and returns, and clients follow the engine's replicated Data Layer state. The Director waits for `UWorldPartitionSubsystem::IsStreamingCompleted` on the changed layers, then broadcasts `OnWorldStateApplied(FResolvedWorldState)`, which the Atmosphere Director uses to refresh captures and the cover uses to lift.
- **Load.** After a save restores story state, the Director resolves before World Partition's first streaming pass and sets every layer while the load screen shows; the load screen waits for `OnWorldStateApplied`. Because layers are derived, a save from any older content version loads into the catalogue as it is now.
- **Lighting data.** Distance fields and any probe data live in the same layer as their geometry, so `L_Mercy_NewWindows` brings its own lighting data.
- **Parity with `objects.json`.** `mercy.layer` is first-match and names one layer, while the catalogue activates one layer per group; parity therefore asserts membership, not equality. At import, US-TLS-01 fails any `map_layer` variant whose asset is not a catalogue row; at run time, `TNWK.World.Resolver.Parity` checks every `M+` position in the `world-state/fixtures` playthroughs. Positions while a mission runs are not compared, because the mission set dresses work in progress.
- **Debug.** `tnwk.World.Layers` draws active layers by group with the reason and time of the last change; `tnwk.World.Beat C4_04` or `tnwk.World.Beat C1_04+` moves the position in Development builds through the same change policy.

**Budgets and headroom.**
- Budget: a full resolve at most 0.2 ms of game thread on the laptop, on beat changes only and inside world-streaming's 2.0 ms share; Director memory at most 2 MB; layer residency counts inside US-WLD-01's 1.275 GB world line, where span layers, season layers, mission sets and prefetch together are capped at 700 MB, landing at or under 595 MB at the worst beat, which this story lints per beat (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits); each span layer lands at or under 2,550 actors and 127.5 MB.
- Capacity headroom: the resolver and lint are tested with a 34-row catalogue and 20 exclusivity groups, twice today's.
- Extension headroom: a new layer is one catalogue row and one Data Layer; new outcome predicates need no code; co-op works because authority is already enforced; a UE6 port touches only the apply step.
- Schedule headroom: the high estimate of 9 covers UE-294749 workarounds if packaged-build layer state diverges from the editor.

**Test plan.**
- Automation `TNWK.World.Resolver.Golden` runs the beat × outcome table headless; `TNWK.World.Resolver.Exclusivity` runs the seeded bad catalogue.
- A packaged functional test drives the beat picker and reads `UDataLayerManager`; a seeded foreign write proves criterion 4. A dedicated-server session with one client runs as a nightly extension test that does not gate this story, so co-op authority stays proven without becoming M1 exit work.
- The parity check runs on the `world-state/fixtures` playthroughs per change.
- US-QA-02's beat × outcome sweep consumes the resolver contract.

**Out of scope.**
- Cover, Out of sight, Prefetch and the never-in-view monitor (US-WLD-03); variants and mission sets (US-WLD-04); seasons beyond `S_Leaf` (US-WLD-05).
- Building the M4 layers' content.

**Risks and open questions.**
- Resolved 10 December 2026: spans that a mission itself causes now end or start at `M+` (completion) in the architecture catalogue, so the press room, windows, aftermath, evacuation and 1910 layers switch when `objects.json` does. The C1_04 and C3_05 mission sets carry the work in progress.
- Resolved 10 December 2026: `objects.json` and the catalogue use the same names (`L_Mercy_*`), and catalogue predicates read `c6_02.mercy_status` directly; there is no name map and no `MercyEnding` key.
- Risk: from C6_05+ the 1910 layers need `c6_02.mercy_status` set; if it were unset, no `Mercy.Build` layer would show while `objects.json` falls back to `evacuated`. Mitigation: the resolver asserts the flag is set from `C6_02+` on, and US-QA-02's sweep covers it.

## US-WLD-03: Change policy and the never-in-view guarantee

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 3 / 5 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-WLD-02, US-UI-04
- **Traces to:** D-WS-04, CIN-02, CIN-05; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md, Load times; WORLD_STREAMING_ARCHITECTURE.md, Content limits; WORLD_STREAMING_ARCHITECTURE.md, First deliverable
- **Missions:** all

**Story.** As a player, I want Mercy to change only while the screen is covered or while I am looking elsewhere, so that the place feels lived in and remembered, never swapped in front of me.

**Context.** D-WS-04 says places show story changes on arrival, never in view. Section 2 of the architecture sets three policies: Cover (beat changes, chapter cards, mission fades, sleep, the C6_04 "months pass" cards; at most 1.5 s of hold on the laptop), Out of sight (outcomes set in free roam; apply when the object has been outside the frustum or beyond 60 m for 2 s) and Prefetch (load target layers one mission ahead so the cover swap only flips activation). It also asks for a debug overlay that draws violations in red. The first deliverable's criteria 1 and 2 test both. The Cover API from US-UI-04 provides `BeginCover`, `IsCovered` and `EndCoverWhenReady`. Seamless moments (CIN-02) and the continuous sequence from C5_04 into C5_05 have no cover at all.

**Scope.**
- `UWorldChangePolicy` in `TNWKWorld`: a queue of pending changes (layer, season-layer, variant and mission-set changes) tagged Cover, OutOfSight or Prefetch by their trigger.
- The Cover path: register pending swaps against the current cover token, apply while `IsCovered` is true, and report done so `EndCoverWhenReady` releases. It never ends a cover early.
- The Out of sight path: per-change bounds tracked against every active view (the player camera and any scene camera), time-sliced at 10 Hz, with the 2 s timer reset on any camera cut.
- The Prefetch path: on `OnBeatChanged`, layers for the next mission in bible order move to `Loaded` when they fall inside the loading range and the prefetch budget.
- A streaming boost under cover that raises the level-streaming time limits while the screen is covered and restores them on release.
- `UNeverInViewMonitor`, independent of the policy: it watches every actor that enters or leaves the world through a Data Layer and every variant swap, and records a violation when nothing covers the screen and the bounds intersect a view frustum within 60 m.
- The overlay `tnwk.World.NeverInView 1`, red bounds and a label, in Development and Test packaged builds.
- The violation log, `NeverInView.csv` (time, beat, layer or object ID, actor, distance, policy, camera), exposed through the resolver contract.
- A lint rule: no span-layer or mission-set boundary may fall on a beat that starts without cover; today that is C5_05.

**Acceptance criteria.**
1. Given a packaged build on the reference laptop, when the beat changes from P01 to C4_04 and back behind a mission fade 20 times each way, then every pending change applies and the cover releases within 1.5 s every time, measured from the first fully opaque presented frame to the first reveal frame (WORLD_STREAMING_ARCHITECTURE.md, Load times).
2. Given a scripted ten-minute walk through Mercy's yard while the beat picker switches every 30 s, with and without cover, when the run ends, then the violation log is empty.
3. Given ten seeded faults that force an immediate in-view apply, when they run, then all ten appear in the log and the overlay draws each in red.
4. Given an outcome set in free roam with an affected object 20 m ahead, when the player keeps looking at it for 60 s, then it does not change; when the player turns away for 2 s or walks beyond 60 m for 2 s, then it changes within the next 0.5 s.
5. Given a scene camera cut while an Out of sight change is pending, when the new view contains the object within 60 m, then the timer resets and nothing changes in that view.
6. Given Prefetch on and C4_03 complete, when the C4_04 start fade begins, then the C4_04 layers are already `Loaded`, the flip completes in at most 0.5 s, and prefetched data is at most 120 MB.
7. Given a cover still held at 1.5 s, when swaps are pending, then the cover stays up, the overrun is logged as a budget breach, and the nightly perf job fails.

**Technical approach.**
- Frustum tests use the view's culling frustum with a 5% margin, against each change's combined bounds for actors inside the loading range only.
- Cover changes are applied in exclusivity-group order, so no group is ever briefly empty or doubled while the screen is covered.
- The boost raises the per-frame streaming limits to 8 ms while covered; the cover screen is static, so the frame cost is not visible.
- Prefetch skips layers whose predicate depends on an unset outcome; those load inside the cover instead.
- The monitor stays compiled into Test builds so QA's packaged runs prove the rule; it is compiled out of Shipping.

**Budgets and headroom.**
- Budget: the Out of sight tracker at most 0.15 ms of game thread per frame with 256 pending changes; the monitor at most 0.1 ms in Test builds; cover swaps targeted at 1.24 s, so that with US-UI-04's one-frame reveal the cover lands at or under 1.275 s, 85% of 1.5 s; prefetched data at most 120 MB inside US-WLD-01's world line.
- Capacity headroom: the queue and tracker are sized for 512 pending changes and four simultaneous views, twice the worst case of the 1910 swap plus a split screen that is not planned.
- Extension headroom: a fourth policy, for example a fast-travel load screen, is one more trigger tag; new cover kinds come from the Cover API without changes here.
- Schedule headroom: the high estimate of 8 covers a second pass if the boost under cover hitches the cover card's own animation.

**Test plan.**
- A packaged functional test on the reference laptop for criteria 1, 2 and 3, run nightly through US-QA-01, with the log attached to the run.
- Automation `TNWK.World.OutOfSight` drives a camera through look-at, turn-away and distance cases, including a cut.
- Prefetch memory is read from LLM in the nightly run; the lint rule is proven with a seeded span boundary at C5_05.
- QA signs off criterion 7 from a deliberately oversized test layer.

**Out of scope.**
- Drawing the cover screens and their timing (US-UI-04); seamless handoff cameras (US-CIN-02).
- Which layers and variants change (US-WLD-02 and US-WLD-04).

**Risks and open questions.**
- Risk: a free-roam outcome on an object the player stares at for a long time never applies. Mitigation: it applies at the next cover at the latest, and the log shows how long it waited.
- Risk: sleep and "time passes" covers are shorter than the swap. Mitigation: US-UI-04 holds covers until swaps report done, so a slow swap costs time, not correctness.
- Open question for the writers: do any C6_04 "months pass" cards need layer changes at all, since Chapter 6 is contained maps?

## US-WLD-04: State variants and mission sets

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 3 / 4 / 6 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-01, US-WLD-02
- **Traces to:** D-WS-02, D-WS-04, CIN-01, CLO-03, INT-09; P01 test T4; P01 test T7; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; WORLD_STATE.html, world-object variants
- **Missions:** all

**Story.** As a designer, I want single objects to show the state the story says they are in, and mission-only dressing to exist only while its mission runs, so that the card under the table leg, Bea's hat and the fund jar carry the story without extra layers or copied rooms.

**Context.** `world-state/data/objects.json` lists 24 objects whose look depends on story state, each with ordered variants. The first match wins, the last is the default, and 21 objects use `nextEntry`, so they show the state as of the player's last arrival in their zone; three supper objects use `scene`. `IStoryState::Resolve(objectId)` already applies those rules. The architecture makes these tier 3 state variants on `UStateVariantComponent`, and mission-only dressing tier M mission sets owned by mission scripts. M1 needs three variants: the card under the table leg (`mercy.table.short_leg`), Bea's hat on its peg (`mercy.reading_room.bea_peg`) and the fund jar (`mercy.fund_jar`). P01 test T4 has the player stop the rock with the folded card, and P01 test T7 then blends into supper with no cut, so the variant must not pop. CIN-01 needs scenes to show the same variants as play.

**Scope.**
- `UStateVariantComponent`: an `ObjectId` bound to an imported `objects.json` entry (US-TLS-01), and one action per variant ID: visibility, mesh swap to the variant's `asset` (`none` hides it), a material scalar, or a transform.
- Resolution only through `IStoryState::Resolve`; the component never evaluates conditions itself, and every change goes through the change policy (US-WLD-03).
- `RefreshForScene()` for the three `scene` objects, called through the Scene API when their scene starts.
- The M1 variants: `mercy.table.short_leg` (`rocking`, `folded_card`, `wooden_shim`), `mercy.reading_room.bea_peg` (`bea_hat`, `empty`) and `mercy.fund_jar` (`low`, `half`, `full` at the `fund.balance` thresholds 60 and 120 in `objects.json`). The jar is three meshes and never a number, bar or colour on screen.
- `UMissionSetSubsystem`, the mission-set lifecycle API for gameplay: `RegisterMissionSet`, `PrefetchMissionSet`, `ActivateMissionSet`, `ReleaseMissionSet`, `HoldVariant` and `ReleaseVariant`; states Unloaded, Loading, Loaded, Active and Releasing; events on each change.
- Mission sets named `M_<MissionId>_<Name>`, each a runtime Data Layer under the one-layer-per-actor rule. M1 sets: `M_P01_TableCarry` and `M_C4_04_WhatCameBack`, which holds the authored covered-body dressing the architecture names, placed with restraint.
- The overlay `tnwk.World.Variants`, showing object ID, shown variant, pending variant and hold state.
- Lint rules: unknown object or variant IDs, a variant with no action, and a `TEMP_` variant asset reachable from Shipping.

**Acceptance criteria.**
1. Given the beat picker in a packaged build on the reference laptop, when the beat is C4_04, then the short leg shows `folded_card` and the peg shows `bea_hat`; when the beat is P01 before the carry, then the short leg shows `rocking`.
2. Given every `world-state/fixtures` playthrough, when the C++ components are compared with the Node reference `resolve(objectId)` at each between-missions beat, then every placed object matches.
3. Given `fund.balance` set to 59, 60, 119 and 120 in turn, when the player re-enters the Mercy zone each time, then the jar shows `low`, `half`, `half` and `full`, and no number about the fund appears.
4. Given P01 running with `HoldVariant("mercy.table.short_leg")`, when the player places the card and P01 completes into the supper handoff, then the never-in-view log is empty and the placed card and the `folded_card` mesh differ by at most 0.5 cm and 1°.
5. Given `M_C4_04_WhatCameBack`, when C4_04 starts behind its fade, then the set is active before the cover releases; when C4_04 completes or fails, then it unloads at the next cover; and activation during any other mission is refused with an error naming both missions.
6. Given 50 checkpoint restarts inside C4_04, when each restart finishes, then the set is active exactly once and its actor count is unchanged.

**Technical approach.**
- Components register with a `TNWKWorld` registry on `BeginPlay` and listen to `OnBeatChanged`, `OnOutcomeSet` and zone arrivals; nothing ticks.
- Variant assets are soft references; only the shown and pending variants are loaded.
- `HoldVariant` freezes a component while a mission's interactable owns the object; on release, the component resolves and its first change goes through the policy, so a matched transform makes the switch invisible.
- Mission sets reuse US-WLD-02's apply step and US-WLD-03's policies; the owning mission is checked against `CurrentBeat`.

**Budgets and headroom.**
- Budget: a full refresh of 48 components at most 0.3 ms of game thread, zero per-frame cost when idle; variant assets resident at most 20 MB; each mission set at most 2,550 actors and 127.5 MB, with at most two sets resident, inside US-WLD-01's 1.275 GB world line and the 700 MB resident-layer cap (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits).
- Capacity headroom: built for 48 objects with up to 16 variants each, twice today's 24 objects, and mission sets for all 36 required and 16 companion missions.
- Extension headroom: new variant actions (decal, light preset, Niagara toggle) are new action types; the Amos's coat garment variants under CLO-03 reuse the component through character-animation's garment slots.
- Schedule headroom: the high estimate of 6 covers a second pass on the P01 hold and release with character-animation's interactables.

**Test plan.**
- Automation `TNWK.World.Variants.Parity` compares components with the Node reference on the fixtures.
- A packaged functional test on the reference laptop covers criteria 1, 3 and 4, with the never-in-view log attached.
- A mission-set lifecycle test drives start, fail, complete and 50 restarts with a stub mission script.

**Out of scope.**
- The condition logic and `nextEntry` snapshots (US-NAR-01, US-NAR-02); mission scripts and checkpoints (US-GPL-01); the card interaction (US-ANI-02).
- Variants for M4 content, such as the wage packets, the stove and Archie's drawing.

**Risks and open questions.**
- Resolved 10 December 2026: `enterZone` is in the mission runtime API, and the contracts table gives the call to this department's zone volumes; this department also lints that every `nextEntry` object sits at least 60 m inside its zone's edge.
- Answered: `objects.json` decides which variant shows (CLAUDE.md), so the fund jar is three meshes. This department, as owner of WORLD_STREAMING_ARCHITECTURE.md, corrects its "material parameter" wording and rebuilds the page.

## US-WLD-05: Season Controller and baked seasonal foliage

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-WLD-02, US-REN-01, US-NAR-02
- **Traces to:** D-WS-04, D-CH-17; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §6; WORLD_STREAMING_ARCHITECTURE.md, Content limits; WORLD_STREAMING_ARCHITECTURE.md, Load times
- **Missions:** all

**Story.** As a player, I want the valley to move from spring green to aspen gold to first snow exactly as the story's dates say, changing only while the screen is covered, so that the seasons mark time in Amos's last year without ever popping in front of me.

**Context.** Section 6 of the architecture takes the season from `StoryDate`, never from play time, and lists the valley profile per chapter: spring for the prologue and Chapter 1, summer for Chapter 2, summer with heat haze for Chapter 3, late summer into early autumn for Chapter 4, autumn with aspen gold for C5_01, winter with first snow from C5_02 to C5_05, contained maps for Chapter 6, and late summer 1910 for the epilogue, autumn for E03. C5_01 to C5_02 is the one change inside a chapter, so C5_02 starts behind a dated card. Foliage is generated per season by PCG at edit time and baked into season layers `S_Leaf`, `S_Bare` and `S_Snowpack`. Density per preset is Lowest 40%, Laptop 60% and High 100%, chosen by a stable per-instance hash. Foliage WPO runs only within 40 m on the laptop. The Atmosphere Director (US-REN-01) takes a season profile as its second input. The date windows in `world-state/data/calendar.json` are proposals until the writers confirm them.

**Scope.**
- `USeasonController`, a world subsystem reading only `StoryDate` and `CurrentBeat` from `IStoryState`, and replacing US-WLD-02's M1 `ISeasonLayerSource`.
- `DA_SeasonSchedule`, mirroring the §6 table: windows to a valley profile, the season layers, and the `FoliageSeason` and `AspenGold` values to send.
- Season profile instances for the Atmosphere Director: `DA_Season_Spring`, `DA_Season_Summer`, `DA_Season_Autumn`, `DA_Season_Winter` and `DA_Season_LateSummer1910`. Rendering owns the class and the look values; this department chooses which one is current.
- Cover gating: targets are recomputed on `OnDateChanged` and `OnBeatChanged`, but published to the Atmosphere Director's inputs and the Director's season layers only while `IsCovered` is true, or at load.
- `UTNWKSeasonFoliageBaker`, an editor commandlet that runs `PCG_Valley_Leaf`, `PCG_Valley_Bare` and `PCG_Valley_Snowpack` per World Partition region and writes partitioned foliage actors into the matching season Data Layer, with instances sorted by hash.
- `UTNWKBakedFoliageComponent`, an instanced static mesh component that keeps the first `density × N` instances for the current preset before its render state is created.
- WPO disable distance of 40 m on Lowest and Laptop, set per component from the preset subsystem; the High value comes from rendering's preset table.
- Lint rules: no PCG component may generate at runtime, and every baked foliage actor must sit in exactly one season layer.

**Acceptance criteria.**
1. Given every mission's proposed date window, when the schedule test runs, then the profile and season layers match the §6 table for all 36 missions, including autumn for C5_01, winter for C5_02 and autumn for E03.
2. Given 100 game days of clock running with no `StoryDate` change, when the test ends, then no season output has changed.
3. Given C5_01 complete in a packaged build on the reference laptop, when C5_02 starts behind its dated card, then `S_Bare`, `S_Snowpack` and the winter profile are applied while the card is up, within 8 s, and the never-in-view log is empty.
4. Given an `advanceDays` call during free roam with no cover, when the date crosses a profile boundary, then `FoliageSeason` and `AspenGold` read back from `MPC_World` are unchanged until the next cover.
5. Given the baker run twice with the same graphs and seed, when the outputs are hashed, then they are identical, and a cooked build contains no runtime-generating PCG component.
6. Given one view on Lowest, Laptop and High, when instances are listed per cell, then every Lowest instance is in the Laptop set, every Laptop instance is in the High set, and counts are 40%, 60% and 100% of the bake within 1% per cell.
7. Given the P02 gallop golden path on the Laptop preset, when it is profiled, then no foliage instance beyond 40 m runs WPO, foliage takes at most 1.7 ms of the 7.0 ms base pass, and the world memory line stays at or under 1.275 GB at the densest stand.

**Technical approach.**
- The hash is xxHash64 of the instance position quantised to 1 cm and its species ID; because the baker sorts by it, preset density is a single truncation, not a per-instance test.
- Aspens in `S_Leaf` and `S_Bare` come from one PCG point set, so positions and hashes match and the same trees stand at every preset; conifers live in the base tier and take snow through `SnowAmount`.
- Chapter 6's contained maps read the same controller, so window and street views follow the date.
- 1910 tree growth near Mercy and the Price cottage is baked into `L_Valley_1910_Growth`, a span layer, never a season layer.

**Budgets and headroom.**
- Budget: foliage at most 2.0 ms of the base pass on the laptop, landing at or under 1.7 ms; each season layer's data resident in the loading range at or under 127.5 MB; season change at or under 6.8 s, 85% of the 8 s card; controller cost under 0.05 ms per frame.
- Capacity headroom: the schedule takes any number of windows and profiles, and the baker is tested at twice today's planned instance density.
- Extension headroom: a new season profile or a regional profile is a data asset; a new density preset is one value; new species are PCG graph changes with no code.
- Schedule headroom: the high estimate of 10 covers bake times on the full valley and a second pass if `S_Snowpack` overruns its memory share.

**Test plan.**
- Automation `TNWK.World.Season.Schedule` runs the 36-mission table and the 100-day clock test headless.
- A packaged functional test on the reference laptop covers the C5_01 to C5_02 card, with the never-in-view log attached.
- CI runs the baker determinism check and the lint rules; QA profiles the gallop path nightly through US-QA-01.

**Out of scope.**
- Season profile values, grading and `MPC_World` writes (US-REN-01); snow accumulation (the M2 snow story split from US-WLD-06); the dated card itself (US-UI-04).

**Risks and open questions.**
- Open question for the writers and narrative-systems: `calendar.json`'s month table calls November autumn, but the valley is winter from C5_02; the schedule follows the architecture.
- Open question for art: should `S_Snowpack` (drifts, icicles, frozen creek edges) start at C5_02's first snow or at C5_03? Proposal: C5_02, as written.

## US-WLD-06: Weather Controller and surface accumulation

- **Department:** World and streaming (`world-streaming`)
- **Epic:** EP-03 Living world: layers, seasons and weather
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-01, US-NAR-03
- **Traces to:** D-WS-06, D-CH-17, HRS-07; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §5; WORLD_STREAMING_ARCHITECTURE.md §7; WORLD_STREAMING_ARCHITECTURE.md, First deliverable
- **Missions:** all

**Story.** As a player, I want weather that builds, breaks and leaves the ground wet or snowed on, and that holds when I save and load, so that C4_04's rain and C5_02's first snow feel like the valley's own weather, not a filter.

**Context.** Section 5 of the architecture defines ten states (Clear, Hazy/Dust, Fair cumulus, Overcast, Mist, Drizzle, Rain, Thunderstorm, Light snow, Heavy snow), climate tables per season and region (valley floor, high pass, creek bottom), transitions of 20 to 40 game minutes with storms building over at least 30 and clouds leading wind leading precipitation, and saved `Wetness` and `SnowAmount`. Missions lock weather through the Atmosphere Director's inputs: C4_03 a thunderstorm, C4_04 rain under full overcast, C5_02 first snow, C5_04 light snow and calm. `calendar.json` lists each chapter's allowed weather with its own tags. The first deliverable's criteria 5 and 7 need rain, wetness, puddles and eave drips in Mercy's yard, saved and restored. Rain, wetness, the ten states and the full climate tables are this story and close in M1. Snow accumulation on surfaces, melt and deformation move to a new M2 world-streaming story (ID from the producer) that builds on this controller; this story holds, saves and publishes `SnowAmount` at zero accumulation so that story changes neither the save nor the Atmosphere inputs.

**Scope.**
- `UWeatherController`, a world subsystem with authority, holding the current state, the target, transition progress and a seeded random stream.
- `DA_WeatherState_*` for the ten states; 12 climate tables `DA_Climate_<Season>_<Region>`, with 1910 using summer; `AWeatherRegionVolume` for the three regions.
- `DA_CalendarWeatherMap`, mapping calendar tags to states. Proposal: `humid` to Fair cumulus; `dust`, `heat_haze` and `dry_wind` to Hazy/Dust; `storm` to Thunderstorm; `rain` to Drizzle and Rain; `snow` to Light and Heavy snow; `clear_cold`, `winter_clear` and `summer_still` to Clear; `thaw` to Overcast and Drizzle.
- Mission locks read from the Atmosphere Director's inputs: applied at the mission-start cover, released into normal transitions.
- Output of `FWeatherState` (cloud cover and type, precipitation, wind, fog density, temperature, `Wetness`, `SnowAmount`, lightning events) into the Atmosphere Director's inputs, which write `MPC_World`.
- Save data as two entities in the save's physical snapshot, `world.weather` and `world.surface`, agreed with US-NAR-03.
- `MF_TNWK_Puddles` driven by `Wetness`, and `AEaveDripSpline` Niagara drips.
- A precipitation occlusion capture: 256 × 256 top-down depth on the laptop, refreshed after 8 m of movement or a layer change.
- GPU Niagara rain, falling snow and splashes around the camera at 35%, 60% and 100% of particles on Lowest, Laptop and High.
- A weather cap for Fire System locks: while a lock marks an active Fire System zone, weather GPU work drops to its 0.5 ms share.

**Acceptance criteria.**
1. Given Mercy's yard under the C4_04 lock in a packaged build on the reference laptop, when rain runs for 30 game minutes, then `Wetness` reaches at least 0.8 and puddles and eave drips appear; when the sun returns, then it falls to 0.1 within 2 game hours (±15 minutes), and drips stop below 0.3.
2. Given a save during an Overcast to Rain transition with `Wetness` at 0.6, when it is loaded, then state, progress, `Wetness` and `SnowAmount` match within 0.01, and the next 2 game hours of weather match the unsaved run.
3. Given 1,000 simulated game days per chapter with no locks, when the log is checked, then only mapped calendar states occur, every duration lies within its table's limits, storms build over at least 30 game minutes, and every transition orders clouds, then wind, then precipitation.
4. Given rain over the reading-room porch, when the player stands under it, then no rain particles render below the roof, the porch floor stays dry, and the occlusion capture refreshes only after 8 m of movement.
5. Given the worst rain view in Mercy on the Laptop preset, when it is profiled after 15 minutes plugged in, then precipitation, splashes, drips and occlusion take at most 1.0 ms of GPU together, and p99 frame time stays within 33.3 ms.
6. Given a test lock flagged as a Fire System lock with Light snow and calm wind, as C5_04 will use, when it is profiled on the Laptop preset after 15 minutes plugged in, then weather GPU work stays at or under 0.42 ms, the wind stays calm for 60 game minutes, and removing the flag restores the normal share at the next transition.

**Technical approach.**
- Transitions run in three overlapping phases (clouds 0 to 40%, wind 30 to 70%, precipitation 60 to 100% of the transition), so the order holds for every pair of states.
- The player's region picks the table for the next transition; the current state always finishes, so crossing a ridge never flips the sky.
- Drying takes about 2 game hours in sun and a proposed 4 under full overcast, scaled by temperature.
- `SnowAmount` is a held, saved and published value from M1, fixed at zero accumulation here, so the M2 snow story adds accumulation, melt and the deformation target behind the same output.
- The Fire System lock cap reads a flag on the mission lock from the Atmosphere inputs; weather never reads fire state directly.

**Budgets and headroom.**
- Budget: weather GPU work (particles, splashes, drips and occlusion) allocated 1.2 ms of the 3.0 ms translucency line, landing at or under 1.0 ms; under any lock with an active Fire System zone (C5_04) weather is capped at 0.5 ms, landing at or under 0.42 ms, so fire keeps 2.5 ms (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits); the controller at most 0.1 ms of game thread inside world-streaming's 2.0 ms share; particle buffers allocated 24 MB of the 0.1 GB effects line, landing at or under 20.4 MB; terrain snow texture at most 64 MB of the texture pool, agreed with rendering, reserved for the M2 snow story.
- Capacity headroom: tables, states and regions are data, tested at 20 states and 6 regions, twice today's.
- Extension headroom: new weather, ash fall for C5_05 on the snow system, new regions, and lightning hooks for the Flash Governor (US-REN-06) need no controller changes.
- Schedule headroom: the high estimate of 9 covers tuning the 1,000-day climate run against the calendar tags and a second pass on puddle and drip readability on Iris Xe; snow blending and deformation tuning now sit in the M2 snow story.

**Test plan.**
- Automation `TNWK.World.Weather.Climate` runs the 1,000-day simulation headless per chapter; `TNWK.World.Weather.SaveLoad` round-trips through save format 1.
- A packaged functional test in Mercy's yard on the reference laptop covers criteria 1, 4 and 5 nightly through US-QA-01.
- A test map with a flagged test lock covers criterion 6 nightly; the real C5_04 lock is profiled with US-GPL-04 in M3.

**Out of scope.**
- Sky, clouds, fog, exposure, grading and `MPC_World` writes (US-REN-01); lightning flash limits (US-REN-06); the save container (US-NAR-03).
- Fire smoke and the C5_04 fire (US-GPL-04).
- Snow accumulation on surfaces, slope- and normal-aware snow blending, the terrain snow runtime virtual texture, melt, and the deformation target (512 × 512 on the laptop, 1024 × 1024 on High) fed by `UDeformationStampComponent` on feet, hooves and wheels, with the C5_02 ruts test: a new M2 world-streaming story split from this one (ID from the producer), depending on this story and US-WLD-05; US-HOR-03 depends on it.

**Risks and open questions.**
- Note for the producer: the split above needs a new M2 story in the map (proposed 2 / 3 / 5 engineer-weeks); until it exists, snow accumulation and deformation have no owner and US-HOR-03's snow criteria cannot be signed.
- Open question for the owner: architecture open question 3, whether free-roam rain may fall on a mission whose colour-script tile is clear; the default is that listed missions lock weather.
- Open question for narrative-systems: the save's physical snapshot accepts these entities; confirm the names.
