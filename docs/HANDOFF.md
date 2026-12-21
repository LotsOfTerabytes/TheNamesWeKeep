# Handoff: from design to core code

**Project:** *The Names We Keep* (working title; an unofficial fan concept, not affiliated with or endorsed by Rockstar Games)
**Date:** 10 December 2026
**From:** the design and planning sessions that produced every document in this folder
**To:** the team, human or AI, that builds the game's core code, starting at milestone M0
**Read this first, then:** `AGENTS.md`, `CLAUDE.md`, `docs/backlog/README.md`

---

## 1. What you are building

A single-player Western narrative game set from spring 1903 to July 1904, with a playable epilogue in 1910. The player is Amos Rook, an outlaw who helped trap people inside a burning bunkhouse in 1891, then Nell Duarte, the girl he carried out of it. An outlaw crew buys an abandoned company settlement, Mercy, and tries to become a community; the railway company comes to take it back. The story is fixed in its facts and open in its material outcomes: who keeps their home, what is returned, who trusts whom.

Most of the game is people doing things with their hands: carrying a table through a doorway, lifting hinge pins, lifting a bar, carrying people out of a fire, folding a cloth. The code exists to make those moments, a living valley that changes with the story, and the memory of every choice the player makes.

## 2. Fixed decisions (do not reopen without the owner)

| Area | Decision | Where |
|---|---|---|
| Engine | Unreal Engine 5.8.x, locked to patch releases; systems in C++ with data assets, Blueprint only as thin glue | D-CH-01, `CLAUDE.md` item 1 |
| Platform | Windows 10 and 11, 64-bit, DirectX 12, PC only, no consoles | D-CH-17 |
| Minimum machine | The owner's Dell Latitude 5540: Core i7-1370P, Intel Iris Xe integrated graphics, 32 GB shared memory, 1080p 60 Hz screen, NVMe SSD | D-CH-17 |
| Frame rate | 30 fps locked with even pacing on that laptop, 1080p output from 720p internal with XeSS (TSR fallback), measured plugged in after 15 minutes | `CLAUDE.md` item 3 |
| World | One valley about 4 km × 3 km on World Partition, HLOD beyond; county seat, courthouse and jail, mail-stop interior and the 1891 memory are contained maps | `CLAUDE.md` item 4 |
| Clock | One game day is 48 real minutes; missions can lock or script it | `CLAUDE.md` item 5 |
| Input | Designed around a PS4 DualShock 4, with full keyboard and mouse support | D-CH-18 |
| Physical animation | An in-house active-ragdoll layer; Euphoria is not used | D-CH-02 |
| Story state | One append-only journal; facts computed from completed missions; the Node build in `world-state/` is the rule of record | D-WS-01 to D-WS-03 (proposed, built and tested) |

**Proposed, not yet decided:** the M0 engine gate (if no Unreal GI path holds 30 fps on the laptop, the engine choice goes back to the owner, with Unity 6 prepared), Wwise as audio middleware (D-CH-06, FMOD fallback), the MetaHuman facial rig on original heads (D-CH-12).

## 3. What exists today

| Thing | State |
|---|---|
| Story, art direction, map, interface spec, dialogue draft | Written; see the document map in `AGENTS.md` |
| World streaming, lighting and performance architecture | `docs/WORLD_STREAMING_ARCHITECTURE.md` v2: layers, Atmosphere Director, weather, seasons, Fire System, Flash Governor, every budget |
| Character, animation, interaction and input requirements | `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`: RIG, CLO, CAP, INT, INP, PHY, DLG, CIN, HRS requirements and the P01 prototype tests T1 to T10 |
| World-state reference build | `world-state/`: schemas, records for all 36 required and 16 companion missions, a plain-Node implementation, tests, three full test playthroughs and golden saves. Run `node --test "world-state/test/*.test.js"` and `node world-state/tools/validate.js` |
| Agent team | `.claude/agents/`: `producer`, `technical-director` and 13 department agents |
| Code backlog | `docs/backlog/`: contracts, milestones M0 to M5, the story template, and 76 user stories. `docs/MISSION_BUILD_SHEETS.md` shows what each mission needs. Render and validate with `node tools/render-backlog.js` |
| Game code, Unreal project, CI | **None yet.** That is your job, starting with US-ENG-01 |

