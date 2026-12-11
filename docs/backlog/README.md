# Code backlog: agent team, plan and user stories

**Status:** v1, 10 December 2026. Draft for team review.
**Scope:** all code development for *The Names We Keep* from the M0 engine gate to the full catalogue (M4): 59 user stories across 13 departments. Art, writing, casting and capture are not in this backlog except where code serves them.
**Sources:** `docs/STORY_BIBLE.md`, `docs/VISUAL_REQUIREMENTS.html`, `docs/MAP_DESIGN.html`, `DESIGN.md`, `docs/WORLD_STREAMING_ARCHITECTURE.md`, `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`, `docs/DIALOGUE_DRAFT.md`, `world-state/`. Decisions are in `AGENTS.md` (`D-CH-*`, `D-WS-*`) and `CLAUDE.md`.
**Rendered page:** `node tools/render-backlog.js` builds `docs/BACKLOG.html` and a Jira-ready `docs/BACKLOG.csv` from this file and `docs/backlog/stories/*.md`, and fails if a story breaks the template, a dependency or a requirement ID.

---

## Summary

Fifteen agents, defined in `.claude/agents/`, cover the code departments a Rockstar-scale open-world narrative game needs, sized down to what this story and one laptop demand: two leads (producer, technical director) and thirteen departments. Each department owns a story prefix, a set of requirement IDs, and named contracts with its neighbours, so no behaviour has two owners.

The backlog runs in six milestones that follow the architecture documents: M0 proves the engine on the Iris Xe laptop, M1 delivers Mercy's yard in two states and the P01 interaction prototype, M2 the valley and the bible's first playable slice (P01, P02, C1_01), M3 fire and the C5_04 prototype, M4 the full catalogue on the floor machine, and M5 every remaining mission built on those systems plus a release build. The code backlog alone does not make a finished game; "What the code backlog does not build" lists the production work it depends on.

Every story carries testable acceptance criteria, a three-point estimate, and explicit **headroom**: a budget margin, capacity beyond today's content, room to extend without rework, and schedule range.

---

## The agent team

Use an agent by asking for it by name, for example "ask the world-streaming agent to draft the span-layer resolver" or "have qa-performance review US-REN-05's acceptance criteria". Each agent's full brief is its file in `.claude/agents/`.

| Agent | Department | Story prefix | Owns | Main requirement IDs |
|---|---|---|---|---|
| `producer` | Production | (plan) | Milestones, story map, dependency graph, this file, the backlog page | — |
| `technical-director` | Technical direction | (reviews) | Cross-department contracts, budgets, proposed decisions, architecture reviews | All `D-*` |
| `engine-platform` | Engine and platform | US-ENG | UE 5.8.x project, presets, frame pacing, upscaling, shader precache, driver gate, engine gate, input platform layer | D-CH-01, D-CH-17, D-CH-18, INP-06 |
| `narrative-systems` | Narrative systems and world state | US-NAR | C++ world-state core, `IStoryState`, calendar, saves, mission runtime, conduct | D-WS-01 to D-WS-07 |
| `world-streaming` | World and streaming | US-WLD | World Partition, HLOD, World State Director, span layers, variants, seasons, weather | D-WS-04 |
| `rendering-lighting` | Rendering and lighting | US-REN | Atmosphere Director, solar model, lamps, laptop GI, grading, look cams, Flash Governor | — |
| `character-animation` | Character, animation and physics | US-ANI | Skeletons, interactables, locomotion, IK, paired and body carry, active ragdoll, detail scaling | RIG, INT, PHY, CLO, D-CH-02 to D-CH-04 |
| `horses-wagons` | Horses and wagons | US-HOR | Horse identity, locomotion, rider sync, bond and fear, wagons and teams | HRS, D-CH-09, D-CH-10 |
| `ai-behaviour` | AI and behaviour | US-AI | Mercy daily life, combat AI and surrender, companions, essential escapes, Archie's exclusion | PHY-03, PHY-04, PHY-09, D-CH-14, D-CH-15 |
| `gameplay-missions` | Gameplay and missions | US-GPL | Mission scripting, combat kit, allocation, Fire System, rail corridor, craft interactions | INT-13, PHY-03 |
| `audio-dialogue` | Audio and dialogue | US-AUD | Audio engine and soundscape, line database, conversation director, concurrent and riding talk | DLG, D-CH-05, D-CH-06 |
| `cinematics` | Cinematics | US-CIN | Real-time scenes, seamless handoffs, playable scenes, variant performances, camera language | CIN, D-CH-07, D-CH-13 |
| `ui-ux` | Interface and accessibility | US-UI | Prompts, subtitles and choices, paper interfaces, cover screens, front end and settings | INT-12, INP-03, DLG-11, DLG-14 |
| `tools-pipeline` | Tools and pipeline | US-TLS | World-state import, CI, packaged builds, nightly laptop runs, content lint | D-CH-16 |
| `qa-performance` | QA, performance and certification | US-QA | Perf automation, beat × outcome sweep, photosensitivity and accessibility certification, playtests | — |

