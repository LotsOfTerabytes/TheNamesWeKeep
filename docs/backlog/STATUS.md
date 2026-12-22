# Story status

Owned by the `producer`. Each department updates its own rows. States: not started, ready, in progress, in review, accepted. Evidence names the packaged build, the machine and the numbers.

## M0 prerequisite preflight 10 December 2026

The technical-director and qa-performance approved the Definition of Ready for **US-ENG-01**. Its bootstrap is now **in review** on `us-eng-01-bootstrap` after local editor, package and functional-smoke verification; other stories retain their recorded states. No acceptance criterion has been signed off, and no packaged-build performance budget has been measured. See the [M0 prerequisite review](../M0_PREREQUISITES.md) for the installed versions, sources and remaining checks.

- Local Git and LFS are configured on `us-eng-01-bootstrap`; Unreal ignore rules and binary-asset attributes were checked. Another session created base commit `1cbfc26`, and the branch tracks `origin/main`. Existing staged and unstaged work is preserved; this status update creates no commit or remote.
- Visual Studio 2022 Community 17.14.46, MSVC 14.44.35230, the .NET Framework 4.6.2 targeting pack, and all five Visual Studio game development components are installed. Unreal Turnkey verified Windows SDK 10.0.26100.0. A standalone UE 5.8.4 Win64 Development Editor module compiled and linked successfully. See `Saved/Prerequisites/ue-5.8.4-toolchain.log`.
- Portable PresentMon 2.6.1 was installed and its release hash, Intel signature and CLI launch checked. Its non-elevated capture preflight failed with trace access denied; the capture runner needs elevation. No usable performance capture was taken. The signed Intel graphics driver is 32.0.101.7077; its Unreal performance is unqualified. The last power check found battery operation, so mains power and the required 15-minute soak remain prerequisites for performance evidence.
- The initial world-state preflight passed 58 tests and content validation; `Saved/Prerequisites/m0-inventory-2026-12-10.json` preserves that historical snapshot. A later independent check of the current working world-state passed 63 of 63 tests and validated content 0.1.2, including concurrent later work; this is not C++ parity acceptance.
- UE 5.8.4 (changelist 58902052) is installed and matches the M0 pin in `HANDOFF.md`. The separate UE 5.9.0 installation has its own directory. The earlier legacy Launcher installation can be skipped.
- US-ENG-01 verification uses an isolated source allow-list. Its UE 5.8.4 editor build succeeded in 102 actions, followed by successful incremental map-generator and lint rebuilds. The final original `L_Bootstrap` generation and clean-map BlueprintGlue commandlet each reported zero warnings and zero errors. The 5,994-byte map was copied to `Content/Maps/L_Bootstrap.umap`, and its lockable LFS attributes were verified. Logs are in `Saved/M0/`, including `US-ENG-01-isolated-editor-build.log`, `US-ENG-01-bootstrap-map.log` and `US-ENG-01-blueprint-lint.log`.
- The isolated Win64 Development package completed successfully with a BuildCookRun time of **294.46 s** and AutomationTool exit code 0 (`Saved/M0/US-ENG-01-isolated-package.log`). The config-default DX12/SM5 smoke loaded `L_Bootstrap` on Iris Xe with driver 32.0.101.7077, passed `TNWK.Platform.SubsystemDefaults`, and exited with status 0 (`Saved/M0/US-ENG-01-packaged-dx12-verified.log`). This package contains the isolated scratch code and map, not all concurrent working-tree changes.
- The shared `DefaultGraphicsRHI` is restored to DX12, preserving the other settings. Both pre-package BlueprintGlue and platform automation passed. Local module checks passed 6 of 6 tests over 18 modules, verified the Launcher pin and rejected a synthetic unregistered engine patch. These are local implementation and functional checks; warmed-up AC laptop measurements, harness/CI verification and formal acceptance remain pending.
- The reviewed bootstrap permits the documented second-wave implementation handoff once each receiving story has its own technical and QA readiness approval. US-ENG-01 remains in review until its pending evidence is collected; this handoff does not waive acceptance or start other stories automatically.
- CI server, build agents, remote and artifact storage, the High reference PC, distribution/input path and plugin choices remain open for their dependent stories. Git with LFS and the current reference laptop are settled; these later choices do not block US-ENG-01's approved bootstrap work.

## M0 implementation checkpoint 11 December 2026