## 4. How the work is organised

- **Departments and agents.** Thirteen code departments, each with one agent, one story prefix (`US-ENG`, `US-NAR`, `US-WLD`, `US-REN`, `US-ANI`, `US-HOR`, `US-AI`, `US-GPL`, `US-AUD`, `US-CIN`, `US-UI`, `US-TLS`, `US-QA`) and one story file in `docs/backlog/stories/`. The producer owns the story map; the technical director owns the contracts between departments.
- **Contracts.** Departments use each other only through the contracts table in `docs/backlog/README.md`: `IStoryState`, the mission runtime API, the preset and platform subsystems, the Cover API, the layer and variant resolver, `MPC_World`, interactable data, the conversation director API, the mission scripting API and the scene API.
- **Ready and done.** A story starts only when it meets the Definition of Ready; it is done only when `qa-performance` signs off every acceptance criterion with evidence from a packaged build on the reference laptop.
- **Headroom.** Every story lands at or under 85% of its budget, builds for twice today's content (ten times for text), names what can be added later, and carries a high estimate; 20% of each milestone stays unallocated.

## 5. Where to start: the M0 critical path

M0's exit criterion: the engine-gate benchmark scene holds the Laptop budget on the reference laptop with at least one GI path, or the engine choice goes back to the owner.

| Order | Story | Department | Can run alongside |
|---|---|---|---|
| 1 | US-ENG-01 Project bootstrap and module architecture | engine-platform | Nothing; everything depends on it |
| 2 | US-TLS-02 CI, packaged builds, nightly laptop runs and content lint | tools-pipeline | 3, 4, 5 |
| 3 | US-NAR-01 Read-only story-state interface and debug beat picker | narrative-systems | 2, 4, 5 |
| 4 | US-WLD-01 World Partition, HLOD and predictive streaming | world-streaming | 2, 3, 5 |
| 5 | US-ENG-02 Scalability presets and the first-launch benchmark | engine-platform | 2, 3, 4 |
| 6 | US-ENG-03 Locked 30 fps on the laptop | engine-platform | 7 |
| 7 | US-REN-03 Laptop global illumination path and sun-bounce fill | rendering-lighting | 6, 8 |
| 8 | US-QA-01 Performance automation on the reference laptop | qa-performance | 7 |
| 9 | US-ENG-04 The M0 engine gate | engine-platform | Nothing; it closes M0 |

After M0, M1 builds two things side by side: Mercy's yard switching between P01 and C4_04 (world, rendering, narrative, UI cover screens) and the P01 interaction prototype (animation, audio, cinematics, UI prompts and subtitles). The story map in `docs/backlog/README.md` has every dependency.

## 6. What the owner must provide before or during M0