### How the agents work together

1. **Plan.** `producer` keeps the story map below and sequences by dependency, then by milestone exit criteria.
2. **Ready.** The owning department drafts or updates the story; `technical-director` reviews contracts and budgets; `qa-performance` reviews the acceptance criteria and test plan. Only then is it ready (Definition of Ready below).
3. **Build.** The owning department implements; it consumes other departments only through the contracts table.
4. **Accept.** `qa-performance` signs off each acceptance criterion with evidence from a packaged build on the reference laptop.
5. **Escalate.** Anything that changes a decision, the platform, the story or scope goes to the owner as an open question; no agent decides it.

---

## Contracts between departments

A contract is the only way one department uses another's work. Changing a contract needs `technical-director` review and a note to every consumer.

| Contract | Owner | Consumers | What it is |
|---|---|---|---|
| `IStoryState` | narrative-systems | world-streaming, rendering-lighting, ai-behaviour, audio-dialogue, cinematics, ui-ux, horses-wagons | Read-only queries `CurrentBeat`, `StoryDate`, `Fact`, `Outcome`, `Resolve(objectId)`, `Band`, `FreeRoam`, `AvailableMissions`, `WhyNotStart(missionId)`, `ExpiringArcs(beforeMission)`, `Value(name)`, `PendingAcks`, `Knows(knower, fact)`, matching `world-state/src/world.js`; events `OnBeatChanged`, `OnOutcomeSet`, `OnDateChanged` |
| Mission runtime API | narrative-systems | gameplay-missions, ai-behaviour (`recordConduct` only), world-streaming (`enterZone` from zone volumes only) | The only writes to story state: `startMission`, `reachStage`, `choose`, `chooseApproach`, `completeMission`, `failMission`, `recordConduct`, `addLedger`, `addFund`, `advanceDays`, `enterZone`, `abandonMission` (companion missions only) |
| Preset and platform subsystems | engine-platform | all | Current preset and change events; power source, thermal state, driver version; input device in use |
| Cover API | ui-ux | world-streaming, cinematics, narrative-systems, gameplay-missions, audio-dialogue | `BeginCover(reason)`, `IsCovered`, `AddPendingWork(token)`, `CompleteWork(token)`, `EndCoverWhenReady(token)`: chapter cards, fades, sleep and "time passes" cards, held until pending swaps report done (at most 1.5 s on the laptop) |
| Layer and variant resolver | world-streaming | gameplay-missions, cinematics, qa-performance, character-animation, ui-ux | Active span layers, season layers, variant states, mission-set lifecycle, never-in-view violation log |
| Atmosphere inputs and `MPC_World` | rendering-lighting | world-streaming, gameplay-missions, character-animation, ai-behaviour, audio-dialogue | Season profile, weather state, location volume, mission locks, override requests; global parameters `Wetness`, `SnowAmount`, `SnowLine`, `WindDir`, `WindStrength`, `Temperature`, `FoliageSeason`, `AspenGold`, `DustAmount`, `FireGlow` |
| Interactable data | character-animation | gameplay-missions, ai-behaviour, ui-ux, horses-wagons, audio-dialogue, cinematics | Handles, approach points, verbs, hold timings, carrier slots, mass, constraints, states, `CloseView` framings; `OnSmallContact` events for small hand work (US-ANI-08) |
| Conversation director API | audio-dialogue | gameplay-missions, cinematics, ai-behaviour, ui-ux, character-animation | Start, interrupt and resume conversations; line, caption and choice events; delivery types including `Sung`; threat interruptions from ai-behaviour |
| AI behaviour API | ai-behaviour | gameplay-missions, cinematics | Combat spaces, the essential set and authored escapes, encounter roles, surrender state, companion follow orders, and Archie's exclusion |
| Mission scripting API | gameplay-missions | cinematics, ai-behaviour | Objectives, triggers, encounters, checkpoints, mission sets, restart rules |
| Scene API | cinematics | gameplay-missions, audio-dialogue | Play, hand off, hold and release scenes; playable-scene verbs; variant selection; handoff blend timing and `MusicSilence` windows |
| Player pawn and camera | gameplay-missions | ui-ux, cinematics, audio-dialogue, ai-behaviour | The controlled character (Amos or Nell); `OnFocusChanged`, `GetLiveView`, `ResetToView`, camera facing; reads each interactable's `CloseView` (US-GPL-07) |
| Lint and CI rules | tools-pipeline | all | Each department supplies its rules; the framework runs them per change and nightly |

