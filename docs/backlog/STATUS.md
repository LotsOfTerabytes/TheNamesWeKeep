# Story status

Owned by the `producer`. Each department updates its own rows. States: not started, ready, in progress, in review, accepted. Evidence names the packaged build, the machine and the numbers.

## M0 prerequisite preflight 10 December 2026

The technical-director and qa-performance have approved the Definition of Ready for **US-ENG-01 alone**. Its implementation is **in progress** on `us-eng-01-bootstrap`; other stories retain their recorded states. No acceptance criterion has been signed off, and no packaged-build performance budget has been measured. See the [M0 prerequisite review](../M0_PREREQUISITES.md) for the installed versions, sources and remaining checks.

- Local Git and LFS are configured on `us-eng-01-bootstrap`; Unreal ignore rules and binary-asset attributes were checked. No commits, staged changes or remotes were created.
- Visual Studio 2022 Community 17.14.46, MSVC 14.44.35230, the .NET Framework 4.6.2 targeting pack, and all five Visual Studio game development components are installed. Unreal Turnkey verified Windows SDK 10.0.26100.0. A standalone UE 5.8.4 Win64 Development Editor module compiled and linked successfully. See `Saved/Prerequisites/ue-5.8.4-toolchain.log`.
- Portable PresentMon 2.6.1 was installed and its release hash, Intel signature and CLI launch checked. Its non-elevated capture preflight failed with trace access denied; the capture runner needs elevation. No usable performance capture was taken. The signed Intel graphics driver is 32.0.101.7077; its Unreal performance is unqualified.
- World-state baseline checks passed: 58 tests, zero failures, and content validation passed. Local raw inventory is in `Saved/Prerequisites/m0-inventory-2026-12-10.json` (ignored by Git).
- UE 5.8.4 (changelist 58902052) is installed and matches the M0 pin in `HANDOFF.md`. The separate UE 5.9.0 installation has its own directory. The earlier legacy Launcher installation can be skipped.
- Local tools verify all 18 module boundaries and the Launcher engine pin. These are implementation checks, not acceptance sign-off; packaged-build and harness evidence and the other acceptance criteria remain pending.
- CI server, build agents, remote and artifact storage, the High reference PC, distribution/input path and plugin choices remain open for their dependent stories. Git with LFS and the current reference laptop are settled; these later choices do not block US-ENG-01's approved bootstrap work.

## US-NAR-01 implementation checkpoint 13 December 2026

US-NAR-01 remains **in progress** on `us-nar-01-story-state`; zero acceptance criteria are signed off. The packaged Development snapshot backend previously passed the event sweep across 42 P01–C4_04 beat states in both directions, selector parity and yard-fixture checks. Node reference validation passes all 68 tests. The earlier packaged baseline measured 126.010 ms catalog load (121.685 ms file read/decode, 4.325 ms indexing), 0.523 ms initial selection and 5,749,280 bytes owned catalog/index memory. A separate Development capture measured 1,000 mixed queries at p50 0.1651 ms, p95 0.2501 ms and max 0.2981 ms. These are diagnostic runs, not the plugged-in, 15-minute reference-laptop QA sign-off; the load and p95 query figures miss the story budgets of 30 ms and 0.2 ms.

The active change replaces the retained TCHAR catalog with a UTF-8 byte buffer and byte spans, avoiding a full UTF-16 copy. It now compiles in the focused M0 target after the reflected `FTNWKCloseViewFraming` name collision was resolved on the bootstrap side. The latest Development `TheNamesWeKeepM0` harness booted `L_MercyYardPreview` with no input-binding ensure and recorded 3.036 ms catalog load (0.971 ms read/decode, 2.066 ms indexing), 0.366 ms initial selection and 2,878,152 bytes owned catalog/index memory. All four Unreal story tests passed (exit code 0): `TNWK.Story.Events.Order`, `TNWK.Story.Stub.Parity`, `TNWK.Story.Stub.QueryTiming` and `TNWK.Story.Stub.YardFixture`; the 1,000-query diagnostic reported p50 0.037600 ms, p95 0.040700 ms and max 0.060800 ms. The separate `TNWK.Game.MercyPreview` test logged the P01 → C4_04 → P01 picker sequence and its authored object variants. A Shipping target also compiled successfully; raw-string scans found neither `tnwk.Story` nor `FSnapshotStoryBackend` in the binary. The first loose-file packaged smoke measured 264.175 ms cold catalog load, so the Development export is now staged as UFS in the cooked container; the replacement packaged run measured 3.458 ms total load (1.114 ms read/decode, 2.344 ms indexing), 0.740 ms selection and 2,877,984 bytes owned catalog/index memory, then booted P01 cleanly. These are NullRHI diagnostics, not plugged-in reference-laptop QA evidence; no acceptance criterion is signed off. The map starts in P01 and exposes the existing Tab/F1/F2 picker for P01/C4_04, with WASD and mouse movement. The expected missing `DA_SpanLayerCatalogue` warning remains until US-WLD-02 lands.

