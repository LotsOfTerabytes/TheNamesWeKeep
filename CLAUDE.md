# The Names We Keep: project instructions

An original single-player Western narrative game, written as an unofficial fan concept set in Rockstar's Red Dead world. This folder holds the story, design and architecture documents, the world-state reference implementation in `world-state/`, and the Unreal Engine 5.8 project (`TheNamesWeKeep.uproject`, 18 game modules in `Source/`). The game code compiles and runs as a grey-box proof map; there is no finished art, audio or mission yet. `docs/HANDOFF.md` section 10 has the current state.

Read `AGENTS.md` too: it holds the cross-document decision IDs (`D-CH-*`, `D-WS-*`), the requirement indexes and the rules for working alongside other sessions.

## Documents

| File | What it is | Owner of |
|---|---|---|
| `docs/STORY_BIBLE.md` | The story: characters, 36 missions, endings, tracks, guardrails | Story facts, mission IDs. Don't edit without the user asking. |
| `docs/VISUAL_REQUIREMENTS.html` | Art direction: colour script, cast, places, props, interface, accessibility | Look targets per mission, colour rules |
| `docs/ART_OVERHAUL_PLAN.md` | Plan to replace every placeholder graphic with painterly art made in Blender (`AGENTS.md` D-ART-01, D-ART-02) | How the art is made, and in what order |
| `docs/MAP_DESIGN.html` | Map design: Mercy valley zones, the rail corridor, contained town sets, ride-time targets | Where places are, how long rides take |
| `DESIGN.md` (+ `docs/DESIGN.html`) | Interface design system: tokens, components, layout, scaling | Interface values |
| `docs/WORLD_STREAMING_ARCHITECTURE.md` (+ `.html`) | World streaming, time of day, weather, seasons: plan and architecture | Layers, lighting system, weather, presets and performance budgets |
| `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` (+ `.html`) | Character, animation, interaction, input and horse requirements | Characters, animation, interaction, input |
| `docs/DIALOGUE_DRAFT.md` (+ `.html`) | Proposed dialogue, one key scene per mission | Draft dialogue |
| `docs/SMALL_TALK.md` | Proposed small talk: what people in Mercy say when Amos walks up to them on a free day | Small-talk lines |
| `world-state/` (+ `docs/WORLD_STATE.html`) | Schemas, mission records, story calendar, world-object variants, conduct rules, save format, and the Node reference build with tests | What the game remembers; story date windows; which object variant shows |
| `docs/backlog/` (+ `docs/BACKLOG.html`, `docs/BACKLOG.csv`) | The code backlog: agent team, contracts between departments, milestones M0–M5, story template, and 76 user stories (`US-*`), one file per department in `docs/backlog/stories/` | Story map, story IDs, estimates, acceptance criteria |
| `.claude/agents/` | The agent team: `producer`, `technical-director` and 13 department agents, one per story prefix | Who owns which system, contract and story |
| `docs/HANDOFF.md` | Handoff from design to core code: fixed decisions, what exists, the M0 critical path, what the owner must provide, rules, working agreements | Where code work starts |
| `docs/KICKOFF_PROMPT.md` | A paste-ready prompt that starts another AI session on M0 with the agent team | — |
| `docs/MISSION_BUILD_SHEETS.md` | One build sheet per mission, generated from world-state data, the layer catalogue, mission locks and the backlog: what each mission needs from the systems, and gaps | Generated; never edited by hand |
| `docs/backlog/STATUS.md` | Story status board: state, branch and evidence for each of the 76 stories | Story progress; each department updates its own rows |

Published artifacts (private to the user until they share them):
- Visual requirements: https://claude.ai/artifact/GCYMcfLgNPygDz6VxQVscT
- Map design: https://claude.ai/artifact/27LjLWcXh3rJZ7ckdCAf3z
- Interface spec: https://claude.ai/artifact/8utPByYRVQXKrXebTYdvwZ
- World architecture: https://claude.ai/artifact/H4AYZvTY3VY2Vb676Rxubx
- Character pipeline: https://claude.ai/artifact/VQQtRu9qY69k9RVHwFdM1X
- Dialogue draft: https://claude.ai/artifact/UWLhYXPMjHKxMgs9iM6Cgq

**Rendered pages are built by scripts, never edited by hand.** Edit the source, then run its script (Node.js only, no packages, no arguments, runs from any folder):