---

## Milestones

These merge the world architecture's M0–M4 with the character pipeline's prototypes and the bible's first playable slice. A milestone closes only when its exit criteria pass **in a packaged build on the reference laptop, plugged in after 15 minutes**.

| Milestone | Delivers | Exit criteria |
|---|---|---|
| M0 Foundations and engine gate | UE 5.8.x project, presets, frame pacing, CI with packaged builds, nightly perf on the laptop, World Partition and HLOD, laptop GI candidates, `IStoryState` with a debug beat picker, the engine-gate benchmark | The benchmark scene holds the Laptop budget with at least one GI path, or the engine choice goes back to the owner |
| M1 Mercy yard and P01 prototype | Mercy's yard switching between P01 and C4_04; the Atmosphere Director, weather with wetness, look cams; the C++ world-state core and saves; interactables, paired carry, active ragdoll, the conversation director, the supper handoff, prompts and subtitles, cover screens | The world architecture's seven first-deliverable criteria and the character pipeline's P01 tests T1–T10 |
| M2 Valley, seasons and the first slice | Full valley, four seasons, snow; horses, wagons, riding conversations; mission runtime and conduct; combat kit and allocation; Mercy daily life; paper interfaces and the front end; P02 and C1_01 | Golden paths within budget; P01, P02 and C1_01 playable end to end; the bible's slice test passes |
| M3 Fire and C5_04 | Fire System, Flash Governor, body carry, the 1891 memory with `LO_Memory1891`, playable scenes (C5_05), photosensitivity and accessibility certification | P02, C4_03 and C5_04 captures pass in SDR and HDR on Laptop and High; C5_04 completes with no failure by timing |
| M4 Full catalogue and floor | Every span layer and variant, the 1910 outcomes, the alternate site, the rail corridor at 20 m/s, the payroll crisis, craft interactions, the Lowest preset on the floor machine | The beat × outcome sweep is clean; all 36 required missions are buildable from the systems; Lowest holds 30 fps on the agreed floor laptop |

| M5 Full campaign and release | The remaining 33 required missions and the eight companion arcs scripted on the M0–M4 systems, the score, installer, crash reporting and patches, full-campaign regression | Every required mission completes in every outcome combination in a packaged build on the reference laptop; a new player finishes P01 to E04 without a blocking defect; the release build installs, updates and reports crashes |

M5's mission stories cover the code and scripting work only. They assume the art, performance capture, voice and music for each chapter arrive on the schedule in "What the code backlog does not build"; where those are late, a mission ships on greybox and `TEMP_` assets inside the studio, never to players.

### What the code backlog does not build

Finishing every story here gives working systems, the first slice and all missions scripted. A game that people can play end to end also needs production work that no code department owns:

- **Writing:** the full screenplay for 36 required missions and 16 companion missions. `docs/DIALOGUE_DRAFT.md` has one key scene per mission; the bible's 24 to 30 hours need roughly 40 times that.
- **Art:** the valley, Mercy in every state, Lark Siding, the county seat, the rail corridor, the 1891 memory, about 60 named characters and their wardrobes, horses, wagons and props, all original and with authored LODs for the laptop.
- **Performance capture and animation:** body and face capture for every scene and for locomotion and interaction sets.
- **Voice and music:** a cast to record every line, and an original score.
- **Localisation, ratings and legal:** translation, age rating and clearance. The game is an unofficial fan concept set in another company's world, so it cannot be sold, and any public release needs separate legal advice first.

Each needs its own team, budget and plan; none is estimated in engineer-weeks here.

---

## Epics

| Epic | Theme | Departments |
|---|---|---|
| EP-01 | Foundations and platform | engine-platform, tools-pipeline |
| EP-02 | Story state and persistence | narrative-systems |
| EP-03 | Living world: layers, seasons and weather | world-streaming |
| EP-04 | Light and look | rendering-lighting |
| EP-05 | Hands and bodies | character-animation |
| EP-06 | Horses and wagons | horses-wagons |
| EP-07 | People: behaviour and conversation | ai-behaviour, audio-dialogue |
| EP-08 | Missions and set-piece systems | gameplay-missions |
| EP-09 | Story scenes | cinematics |
| EP-10 | Interface and accessibility | ui-ux |
| EP-11 | Quality, performance and certification | qa-performance |
| EP-12 | Campaign production: every mission on the systems | gameplay-missions, with cinematics, audio-dialogue and ai-behaviour |
| EP-13 | Release | engine-platform, qa-performance |

---

## Story map

The source of truth for IDs, titles, owners, milestones and dependencies. Departments write the story text in `docs/backlog/stories/<PREFIX>.md`; the renderer checks those files against this table.

