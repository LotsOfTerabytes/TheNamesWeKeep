# AGENTS.md

Instructions for AI agents and contributors working in this folder. Read this first, then the documents it points to. `CLAUDE.md` carries the same project rules for Claude Code plus the confirmed world, lighting and performance decisions; follow both. Its platform and frame-rate items match D-CH-17 and D-CH-18 as of 10 December 2026.

## Project

**The Names We Keep** (working title) is an unofficial fan concept for a single-player Western narrative game set in spring 1903 to July 1904, with a 1910 epilogue. The player is Amos Rook, then Nell Duarte. The folder holds design documents only; there is no code or engine project yet.

## Document map

Read in this order. When documents disagree, the earlier one wins on story; later ones win on their own subject.

| File | What it is | Authority |
|---|---|---|
| `docs/STORY_BIBLE.md` | Story, characters, the 36 required missions (P01–E04), endings, guardrails | Story facts, mission IDs, guardrails |
| `docs/VISUAL_REQUIREMENTS.html` | Art direction: colour script, cast, places, props, per-mission visual requirements. Published at https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT | Look of the world and scenes |
| `docs/ART_OVERHAUL_PLAN.md` | The plan to replace every placeholder graphic: what is wrong today, the painterly rules, how art is made, and the order of work (A1 to A7) | How the art is made, and in what order |
| `docs/MAP_DESIGN.html` | Map design: Mercy valley open zones, the rail corridor, contained town sets, ride-time targets. Published at https://claude.ai/artifact/27LjLWcXh3rJZ7ckdCAf3z | Where places are and how long it takes to ride between them. Everything east of the map edge is a schematic of relationships, not a tracing of the established map: check attachment points, especially where the spur leaves the line at Riggs Station, against the established map before block-out |
| `docs/DIALOGUE_DRAFT.md` | Draft 1 dialogue: one key scene for each of the 36 missions, with choices and variants | Draft only: fixed lines are quoted from the bible; new supporting names and all other lines are proposals for the writers |
| `docs/DIALOGUE_DRAFT.html` | Rendered copy of the dialogue draft, built by `tools/render-dialogue.js`. Published at https://claude.ai/artifact/UWLhYXPMjHKxMgs9iM6Cgq | Mirror only; edit the `.md` |
| `DESIGN.md` | Interface design system: colour and type tokens, components, layout, accessibility | In-game interface values |
| `docs/DESIGN.html` | Rendered copy of `DESIGN.md`, built by `tools/render-design.js`. Published at https://claude.ai/artifact/8utPByYRVQXKrXebTYdvwZ | Mirror only; edit `DESIGN.md` |
| `docs/WORLD_STREAMING_ARCHITECTURE.md` (+ `.html`) | World streaming, time of day, weather and seasons: span layers, the lighting system, budgets. Published at https://claude.ai/artifact/H4AYZvTY3VY2Vb676Rxubx | Levels, lighting, weather, performance budgets; its confirmed decisions are summarised in `CLAUDE.md` |
| `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` | Character, animation and interaction pipeline: interactions, physical animation, conversations, cinematics, horses, P01 prototype | How characters and horses move, handle objects and talk |
| `docs/CHARACTER_PIPELINE_REQUIREMENTS.html` | Rendered copy of the pipeline requirements, built by `tools/render_pipeline.js`. Published at https://claude.ai/artifact/VQQtRu9qY69k9RVHwFdM1X | Mirror only; edit the `.md` |
| `docs/WORLD_STATE.html` | World-state foundation: the story journal, facts and outcomes, the story calendar, world-object variants, the conduct rulebook and the save format. Generated from `world-state/` by `world-state/tools/build-doc.js`; not published yet | What the game remembers: facts, flags, the calendar, which object variant shows, saves |
| `world-state/` | Schemas (mission record, save, content), records for all 36 required and 16 companion missions, the Node reference implementation, its tests and golden saves. Start at `world-state/README.md` | Rules of record: the engine port must give the same answers on the same golden saves and test playthroughs |
| `docs/MISSION_BUILD_SHEETS.md` | One build sheet per mission, generated from world-state data, the layer catalogue, mission locks and the backlog: what each mission needs from the systems, and gaps | Generated; never edited by hand |
| `docs/backlog/` | The code backlog: the agent team, contracts between departments, milestones M0–M5, the story template, estimation and headroom policy, Definition of Ready and Done, and the story map in `README.md`; 59 user stories in `stories/<PREFIX>.md`, one file per department | Story IDs (`US-*`), owners, milestones, dependencies, acceptance criteria and estimates for all code work |
| `docs/BACKLOG.html`, `docs/BACKLOG.csv` | Rendered backlog page and a Jira-ready CSV, built by `tools/render-backlog.js`; not published yet | Mirror only; edit `docs/backlog/` |
| `.claude/agents/` | The agent team: `producer`, `technical-director`, and one agent per code department (`engine-platform`, `narrative-systems`, `world-streaming`, `rendering-lighting`, `character-animation`, `horses-wagons`, `ai-behaviour`, `gameplay-missions`, `audio-dialogue`, `cinematics`, `ui-ux`, `tools-pipeline`, `qa-performance`) | Each agent's ownership, contracts, budgets and story prefix |
| `docs/HANDOFF.md` | Handoff from design to core code: fixed decisions, what exists, the M0 critical path, what the owner must provide, rules that never break, working agreements, how to report back | Where code work starts; read it before any code task |
| `docs/KICKOFF_PROMPT.md` | Paste-ready prompt that starts a new AI session on M0 with the agent team | Not an authority; it points to the documents above |
| `docs/backlog/STATUS.md` | Story status board (state, branch, evidence) generated from the story map | Story progress; departments update their own rows, the producer adds rows when the map changes |