US-ENG-01 remains **in review**. The shared checkout is at `0991130`; story worktrees retain their recorded bases and uncommitted bootstrap handoff. No acceptance criterion is signed off, and no performance budget has been measured. The [technical and QA checkpoint in the handoff](../HANDOFF.md) records the conditions below.

- **US-TLS-02 is in progress** on `us-tls-02-pipeline`: the CI pipeline, nightly target policy, P01 slots and lint configuration are saved. CI targets and Unreal integration still need verification.
- **US-ENG-02 is in progress** on `us-eng-02-presets`: the GPU-timing picker, preset data asset, CVar validation and picker/guard automation source are saved. Unreal compilation, integration and packaged-laptop evidence remain pending.
- **US-NAR-01 is ready for its reviewed foundations**, with no implementation started, on `us-nar-01-story-state`. Technical and QA reviews require a named export-only fixture and Node regression: careless through C4_03, a test-only $25 supplies expense through the existing fund API, then start C4_04 and enter Mercy. Compare with P01 After; preserve the 216 canonical snapshots and game content. Export all 30 current objects and demonstrate capacity for at least 60. Packaged parity, event ordering, Shipping exclusion, stale-export checks and performance evidence remain required.
- **US-WLD-01 is ready for its reviewed foundations**, with no implementation started, on `us-wld-01-streaming`. High's 1.0× streaming range is tested through a Development-only profile while Iris Xe retains Laptop rendering. HLOD lands at 0.21 GB against the 0.25 GB criterion ceiling. Efficiency-core placement remains gated on the engine-platform contract and a WPR trace of actual loading/decompression execution; no affinity claim or 90% criterion is accepted yet.

## M0 implementation checkpoint 12 December 2026

- **US-ENG-03 remains in progress** on `us-eng-03-pacing`. The packaged D3D12 SM5 bootstrap diagnostic converted 17 bound PSOs against the same cook's stable keys. A subsequent packaged 3 km valley recording parsed 40 bound PSOs. The active-display pacing adapter and preset benchmark integration compile, with a packaged smoke confirming sync interval 2 and the 30 fps cap on the reference panel. Route coverage, shader preparation, presented cadence, thermal qualification and all QA sign-offs remain open.
- **US-TLS-02 remains in progress** on `us-tls-02-pipeline`. BuildGraph list validation, 45 portable tests and the combined-source `PsoSeedGate` and `PsoSeedPackage` run passed. `psoseed-integration-20261212-d` produced a distinct Mercy Valley recording seed with verified registry and 10,389 SM5 shader keys. The same run correctly blocked `WorldStreamingChecks` without a normal package manifest. Packaged qualification remains open. See the [M0 handoff](../HANDOFF.md).
- The next checkpoint verified unattended capture of both valley routes and rebuilding 40 unique stable PSOs from the same seed in US-TLS-02. All 54 tools tests passed. In US-ENG-03, the shader preparation coordinator built and passed its lifecycle test. Native cache observation and startup integration remain open. No QA acceptance state changed.
- The Development shader observer verified the real 40-entry bundled cache lifecycle on the game thread in a diagnostic package. Default bootstrap, disabled-cache and recorder regressions passed. US-TLS-02 also verified the explicit Windows UFS cache path and now checks the normal Package manifest against it. All 55 tools tests passed. Early observation is proven in the diagnostic configuration. Normal startup integration, complete route coverage and laptop qualification remain open.
- The US-ENG-03 preparation bridge verified a real 40-entry packaged cache and live referenced shaders, reported Ready after the game-thread drain, and rejected the wrong digest. Both packaged lifecycle and observer tests passed in each case. This remains a Development diagnostic and supplies no criterion sign-off. Normal startup integration is still open.
- US-ENG-03 now has a packaged `FT_PacingStress` fixture. A 30-second Laptop smoke at 1920×1080 exercised all three GPU workloads and saved 900 samples. See `Saved/M0/US-ENG-03-pacing-stress-smoke-default.log` and its CSV. Warmed workload calibration, presented cadence and QA sign-off remain open.
- US-REN-03 saved `MPC_World` and the unshadowed sun-bounce component on `us-ren-03-laptop-gi`. Four packaged D3D12 SM5 diagnostics passed, including the ten-parameter asset contract and the fill lifecycle. See `Saved/M0/US-REN-03-mpc-and-fill-tests.log`. Benchmark integration and QA acceptance remain open.
- US-REN-03 packaged `FT_MercyFixedSun` and verified fill on and off from the same fixed sun. The Iris Xe GPU profile shows screen-space AO and distance-field lighting with actual object and global cone traces. Four packaged lighting tests passed. See the `US-REN-03-fixed-sun-final-*` logs and captures under `Saved/M0/`. Full benchmark integration and warmed qualification are pending.
- US-REN-03 verified three cascades on Laptop, two on Lowest and actual distance-field shadows in the packaged Mercy fixture. The stock cache reused the fixed sun's far cascade and redrew it with the sun moving after 0.377° of yaw. See `Saved/M0/US-REN-03-cascade-*.log`. Far-cascade invalidation design, warmed budget evidence and QA acceptance remain open.