| ID | Title | Department | Epic | Milestone | Priority | Depends on |
|---|---|---|---|---|---|---|
| US-ENG-01 | Project bootstrap and module architecture | engine-platform | EP-01 | M0 | Must | none |
| US-ENG-02 | Scalability presets and the first-launch benchmark | engine-platform | EP-01 | M0 | Must | US-ENG-01 |
| US-ENG-03 | Locked 30 fps on the laptop: pacing, upscaling, power and shader precache | engine-platform | EP-01 | M0 | Must | US-ENG-01, US-ENG-02 |
| US-ENG-04 | The M0 engine gate | engine-platform | EP-01 | M0 | Must | US-ENG-02, US-ENG-03, US-WLD-01, US-REN-03, US-TLS-02, US-QA-01 |
| US-ENG-05 | Input platform layer: DualShock 4, keyboard and mouse, remapping | engine-platform | EP-01 | M1 | Must | US-ENG-01 |
| US-ENG-06 | Release builds: installer, crash reporting and patches | engine-platform | EP-13 | M5 | Must | US-ENG-04, US-TLS-02, US-UI-05, US-NAR-03 |
| US-NAR-01 | Read-only story-state interface and debug beat picker | narrative-systems | EP-02 | M0 | Must | US-ENG-01 |
| US-NAR-02 | World-state core in C++ with golden parity | narrative-systems | EP-02 | M1 | Must | US-NAR-01, US-TLS-01 |
| US-NAR-03 | Save system format 1 | narrative-systems | EP-02 | M1 | Must | US-NAR-02 |
| US-NAR-04 | Mission runtime | narrative-systems | EP-02 | M2 | Must | US-NAR-02, US-TLS-01 |
| US-NAR-05 | Conduct, witnesses and owed acknowledgements | narrative-systems | EP-02 | M2 | Must | US-NAR-04 |
| US-WLD-01 | World Partition, HLOD and predictive streaming | world-streaming | EP-03 | M0 | Must | US-ENG-01 |
| US-WLD-02 | World State Director and span layers | world-streaming | EP-03 | M1 | Must | US-NAR-01, US-WLD-01 |
| US-WLD-03 | Change policy and the never-in-view guarantee | world-streaming | EP-03 | M1 | Must | US-WLD-02, US-UI-04 |
| US-WLD-04 | State variants and mission sets | world-streaming | EP-03 | M1 | Must | US-NAR-01, US-WLD-02 |
| US-WLD-05 | Season Controller and baked seasonal foliage | world-streaming | EP-03 | M2 | Must | US-WLD-02, US-REN-01, US-NAR-02 |
| US-WLD-06 | Weather Controller and surface accumulation | world-streaming | EP-03 | M1 | Must | US-REN-01, US-NAR-03 |
| US-REN-01 | Atmosphere Director and MPC_World | rendering-lighting | EP-04 | M1 | Must | US-ENG-02, US-NAR-01 |
| US-REN-02 | Solar model, light units, exposure and the lamp library | rendering-lighting | EP-04 | M1 | Must | US-REN-01 |
| US-REN-03 | Laptop global illumination path and sun-bounce fill | rendering-lighting | EP-04 | M0 | Must | US-ENG-02, US-WLD-01 |
| US-REN-04 | Grading stack and the look-override registry | rendering-lighting | EP-04 | M1 | Must | US-REN-01 |
| US-REN-05 | Look-cam conformance and the colour-script report | rendering-lighting | EP-04 | M1 | Must | US-REN-01, US-TLS-02, US-QA-01 |
| US-REN-06 | Flash Governor | rendering-lighting | EP-04 | M3 | Must | US-REN-01, US-REN-04 |
| US-ANI-01 | Shared skeletons, retargeting and grip poses | character-animation | EP-05 | M1 | Must | US-ENG-01 |
| US-ANI-02 | Interactable data model and authoring tools | character-animation | EP-05 | M1 | Must | US-ANI-01 |
| US-ANI-03 | Locomotion and approach: motion matching, motion warping and hand IK | character-animation | EP-05 | M1 | Must | US-ANI-01, US-ANI-02 |
| US-ANI-04 | Active-ragdoll balance layer | character-animation | EP-05 | M1 | Must | US-ANI-01 |
| US-ANI-05 | Paired carry, doorway fit and constraint objects | character-animation | EP-05 | M1 | Must | US-ANI-02, US-ANI-03, US-ANI-04 |
| US-ANI-06 | Body carry and assisted walking | character-animation | EP-05 | M3 | Must | US-ANI-04, US-ANI-05 |
| US-ANI-07 | Character detail scaling: faces, cloth and update rates | character-animation | EP-05 | M2 | Must | US-ANI-01, US-ENG-02 |
| US-ANI-08 | Small hand work: envelopes, type, cups and tabletop objects | character-animation | EP-05 | M2 | Must | US-ANI-02, US-ANI-03 |
| US-HOR-01 | Horse identity, locomotion and rider sync | horses-wagons | EP-06 | M2 | Must | US-ANI-01, US-ANI-03, US-NAR-02 |
| US-HOR-02 | Horse behaviour: bond, fear, whistle and riding in formation | horses-wagons | EP-06 | M2 | Must | US-HOR-01 |
| US-HOR-03 | Wagons, teams and seat capacity | horses-wagons | EP-06 | M2 | Must | US-HOR-01, US-ANI-04 |
| US-AI-01 | Mercy daily life: schedules and routines on shared interactables | ai-behaviour | EP-07 | M2 | Must | US-ANI-02, US-NAR-02, US-WLD-02, US-ANI-08 |
| US-AI-02 | Combat AI, surrender and witnesses | ai-behaviour | EP-07 | M2 | Must | US-ANI-04, US-NAR-05, US-GPL-02 |
| US-AI-03 | Companions, essential characters and Archie's exclusion | ai-behaviour | EP-07 | M2 | Must | US-GPL-01, US-HOR-02 |
| US-AI-04 | Valley wildlife: animals, seasons and reactions | ai-behaviour | EP-07 | M2 | Must | US-HOR-01, US-WLD-01, US-WLD-05 |
| US-GPL-01 | Mission scripting toolkit and checkpoints | gameplay-missions | EP-08 | M2 | Must | US-NAR-04, US-WLD-04, US-UI-04 |
| US-GPL-02 | Restraint-first combat kit | gameplay-missions | EP-08 | M2 | Must | US-ANI-04, US-ENG-05, US-NAR-05 |
| US-GPL-03 | Physical allocation: envelopes, the fund and cargo | gameplay-missions | EP-08 | M2 | Must | US-ANI-02, US-NAR-04, US-UI-03, US-HOR-03, US-WLD-04, US-ANI-08 |
| US-GPL-04 | Fire System and fire light for C5_04 | gameplay-missions | EP-08 | M3 | Must | US-GPL-01, US-REN-02, US-REN-06, US-ANI-06 |
| US-GPL-05 | Rail corridor systems and the payroll crisis | gameplay-missions | EP-08 | M4 | Must | US-GPL-01, US-AI-02, US-WLD-01, US-CIN-03 |
| US-GPL-06 | Craft interactions: the press, typesetting and the letter | gameplay-missions | EP-08 | M4 | Must | US-ANI-02, US-UI-03, US-GPL-01, US-ANI-08 |
| US-GPL-07 | Player character controller and gameplay camera | gameplay-missions | EP-08 | M1 | Must | US-ANI-03, US-ENG-05 |
| US-GPL-08 | Free roam: mission starts, wayfinding, failure and retry | gameplay-missions | EP-08 | M2 | Must | US-GPL-01, US-GPL-07, US-UI-03, US-HOR-01, US-UI-04, US-AUD-04, US-AI-03, US-NAR-03 |
| US-GPL-09 | Chapter 1 missions: C1_02 to C1_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-06, US-CIN-03, US-AUD-04, US-AI-01, US-HOR-03, US-AI-03, US-UI-02, US-UI-04 |
| US-GPL-10 | Chapter 2 missions: C2_01 to C2_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-02, US-AI-02, US-CIN-03, US-REN-04, US-HOR-02, US-GPL-03, US-HOR-03, US-AI-03, US-AUD-04, US-AI-01, US-UI-02, US-ANI-08, US-GPL-17 |
| US-GPL-11 | Chapter 3 missions: C3_01 to C3_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-03, US-HOR-03, US-CIN-03, US-WLD-04, US-GPL-02, US-AI-02, US-AI-03, US-HOR-02, US-GPL-04, US-GPL-07 |
| US-GPL-12 | Chapter 4 missions: C4_01 to C4_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-05, US-GPL-03, US-ANI-06, US-CIN-03, US-GPL-06, US-REN-06, US-AI-03 |
| US-GPL-13 | Chapter 5 missions: C5_01 to C5_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-04, US-HOR-03, US-ANI-06, US-CIN-03, US-UI-04, US-GPL-03, US-GPL-02, US-AI-03 |
| US-GPL-14 | Chapter 6 missions: C6_01 to C6_05 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-GPL-06, US-CIN-03, US-UI-03, US-UI-04 |
| US-GPL-15 | Epilogue missions: E01 to E04 | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-WLD-05, US-CIN-03, US-AI-01, US-GPL-06, US-GPL-02, US-AI-02, US-HOR-03, US-UI-04 |
| US-GPL-16 | Companion stories: eight optional arcs | gameplay-missions | EP-12 | M5 | Should | US-GPL-08, US-AI-03, US-UI-03, US-HOR-03, US-GPL-06 |
| US-GPL-17 | Free-roam activities: fishing, cards, contests, hunting, deliveries and claims | gameplay-missions | EP-12 | M5 | Must | US-GPL-08, US-ANI-08, US-AI-04, US-HOR-02, US-GPL-02, US-UI-03 |
| US-GPL-18 | First slice missions: P01, P02 and C1_01 | gameplay-missions | EP-08 | M2 | Must | US-GPL-01, US-GPL-02, US-GPL-03, US-GPL-07, US-GPL-08, US-ANI-05, US-ANI-08, US-CIN-02, US-AUD-04, US-AI-01, US-HOR-02, US-REN-04, US-UI-03 |
| US-AUD-01 | Audio engine, voice streaming and soundscape | audio-dialogue | EP-07 | M1 | Must | US-ENG-01 |
| US-AUD-02 | Line database, screenplay import and localisation | audio-dialogue | EP-07 | M1 | Must | US-AUD-01, US-TLS-01 |
| US-AUD-03 | Conversation director: priority, interruption and resumption | audio-dialogue | EP-07 | M1 | Must | US-AUD-01, US-AUD-02 |
| US-AUD-04 | Concurrent, riding and working conversations, and barks | audio-dialogue | EP-07 | M2 | Must | US-AUD-03, US-HOR-02 |
| US-AUD-05 | Score and music director | audio-dialogue | EP-07 | M2 | Must | US-AUD-01, US-NAR-02, US-HOR-01, US-UI-04, US-CIN-02 |
| US-CIN-01 | Real-time story scenes on live world state | cinematics | EP-09 | M1 | Must | US-NAR-01, US-AUD-03, US-ANI-01, US-UI-04, US-WLD-03, US-REN-01 |
| US-CIN-02 | Seamless handoffs between play and scene | cinematics | EP-09 | M1 | Must | US-CIN-01, US-ANI-03 |
| US-CIN-03 | Playable scenes, variant performances and camera language | cinematics | EP-09 | M3 | Must | US-CIN-02, US-ANI-04, US-ANI-07, US-UI-05, US-GPL-01, US-ANI-08 |
| US-UI-01 | Prompts and input-device symbols | ui-ux | EP-10 | M1 | Must | US-ENG-05, US-ANI-02 |
| US-UI-02 | Subtitles, captions and dialogue choices | ui-ux | EP-10 | M1 | Must | US-AUD-03 |
| US-UI-03 | Paper interfaces: journals, fund book, slate, documents and map | ui-ux | EP-10 | M2 | Must | US-NAR-02, US-UI-01 |
| US-UI-04 | Cover screens: chapter cards, fades and the continuous-sequence warning | ui-ux | EP-10 | M1 | Must | US-ENG-01 |
| US-UI-05 | Front end, settings, accessibility and remapping | ui-ux | EP-10 | M2 | Must | US-ENG-02, US-ENG-05 |
| US-TLS-01 | World-state import and editor validation | tools-pipeline | EP-01 | M1 | Must | US-ENG-01, US-TLS-02 |
| US-TLS-02 | CI, packaged builds, nightly laptop runs and content lint | tools-pipeline | EP-01 | M0 | Must | US-ENG-01 |
| US-QA-01 | Performance automation on the reference laptop | qa-performance | EP-11 | M0 | Must | US-TLS-02, US-ENG-03 |
| US-QA-02 | Beat × outcome sweep | qa-performance | EP-11 | M1 | Must | US-WLD-02, US-WLD-04, US-REN-05, US-WLD-03, US-NAR-02 |
| US-QA-03 | Photosensitivity and accessibility certification | qa-performance | EP-11 | M3 | Must | US-REN-06, US-UI-05, US-GPL-04, US-UI-02 |
| US-QA-04 | Playtest programme | qa-performance | EP-11 | M1 | Must | US-ANI-05, US-CIN-02 |
| US-QA-05 | Full-campaign regression and release sign-off | qa-performance | EP-11 | M5 | Must | US-QA-02, US-QA-03, US-QA-04, US-ENG-06, US-GPL-09, US-GPL-10, US-GPL-11, US-GPL-12, US-GPL-13, US-GPL-14, US-GPL-15, US-GPL-16 |