Other foundation documents add their own rows here when they land.

## Standing rules for all work

- **Facts and outcomes are separate.** Amos's 1891 actions, Bea's death, his confession, conviction and execution, Nell's survival and the honest publication are fixed. Player choices change material conditions only. Nothing may let an outcome rewrite a fact.
- **No meters.** Restitution, readiness, evidence and trust never appear as bars, numbers or colours. The same applies to bond with horses or people. Show consequences as changed objects and behaviour.
- **Original work only.** Do not copy Rockstar's (or any game's) assets, HUD, fonts, wordmark, cinematics or level geometry. Existing towns named in the bible are built as original sets. Any logo uses "The Names We Keep" only; the working title contains another company's trademark.
- **Flag new story facts.** Anything that adds a fact the bible does not state is marked "New detail" and needs writer sign-off.
- **Use the bible's mission IDs exactly** (P01, P02, C1_01 … C6_05, E01 … E04).
- **Restraint around death.** Deaths are authored, short, with no slow motion. No burning people, no gallows, no lingering on bodies.
- **Accessibility is required, not optional.** No button-mashing, holds adjustable and available as toggles, no timed choices in C2_05, C6_01 or C6_05, subtitles on by default, no interface text below 20 px at 1080p, judged on the reference laptop at 60 cm, and never below 17 px at any resolution (the minimum set in `DESIGN.md`).
- **Archie stays out of combat spaces**, enforced by systems, not only by mission design.
- **Windows PC only, and it must run on a laptop.** The minimum machine is the owner's reference laptop (Dell Latitude 5540: Core i7-1370P, Intel Iris Xe integrated graphics, 32 GB shared memory, 1080p screen, NVMe SSD) or weaker, at a working target of 30 fps. Set every budget there first.
- **Design input around a PS4 DualShock 4** on that laptop, with **full keyboard and mouse support** too. Prompts show PlayStation button symbols, or keys when the keyboard or mouse is in use; rumble is physical feedback only; the light bar never shows a meter.
- **Essential characters survive through authored escapes**, never visible invulnerability.

## Working in this folder

- Several sessions may edit here at once. Re-read this file immediately before changing it, and change only the section you own with an exact-text edit. Never rewrite the whole file.
- **Rendered pages are never edited by hand.** Edit the Markdown source, then run its script (Node.js only, no packages, runs from any folder, no arguments needed). Each script rebuilds the current page byte for byte.
  - `node tools/render-design.js`: `DESIGN.md` to `docs/DESIGN.html`
  - `node tools/render-dialogue.js`: `docs/DIALOGUE_DRAFT.md` to `docs/DIALOGUE_DRAFT.html`
  - `node tools/render_pipeline.js`: `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` to `docs/CHARACTER_PIPELINE_REQUIREMENTS.html`. Its header figures and mission-by-system chart are derived from the Markdown's tables, so keep their column layout.
  - `node world-state/tools/build-doc.js`: the data in `world-state/data` to `docs/WORLD_STATE.html`. Its source is data, not Markdown; content rules are in `world-state/README.md`.
  - `node tools/render-world.js`: `docs/WORLD_STREAMING_ARCHITECTURE.md` to `docs/WORLD_STREAMING_ARCHITECTURE.html`. Its layer timeline is drawn from the Markdown's layer catalogue as copied into the script, and its tile colours come from `docs/VISUAL_REQUIREMENTS.html`.
  - `node tools/render-backlog.js`: `docs/backlog/README.md` and `docs/backlog/stories/*.md` to `docs/BACKLOG.html` and `docs/BACKLOG.csv`. It checks every story against the story map, the template, the requirement IDs in the source documents and dependency order, and writes nothing if a check fails.