1. **Source control:** decided 10 December 2026: **Git**, with large-file storage for binary assets.
2. **The reference laptop:** decided 10 December 2026: its spec is the baseline for every budget and nightly run for now. Whether to buy a second unit for nightly runs is still open. Budgets measured on other machines do not count.
3. **Toolchain:** engine installed 10 December 2026: **UE 5.8.4** (changelist 58902052) at `C:\Users\jesse.russell\Epic Games\UE_5.8`. Set `TheNamesWeKeep.uproject`'s `EngineAssociation` to `5.8` and build only against this install. UE 5.9.0 is also installed at `C:\Users\jesse.russell\Epic Games\UE_5.9`; do not use it, because moving off 5.8.x is the owner's decision (raise it only if the M0 engine gate fails on 5.8).
   - **Compiler, pinned 10 December 2026** from UE 5.8.4's own `Engine/Config/Windows/Windows_SDK.json`:
     - **Visual Studio 2022 17.14**, with the **MSVC 14.44 compiler at build 14.44.35211 or later**.
     - **Windows SDK 10.0.26100.0.**

     The engine bans compiler builds 14.44.0 to 14.44.35210 for a template compile error. Unreal checks the build number in `cl.exe`'s product version, not the toolset folder's name; the 17.14 folder stays `14.44.35207` through later updates. The SDK is the one installed on the reference laptop. UE 5.8.4 accepts 10.0.19041 and later, and Epic's own default is 10.0.22621.

     Required Visual Studio components:
     - the C++ desktop and game workloads;
     - the .NET 4.6.2 targeting pack;
     - the Unreal IDE and debugger components.

     Visual Studio 2026 (MSVC 14.50.35723 or later) is the only other toolset 5.8.4 prefers. It is not used here, so every machine and CI agent builds with the same compiler.
   - **Reference laptop, checked 10 December 2026: meets the pin.** It has Visual Studio 2022 17.14.19, `cl.exe` product version 14.44.35219 in folder `14.44.35207`, and SDK 10.0.26100.0. M0 needs no Visual Studio update.
   - **Intel graphics driver, pinned 10 December 2026:**
     - **Measurement driver: 32.0.101.7077.** This is what the reference laptop runs now. Every budget, look cam and nightly run is measured on it. Changing it is a deliberate re-baseline: qa-performance runs the nightly set before and after, and records both.
     - **Minimum for players: 32.0.101.5989.** UE 5.8.4 denies older drivers on D3D12 for Iris Xe and other Gen 11 and newer graphics, and the driver check (US-ENG) warns below it.
     - **Re-baseline candidate: 32.0.101.8509** (February 2026), the version 5.8.4 suggests in `Engine/Config/BaseHardware.ini`. It is not verified for this Dell's Iris Xe. Intel and Dell may ship integrated-graphics drivers on a separate branch. engine-platform tries it in M0 and adopts it only if the nightly set holds or improves.
4. **Distribution:** Steam or not. It decides whether the DualShock 4 is read through Steam Input or a project HID layer (INP-06).
5. **Licences:** Wwise (if D-CH-06 is accepted), XeSS plugin 3.1 terms, and a photosensitivity analyser (Harding FPA or PEAT) before M3.
6. **Answers to the open questions** in `AGENTS.md` and in each story's "Risks and open questions", especially the weakest supported laptop and whether a named horse can die in free roam.

## 7. Rules that must never break

1. Story facts never change with player choices; only outcomes do. No call and no save field can set a fact (D-WS-02).
2. No meters: restitution, readiness, evidence, trust and bond never appear as bars, numbers or colours. Mercy's slate shows practical counts only.
3. Original work only: never copy Rockstar's or any game's assets, HUD, fonts, wordmark, map geometry, animation or cinematics.
4. Laptop first: every budget is set on the reference laptop; presets change quality, never the look; nothing depends on Nanite, virtual shadow maps, MegaLights or full Lumen.
5. Nothing changes in view: layers and variants change under cover or out of sight (D-WS-04); layers are derived and never saved.
6. One lighting system: only the Atmosphere Director sets sun, sky, fog, exposure and grade; only the Fire System makes ember-range light; the only look override is `LO_Memory1891`.
7. Restraint around death: authored, short, no slow motion, no burning people, no gallows (D-CH-13).
8. Accessibility: no button-mashing, holds adjustable and available as toggles, no timed choices in C2_05, C6_01 or C6_05, subtitles on by default, no interface text below 20 px at 1080p on the laptop at 60 cm.
9. Essential characters survive by authored escape (D-CH-14); Archie never enters a combat space (D-CH-15).
10. `TEMP_` assets never ship (D-CH-16).

## 8. Working agreements