- US-QA-01 started on `us-qa-01-laptop-performance` after bounded technical and QA review. The offline PresentMon analyzer passed nine regression tests and validated both supported exports with a public Intel trace replayed by the installed binary. The current packaged demo capture preflight returned ETW access denied. Nightly and reference-laptop acceptance remain open. See the [handoff](../HANDOFF.md).
- US-QA-01 linked pacing analysis to native Unreal stress markers and checks the full phase sequence. Three new regressions passed. The archived three-phase log joined successfully with synthetic presentation rows and stayed diagnostic. Live capture, warmed qualification and QA acceptance remain open.

- US-NAR-01 passed a packaged Mercy event sweep over 42 story states in both directions. The test verifies same-frame callbacks, final-state visibility and exact events for each transition. Parity, yard fixture and preview regression also passed. See `Saved/M0/US-NAR-01-event-sweep-tests.log`. This Development run leaves Shipping inspection, warmed budgets and QA acceptance open.
- US-NAR-01 now compiles the developer yard controls out of Shipping. The Shipping bootstrap launched and passed the linked-symbol and staged-content audit with no findings. See `Saved/M0/US-NAR-01-shipping-symbol-audit.json`. Shipping console verification, CI wiring and warmed budgets remain open.
- US-NAR-01 added the packaged story query and load diagnostic. It restored the Development picker after a generated-constructor regression and passed all five tests with LF and CRLF snapshots. On the short Iris Xe run, read and decode took 121.685 ms, indexing 4.325 ms and 1,000 reads reached 0.298 ms in the slowest sampled frame. This leaves the load, query and full memory budgets unaccepted. See `Saved/M0/US-NAR-01-query-timing-tests-split.log`.

## Stories

## Swarm checkpoint 22 December 2026

The first pass over 26 M1 and M2 stories is merged into `us-eng-01-bootstrap` and compiles on UE 5.8.4. Their unit tests pass in the editor. That is all "in progress" means below: no acceptance criterion is signed off, nothing was measured in a 15-minute run, and most of it stands on grey-box shapes. The evidence column says what is in the early playable and what is only built and tested.