---

## Story template

Every story uses exactly this shape, in this order. The renderer rejects a story that is missing a field or section. Write for an engineer who joins tomorrow: name the files, IDs, numbers and missions; no "etc.", no "as appropriate".

```markdown
## US-XXX-NN: Title from the story map

- **Department:** Department name (`agent-name`)
- **Epic:** EP-NN Epic name
- **Milestone:** M0 to M5
- **Priority:** Must, Should or Could
- **Estimate:** L / M / H engineer-weeks (low / likely / high)
- **Depends on:** story IDs from the story map, or none
- **Traces to:** requirement and decision IDs (INT-04, D-WS-04, …) and document sections
- **Missions:** mission IDs this unblocks, or "all"

**Story.** As a <player, designer, artist, engineer, writer, QA lead or producer>, I want <capability>, so that <outcome tied to the story or the laptop>.

**Context.** Why this exists, which story moments depend on it, and what already exists in the repository.

**Scope.**
- What is built, as concrete deliverables (classes, data assets, tools, test maps).

**Acceptance criteria.**
1. Given …, when …, then … (measurable; on the reference laptop in a packaged build where performance or look is involved).

**Technical approach.**
- Engine features, data flow, key classes, where it plugs into the contracts.

**Budgets and headroom.**
- Budget: its share of frame time, threads, memory and load time on the reference laptop.
- Capacity headroom: the scale it is built for beyond today's content.
- Extension headroom: what can be added later without rework.
- Schedule headroom: why the high estimate is what it is.

**Test plan.**
- Automated tests, functional tests, test maps, and how QA proves each acceptance criterion.

**Out of scope.**
- What a neighbouring story or a later milestone covers.

**Risks and open questions.**
- Risk, mitigation, and any question for the owner or the writers.
```