- `node tools/render-design.js`: `DESIGN.md` to `docs/DESIGN.html`
- `node tools/render-world.js`: `docs/WORLD_STREAMING_ARCHITECTURE.md` to its `.html` (tile colours come from `docs/VISUAL_REQUIREMENTS.html`)
- `node tools/render_pipeline.js`: `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` to its `.html`
- `node tools/render-dialogue.js`: `docs/DIALOGUE_DRAFT.md` to its `.html`
- `node world-state/tools/build-doc.js`: `world-state/data` to `docs/WORLD_STATE.html`
- `node tools/build-mission-sheets.js`: `world-state/data`, the architecture's layer catalogue and mission locks, and `docs/backlog/` to `docs/MISSION_BUILD_SHEETS.md`. Run it after changing any of them.
- `node tools/layer-golden.js`: the span-layer catalogue and `world-state` to `world-state/fixtures/layers-golden.json`, the golden table the C++ World State Director must match (US-WLD-02). It checks exclusivity and parity with `mercy.layer` and writes nothing on a failure.
- `node world-state/tools/make-synthetic.js [--scale N]`: a synthetic content set N times today's size (default 10) in `Saved/Synthetic/`, validated by the reference loader, for capacity tests (US-TLS-01).
- `node tools/import-screenplay.js`: `docs/DIALOGUE_DRAFT.md` and `docs/SMALL_TALK.md` to `Saved/Dialogue/lines.json`, the reference line database for US-AUD-02 (IDs, speakers, choices, variants, fixed lines, phrase marks). Each variant phrase maps to a world-state condition in `tools/dialogue-conditions.json`, checked against `world-state/data`; a new variant phrase in the draft needs an entry there.
- `tools/perform-voices.py` and `node tools/finish-voices.js`: temporary spoken lines for the early playable, from `tools/voice-direction.json` and `lines.json` to `Saved/Voices/lines/`; then `-run=TNWKImportVoices` makes the `TEMP_` assets. The Python packages live in `Saved/Voices/`. These voices never ship (`docs/HANDOFF.md` section 10).
- `node tools/render-backlog.js`: `docs/backlog/README.md` and `docs/backlog/stories/*.md` to `docs/BACKLOG.html` and `docs/BACKLOG.csv` (Jira import). It validates every story against the story map, the template, requirement IDs and dependency order, and writes nothing if a check fails.

## Agent team and code backlog

All code work is planned in `docs/backlog/` and owned by the agents in `.claude/agents/`. Use them by name when work touches their area:

| Agent | Story prefix | Owns |
|---|---|---|
| `producer` | (plan) | Milestones, the story map, dependencies, `docs/backlog/README.md` |
| `technical-director` | (reviews) | Cross-department contracts, budgets, proposed decisions |
| `engine-platform` | US-ENG | UE 5.8.x project, presets, 30 fps pacing, shader precache, engine gate, input layer |
| `narrative-systems` | US-NAR | C++ world-state core, `IStoryState`, saves, mission runtime, conduct |
| `world-streaming` | US-WLD | World Partition, span layers, variants, change policy, seasons, weather |
| `rendering-lighting` | US-REN | Atmosphere Director, lamps, laptop GI, grading, look cams, Flash Governor |
| `character-animation` | US-ANI | Skeletons, interactables, locomotion and IK, paired and body carry, active ragdoll, detail scaling |
| `horses-wagons` | US-HOR | Horse identity and locomotion, bond and fear, wagons and teams |
| `ai-behaviour` | US-AI | Mercy daily life, combat AI and surrender, companions, essential escapes, Archie's exclusion |
| `gameplay-missions` | US-GPL | Mission scripting, combat kit, allocation, Fire System, rail corridor, craft interactions |
| `audio-dialogue` | US-AUD | Audio engine and soundscape, line database, conversation director |
| `cinematics` | US-CIN | Real-time scenes, seamless handoffs, playable scenes, camera language |
| `ui-ux` | US-UI | Prompts, subtitles and choices, paper interfaces, cover screens, front end |
| `tools-pipeline` | US-TLS | World-state import, CI, nightly laptop runs, content lint |
| `qa-performance` | US-QA | Perf automation, beat × outcome sweep, certification, playtests |

Backlog rules:

- `docs/backlog/README.md` is the source of truth for story IDs, titles, owners, milestones and dependencies. A department changes only its own file in `docs/backlog/stories/`; the producer changes the story map.
- Story IDs (`US-ENG-01` …) are stable. Never renumber; withdraw a story by marking it withdrawn.
- A story is ready only when it meets the Definition of Ready in the README; it is done only when `qa-performance` signs off every acceptance criterion in a packaged build on the reference laptop.
- Departments use each other only through the contracts table in the README (`IStoryState`, the mission runtime API, the Cover API, `MPC_World`, interactable data, the conversation director API).
- Every story keeps four kinds of headroom: budget (land at or under 85% of its allocation), capacity (2× today's content, 10× for text data), extension, and schedule (high estimate; 20% of each milestone unallocated).

## Rules for every document

- Mission IDs are always the bible's: `P01`, `P02`, `C1_01` … `C6_05`, `E01` … `E04`. Ranges are written `[from, to)`.
- Story facts (what happened in 1891, Bea's and Amos's deaths, the publication) never change with player choices. Only outcomes do.
- Anything that adds a story fact the bible doesn't state is marked as a new detail for the writers to approve.
- All art, interface, type and logos are original. Never copy Rockstar's assets, HUD, wordmark, map geometry or cinematics. Pages carry the "unofficial fan concept" line.
- No morality, honour or forgiveness meter, anywhere.
- Each `.html` page has a local file in the folder. Change the source and rebuild the local page first, then republish, so the two never drift.
- Publish or republish an artifact only when the user asks. Until then a local page may be ahead of its published copy; say so when reporting.

## World, lighting and performance (from WORLD_STREAMING_ARCHITECTURE.md)

Follow these when writing anything about levels, environments, lighting, weather or technical budgets.

**Decided by the user** (treat as settled; raise it with the user before proposing otherwise). Items 1, 4 and 5 were confirmed on 9 December 2026; items 2 and 3 were revised on 10 December 2026 and match `AGENTS.md` D-CH-17.

1. **Engine:** Unreal Engine 5.8.x, locked to patch releases (5.8 is the last planned UE5; UE6 early access is targeted for late 2027). Systems in C++ with data assets; Blueprint only as thin glue. *Proposed, not yet decided:* an M0 engine gate. If no Unreal GI path holds 30 fps on the reference laptop, the engine choice goes back to the user, with Unity 6 as the prepared alternative.
2. **Platform:** Windows 10 and 11, 64-bit, DirectX 12, PC only; no consoles. The minimum machine is the user's reference laptop: Dell Latitude 5540, Core i7-1370P, Intel Iris Xe integrated graphics, 32 GB memory shared with the GPU, 1920×1080 60 Hz screen, NVMe SSD. Weaker laptops run on a Lowest preset; how much weaker is still open. An SSD is required.
3. **Frame rate:** 30 fps locked with even pacing on the reference laptop: 1080p output, 720p internal, upscaled with XeSS (TSR where XeSS isn't available), measured plugged in after 15 minutes of play. Discrete-GPU PCs get a High preset with a 60 fps target.
4. **World size:** one valley about 4 km × 3 km of playable space with HLOD mountains beyond. The county seat, courthouse and jail, the mail-stop interior and the 1891 memory are contained maps.
5. **Clock:** one in-game day is 48 real minutes (2 minutes per game hour) by default; missions can lock or script it.

Input is designed around a PS4 DualShock 4 with full keyboard and mouse support (`AGENTS.md` D-CH-18, owned by the character pipeline).

Architecture rules:

- **Design for the laptop first.** Every budget is set on the reference laptop. Nanite, virtual shadow maps, MegaLights and full Lumen are High-preset extras: every mesh ships with authored LODs, and nothing in the look may depend on a High-only feature.
- **Presets change quality, never the look.** Lowest, Laptop and High share the same sun, sky, weather, season and grade. Look cams run on the Laptop preset; High must land within OKLab 0.05 of it.
- **One valley, never copied.** Changes to Mercy and the valley are span layers named `L_<Area>_<State>` with a span `[fromMission, toMission)` and an optional outcome predicate. Each actor sits in exactly one span layer. Small per-object changes are state variants, not layers. Mission-only dressing is a mission set. `world-state/data/objects.json` decides which variant shows; the architecture doc decides how it's built and streamed.
- **Layers are derived, never saved.** Saves hold story state, the clock, weather and surface accumulation.
- **Nothing changes in view.** Layer and variant changes happen under cover (chapter card, fade, sleep) or out of sight (`AGENTS.md` D-WS-04).
- **One lighting system.** Only the Atmosphere Director sets sun, sky, clouds, fog, exposure and grade. The only approved look override is `LO_Memory1891` (P02 and the C2_01 insert). C4_04's grief and C5_04's snow against fire come from weather and the clock.
- **Ember is reserved for fire.** Only the Fire System may create lights in the ember range.
- **Colour script is a test.** Each mission has a look cam; captures are compared in OKLab to the mission's three colour-script targets (tolerance 0.10 per band).
- **Photosensitivity.** The Flash Governor enforces ITU-R BT.1702: no more than three flashes a second over 25% of any 10° field (about 640×360 px at 1080p). P02, C4_03 and C5_04 are tested in SDR and HDR.
- **Budgets:** GPU, CPU, memory and load-time tables live in the architecture doc. The process stays under 10 GB so a 16 GB laptop can run it. Streaming is sized for a 20 m/s train.
- **Seasons** come from the story date (`world-state/data/calendar.json`), change only under cover, and foliage per season is baked by PCG at edit time.