- **Repository layout:** keep this folder's documents where they are and add the Unreal project beside them (US-ENG-01 names it `TheNamesWeKeep.uproject`, with modules `TNWKCore`, `TNWKPlatform`, `TNWKInput`, `TNWKStory`, `TNWKWorld`, `TNWKRender`, `TNWKAnimation`, `TNWKHorses`, `TNWKAI`, `TNWKMissions` and the rest listed in that story).
- **One story, one branch.** Name branches after the story (`us-eng-01-bootstrap`); two departments never edit the same files at once.
- **Status.** Track every story's state (not started, ready, in progress, in review, accepted) in `docs/backlog/STATUS.md`. Only the producer changes the story map; departments change their own story files and status rows.
- **Documents stay true.** When code changes what a design document says, update the source document and rebuild its page with its script (`CLAUDE.md`, rendered pages). Never edit a rendered `.html` by hand.
- **Parity.** Anything the world state answers must match the Node build in `world-state/` on the golden saves and the three playthroughs; the Node build changes first, with its tests.
- **Publishing.** Artifacts are published only when the owner asks.
- **Escalation.** Engine, platform, scope and story questions go to the owner as written questions; no agent decides them.

## 9. How to report back

At the end of each working session, the team reports in `docs/backlog/STATUS.md` and in one short note to the owner: stories moved, acceptance criteria signed off with the evidence (build, laptop, numbers), budgets measured, new risks, and questions that need the owner.

## 10. Current implementation checkpoint — 13 December 2026

- US-NAR-01 is in progress on `us-nar-01-story-state`; no criterion has QA sign-off. Its prior packaged Development event sweep covered 42 P01–C4_04 beat states forward and backward, and snapshot parity and the Mercy fixture passed. The Node reference suite passes 68 tests and content validation.
- Prior diagnostic baseline: snapshot load 126.010 ms (121.685 ms read/decode and 4.325 ms index), first selection 0.523 ms, retained catalog/index 5,749,280 bytes. A separate Development query capture measured 1,000 mixed reads at p50 0.1651 ms, p95 0.2501 ms and max 0.2981 ms. The 30 ms load and 0.2 ms worst-case-frame targets were not met; these diagnostics are not qualifying laptop evidence.
- The UTF-8 byte-buffer and byte-span index optimization now compiles in the focused `TheNamesWeKeepM0` UE 5.8.4 target. The latest Development NullRHI run booted `L_MercyYardPreview` without the prior input-binding ensure and measured 3.036 ms catalog load (0.971 ms read/decode, 2.066 ms indexing), 0.366 ms first selection and 2,878,152 bytes owned catalog/index memory. All four Unreal story tests passed with exit code 0 (`TNWK.Story.Events.Order`, `TNWK.Story.Stub.Parity`, `TNWK.Story.Stub.QueryTiming`, `TNWK.Story.Stub.YardFixture`); the 1,000-query diagnostic reported p50 0.037600 ms, p95 0.040700 ms and max 0.060800 ms. The separate `TNWK.Game.MercyPreview` test passed and logged the P01 → C4_04 → P01 story-picker sequence and variants. A Shipping target also compiled successfully; raw-string scans found neither `tnwk.Story` nor `FSnapshotStoryBackend` in its binary. The first loose-file packaged smoke measured 264.175 ms cold catalog load, so the Development export is now staged as UFS in the cooked container; the replacement packaged run measured 3.458 ms total load (1.114 ms read/decode, 2.344 ms indexing), 0.740 ms selection and 2,877,984 bytes owned catalog/index memory, then booted P01 cleanly. The M0 map starts at P01 and exposes Tab/F1/F2 story selection for P01/C4_04 plus WASD/mouse movement. The `DA_SpanLayerCatalogue` warning is expected until US-WLD-02 provides the asset. These are harness/packaged NullRHI diagnostics, not plugged-in reference-laptop QA evidence.
- The packaged M0 smoke artifact is under `Saved/M0/PackagedUFS/Windows/TheNamesWeKeepM0/`; launch the top-level `Saved/M0/PackagedUFS/Windows/TheNamesWeKeepM0.exe` with `/Game/World/Debug/L_MercyYardPreview` to open the greybox yard. `Saved/M0` remains local evidence and is not a published release artifact.
- Next: run the staged package through the reference-laptop plugged-in warm-up, capture load, memory, queries and picker switching, and have qa-performance review the evidence. No criteria are accepted until that evidence is recorded.