| ID | Title | Department | Milestone | State | Branch | Evidence |
|---|---|---|---|---|---|---|
| US-ENG-01 | Project bootstrap and module architecture | engine-platform | M0 | in review | us-eng-01-bootstrap | |
| US-ENG-02 | Scalability presets and the first-launch benchmark | engine-platform | M0 | in progress | us-eng-02-presets | Merged 21 Dec (superseded by US-ENG-03's version). Worktree harness: 4 platform tests passed in editor and package. Laptop benchmark, battery and QA evidence pending |
| US-ENG-03 | Locked 30 fps on the laptop: pacing, upscaling, power and shader precache | engine-platform | M0 | in progress | us-eng-03-pacing | Merged 21 Dec. Worktree harness: 8 platform tests passed in editor and package. First diagnostic: TSR costs 16.8 ms against the 4.0 ms post line. XeSS, PresentMon, thermal and shader-preparation evidence pending |
| US-ENG-04 | The M0 engine gate | engine-platform | M0 | in progress | us-eng-01-bootstrap | Started 21 Dec: `-run=TNWKGateReport` and two passing tests on synthetic captures. Gate scene, configuration matrix and laptop evidence not started. See the handoff, section 10 |
| US-ENG-05 | Input platform layer: DualShock 4, keyboard and mouse, remapping | engine-platform | M1 | in progress | `us-eng-01-bootstrap` | In the early playable since 22 December: it reads the player's own keys, mouse and sticks through this layer. Rebinding takes effect at once and survives a restart; Escape and Options always pause. Editor build on the reference laptop: `TNWK.Input`, `TNWK.Game.PlayerOptions` and `TNWK.Game.OpeningRebind` pass, the last also across two processes. Mouse turn per count is unchanged (0.05° across, 0.04° up and down). The controller is tested with made-up button events only: no real one tried, and no DualShock 4 light, rumble or touchpad (HID) yet |
| US-ENG-06 | Release builds: installer, crash reporting and patches | engine-platform | M5 | not started | | |
| US-NAR-01 | Read-only story-state interface and debug beat picker | narrative-systems | M0 | in progress | us-nar-01-story-state | Merged 21 Dec onto the US-NAR-02 journal core; the snapshot backend is retired and its export is now the parity oracle. Snapshot parity, event order and Mercy preview tests ported |
| US-NAR-02 | World-state core in C++ with golden parity | narrative-systems | M1 | not started | | |
| US-NAR-03 | Save system format 1 | narrative-systems | M1 | in progress | `us-eng-01-bootstrap` | Compiled; save tests pass. The early playable still saves through its own slots, and autosaves are not turned on |
| US-NAR-04 | Mission runtime | narrative-systems | M2 | in progress | `us-eng-01-bootstrap` | Compiled; mission tests pass. No autosave or conduct wiring in the early playable yet |
| US-NAR-05 | Conduct, witnesses and owed acknowledgements | narrative-systems | M2 | in progress | `us-eng-01-bootstrap` | Compiled; conduct tests pass, checked against fixtures from `world-state`. Nothing in play reports conduct yet |
| US-WLD-01 | World Partition, HLOD and predictive streaming | world-streaming | M0 | in progress | us-wld-01-streaming | Merged 21 Dec: 3 km valley proxy, predictive streaming source, probes. HLOD, streaming budgets and laptop evidence pending |
| US-WLD-02 | World State Director and span layers | world-streaming | M1 | not started | | |
| US-WLD-03 | Change policy and the never-in-view guarantee | world-streaming | M1 | in progress | `us-eng-01-bootstrap` | Compiled; world tests pass. Not wired into the early playable |
| US-WLD-04 | State variants and mission sets | world-streaming | M1 | in progress | `us-eng-01-bootstrap` | Compiled; world tests pass. No finished object variants to show |
| US-WLD-05 | Season Controller and baked seasonal foliage | world-streaming | M2 | in progress | `us-eng-01-bootstrap` | Compiled; world tests pass. No seasonal foliage exists to bake |
| US-WLD-06 | Weather Controller and surface accumulation | world-streaming | M1 | in progress | `us-eng-01-bootstrap` | Compiled; world tests pass. Free days in the early playable now use the valley's own weather |
| US-REN-01 | Atmosphere Director and MPC_World | rendering-lighting | M1 | not started | | |
| US-REN-02 | Solar model, light units, exposure and the lamp library | rendering-lighting | M1 | in progress | `us-eng-01-bootstrap` | Compiled; render tests pass, and `TNWK.Game.OpeningNight` still passes. The lamp library is not used by the early playable yet |
| US-REN-03 | Laptop global illumination path and sun-bounce fill | rendering-lighting | M0 | in progress | us-ren-03-laptop-gi | Merged 21 Dec. Worktree harness: 11 render tests passed in editor and package. GI candidate timings on the laptop and the US-ENG-04 comparison pending |
| US-REN-04 | Grading stack and the look-override registry | rendering-lighting | M1 | in progress | `us-eng-01-bootstrap` | Compiled; render tests pass. `LO_Memory1891` waits for its sign-off |
| US-REN-05 | Look-cam conformance and the colour-script report | rendering-lighting | M1 | in progress | `us-eng-01-bootstrap` | Compiled; render tests pass. No look-cam captures compared: there is no finished art to capture |
| US-REN-06 | Flash Governor | rendering-lighting | M3 | not started | | |
| US-ANI-01 | Shared skeletons, retargeting and grip poses | character-animation | M1 | not started | | |
| US-ANI-02 | Interactable data model and authoring tools | character-animation | M1 | not started | | |
| US-ANI-03 | Locomotion and approach: motion matching, motion warping and hand IK | character-animation | M1 | in progress | `us-eng-01-bootstrap` | Compiled; 9 animation tests pass. Every grey-box person in the early playable walks with it. Procedural, not motion matching; no Control Rig, no finished skeleton |
| US-ANI-04 | Active-ragdoll balance layer | character-animation | M1 | not started | | |
| US-ANI-05 | Paired carry, doorway fit and constraint objects | character-animation | M1 | in progress | `us-eng-01-bootstrap` | Compiled; carry tests pass. Not in play: the opening still uses its own table carry. No hinge pins, bar or assist mode |
| US-ANI-06 | Body carry and assisted walking | character-animation | M3 | not started | | |
| US-ANI-07 | Character detail scaling: faces, cloth and update rates | character-animation | M2 | not started | | |
| US-ANI-08 | Small hand work: envelopes, type, cups and tabletop objects | character-animation | M2 | not started | | |
| US-HOR-01 | Horse identity, locomotion and rider sync | horses-wagons | M2 | not started | | |
| US-HOR-02 | Horse behaviour: bond, fear, whistle and riding in formation | horses-wagons | M2 | in progress | `us-eng-01-bootstrap` | Compiled; horse tests pass. In the early playable: whistle, grazing, shying at a predator. Bond is not saved |
| US-HOR-03 | Wagons, teams and seat capacity | horses-wagons | M2 | in progress | `us-eng-01-bootstrap` | Compiled; wagon tests pass. The wagon is moved along the road, not simulated; the early playable still uses its stand-in |
| US-AI-01 | Mercy daily life: schedules and routines on shared interactables | ai-behaviour | M2 | not started | | |
| US-AI-02 | Combat AI, surrender and witnesses | ai-behaviour | M2 | not started | | |
| US-AI-03 | Companions, essential characters and Archie's exclusion | ai-behaviour | M2 | in progress | `us-eng-01-bootstrap` | Compiled; AI tests pass. Not in play. No mounted companions, navigation mesh or escape animation |
| US-AI-04 | Valley wildlife: animals, seasons and reactions | ai-behaviour | M2 | in progress | `us-eng-01-bootstrap` | Compiled; wildlife tests pass. Animals live in the early playable's valley (`TNWK.Game.OpeningLiving`). They ignore trees. Species list waits for the writers |
| US-GPL-01 | Mission scripting toolkit and checkpoints | gameplay-missions | M2 | not started | | |
| US-GPL-02 | Restraint-first combat kit | gameplay-missions | M2 | in progress | `us-eng-01-bootstrap` | Compiled; combat tests pass. Not in play yet |
| US-GPL-03 | Physical allocation: envelopes, the fund and cargo | gameplay-missions | M2 | in progress | `us-eng-01-bootstrap` | Compiled; allocation tests pass. Not in play yet; envelope names and amounts wait for the writers |
| US-GPL-04 | Fire System and fire light for C5_04 | gameplay-missions | M3 | not started | | |
| US-GPL-05 | Rail corridor systems and the payroll crisis | gameplay-missions | M4 | not started | | |
| US-GPL-06 | Craft interactions: the press, typesetting and the letter | gameplay-missions | M4 | not started | | |
| US-GPL-07 | Player character controller and gameplay camera | gameplay-missions | M1 | not started | | |
| US-GPL-08 | Free roam: mission starts, wayfinding, failure and retry | gameplay-missions | M2 | in progress | `us-eng-01-bootstrap` | Compiled; free-roam tests pass. In play: three free days, about 20 things to do, a 1.7 km × 1.5 km grey-box valley |
| US-GPL-09 | Chapter 1 missions: C1_02 to C1_05 | gameplay-missions | M5 | not started | | |
| US-GPL-10 | Chapter 2 missions: C2_01 to C2_05 | gameplay-missions | M5 | not started | | |
| US-GPL-11 | Chapter 3 missions: C3_01 to C3_05 | gameplay-missions | M5 | not started | | |
| US-GPL-12 | Chapter 4 missions: C4_01 to C4_05 | gameplay-missions | M5 | not started | | |
| US-GPL-13 | Chapter 5 missions: C5_01 to C5_05 | gameplay-missions | M5 | not started | | |
| US-GPL-14 | Chapter 6 missions: C6_01 to C6_05 | gameplay-missions | M5 | not started | | |
| US-GPL-15 | Epilogue missions: E01 to E04 | gameplay-missions | M5 | not started | | |
| US-GPL-16 | Companion stories: eight optional arcs | gameplay-missions | M5 | not started | | |
| US-GPL-17 | Free-roam activities: fishing, cards, contests, hunting, deliveries and claims | gameplay-missions | M5 | not started | | |
| US-GPL-18 | First slice missions: P01, P02 and C1_01 | gameplay-missions | M2 | not started | us-eng-01-bootstrap | Grey-box stand-in only, 21 Dec: P01, P02 and C1_01 play from title to ending in the package with TEMP sets and simple interactions. The story itself waits on its dependencies. See the handoff, section 10 |
| US-AUD-01 | Audio engine, voice streaming and soundscape | audio-dialogue | M1 | in progress | `us-eng-01-bootstrap` | Compiled; outdoor sound by place, hour, season and weather is in play, made in code. No Wwise, thunder, rooms or occlusion |
| US-AUD-02 | Line database, screenplay import and localisation | audio-dialogue | M1 | not started | | |
| US-AUD-03 | Conversation director: priority, interruption and resumption | audio-dialogue | M1 | not started | | |
| US-AUD-04 | Concurrent, riding and working conversations, and barks | audio-dialogue | M2 | in progress | `us-eng-01-bootstrap` | Compiled; dialogue tests pass. Barks are wired for free days. No bridge lines or free-roam riding talk are written |
| US-AUD-05 | Score and music director | audio-dialogue | M2 | in progress | `us-eng-01-bootstrap` | Compiled; music made in code is in play, with its own volume. Nobody has judged it by ear |
| US-CIN-01 | Real-time story scenes on live world state | cinematics | M1 | not started | | |
| US-CIN-02 | Seamless handoffs between play and scene | cinematics | M1 | not started | | |
| US-CIN-03 | Playable scenes, variant performances and camera language | cinematics | M3 | not started | | |
| US-UI-01 | Prompts and input-device symbols | ui-ux | M1 | in progress | `us-eng-01-bootstrap` | In the early playable since 22 December: prompts and the controls page show the bound key or button for the device last used, and holds follow the player's hold time and one-press choice. One prompt at a time so far. `TNWK.UI.Prompts` and `TNWK.Game.OpeningRebind` pass. No outlines, `FT_UI_Prompts` map or performance figures yet |
| US-UI-02 | Subtitles, captions and dialogue choices | ui-ux | M1 | not started | | |
| US-UI-03 | Paper interfaces: journals, fund book, slate, documents and map | ui-ux | M2 | in progress | `us-eng-01-bootstrap` | Compiled; interface tests pass. Map, notebook, fund book and papers open in play, by the real keys. No read-aloud or finished fonts |
| US-UI-04 | Cover screens: chapter cards, fades and the continuous-sequence warning | ui-ux | M1 | not started | | |
| US-UI-05 | Front end, settings, accessibility and remapping | ui-ux | M2 | in progress | `us-eng-01-bootstrap` | In the early playable since 22 December: the settings screen and remapping page replace the first ones, from the title and the pause menu; saved choices carry over once. Rows with nothing behind them are left out (preset, motion blur, rumble, light bar, outlines and five more). `TNWK.UI.Settings`, `TNWK.Game.OpeningKeys` and `TNWK.Game.OpeningScreens` pass; screens looked at in 1280 × 720 and 1920 × 1080 at 100% and 150% text. No title map, load screen or first-run flow |
| US-TLS-01 | World-state import and editor validation | tools-pipeline | M1 | not started | | |
| US-TLS-02 | CI, packaged builds, nightly laptop runs and content lint | tools-pipeline | M0 | in progress | us-tls-02-pipeline | Merged 21 Dec: build graph, lint commandlets, shader-cache tools; portable tests pass. CI host, nightly runs and packaged evidence pending |
| US-QA-01 | Performance automation on the reference laptop | qa-performance | M0 | in progress | us-qa-01-laptop-performance | Merged 21 Dec: PresentMon and pacing analyzers; 12 tests pass. Real packaged captures on the laptop pending |
| US-QA-02 | Beat × outcome sweep | qa-performance | M1 | not started | | |
| US-QA-03 | Photosensitivity and accessibility certification | qa-performance | M3 | not started | | |
| US-QA-04 | Playtest programme | qa-performance | M1 | not started | | |
| US-QA-05 | Full-campaign regression and release sign-off | qa-performance | M5 | not started | | |