- **Code work goes through the backlog.** Each department agent in `.claude/agents/` owns one story prefix and one file in `docs/backlog/stories/`; the `producer` owns the story map in `docs/backlog/README.md`. Story IDs (`US-*`) follow the same rule as requirement IDs: never renumber, withdraw instead. Departments use each other only through the contracts table in the backlog README.
- **Publish or republish an artifact only when the user asks** (the same rule as `CLAUDE.md`). Until then the local page may be ahead of the published one; say so when reporting. A republish always sends the local file, so the local copy must hold every edit.
- Requirements carry stable IDs (for example `INT-04`, `D-CH-03`). Do not renumber; retire an ID by marking it withdrawn.

## Decisions

### Character, animation and interaction (`D-CH-*`)

Full rationale in `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`, section 2.

| ID | Decision | Status |
|---|---|---|
| D-CH-01 | Engine: Unreal Engine 5.8.x, locked to patch releases (same as `docs/WORLD_STREAMING_ARCHITECTURE.md`); requirements stay engine-neutral | Decided: confirmed by the project owner, 9 December 2026 |
| D-CH-02 | Physical animation: an in-house active-ragdoll layer on engine physics, built to Euphoria's behaviour bar. Euphoria itself is not used (NaturalMotion stopped licensing it in 2017) | Decided: in-house layer accepted by the project owner, 9 December 2026 |
| D-CH-03 | Motion matching for human and horse locomotion | Decided |
| D-CH-04 | Interactions are data on each object (grips, approach points, verbs, weight, carrier slots), not per-mission script | Decided |
| D-CH-05 | One conversation director handles all dialogue: priority, interruption, resumption, concurrency | Decided |
| D-CH-06 | Audio middleware: Wwise (FMOD fallback) | Proposed |
| D-CH-07 | All story scenes run in engine in real time with current world state; no pre-rendered story video | Decided |
| D-CH-08 | No button-mashing or quick-time failure in interactions | Decided |
| D-CH-09 | Horses are persistent characters with identity, not vehicles | Decided |
| D-CH-10 | No on-screen bond or trust meter for horses or people | Decided |
| D-CH-11 | Performance capture (body, face, voice together) for story scenes; separate libraries for locomotion and interactions | Decided |
| D-CH-12 | One facial rig standard; MetaHuman facial rig on original custom heads | Proposed |
| D-CH-13 | Deaths are authored, never left to ragdoll | Decided |
| D-CH-14 | Essential characters survive by authored escape or checkpoint restart | Decided |
| D-CH-15 | Archie excluded from combat spaces by spawn and AI rules | Decided |
| D-CH-16 | Prototype-only temporary assets must be prefixed `TEMP_` and never ship | Decided |
| D-CH-17 | Platform: Windows PC only, no consoles. The reference laptop (Iris Xe integrated graphics) is the minimum machine; every character, animation, cloth, face and dialogue budget is set there | Decided: project owner, 9 December 2026 ("no console just pc", "this or worse"). Replaces the console targets and Series S floor |
| D-CH-18 | Input designed around the PS4 DualShock 4 on the laptop: PlayStation button symbols, rumble as physical feedback, light bar never a meter | Decided: project owner, 9 December 2026, with full keyboard and mouse support ("Yes, full support", "only PC needed") |

### Art (`D-ART-*`)

Full plan in `docs/ART_OVERHAUL_PLAN.md`.

| ID | Decision | Status |
|---|---|---|
| D-ART-01 | The look is painterly: realistic shapes and proportions with simplified, hand-painted surfaces. The colour script, colour rules and silhouettes in `docs/VISUAL_REQUIREMENTS.html` still apply | Decided: project owner, 22 December 2026 |
| D-ART-02 | Art is made with Blender 5.2 LTS scripts. Public-domain (CC0) scans from Poly Haven and ambientCG may be used as raw material and are always repainted; no other library assets | Decided: project owner, 22 December 2026 (Blender and the CC0 downloads); the repainting rule follows from D-ART-01 |

