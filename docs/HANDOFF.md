# Handoff: from design to core code

**Project:** *The Names We Keep* (working title; an unofficial fan concept, not affiliated with or endorsed by Rockstar Games)
**Date:** 10 December 2026
**Latest implementation checkpoint:** 11 December 2026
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
| Game code and Unreal project | `TheNamesWeKeep.uproject`, Win64 targets, default configuration, 18 C++ modules and initial US-ENG-01 checks exist. The shared checkout also contains work from other departments. Use the status board for each story's review state. |
| CI and laptop acceptance | US-ENG-01 is in review after local build and packaged smoke verification. CI integration and the warmed-up laptop evidence for QA acceptance are pending. |

**Current bootstrap handoff (10 December 2026).** A clean UE 5.8.4 editor build ran 102 compile and link actions in an isolated copy. It included the full Core, Platform, Editor and Tests bootstrap modules and the 14 other module entry points. The module checker passes six tests. The engine patch check accepted the installed build identity and rejected an unregistered change in a synthetic source checkout. The original `Content/Maps/L_Bootstrap.umap` was generated with zero warnings and errors. Blueprint lint, `TNWK.Editor.BlueprintGlue` and `TNWK.Platform.SubsystemDefaults` passed locally with NullRHI.

The isolated Development Win64 package built in 294.46 seconds. The packaged smoke test selected DX12 and `PCD3D_SM5` by default on the Iris Xe driver 32.0.101.7077, loaded `L_Bootstrap` and passed `TNWK.Platform.SubsystemDefaults`. The shared default is now DX12 with SM5 for bootstrap. Earlier device logs show why SM6 alone fails on this driver: the selected adapter lacks the 64-bit atomic support Unreal requires. The High preset's shader path remains separate work.

The shared checkout contains other departments' work. Package evidence covers the isolated bootstrap inputs only. See `Saved/M0/bootstrap-isolated-source.json` for inputs, `Saved/M0/US-ENG-01-isolated-package.log` for packaging and `Saved/M0/US-ENG-01-packaged-dx12-verified.log` for startup. The smoke ran offscreen on battery. The latest power check on 11 December showed mains power at 100% charge. PresentMon 2.6.1 needs an elevated capture on this laptop. The 15-minute warm-up and qualifying M0 measurements have yet to run. See [story status](backlog/STATUS.md).

**M0 implementation handoff.** US-ENG-01 is in review. Technical and QA readiness checks cleared US-TLS-02 and US-ENG-02 for implementation against the reviewed bootstrap. The tools and engine agents hit their usage limit before saving story implementation. The technical director's US-NAR-01 and US-WLD-01 readiness review stopped at the same limit. Resume that review and get the QA readiness check before starting either story. No acceptance criteria have QA sign-off.

| Worktree branch | Resume here |
|---|---|
| `us-tls-02-pipeline` | Implement provider-neutral BuildGraph packaging, content lint and nightly entry points. The CI provider and runner access remain open. |
| `us-eng-02-presets` | Implement first-launch preset selection, look invariance, settings and the battery offer. The weaker laptop floor and High test machine are still open. |
| `us-nar-01-story-state` | Finish technical and QA readiness reviews. Build the Node beat export and its tests before the Unreal reader and debug picker. |
| `us-wld-01-streaming` | Finish technical and QA readiness reviews. Build the partitioned proxy valley, HLOD and predictive sources through the preset contract. |

All four attached worktrees are under `C:\Users\jesse.russell\.codex\worktrees\<branch>\RedDeadGame`. Each carries the same seven uncommitted bootstrap updates on top of `1cbfc26`, including `L_Bootstrap.umap`. There were no story-specific file changes in those worktrees at this checkpoint. Keep each story in its own checkout and leave the concurrent work in the shared checkout intact. Review these four stories before moving on to pacing and upscaling, the GI comparison and performance automation. US-ENG-04 closes M0 with a packaged engine-gate report after the laptop's 15-minute warm-up on mains power.

### Status on 11 December 2026, 8 am (design and build session)

**Done and checked.**
- Backlog: 76 stories in milestones M0 to M5 (`docs/backlog/`), validated by `node tools/render-backlog.js` (about 476 engineer-weeks likely). M5 covers every remaining mission and a release build. US-GPL-18 builds the M2 slice (P01, P02, C1_01), US-GPL-17 free-roam activities and US-AI-04 wildlife. Contracts now cover the free-roam reads, `abandonMission`, `Value`, `PendingAcks` and `Knows`, the player pawn and camera, and the AI behaviour API. The audio frame budget is rebalanced to 1.0 ms.
- Architecture: span bounds use beat positions `M` (running) and `M+` (complete), and the catalogue matches `objects.json` (`docs/WORLD_STREAMING_ARCHITECTURE.md` §2).
- World-state content 0.1.2: companion missions can be abandoned; the C4_05 and C5_04 freezes; the rationing slate, the track plan and the left-behind piles; and the table and cup at Lark Siding when Mercy is lost. 63 tests pass. C5_03 moved to the Riggs Station freight shed.
- Reference tools: `tools/layer-golden.js` (golden layer table; exclusivity and parity pass), `world-state/tools/make-synthetic.js` (10x content, validated), `tools/import-screenplay.js` (433 lines, 36 scenes, 11 choices, 22 variants), `tools/build-mission-sheets.js` (`docs/MISSION_BUILD_SHEETS.md`, no gaps).
- Reviews and procedures: `docs/backlog/REVIEW_READY_M1_M2.md` (9 ready, 35 ready with fixes, 4 not ready, 15 proposed decisions; its fixes were mostly applied before a usage limit stopped the agent) and `docs/qa/P01_TEST_PROCEDURES.md` (capture protocol, T1 to T10, M1 sign-off).
- Toolchain pinned (section 6 item 3). GitHub remote: https://github.com/LotsOfTerabytes/TheNamesWeKeep, with one snapshot commit (`1cbfc26`) on `main`.