### Writing rules for story files

- One file per department, `docs/backlog/stories/<PREFIX>.md`, starting with the line `# <Department name> stories`, a blank line, one short paragraph naming the owner agent and what the department covers, then its stories in ID order.
- ID, title, department, epic, milestone, priority and dependencies match the story map exactly. If a department thinks the map is wrong, it keeps the map's values and tells the producer.
- Estimates read `4 / 6 / 9 engineer-weeks (low / likely / high)`, likely at most 8.
- "Budgets and headroom." has four bullets starting `Budget:`, `Capacity headroom:`, `Extension headroom:` and `Schedule headroom:`.
- 4 to 8 acceptance criteria, numbered, in Given / when / then form.
- "Traces to" and the story text use only requirement IDs that exist (`D-CH-*`, `D-WS-*`, `RIG-*`, `CLO-*`, `CAP-*`, `INT-*`, `INP-*`, `PHY-*`, `DLG-*`, `CIN-*`, `HRS-*`, and P01 tests written as "P01 test T5"); documents are cited as "WORLD_STREAMING_ARCHITECTURE.md §4". Only the bible's mission IDs.
- 700 to 1,100 words per story. Real numbers, file names, classes and missions; plain English; no "etc.".
- For the renderer: no tables, no HTML, no nested lists, no line starting with `#` except the file title and story headings, and no `|` character anywhere. Code identifiers in backticks; a hex colour never starts a line.