### World state (`D-WS-*`)

Full rationale in `docs/WORLD_STATE.html`, Decisions section. Enforced by `node world-state/tools/validate.js` and the tests in `world-state/test/`.

| ID | Decision | Status |
|---|---|---|
| D-WS-01 | Story state is one append-only journal; everything the game reads is computed from it | Proposed |
| D-WS-02 | Facts are computed from completed missions; no call and no save field can set a fact | Proposed |
| D-WS-03 | Mission records follow `world-state/schema/mission.schema.json`; the Node build in `world-state/src` is the reference the engine port must match | Proposed |
| D-WS-04 | Places show story changes on arrival (entry, load, fast travel), never in view; scene dressing reads the state when its scene starts | Proposed |
| D-WS-05 | One conduct rulebook for missions and free roam; serious acts are owed an authored acknowledgement | Proposed |
| D-WS-06 | Save format 1: journal plus physical snapshot, checksum, one-step migrations, permanent golden saves | Proposed |
| D-WS-07 | Engine and platform follow D-CH-01 and D-CH-17. Measured on the reference laptop: a full campaign replays in under 0.1 ms and a save loads in about 1.3 ms | Decided by D-CH-01 and D-CH-17 |

## Requirements index

### Character, animation and interaction

In `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`:

- `RIG-*` skeletons and rigs; `CLO-*` costume and cloth; `CAP-*` capture.
- `INT-*` interaction framework: grips, paired carry, fit and collision, constraint objects (pins, bars), body carry, small hand work, interrupt and resume.
- `INP-*` controller and input: DualShock 4 first over USB and Bluetooth, one button per role, PlayStation symbols, rumble, light bar, Windows support for the controller, remapping, full keyboard and mouse play, touchpad for menus.
- `PHY-*` physically reactive bodies: balance, non-lethal combat, surrender, injury, authored deaths, budgets.
- `DLG-*` conversation system: interrupt at phrase marks, resume with bridge lines, up to four concurrent conversations, riding and working conversations, world-state aware lines.
- `CIN-*` seamless in-engine cinematics: no cut at C5_05, C6_05, E04 and P01's supper handoff.
- `HRS-*` horse system: identity, locomotion, rider sync, bond through behaviour, wagons and teams.

**First deliverable:** the P01 interaction prototype, section 9, tests T1–T10 (paired table carry, doorway fit, lifting hinge pins, the card shim, an interruptible conversation, a seamless handoff to supper, accessibility on controller and on keyboard and mouse, and 30 fps on the reference laptop). Next: P02 (horses, riding conversation, memory match-cut), then C5_04 (body carry, bar, fire).

### World state

In `world-state/`:

- `schema/mission.schema.json` is the bible's mission data contract; `schema/save.schema.json` is the save format; `schema/content.schema.json` covers facts, tracks, harms, calendar, conduct, reactions, freeze points, companion arcs and world objects.
- Every world object that changes with the story, and each of its variants, is in `data/objects.json`. `node world-state/tools/manifest.js` prints the art list.
- Run `node world-state/tools/validate.js` and `node --test "world-state/test/*.test.js"` before committing any change to world-state data.

## Open questions that cross documents