## Stories

| ID | Title | Department | Milestone | State | Branch | Evidence |
|---|---|---|---|---|---|---|
| US-ENG-01 | Project bootstrap and module architecture | engine-platform | M0 | in progress | us-eng-01-bootstrap | |
| US-ENG-02 | Scalability presets and the first-launch benchmark | engine-platform | M0 | not started | | |
| US-ENG-03 | Locked 30 fps on the laptop: pacing, upscaling, power and shader precache | engine-platform | M0 | not started | | |
| US-ENG-04 | The M0 engine gate | engine-platform | M0 | not started | | |
| US-ENG-05 | Input platform layer: DualShock 4, keyboard and mouse, remapping | engine-platform | M1 | not started | | |
| US-ENG-06 | Release builds: installer, crash reporting and patches | engine-platform | M5 | not started | | |
| US-NAR-01 | Read-only story-state interface and debug beat picker | narrative-systems | M0 | in progress | us-nar-01-story-state | M0 harness + TNWK.Game.MercyPreview pass; 3.036 ms load / 2,878,152 bytes; QA acceptance pending |
| US-NAR-02 | World-state core in C++ with golden parity | narrative-systems | M1 | not started | | |
| US-NAR-03 | Save system format 1 | narrative-systems | M1 | not started | | |
| US-NAR-04 | Mission runtime | narrative-systems | M2 | not started | | |
| US-NAR-05 | Conduct, witnesses and owed acknowledgements | narrative-systems | M2 | not started | | |
| US-WLD-01 | World Partition, HLOD and predictive streaming | world-streaming | M0 | not started | | |
| US-WLD-02 | World State Director and span layers | world-streaming | M1 | not started | | |
| US-WLD-03 | Change policy and the never-in-view guarantee | world-streaming | M1 | not started | | |
| US-WLD-04 | State variants and mission sets | world-streaming | M1 | not started | | |
| US-WLD-05 | Season Controller and baked seasonal foliage | world-streaming | M2 | not started | | |
| US-WLD-06 | Weather Controller and surface accumulation | world-streaming | M1 | not started | | |
| US-REN-01 | Atmosphere Director and MPC_World | rendering-lighting | M1 | not started | | |
| US-REN-02 | Solar model, light units, exposure and the lamp library | rendering-lighting | M1 | not started | | |
| US-REN-03 | Laptop global illumination path and sun-bounce fill | rendering-lighting | M0 | not started | | |
| US-REN-04 | Grading stack and the look-override registry | rendering-lighting | M1 | not started | | |
| US-REN-05 | Look-cam conformance and the colour-script report | rendering-lighting | M1 | not started | | |
| US-REN-06 | Flash Governor | rendering-lighting | M3 | not started | | |
| US-ANI-01 | Shared skeletons, retargeting and grip poses | character-animation | M1 | not started | | |
| US-ANI-02 | Interactable data model and authoring tools | character-animation | M1 | not started | | |
| US-ANI-03 | Locomotion and approach: motion matching, motion warping and hand IK | character-animation | M1 | not started | | |
| US-ANI-04 | Active-ragdoll balance layer | character-animation | M1 | not started | | |
| US-ANI-05 | Paired carry, doorway fit and constraint objects | character-animation | M1 | not started | | |
| US-ANI-06 | Body carry and assisted walking | character-animation | M3 | not started | | |
| US-ANI-07 | Character detail scaling: faces, cloth and update rates | character-animation | M2 | not started | | |
| US-ANI-08 | Small hand work: envelopes, type, cups and tabletop objects | character-animation | M2 | not started | | |
| US-HOR-01 | Horse identity, locomotion and rider sync | horses-wagons | M2 | not started | | |
| US-HOR-02 | Horse behaviour: bond, fear, whistle and riding in formation | horses-wagons | M2 | not started | | |
| US-HOR-03 | Wagons, teams and seat capacity | horses-wagons | M2 | not started | | |
| US-AI-01 | Mercy daily life: schedules and routines on shared interactables | ai-behaviour | M2 | not started | | |
| US-AI-02 | Combat AI, surrender and witnesses | ai-behaviour | M2 | not started | | |
| US-AI-03 | Companions, essential characters and Archie's exclusion | ai-behaviour | M2 | not started | | |
| US-AI-04 | Valley wildlife: animals, seasons and reactions | ai-behaviour | M2 | not started | | |
| US-GPL-01 | Mission scripting toolkit and checkpoints | gameplay-missions | M2 | not started | | |
| US-GPL-02 | Restraint-first combat kit | gameplay-missions | M2 | not started | | |
| US-GPL-03 | Physical allocation: envelopes, the fund and cargo | gameplay-missions | M2 | not started | | |
| US-GPL-04 | Fire System and fire light for C5_04 | gameplay-missions | M3 | not started | | |
| US-GPL-05 | Rail corridor systems and the payroll crisis | gameplay-missions | M4 | not started | | |
| US-GPL-06 | Craft interactions: the press, typesetting and the letter | gameplay-missions | M4 | not started | | |
| US-GPL-07 | Player character controller and gameplay camera | gameplay-missions | M1 | not started | | |
| US-GPL-08 | Free roam: mission starts, wayfinding, failure and retry | gameplay-missions | M2 | not started | | |
| US-GPL-09 | Chapter 1 missions: C1_02 to C1_05 | gameplay-missions | M5 | not started | | |
| US-GPL-10 | Chapter 2 missions: C2_01 to C2_05 | gameplay-missions | M5 | not started | | |
| US-GPL-11 | Chapter 3 missions: C3_01 to C3_05 | gameplay-missions | M5 | not started | | |
| US-GPL-12 | Chapter 4 missions: C4_01 to C4_05 | gameplay-missions | M5 | not started | | |
| US-GPL-13 | Chapter 5 missions: C5_01 to C5_05 | gameplay-missions | M5 | not started | | |
| US-GPL-14 | Chapter 6 missions: C6_01 to C6_05 | gameplay-missions | M5 | not started | | |
| US-GPL-15 | Epilogue missions: E01 to E04 | gameplay-missions | M5 | not started | | |
| US-GPL-16 | Companion stories: eight optional arcs | gameplay-missions | M5 | not started | | |
| US-GPL-17 | Free-roam activities: fishing, cards, contests, hunting, deliveries and claims | gameplay-missions | M5 | not started | | |
| US-GPL-18 | First slice missions: P01, P02 and C1_01 | gameplay-missions | M2 | not started | | |
| US-AUD-01 | Audio engine, voice streaming and soundscape | audio-dialogue | M1 | not started | | |
| US-AUD-02 | Line database, screenplay import and localisation | audio-dialogue | M1 | not started | | |
| US-AUD-03 | Conversation director: priority, interruption and resumption | audio-dialogue | M1 | not started | | |
| US-AUD-04 | Concurrent, riding and working conversations, and barks | audio-dialogue | M2 | not started | | |
| US-AUD-05 | Score and music director | audio-dialogue | M2 | not started | | |
| US-CIN-01 | Real-time story scenes on live world state | cinematics | M1 | not started | | |
| US-CIN-02 | Seamless handoffs between play and scene | cinematics | M1 | not started | | |
| US-CIN-03 | Playable scenes, variant performances and camera language | cinematics | M3 | not started | | |
| US-UI-01 | Prompts and input-device symbols | ui-ux | M1 | not started | | |
| US-UI-02 | Subtitles, captions and dialogue choices | ui-ux | M1 | not started | | |
| US-UI-03 | Paper interfaces: journals, fund book, slate, documents and map | ui-ux | M2 | not started | | |
| US-UI-04 | Cover screens: chapter cards, fades and the continuous-sequence warning | ui-ux | M1 | not started | | |
| US-UI-05 | Front end, settings, accessibility and remapping | ui-ux | M2 | not started | | |
| US-TLS-01 | World-state import and editor validation | tools-pipeline | M1 | not started | | |
| US-TLS-02 | CI, packaged builds, nightly laptop runs and content lint | tools-pipeline | M0 | not started | | |
| US-QA-01 | Performance automation on the reference laptop | qa-performance | M0 | not started | | |
| US-QA-02 | Beat × outcome sweep | qa-performance | M1 | not started | | |
| US-QA-03 | Photosensitivity and accessibility certification | qa-performance | M3 | not started | | |
| US-QA-04 | Playtest programme | qa-performance | M1 | not started | | |
| US-QA-05 | Full-campaign regression and release sign-off | qa-performance | M5 | not started | | |