---

## Estimation

- **Unit:** engineer-weeks, three points: low, likely, high. One engineer-week is five focused days of one engineer, including tests and review, excluding art and capture time.
- **Planning:** milestones are planned on the likely figure; the schedule risk of the milestone is the sum of (high − likely) across its stories.
- **Split rule:** a story whose likely estimate exceeds 8 engineer-weeks is split along a seam that ships value on its own, unless the department explains why it can't be.

## Headroom policy

Every story states four kinds of headroom; the reviewers reject a story that leaves one out.

| Kind | Minimum |
|---|---|
| Budget | Designed to land at or under **85%** of its allocation in the world architecture's tables (frame time, threads, memory, load time), so the 4.8 ms GPU headroom line on the laptop is never spent by accident |
| Capacity | Data and runtime structures sized for at least **2×** today's content (missions, objects, layers, characters, lights), and **10×** for text data such as dialogue lines and journal entries |
| Extension | Names the things that can be added later without rework: new missions, new verbs, new weather, a UE6 port, co-op authority, more presets |
| Schedule | A high estimate that covers the story's named risks; at least 20% of each milestone stays unallocated |

## Definition of Ready

1. One owning department and agent; the story matches its row in the story map.
2. Every requirement or decision it traces to exists in the source documents.
3. Acceptance criteria are measurable and say where they are measured.
4. Dependencies exist and belong to the same or an earlier milestone.
5. `technical-director` has reviewed contracts and budgets; `qa-performance` has reviewed the acceptance criteria and test plan.
6. It respects the house rules: facts never change with outcomes, no meters, original work only, restraint around death, accessibility, Archie out of combat spaces.

## Definition of Done

1. Code in C++ with data assets; Blueprint only as thin glue; reviewed by a second engineer.
2. Automated tests merged and passing in CI; lint rules for the story added to the content lint where it introduces a rule.
3. Every acceptance criterion signed off by `qa-performance` with evidence from a packaged build on the reference laptop where performance or look is involved.
4. Budgets measured plugged in after 15 minutes (20 for character-pipeline tests), with the numbers recorded on the story.
5. No `TEMP_` asset reachable from a shipping configuration.
6. Documentation updated in the owning source document, and its rendered page rebuilt by its script.