- Platform changed on 9 December 2026: Windows PC only, minimum machine the reference laptop, input designed around a PS4 DualShock 4 (D-CH-17, D-CH-18). Resolved on 10 December 2026: `CLAUDE.md` and `docs/WORLD_STREAMING_ARCHITECTURE.md` v2 now set Lowest, Laptop and High presets, the laptop GPU, CPU and memory budgets, and a proposed M0 engine gate on the reference laptop. World size and the game clock are unaffected.
- How much weaker than the reference laptop the game must run on; whether PS5 DualSense and Xbox controllers are supported too.
- Writer sign-off on all "New detail" items in the visual requirements and the character pipeline document.
- Story dates: every mission window in `world-state/data/missions.json` is a proposal, because the bible gives seasons and months, not days. Writers confirm them; the validator catches any change that breaks the story order.
- From the backlog drafting (10 December 2026), for the producer and technical director:
  - Resolved 10 December 2026: layer names follow the world architecture (`L_<Area>_<State>`). `world-state/data/objects.json` now uses `L_Mercy_*`, including `L_Mercy_1910_Lost` and `L_Mercy_Evacuated`; validator and all 58 tests pass. US-TLS-01 and US-WLD-02 are updated to match, and their architecture is complete.
  - Resolved 10 December 2026: span bounds use beat positions, `M` while a mission runs and `M+` once it is complete. The architecture catalogue now switches the press room, windows, escape wagon, Lark Siding claims, aftermath, evacuation and 1910 layers at `M+`, matching when `objects.json` switches, and its predicates read `c6_02.mercy_status` directly (no `MercyEnding` key).
  - Proposed in US-TLS-01, for the technical director: imported world-state assets under `/Game/WorldState/` are generated, kept out of Git (added to `.gitignore`) and rebuilt from the JSON, with ID aliases written as `[CoreRedirects]`.
  - Dependencies the departments asked to add to the story map: US-QA-02 on US-WLD-03 and US-NAR-02; US-QA-03 on US-GPL-04 and US-UI-02; US-QA-04 on the P01 prototype (US-ANI-05, US-CIN-02); US-CIN-01 on US-UI-04, US-WLD-03 and US-REN-01; US-CIN-03 on US-ANI-04, US-ANI-07, US-UI-05 and US-GPL-01. Change the map and the story files together.
  - US-TLS-02 and US-CIN-03 sit at the 8-week split limit; candidates for splitting (lint rules into a new M1 story).
  - Resolved 10 December 2026: US-ANI-08 now owns INT-09's small hand work. Was: no story owned the rest of INT-09's small hand work (envelopes, type, the gun on Dane's table, the cup); the contracts table should list character-animation as a consumer of the conversation director API and the variant resolver.
  - Character frame-time allocations in the US-ANI stories are proposals; the source documents give none.
  - Some stories run over the 1,100-word target because drafting was stopped mid-trim; the renderer accepts them.
  - Decided by the owner, 10 December 2026: source control is **Git** (with large-file storage for binary assets). The reference laptop spec (D-CH-17) is the baseline for all budgets and nightly runs for now; whether a second unit is bought stays open.
  - Owner, still open: the High reference PC; HDR on the Laptop preset; playtest eligibility and data-protection law; slice-test pass marks (proposed 16 and 14 of 20).
  - Added 10 December 2026: milestone M5 (full campaign and release), epics EP-12 and EP-13, and 14 stories: US-GPL-07 (player controller and camera, M1), US-GPL-08 (free roam, M2), US-ANI-08 (small hand work, M2), US-AUD-05 (score, M2), US-GPL-09 to US-GPL-16 (every remaining mission and the companion arcs, M5), US-ENG-06 (release builds, M5) and US-QA-05 (release sign-off, M5). `docs/MISSION_BUILD_SHEETS.md` checks each mission against them. US-GPL-08 runs over the word target, and the four mission agents stopped at a usage limit before reporting their producer notes, so read those stories' Risks sections for their requests.
  - Dependencies the new stories ask to add: US-ENG-06 on US-NAR-03; US-AUD-05 on US-HOR-01, US-UI-04 and US-CIN-02; US-ANI-08 under US-GPL-03, US-GPL-06, US-AI-01 and US-CIN-03; US-QA-05 on US-GPL-16 for its generous profile. All keep milestone order.
  - For the technical director: the audio stories allocate 1.2 ms (US-AUD-01 0.6, US-AUD-03 0.25, US-AUD-04 0.35) against a 1.0 ms audio game-thread share, and their landing figures reach 100%, not 85%: rebalance. Contracts to extend: audio-dialogue and cinematics as consumers of the interactable data contract; audio-dialogue as a consumer of the Cover API (`AddPendingWork`, `CompleteWork`) and the Scene API (a `MusicSilence` window); a `Sung` delivery type in the conversation director API; US-GPL-07's camera reads each interactable's `CloseView` block.
  - US-ENG-06 finds that UE 5.8.4 refuses D3D12 on Iris Xe below driver 32.0.101.5989, so US-ENG-03's "warn, never block" cannot hold below that minimum; the release preflight explains and quits there. It proposes a 50 GB install limit, 300 MB and 500 MB patch limits, and a Windows 10 22H2 minimum: new numbers for the technical director and owner.
  - The P01 supper plays in M1 (US-CIN-01, US-CIN-02) but small hand work lands in M2 (US-ANI-08): accept `TEMP_` hand animation for the cups and spoon in M1, or move those two grips into M1.
  - Owner, new: Steam or not now also decides the installer branch (US-ENG-06); who holds the code-signing certificate, whose publisher name is public; which crash receiver; whether public-domain period songs may be used after legal review (default no); the release bar of at most 10 S2 and 75 S3 defects (US-QA-05). Human playthroughs need about 100 tester hours outside the engineer-week estimates.
  - Resolved 10 December 2026 (producer and technical director, acting on the departments' requests): 23 stories gained the dependencies they asked for, all keeping milestone order; the contracts table now lists the new consumers, `IStoryState`'s free-roam reads (`FreeRoam`, `AvailableMissions`, `WhyNotStart`, `ExpiringArcs`, matching `world-state/src/world.js`), `enterZone`, the Cover API's `AddPendingWork` and `CompleteWork`, the `Sung` delivery type, `MusicSilence` windows and a new player pawn and camera contract; the audio game-thread share is rebalanced to 0.45 + 0.25 + 0.30 = 1.0 ms with every story landing at 85% or under.
  - Added 10 December 2026: US-GPL-17 (free-roam activities, M5) takes C2_03's fishing, contest and cards out of US-GPL-10 (now 5 / 6 / 9) and covers the bible's post-epilogue deliveries, claims and hunting; US-AI-04 (valley wildlife, M2) supplies the animals for hunting and the predators HRS-05 needs. The backlog is 75 stories.
  - Fixed 10 December 2026: C5_03's record now places it at the Riggs Station freight shed (zone `mail_stop`), as MAP_DESIGN.html and the dialogue draft do; content 0.1.1, validator and 58 tests pass. `L_Mercy_Slate` starts at `C3_03+` to match the slate variant's `altsite.established`. The card-and-shim wording in the architecture and the character pipeline now follows `objects.json` (wooden shim from `C6_05+`, first seen at E04). RIG-03 lists the six grip poses US-ANI-08 adds.
  - Resolved 10 December 2026, content 0.1.2 (63 tests pass): `abandonMission` for companion missions (rolls the journal back to the mission's start, so no new event type and no save change); freezes `c4_05.provable`, `c5_04.injuries` and `c5_04.belongings`; `mercy.slate` gains `rationing` after C4_01 and `mercy.reading_room.track_plan` follows C4_02; the left-behind piles are three `mercy.left_behind.*` objects reading `c5_02.cargo`; when `c6_02.mercy_status` is `elsewhere`, the table and Amos's cup move to `lark_siding.*` objects. Value names and the move to Lark Siding are new details for the writers to approve. E02 and E04 records still name zone `mercy`; their scripts relocate to Lark Siding for `elsewhere` (US-GPL-15).
  - Was still for narrative-systems: no runtime call abandons a companion mission; `outcomes.json` has no freeze for C5_04's injuries or rescued belongings; C4_01's slate and C4_02's track plan have no `objects.json` entries; C4_05 records no optional evidence; `L_Mercy_Evacuated`'s left-behind piles depend on `c5_02.cargo`, which a layer predicate cannot express (proposal: make the piles a state variant); E02 and E04 objects live in zone `mercy`, so their `elsewhere` versions at Lark Siding need a rule.
  - From `docs/qa/P01_TEST_PROCEDURES.md` (10 December 2026), for their owners: which map is the M1 evidence map (grey-box `TM_P01_Carry` or the Mercy yard at P01; producer with character-animation and world-streaming); how hold time, toggles and assist are set at M1 when the settings screen (US-UI-05) is M2 (ui-ux, engine-platform); the default keyboard layout (US-ENG-05); numbers for "visibly rocks", "a hard bump", partner lag and "no fade" (character-animation, cinematics); conversation range (US-AUD-03); the XeSS mode that gives 720p internal (engine-platform, technical-director); whether PresentMon may run elevated on the laptop (owner). Settled by the owner's rule: performance is measured plugged in after 15 minutes; procedures that warm up for 20 minutes are stricter and acceptable. QA's proposed pass marks: average 29.9 to 30.1 fps, p99 at most 34.3 ms, at most 0.3% missed refreshes and never two in a row.
  - Answered from the bible: in C3_05 Amos writes "Measure the doorway first" on the table's underside while Nell watches, so the player, as Amos, writes it.
  - Writers, new: who sings at the C2_03 supper and whether anyone plays an instrument (US-AUD-05).
  - Writers: residents at the C2_03 supper (planned 24); whether C6_05's "formal" tone gets its own take; what in C6_05's transition confirms the execution.