**Written but not compiled or run (M1 code from department agents).** Each lives in its own folder. Nothing below has been built with UnrealBuildTool. A usage limit, and then the stopped 3 am session, interrupted most of them, so expect unfinished files and compile errors:

| Story | Folder under `Source/` | Size | Notes |
|---|---|---|---|
| US-NAR-02 world-state core | `TNWKStory/*/WorldState/` | 21 files, about 5,800 lines | Parity test against `world-state/fixtures` in progress |
| US-WLD-02 span-layer resolver and director | `TNWKWorld/*/WorldState/` | 17 files, about 2,400 lines | Reported complete; golden test reads `world-state/fixtures/layers-golden.json`; `TNWKWorld.Build.cs` changed |
| US-AUD-03 conversation director | `TNWKAudio/*/Conversation/` | 18 files, about 4,300 lines | Tests were being written |
| US-UI-04 Cover API and cover screens | `TNWKUI/*/Cover/` | 24 files, about 3,900 lines | Subsystem was being written; no tests yet |
| US-ANI-02 interactable data model | `TNWKAnimation/*/Interaction/` | 17 files, about 3,800 lines | Component implementation in progress |
| US-GPL-01 mission scripting toolkit | `TNWKMissions/*/Script/` | 12 files, about 3,300 lines | Lint implementation in progress |
| US-REN-01 Atmosphere Director | `TNWKRender/*/Atmosphere/` | 24 files, about 3,100 lines | Director implementation in progress; needs an `MPC_World` asset |
| US-GPL-07 player character and camera | `TNWKGame/*/Player/` | 23 files, about 3,000 lines | Camera component in progress |
| US-HOR-01 horse identity and gaits | `TNWKHorses/*/Horse/` | 14 files, about 1,700 lines | Implementations in progress |
| US-AUD-02 line database | `TNWKAudio/*/Lines/` | 11 files, about 900 lines | Loads `Saved/Dialogue/lines.json` |
| US-CIN-01 scene runtime | `TNWKCinematics/*/Scene/` | 9 files, about 850 lines | Pure rules in progress |
| US-AI-01 Mercy daily life | `TNWKAI/*/DailyLife/` | 5 files, about 700 lines | Early |

**What needs doing next, in order.**
1. Commit and push the uncompiled M1 code above (the 3 am session stopped before it could), then let the owner decide when to run a compile pass.
2. Finish each folder above against its story's acceptance criteria. Each department agent re-reads its own folder and completes it, still without compiling while the M0 swarm builds.
3. Compile pass, once the owner agrees and when the M0 swarm is not building: build the editor target, fix errors folder by folder, and run the automation tests (`TNWK.World.Resolver.*`, `TNWK.Story.Core.Parity` and the others named in each story).
4. Wire the systems together: `IStoryState` (US-NAR-01, M0 swarm) over the US-NAR-02 core; the world director, cover subsystem, conversation director and mission director bound through their narrow interfaces.
5. Early proof of concept in Unreal, which the owner asked for: a grey-box map with the beat picker switching Mercy's layers under a cover screen, and the player camera on a stand-in Amos.
6. The rest of M1 and M2 from the story map, starting with the stories the readiness review marks Ready.

**Owner decisions still open** (details in `AGENTS.md`, "From the backlog drafting"): Steam or not; the High reference PC; HDR on the Laptop preset; who may playtest and under which data-protection law; slice-test pass marks; fast travel; real horse capture or hand-keyed animation; the code-signing certificate holder; the crash-report service; public-domain period songs; the release defect bar; whether PresentMon may run elevated; and whether restarts use `failure.restartFrom` or the latest checkpoint.

**For the 3 am kind of run:** a scheduled task stops at the first permission prompt unless its mode is set to Auto in the app's Scheduled section. The 11 December run stopped after 49 minutes without committing.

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
   - **Reference laptop, checked 10 December 2026: meets the pin.** It has Visual Studio 2022 17.14.46, `cl.exe` product version 14.44.35230 in folder `14.44.35207`, and SDK 10.0.26100.0.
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
