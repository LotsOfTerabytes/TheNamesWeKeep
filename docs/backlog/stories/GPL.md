# Gameplay and missions stories

Owned by the `gameplay-missions` agent. The department turns the bible's mission records into play: the scripting toolkit every mission is built from, the restraint-first combat kit, choices made by handling things rather than picking from menus, the C5_04 Fire System and its light (shared with `rendering-lighting`), the rail corridor and the C4_03 payroll crisis, and the craft work at the press and the letter desk. It writes story state only through the mission runtime and never sets a fact.

## US-GPL-01: Mission scripting toolkit and checkpoints

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-04, US-WLD-04, US-UI-04
- **Traces to:** D-WS-02, D-WS-04, D-WS-05, D-CH-04, D-CH-14, D-CH-15, PHY-09, INT-13, DLG-11; STORY_BIBLE.md, Game structure and mission rules; STORY_BIBLE.md, Mission data contract; WORLD_STREAMING_ARCHITECTURE.md §2
- **Missions:** all

**Story.** As a mission designer, I want one data-driven toolkit of objectives, triggers, encounters, approaches, checkpoints, mission sets and fail rules on top of the mission runtime, so that all 36 required and 16 companion missions are built from the bible's reusable activities without per-mission code, and no mission can write a fact or strand the player.

**Context.** `world-state/data/missions.json` holds 52 records (36 required, 16 companion from `A_ROSA_1` to `A_GRAVES_2`) with 135 stages, 16 marked checkpoints, 11 approaches, five failure conditions (`protected_harmed`, `amos_incapacitated`, `nell_incapacitated`, `witness_lost`, `coach_escapes`) and a `restartFrom` stage each. The reference build in `world-state/src/world.js` shows the runtime's writes (`startMission`, `reachStage`, `choose`, `chooseApproach`, `completeMission`, `failMission`, `recordConduct`, `addLedger`, `addFund`); `failMission` truncates the journal to the last checkpoint. The bible asks that a lost witness during an escort restarts from a nearby checkpoint, that attacks on protected residents fail and restart, and that C5_04 and C5_05 run as an announced continuous sequence once expiring companion stories are resolved. This story provides the Mission scripting API that `ai-behaviour`, `cinematics`, US-GPL-04 and US-GPL-05 build on.

**Scope.**
- `UTNWKMissionDirector`, a game-instance subsystem in `TNWKMissions` that binds a script asset to its runtime record and owns the active mission.
- `UMissionScriptAsset` per record, its stage graph using the record's stage IDs exactly, with journal text keys for US-UI-03.
- Triggers as C++ classes with data parameters: volume, interactable state, conversation event, scene event, actor state (surrendered, incapacitated, seated), `IStoryState` condition, clock window.
- `UEncounterAsset`: spawn groups, roles, AI profiles handed to `ai-behaviour`, a combat-space tag and a population cap.
- Approach bindings that call `chooseApproach` and switch branches.
- Checkpoints from the record, plus restart anchors: physical-only respawn points inside a checkpoint stage, valid until the next runtime write.
- Fail rules mapping each condition to detectors and `failMission`, with a physical snapshot restore.
- Mission-set activation and release through world-streaming's resolver.
- The continuous-sequence gate before C5_04, a coverage commandlet, lint rules and a debug overlay.

**Acceptance criteria.**
1. Given all 52 records imported by US-TLS-01, when `TNWK.Missions.Coverage` runs in CI, then every stage, approach, choice, failure condition and `restartFrom` is bound in its script asset, and an unbound one fails the change with the mission and stage ID.
2. Given grey-box scripts generated from the 36 required mission records (stage graphs only, no encounters, scenes or dressing), when a bot plays each with the reference build's test-playthrough choices, then the journal is event-for-event identical to the reference build's, and the write guard reports zero story writes from outside the runtime.
3. Given the C2_04 escort, when the clerk is lost, then `witness_lost` fires, the runtime restarts from `find_clerk`, and within 3 s behind a fade on the reference laptop the player stands at the last valid restart anchor, no more than 40 m from the loss, with interactables and encounters restored.
4. Given a save before C5_04 with a companion arc unfinished, when the player reaches C5_04's start, then US-UI-04's warning names each expiring arc by title, nothing starts until the player confirms, and declining leaves free roam, the journal and the clock unchanged.
5. Given a mission with a mission set, when it starts and ends, then the set is activated and released through the resolver, and the never-in-view log records zero violations over the M2 golden paths.
6. Given any mission asset, when lint runs, then it fails with the rule name for `archie` in a combat-tagged encounter, a timed fail rule in C5_04 or any rescue stage, a timed choice in C2_05, C6_01 or C6_05, or a restart anchor after a runtime write in the same stage.
7. Given the P02 roadside and C1_01 encounters in a packaged build on the reference laptop, plugged in after 15 minutes, with 24 triggers and 12 spawned actors, then the director costs at or under 0.5 ms average and 1.0 ms peak on the game thread.

**Technical approach.**
- The director holds no story state: it reads `IStoryState` and writes only through the mission runtime API. A Development-build write guard asserts on any other path to the journal, so facts stay computed (D-WS-02).
- Nodes and triggers are data over a small set of C++ classes (D-CH-04); Blueprint only fires named triggers.
- Restart: the director calls `failMission(reason)`, restores the physical snapshot recorded at the returned checkpoint, then places the player at the latest valid anchor, all behind the Cover API so nothing changes in view (D-WS-04).
- An attack on a protected person returns a fail result from `recordConduct`; in a mission the director restarts from the checkpoint, in free roam it applies `lastSafe` from `conduct.json` (D-WS-05).
- Escorts declare essential roles; a lethal state on one raises its failure condition and an authored escape or restart, never visible invulnerability (D-CH-14, PHY-09).
- Timers are a node type on a lint allow list that never includes C2_05, C5_04, C6_01 or C6_05 (INT-13, DLG-11). Archie's exclusion is checked here and enforced at runtime by US-AI-03 (D-CH-15).

**Budgets and headroom.**
- Budget: 0.6 ms of gameplay's 2.0 ms game-thread share allocated, landing at or under 0.5 ms (83%), with every mission script inside it (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); 60 MB of the gameplay, script and interface memory line allocated, landing at or under 50 MB for the active and one prefetched script; restarts within the proposed 3 s checkpoint-restart line, landing at or under 2.55 s, the layer swap inside the 1.5 s cover hold.
- Capacity headroom: sized for 104 records, 270 stages, 64 simultaneous triggers and 32 encounter actors, twice today's content and the largest planned encounter.
- Extension headroom: new triggers and nodes are subclasses; new failure conditions are data plus one detector; new missions need no code; interfaces take a player index for co-op authority; C++ and data assets port to UE6.
- Schedule headroom: the high estimate of 10 covers a second pass on snapshot restore when carried objects and wagons join it, and rework if the runtime's checkpoint shape changes during US-NAR-04.

**Test plan.**
- `TNWK.Missions.Coverage`, `TNWK.Missions.GoldenParity` and `TNWK.Missions.WriteGuard` run per change in CI.
- One functional map per failure condition, including the C2_04 escort, measured on the reference laptop with US-QA-01's harness.
- A save matrix runs the C5_04 gate with every combination of finished and unfinished arcs from `arcs.json`; seeded bad assets prove each lint rule.

**Out of scope.**
- The runtime, conduct assessment and freeze points (US-NAR-04, US-NAR-05); layer and variant resolution (US-WLD-04); warning and cover screens (US-UI-04); AI inside encounters (US-AI-02, US-AI-03); mission content beyond grey-box scripts.

**Risks and open questions.**
- Risk: an anchor could leave the player past a story write after a restart. Mitigation: anchors expire at the next runtime write, by lint and runtime assert.
- Risk: snapshots grow with carried objects. Mitigation: only actors tagged by the script, at most 256 per checkpoint.
- Resolved 10 December 2026: US-UI-04 is in the map's dependencies.
- Blocking before criteria 1 and 3 are built: the owner and writers decide whether a restart uses the record's `failure.restartFrom` or the latest checkpoint reached (they differ in P01, P02 and C4_03; see US-NAR-04). The toolkit follows the Node reference build until then.
- Open question for the owner: may the continuous-sequence warning be skipped on a later playthrough?

## US-GPL-02: Restraint-first combat kit

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-04, US-ENG-05, US-NAR-05
- **Traces to:** PHY-02, PHY-03, PHY-04, PHY-05, PHY-08, PHY-09, PHY-11, D-CH-08, D-CH-13, D-CH-15, D-CH-18, D-WS-05, INP-02, INP-04, INP-07, INP-08; STORY_BIBLE.md, Game structure and mission rules; CHARACTER_PIPELINE_REQUIREMENTS.md §5
- **Missions:** P02, C1_01, C2_04, C3_03, C4_03, C4_05, C5_04, E03

**Story.** As a player, I want to stop men with my hands and my voice as convincingly as with a gun, and to use a firearm with restraint when I must, on a DualShock 4 or on keyboard and mouse, so that C1_01 can be finished without a death and every act I commit is remembered by the story's own rules.

**Context.** The bible says encounters support avoidance, intimidation, retreat or lethal force where credible, that surrendered enemies remain people the story accounts for, and that the player cannot become an unacknowledged serial murderer. PHY-03 asks for shove, grapple, disarm, tackle, restrain and intimidate that look as good as shooting and read at 10 m, tested by completing C1_01 without a lethal action. Bea's rules in the dialogue draft end "Nobody shoots." `world-state/data/conduct.json` defines the acts (`threaten`, `assault`, `rob`, `kill` and others), victim classes and protected classes. US-ANI-04 gives bodies balance and stumble; US-ENG-05 gives the input roles.

**Scope.**
- `UTNWKCombatComponent` with six moves as data assets: shove, grapple, disarm (from a grapple or at arm's length), tackle (from a run), restrain (a grappled or surrendered person) and intimidate (voice and posture, weapon raised or not).
- Firearms: holstered, raised and aimed states; revolver, rifle and shotgun assets; a `Drop` verb leaving the weapon as an interactable (C5_04).
- Aim assist off, low or standard; it slows the reticle near a body and never snaps to a head.
- Proposed default roles for US-ENG-05 and US-UI-01: L2 raise and aim, R2 fire, R1 shove on a press and grapple on a hold, R1 from a run tackles, Square disarms, Cross restrains, L1 intimidates; a matching keyboard and mouse map.
- A conduct reporter, a time guard, an essential-harm filter, a protected-person filter, and a test map mirroring C1_01's `stop_coach`.

**Acceptance criteria.**
1. Given C1_01 in a packaged build on the reference laptop with a DualShock 4, when a tester completes `stop_coach` with only the six non-lethal moves, then the mission completes and the journal holds no `kill` act for C1_01.
2. Given clips of each non-lethal move captured 10 m from the action at 1080p on the Laptop preset, when 20 playtesters new to the game watch them, then at least 16 name each move correctly.
3. Given golden runs of P02, C1_01 and C3_03, when the player aims, fires or performs any move, then global and per-actor time dilation stay at 1.0 on every frame outside the pause menu.
4. Given the C1_01 run on keyboard and mouse with no controller, then every move, aim and shot is available, every hold adjusts from 0.3 to 2.0 s or works as a toggle, and nothing needs repeated presses.
5. Given an act landing on a hostile, security man, lawman, worker, civilian or surrendered person, then exactly one `recordConduct` call carries the act and class from `conduct.json`; an act on a protected person plays no injury and passes the fail result to the mission director.
6. Given Nell, Rosa or a required witness in the line of fire during an escort, when the player fires on them, then no hit reaction plays and the essential-harm event restarts from the nearest checkpoint.
7. Given C1_01 on the reference laptop plugged in after 15 minutes with six bodies in active ragdoll, then the kit costs at or under 0.4 ms average on the game thread and the frame holds 30 fps with p99 within 33.3 ms.

**Technical approach.**
- Moves are paired animations warped onto the target with a handoff to US-ANI-04's balance layer for stumble and recovery (PHY-02). Each has an anticipation of at least 0.25 s and a silhouette chosen for 10 m; non-lethal hits never use a death ragdoll (PHY-05).
- A grapple resolves by holding a direction for the player's hold length, or a toggle, never by tapping (D-CH-08).
- Aiming at a person reports `threaten`, a wounding shot `assault`, a fatal one `kill`. Deaths use a short authored library; physics only settles the body, with no slow motion and no camera change (D-CH-13, PHY-08).
- Surrender belongs to `ai-behaviour`; the kit reads it so restraint works and a shot on a surrendered man reports the `surrendered` class (PHY-04).
- The protected-person filter removes aim assist from players, principals and residents and blocks hit reactions before they play, so Archie is never shown hurt (D-CH-15).
- `UTNWKTimeGuard` asserts time dilation each frame in Development builds; shipping builds clamp it. Witnesses come through `IWitnessProvider`, stubbed until US-AI-02.

**Budgets and headroom.**
- Budget: 0.5 ms of the 20 ms game thread allocated, landing at or under 0.4 ms (80%); active ragdoll inside PHY-11's six-body budget held by US-ANI-04; combat animation data at or under 34 MB, 85% of a 40 MB share of the 0.5 GB animation line (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits).
- Capacity headroom: 12 simultaneous combatants and twelve move types, twice C3_03's planned ambush and today's six moves.
- Extension headroom: new moves, weapons and Nell's set for C3_01 and E03 are data on the same component; new conduct acts need a `conduct.json` entry and a mapping; other controllers slot into US-ENG-05's roles.
- Schedule headroom: the high estimate of 10 covers a second readability pass after the first panel and integration churn with the in-house balance layer.

**Test plan.**
- `TNWK.Combat.TimeGuard`, `TNWK.Combat.ConductMapping` (every act against every class) and `TNWK.Combat.ProtectedFilter` in CI.
- A bot completes `stop_coach` non-lethally on both input devices; US-QA-04 runs the 10 m panel; US-QA-01 records cost on the reference laptop.

**Out of scope.**
- Enemy AI, surrender and witnesses (US-AI-02); restarts and fail rules (US-GPL-01); horses under fire (US-HOR-02); prompts (US-UI-01).

**Risks and open questions.**
- Risk: non-lethal moves feel weaker, so players default to guns. Mitigation: they resolve faster than raising and aiming, and the panel gates the story.
- Risk: grapples look stiff. Mitigation: per-region strength limits with a pure-animation fallback.
- Resolved 10 December 2026: US-NAR-05 is in the map's dependencies.
- Open question for the writers, needed for the M2 slice (US-GPL-18), not for the start: does Bea answer a killing in C1_01? D-WS-05 owes an acknowledgement; the line is theirs.

## US-GPL-03: Physical allocation: envelopes, the fund and cargo

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 3 / 5 / 7 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-02, US-NAR-04, US-UI-03, US-HOR-03, US-WLD-04, US-ANI-08
- **Traces to:** INT-04, INT-09, INT-10, INT-12, HRS-07, D-CH-04, D-CH-08, D-CH-10, D-WS-02, D-WS-04, INP-04; STORY_BIBLE.md, Choices the game remembers; STORY_BIBLE.md, First playable slice; CHARACTER_PIPELINE_REQUIREMENTS.md §10
- **Missions:** C1_01, C2_02, C3_03, C5_02

**Story.** As a player, I want to make the story's allocation choices with my hands, sorting named wage envelopes, handling the fund and loading cargo after everyone has a seat, so that what I chose and whom it cost is something I did and can see on the next return to Mercy, never a coloured option in a menu.

**Context.** The bible names the wage packets and protecting people during evacuation among the pivotal allocation decisions, and wants each consequence legible on the next return. C1_01's record has one action choice, `c1_01.wage_packets` (`returned` or `kept`), whose effects add restitution against `harm.wages` or $41 of illegitimate money to the fund. The dialogue draft shows buff envelopes, each with a name and amount, beside the company cash. `objects.json` shows the result on the next entry: the strongbox holds packets name-up or is bare, and the fund jar is low, half or full. C5_02's `c5_02.cargo` is a multi choice of `tools`, `household_goods` and `provisions`, capped by `c5_02.cargo_slots` (1 to 3, frozen at start from readiness; people always fit). The bible forbids using children as a punishment for missed side tasks.

**Scope.**
- C1_01 `allocate` stage: company cash as one unnamed bundle and each named envelope as its own interactable, read in a close camera. Two destinations, proposed to writers and art: the coach's pay satchel for the camp clerk, or Bea's saddlebag. Placing the tied bundle commits the choice.
- `UAllocationSurface`: turns a completed physical act into exactly one runtime write (`choose`, `addFund` or `addLedger`), configured per mission as data.
- Fund handling in Mercy: money from the strongbox for supplies, subscription money into the jar, each an `addFund` entry with a kind from `tracks.json`; gameplay ledger entries such as `food_retained` within the chapter cap.
- C5_02 seating and cargo, built and proven in M2 on the grey-box test map `TM_C5_02_Convoy` with US-HOR-03's seats; US-GPL-13 integrates it with C5_02's content in M5. Residents seated first, then tools, household goods and provisions loaded as physical piles by paired carry with Tom or Rosa.
- A neutral presentation rule set and its lint.

**Acceptance criteria.**
1. Given C1_01's `allocate` stage, when the player opens the strongbox, then each named envelope is a separate interactable whose name and amount read at no less than 20 px at 1080p in the close camera, and the company cash lies apart as one unnamed bundle.
2. Given the tied bundle placed in the satchel or the saddlebag, when the hold completes, then exactly one `choose` call writes `c1_01.wage_packets` as `returned` or `kept`, and no other path writes that flag.
3. Given either choice, when Amos next enters Mercy, then the strongbox and fund jar show the variants `objects.json` resolves, revealed on entry and never in view.
4. Given every allocation surface, when an interface review and an automated material and prompt scan run, then no prompt, outline, highlight, sound or rumble differs between options and no number or bar shows restitution, readiness or trust.
5. Given the grey-box test map `TM_C5_02_Convoy` with US-HOR-03's convoy at each readiness band, then every resident has a seat on every band, the `cargo` stage cannot begin until all are seated, and the wagon beds accept at most `c5_02.cargo_slots` piles.
6. Given the test convoy leaves, then one `choose` call for `c5_02.cargo` lists the loaded piles, and no child is ever a pile, a withheld seat or the subject of a cargo prompt.
7. Given a supplies purchase and a subscription deposit in free roam, when each hand action completes, then exactly one `addFund` entry with a valid kind is written and the jar changes only on the next entry.

**Technical approach.**
- Surfaces listen to interactable state events from US-ANI-02 and call the runtime; they never write flags themselves (D-WS-02).
- The bundle is one carryable of child envelopes. An envelope taken out to read goes back before the bundle can be placed, because the record holds one value.
- Prompts use plain verbs (`Read`, `Tie`, `Put in the satchel`, `Put in the saddlebag`, `Load`, `Unload`), holds adjustable or toggled (INT-12, D-CH-08); rumble marks physical contact only (INP-04).
- Cargo uses paired carry and safe set-down (INT-04, INT-10); wagon beds expose slots from US-HOR-03. The system asserts seats at least equal residents; if a wagon is short, the "people always fit" rule adds seats and never removes a person.

**Budgets and headroom.**
- Budget: 0.12 ms of the 20 ms game thread allocated, landing at or under 0.1 ms (83%); 18 MB of the gameplay, script and interface line allocated, landing at or under 15 MB for props and close-camera data.
- Capacity headroom: 64 items and 8 destinations per surface, twice the largest planned case (C5_02's piles across three wagons), and any number of surfaces per mission.
- Extension headroom: C2_02's stove and tools, C3_03's returned contribution, the C4_04 inventory and companion missions reuse the surface as data; new destinations and fund kinds need no code.
- Schedule headroom: the high estimate of 7 covers wiring the test convoy to US-HOR-03's seats and a second envelope-readability pass; the C5_02 content integration is US-GPL-13's.

**Test plan.**
- `TNWK.Allocation.SingleWrite` (one write per commit, every surface) and `TNWK.Allocation.Neutrality` (materials, prompts, rumble per option) in CI.
- Functional maps for C1_01's `allocate` stage and `TM_C5_02_Convoy` with readiness forced low, mid and high.
- QA reads envelope text on the reference laptop at 60 cm and records frame cost.

**Out of scope.**
- The fund book (US-UI-03); wagon seats and driving (US-HOR-03); variant display (US-WLD-04); the supper scene (US-CIN-01).
- C5_02 itself, with its snow, roster and residents boarding in the real yard (US-GPL-13, M5); C1_01's full mission around the `allocate` stage (US-GPL-18, M2).

**Risks and open questions.**
- Risk: players miss that the envelopes can be read. Mitigation: Amos reads the first aloud as the stage opens, as in the dialogue draft.
- Resolved 10 December 2026: US-HOR-03 and US-WLD-04 are in the map's dependencies; the C5_02 proof runs on the test map in M2, so this story closes in its own milestone, and US-GPL-13 integrates it.
- Open question for the writers: should returning some envelopes and keeping others be possible? It would need a new outcome in `missions.json`.

## US-GPL-04: Fire System and fire light for C5_04

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M3
- **Priority:** Must
- **Estimate:** 6 / 8 / 11 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-01, US-REN-02, US-REN-06, US-ANI-06
- **Traces to:** INT-06, INT-08, INT-13, PHY-06, PHY-07, PHY-10, HRS-05, D-CH-13, D-CH-14, DLG-14; WORLD_STREAMING_ARCHITECTURE.md §3; WORLD_STREAMING_ARCHITECTURE.md §7; STORY_BIBLE.md, Chapter Five
- **Missions:** P02, C2_01, C5_04

**Story.** As a player, I want the Black Creek archive to burn on a fixed, readable timeline whose smoke and light shape my path while I lift the bar and carry people out, so that the rescue can never be lost by timing and my earlier preparation shows in routes and injuries, on the laptop and without flashes.

**Context.** In C5_04 Amos again stands outside a burning building with people behind a barred door; this time he drops the weapon, lifts the bar, braces the exit and carries people out. The rescue is mandatory: preparation changes injuries, belongings and evidence, never success, and INT-13 forbids failure by timing. The world architecture §7 specifies burn zones with fuel, ignition time and spread links, a deterministic authored timeline, four zone states, smoke driving visibility, coughing and carry speed, at most one shadowed key light per burning zone in view and four in total on the laptop, light leaking through door gaps, 3:1 contrast for the door hardware on every preset, large-area flicker below 3 Hz, and smoke at half resolution within four full-screen overdraw layers. Only the Fire System may create `FireSource` lights (US-REN-02). The P02 memory, reused in C2_01, plays the 1891 fire as a fixed playback.

**Scope.**
- `UBurnZoneAsset`: volume, fuel class, ignition offset, spread links, state times for smouldering, burning, impassable and collapsed, smoke rate and a critical-path tag.
- `UFireTimelineAsset`: the archive's authored graph plus preparation modifiers read from `IStoryState` (readiness band, companion-route flags) that shift non-critical state times and open ally routes.
- `ATNWKFireDirector`: advances zone states, publishes smoke density, and drives Niagara flames, embers, lit smoke, heat distortion and light-leak cards on the door hardware kit.
- A fire light manager: `FireSource` lights only, one shadowed key per burning zone in view, a reserved fire-leak key on the barred door, and fire intensity submitted to the Atmosphere Director for `FireGlow`.
- Flicker under 3 Hz with a damping input from the Flash Governor.
- Smoke-driven carry speed for US-ANI-06, cough barks, heat bracing within 2 m (PHY-07), horse refusal (HRS-05), a seeded playback mode for P02 and C2_01, and a grey-box archive map.

**Acceptance criteria.**
1. Given C5_04 in a packaged build, when a bot never presses early or releases, idles 20 minutes at each stage, or plays at each readiness band, then the mission completes every time and no critical-path zone becomes impassable or collapsed before `carry` completes.
2. Given the same story state and inputs, when C5_04 runs 100 times and is saved and reloaded at each checkpoint, then the zone-state sequence hash is identical every run.
3. Given readiness low, mid and high, then each band opens the ally routes and sets the injury states its data table specifies, and all three complete the rescue.
4. Given C5_04's look cams on Lowest, Laptop and High, then the strap hinges, stirrups and bar hold at least 3:1 contrast against the door leaf; Laptop shows at most one shadowed fire light per burning zone in view and four in total, Lowest at most two.
5. Given the content check, then any ember-range light not created by the Fire System fails, and no character ever carries a fire effect or stands inside a zone when it becomes burning.
6. Given C5_04 captures in SDR and HDR on Laptop and High, when US-REN-06's analyser runs, then all pass, with large-area fire light below 3 Hz and below the 20 cd/m² swing.
7. Given the worst C5_04 view on the reference laptop plugged in after 15 minutes, then flames, embers and smoke cost at or under 2.1 ms GPU, shadowed local lights (fire keys included) stay at or under US-REN-02's 1.4 ms, particle memory is at or under 51 MB, simulation at or under 0.3 ms game thread, and the frame holds 30 fps with p99 within 33.3 ms.
8. Given the densest smoke, then carried and walking rescued people move at no less than 60% of clear-air speed.

**Technical approach.**
- Critical-path zones advance only on stage events (`doors`, `lift_bar`, `brace`, `carry`), never on elapsed time; other zones follow the authored clock. INT-13 holds by construction.
- Determinism: an integer-millisecond timeline, fixed update order and seeded visual noise only; no physics-driven spread (PHY-10).
- Nobody burns: a zone holds at smouldering until its occupants leave; harm is a PHY-06 injury state from the timeline's data, never a burning visual (D-CH-13).
- The fire-leak key is reserved first on every preset; other shadowed keys go to burning zones by screen coverage. The Atmosphere Director stays the only writer of `MPC_World`.
- Smoke overdraw is counted per frame and distant emitters fade first; High adds local volumetric fog volumes.
- Captions for voices behind the door and the bar dropping go to US-UI-02 (DLG-14).

**Budgets and headroom.**
- Budget: under the C5_04 Fire System lock, 2.5 ms of the 3.0 ms translucency line allocated to fire and smoke (light snow keeps 0.5 ms and nothing else runs), landing at or under 2.1 ms (84%); fire's shadowed lights take slots from US-REN-02's pool of four on the Laptop preset and are costed inside its 1.4 ms shadowed share, so this story claims no separate shadow time; 0.35 ms game thread allocated inside gameplay's 2.0 ms share, landing at or under 0.3 ms; particle memory 60 MB of the 0.1 GB effects line, landing at or under 51 MB, beside weather's 24 MB and ambient effects' 16 MB (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits).
- Capacity headroom: 48 burn zones and 96 spread links per building, twice the archive's planned 24 zones, and 16 fire lights before culling.
- Extension headroom: new burning buildings, free-roam fires and new fuel classes are data; High-only volumetrics add detail without changing the look.
- Schedule headroom: the high estimate of 11 covers two lighting passes with `rendering-lighting` to reach 3:1 on Lowest and a Flash Governor tuning loop before the M3 exit.

**Test plan.**
- `TNWK.Fire.NoTimingFail` (idle and early-release bots, every band), `TNWK.Fire.Determinism`, `TNWK.Fire.NoBurningPeople` and the ember-range check in CI.
- Nightly look cams on all presets measure contrast; US-QA-03 runs the analyser in SDR and HDR; US-QA-01 profiles the worst view.

**Out of scope.**
- The Flash Governor and lamp library (US-REN-06, US-REN-02); body carry (US-ANI-06); Harker's capture and C5_05 (US-CIN-03); archive art.

**Risks and open questions.**
- Risk: smoke overdraw near the door breaks the budget. Mitigation: the door view is the profiled case, and the counter fades distant emitters first.
- Open question for `narrative-systems`: `outcomes.json` has no freeze point for C5_04 injuries or rescued belongings; this story reads bands live until one exists.
- Open question for the writers: Amos's forearm burn in the dialogue draft is treated as an authored scene injury, not fire on a person; please confirm.

## US-GPL-05: Rail corridor systems and the payroll crisis

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M4
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-01, US-AI-02, US-WLD-01, US-CIN-03
- **Traces to:** INT-06, PHY-04, PHY-08, D-CH-13, D-CH-14, D-WS-04, D-WS-05; WORLD_STREAMING_ARCHITECTURE.md §8; STORY_BIBLE.md, Chapter Four
- **Missions:** C4_02, C4_03

**Story.** As a player, I want to scout a working railway, throw its switches, open its gate and get trapped workers out before anyone touches the money, so that the C4_03 failure feels like the plan's fault and Meridian's preparation, and Bea's death lands without spectacle.

**Context.** C4_02 scouts the corridor from Riggs Junction to Sixmile Cut, plans the workers' way out and collects signal equipment, by a quiet or armed approach; reconnaissance reveals hired security but misses a reinforcement, which the dialogue draft places on the siding behind the cut, never visible from any scouting position. C4_03 becomes a three-sided crisis among robbers, security and trapped workers: the player reroutes a carriage, opens a service gate and gets workers out before the cash; Bea is shot helping the last workers out and dies with no speech; most of the money never leaves the train. The runtime freezes `c4_03.injuries` from readiness, the C4_02 approach and conduct against workers. Streaming is sized for a 20 m/s train.

**Scope.**
- `ATNWKTrackNetwork`: spline track, switches, sidings and the Sixmile Cut yard; kinematic, deterministic consists (locomotive, pay car, bunk cars) up to 20 m/s with US-WLD-01's predictive streaming source.
- `ATNWKSwitchStand` (lever, lock, white target for the main line, red for the siding, lamp at night) and `ATNWKSignalPost`, as constraint interactables, plus the portable signal equipment from C4_02's `signals` stage.
- `ATNWKServiceGate`, a chained gate with a worker flow lane.
- The reroute: throwing the switch ahead of the pay car sends it into the siding by the gate.
- Countable security: guards keep stable IDs across C4_02 and C4_03; guards the player sees are marked on Nathan's track plan, a US-UI-03 document.
- The reinforcement held only in C4_03's mission set, plus an occlusion sweep tool for C4_02.
- Crisis encounters for three readable groups, the workers-first lock on the pay safe, and Bea's scene handoff to US-CIN-03.

**Acceptance criteria.**
1. Given the C4 corridor golden path at 20 m/s in a packaged build on the reference laptop plugged in after 15 minutes, then no frame exceeds 66.7 ms, p99 stays within 33.3 ms, and the train follows the route its switches set in every run.
2. Given the occlusion sweep from every navigable point at 2 m spacing in C4_02, at standing, crouched and mounted eye heights, then zero pixels of the siding behind the cutting are visible at 1080p, and every guard placed in C4_02 is present in C4_03.
3. Given C4_03, when a bot heads straight for the pay safe, then the safe cannot open until every worker has passed the service gate, and no timer fails the `workers` stage.
4. Given a crisis frame in the storm at 30 m on the Laptop preset, when 20 playtesters label ten sampled characters as crew, security or worker, then at least 90% of labels are correct.
5. Given the last worker through the gate, then Bea's authored death plays through the Scene API in under 6 s with time dilation at 1.0 and no ragdoll, and no system can kill or incapacitate her before that moment.
6. Given C4_03's end, then no gameplay path carries more than the authored amount off the train, and the mission writes no fund entry.
7. Given any act on a worker, guard or civilian in C4_03, then the conduct call carries the `worker`, `security` or `civilian` class, and `c4_03.injuries` matches the reference build for the same journal.

**Technical approach.**
- Trains move on splines with a fixed timestep and no physics derailment; switch state picks the next spline at each frog. Targets and signals change in view only because the player throws them.
- The cut occludes the siding by terrain shape; the sweep renders depth from each sample point against the siding's bounds and fails CI on any visible pixel. The reinforcement exists only in C4_03's mission set (D-WS-04).
- Groups read by costume, posture and behaviour from US-AI-02 factions: workers unarmed and heading for the gate, security in Meridian livery holding positions, the crew moving between. No outlines or colour tags.
- The pay safe's `Open` verb stays disabled until the `workers` stage completes; the cash stage hands to a scene with Amos's "Leave it."
- Bea is essential until her scene; lethal states become authored incapacitation (D-CH-14). Her death is one authored performance (PHY-08, D-CH-13); `bea.died` comes from mission completion, never from gameplay.

**Budgets and headroom.**
- Budget: 0.5 ms of the 20 ms game thread allocated to trains, switches and the crisis, landing at or under 0.42 ms (84%); track and train data at or under 40 MB of a 48 MB gameplay-line allocation; streaming inside US-WLD-01's predictive source and its 64 m margin.
- Capacity headroom: 64 switches, 32 signals and 8 consists per network, twice the corridor's planned content, and trains to 40 m/s in data.
- Extension headroom: Nathan's free-roam railway work, freight runs and E01's arrival reuse the network; new signal types and gates are data.
- Schedule headroom: the high estimate of 10 covers occlusion rework if the cutting moves in block-out and readability tuning in storm light.

**Test plan.**
- `TNWK.Rail.Determinism`, `TNWK.Rail.OcclusionSweep` on every corridor change, and `TNWK.Rail.WorkersFirst` with the greedy bot in CI.
- US-QA-01 drives the 20 m/s golden path nightly; US-QA-04 runs the 30 m labelling panel; QA checks injury freezes against the reference build.

**Out of scope.**
- Combat AI and surrender (US-AI-02); Bea's performance and camera (US-CIN-03); storm lighting and lightning (US-REN-06); corridor art and terrain.

**Risks and open questions.**
- Risk: players read the hidden reinforcement as unfair. Mitigation: C4_02 dialogue names what the crew could not see, and the C4 playtest checks it.
- Open question for the producer: Bea's handoff needs US-CIN-03, not in this story's dependencies on the map.
- Open question for the writers: how the pay car is separated for the reroute is not in the bible; any answer is a new detail.

## US-GPL-06: Craft interactions: the press, typesetting and the letter

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M4
- **Priority:** Must
- **Estimate:** 3 / 5 / 7 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-02, US-UI-03, US-GPL-01, US-ANI-08
- **Traces to:** INT-06, INT-09, INT-10, INT-11, INT-14, D-CH-04, D-CH-08, D-WS-02, DLG-07, DLG-11, INP-04, INP-08; STORY_BIBLE.md, Chapter One; STORY_BIBLE.md, Chapter Six; STORY_BIBLE.md, Epilogue; CHARACTER_PIPELINE_REQUIREMENTS.md §10
- **Missions:** C1_04, C4_05, C6_04, E02

**Story.** As a player, I want to repair and work the press, set type and pull proofs, and write Amos's last letter from things that really happened, so that the machine that carries the truth is one I built with Nell, and the letter can say only what the story allows him to say.

**Context.** In C1_04 Amos and Nell scavenge parts, clean type and print Mercy's first notice; the repair happens whether he keeps the promised day or not. In C4_05 Nell prints names, including Amos's part in Black Creek. In E02 Nell sets type in a composing stick, pulls proofs and revises a passage after Bertha's mark; the evidence track decides how many names the issue prints. In C6_04 the player writes a brief letter from truthful fragments established in play: it must admit harm and free Nell to choose her own life, and it cannot ask her to keep his surname, forgive him or keep visiting. The dialogue draft proposes six fragments, two required. The pipeline's catalogue lists these as small hand work with close-camera versions (INT-09).

**Scope.**
- `ATNWKPress`: part sockets (frame, platen, rollers, ink disc) as constraint objects, ink and impression states, and a printing-run controller that pulls sheets from US-UI-03 document assets.
- Type cleaning and the type case as small-hand-work interactables.
- `UComposingStickTask`: setting a line word by word from the case in reading order, spacing, moving lines to the galley, locking the forme and pulling a proof.
- The E02 revision: Bertha's mark on the proof requires a reset of the marked paragraph with the bar line first, as the bible's scene requires.
- `ULetterWriter` and `UFragmentLibrary`: each fragment has text, line IDs, a required flag, a position rule and an availability condition read through `IStoryState`.
- Paper tags for C6_04's belongings; Nell's and residents' daily use of the press through the same data (INT-11).

**Acceptance criteria.**
1. Given C1_04 with the promise kept and with it late, when the player completes `scavenge`, `clean_type`, `assemble` and `print`, then both runs end with the first notice printed, and every step is a hold adjustable from 0.3 to 2.0 s or a toggle, with no failure state and no repeated presses.
2. Given a press or typesetting task interrupted by a scene, a threat or the player, when it resumes, then it continues from its last stable state with set type, inked rollers and printed sheets unchanged.
3. Given E02 with the evidence band low, mid and high, then the printed list holds the number of names that band allows, Bertha's mark always requires the revision, and with assist on each line completes with one held input.
4. Given each golden save that reaches C6_04, then the letter writer offers only fragments whose conditions hold in that save, always places the admission first and Nell's freedom last, and lets the player add, remove and order the rest.
5. Given the fragment importer, when a fragment carries `asks_surname`, `asks_forgiveness` or `asks_visits`, or has no availability condition, then the import fails and names the fragment.
6. Given the letter and the E02 proof on screen, then no timer shows or runs, no fragment is coloured or marked as better, text is at least 20 px at 1080p, and every action works on a DualShock 4 and on keyboard and mouse.
7. Given the C4_05 press room with Nell and Amos working, in a packaged build on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms and the close cameras hold up at full screen.

**Technical approach.**
- Press parts, sockets and states are interactable data (D-CH-04); fitting uses the same constraint objects that lift hinge pins (INT-06).
- Printing is a rhythm of held pulls with no timing window; rumble marks the platen's impression only (INP-04). Talk layers over the work through the conversation director (DLG-07).
- Typesetting works at word level so it reads as craft without becoming a spelling test; words come from physical case compartments and the stick fills visibly.
- Fragment conditions use the condition language of `objects.json`, evaluated read-only. The letter writes nothing; C6_04 establishes `amos.letter_delivered` on mission completion (D-WS-02).
- Fragments are text data with line IDs through US-AUD-02, so writers add them without code.

**Budgets and headroom.**
- Budget: 0.12 ms of the 20 ms game thread allocated, landing at or under 0.1 ms (83%); 24 MB of the gameplay line allocated to press, type and letter data, landing at or under 20 MB.
- Capacity headroom: 500 fragments and 200 typeset lines per issue, more than 10 times today's six fragments and E02's front page.
- Extension headroom: Nell's free-roam printing jobs, the 1910 reading room's press, new document types, localised type cases and a letter-level typesetting mode reuse the same data.
- Schedule headroom: the high estimate of 7 covers the period-authenticity review of press handling that the bible asks for before final production.

**Test plan.**
- `TNWK.Craft.NoFail` (idle and early-release bots), `TNWK.Craft.Resume` and `TNWK.Craft.FragmentConditions` against every golden save, in CI.
- An import lint test with seeded forbidden tags.
- A C6_04 playtest with five fragment sets checks the letter reads as Amos and asks nothing of Nell; QA records frame cost.

**Out of scope.**
- Documents and paper rendering (US-UI-03); C4_05's protect stage (US-GPL-01, US-GPL-02); C6_05's cloth fold (US-CIN-03).

**Risks and open questions.**
- Risk: word-level typesetting feels like a menu. Mitigation: physical compartments, visible stick and proofs.
- Open question for `narrative-systems` and the writers: should the chosen fragments be recorded so later scenes can refer to them? `missions.json` has no such flag.
- Open question for the producer: the press runs inside mission stages, so US-GPL-01 belongs in this story's dependencies.

## US-GPL-07: Player character controller and gameplay camera

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-03, US-ENG-05
- **Traces to:** INP-01, INP-02, INP-07, INP-08, INT-05, INT-14, CIN-02, CIN-06, CAP-02, D-CH-08, D-CH-18, D-WS-04; P01 tests T1 to T10; CHARACTER_PIPELINE_REQUIREMENTS.md §4 and §9; DESIGN.md §7; VISUAL_REQUIREMENTS.html, C3_01
- **Missions:** all; P01 first

**Story.** As a player with a DualShock 4 or keyboard and mouse, I want to walk Amos, and later Nell, through Mercy and the reading-room doorway with a camera that frames my hands, never clips into a wall and can be made calm for my eyes, so that the P01 carry reads as two people and a table, not a fight with the camera.

**Context.** No story owns the player pawn or camera, yet P01 tests T1 to T10 need both for the M1 exit. US-ANI-03 predicts a trajectory from stick or keys; US-ENG-05 gives Enhanced Input, hold-or-toggle triggers, dead zones and invert. US-CIN-02 blends from the live gameplay view into scenes; US-UI-01 prompts for "the focused interactable", which nothing yet chooses. DESIGN.md forbids slow-motion aiming; VISUAL_REQUIREMENTS.html gives Nell's C3_01 camera a wider view; CIN-06 keeps P02's memory at Amos's eye height. The doorway is 34 in (CAP-02).

**Scope.**
- `ATNWKPlayerController` and `ATNWKPlayerCharacter` in `TNWKGameplay`: walk, jog and run from stick deflection; on keyboard a walk toggle and a run key held or toggled; no repeated presses and no stamina display.
- `UTNWKInteractionFocusComponent`: the focused interactable within 2.5 m from approach cones and camera forward, with 0.2 s hysteresis, published as `OnFocusChanged` for US-UI-01; assist mode widens the cones (INT-14).
- `UTNWKGameplayCameraComponent` with `UTNWKCameraProfile` assets per playable character: on foot, interior, carry, mounted, aim, talk and `_Memory1891`. Proposal: Nell's on-foot view is 4° wider and 0.3 m farther back than Amos's.
- `ATNWKCameraVolume` for interiors, blending over 0.4 s.
- Collision: a sphere sweep, predictive whiskers, and dithered fades of player, partner and load within 0.5 m of the lens.
- `UTNWKCameraComfortSettings`: horizontal FOV 70 to 100° (default 80°), three distances, shake off or scaled, head bob on or off, invert X and Y per device, auto-recentre on or off; every shake passes `UTNWKCameraShakeGate`.
- Mounted mode on `ITNWKCameraTarget`, proven on `ATNWKMountStub` (1.7 to 13 m/s) until US-HOR-01; Triangle mounts (INP-02).
- `GetLiveView()` and `ResetToView()` for the Scene API; test map `TM_Camera_Gauntlet`.

**Acceptance criteria.**
1. Given the P01 prototype map in a packaged build on the reference laptop, when P01 tests T1 to T7 run on a DualShock 4 and then keyboard and mouse, then all pass on both, and both table ends and Nell's head stay in frame in at least 95% of carry frames.
2. Given 1,000 scripted camera poses in the reading room and doorway during a paired carry, then the near plane never intersects collision and the camera never jumps over 0.5 m or 15° between frames.
3. Given each comfort setting changed mid-play, then it applies within one frame and persists; with shake off, the shake log over the C1_01 and P02 test maps records zero amplitude; roll is 0° in every profile.
4. Given aim raised for US-GPL-02, then the aim profile is reached within 0.25 s, the shoulder swaps on one press, and time dilation stays 1.0 on every frame.
5. Given the mount stub at every gait with head bob off, then horizon pitch varies by at most 1°; with auto-recentre off, the camera never turns without look input.
6. Given P01's supper handoff (P01 test T7), then `GetLiveView()` matches the rendered view, control releases within one frame, and hand-back resumes from the scene's final view with no jump above 0.05 m or 1°.
7. Given either device, then mouse look is raw with no acceleration by default, every action is remappable, and none needs more than one press within 1 s (D-CH-08).
8. Given P01 plugged in after 20 minutes (P01 test T10), then controller, focus and camera cost at or under 0.25 ms average game thread, fades at or under 0.15 ms GPU, and p99 frame time stays within 33.3 ms.

**Technical approach.**
- The controller hands intent to US-ANI-03 and never moves the capsule itself, so motion matching keeps the feet honest.
- Profiles are curves (pivot, boom, framing, lag), so new modes are data. Look input applies in the frame it is sampled; recentring eases over 0.6 s and never fights input.
- The carry profile raises the boom 0.4 m on the side away from the partner, so the doorway problem (INT-05) reads from behind; the talk profile favours the listener in stationary conversations, still under player control. Story scenes stay with cinematics (CIN-02).
- Fades use dithered opacity in existing masked materials: no translucency and no extra pass on Iris Xe.
- Protagonist swaps (C3_01, C6_02, E01) happen behind the Cover API, never in view (D-WS-04).
- No slow motion, letterboxed travel camera, roll or aim snap.

**Budgets and headroom.**
- Budget: 0.3 ms of the 20 ms game thread allocated, landing at or under 0.25 ms (83%); 0.18 ms of the 7.0 ms base pass for fades, landing at or under 0.15 ms; 6 MB of an 8 MB share of the gameplay, script and interface line.
- Capacity headroom: 32 profiles, 128 loaded camera volumes and 64 focus candidates, twice today's plan and the C2_03 supper table.
- Extension headroom: wagon-seat and moving-train profiles are data; a co-op player adds a second camera instance with no interface change; C++ and data assets port to UE6.
- Schedule headroom: the high estimate of 9 covers doorway collision tuning during the paired carry and a retune when US-HOR-01's horse replaces the stub.

**Test plan.**
- `TNWK.Camera.CollisionSweep`, `TNWK.Camera.Comfort` and `TNWK.Camera.HandoffView` run in CI on US-ENG-05's HID replay.
- QA runs P01 tests T1 to T10 on both devices with US-QA-04's players; US-QA-01's harness records cost.

**Out of scope.**
- Locomotion (US-ANI-03); prompts and settings screens (US-UI-01, US-UI-05); aim assist and weapons (US-GPL-02); riding (US-HOR-01); scene cameras (US-CIN-02, US-CIN-03); motion blur (rendering-lighting).

**Risks and open questions.**
- Risk: the camera jams between table, Nell and frame. Mitigation: the carry profile, whiskers and fades, gated by P01 tests T2 and T3.
- Risk: motion discomfort at 30 fps. Mitigation: no roll; defaults set in US-QA-04's P01 sessions.
- Note for the producer: mounted sign-off on a real horse waits for US-HOR-01 in M2. The request that US-UI-05 add FOV, distance, invert X and auto-recentre is with ui-ux as a review note on US-UI-05; this story stays as written.
- Resolved 10 December 2026: the player pawn and camera contract (`OnFocusChanged`, `GetLiveView`, `ResetToView`, camera facing) is in the contracts table, with ui-ux, cinematics, audio-dialogue and ai-behaviour as consumers.

## US-GPL-08: Free roam: mission starts, wayfinding, failure and retry

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-01, US-GPL-07, US-UI-03, US-HOR-01, US-UI-04, US-AUD-04, US-AI-03, US-NAR-03
- **Traces to:** D-WS-02, D-WS-04, D-WS-05, D-CH-08, D-CH-10, DLG-06, DLG-12, DLG-14, HRS-08; STORY_BIBLE.md, Game structure and mission rules; STORY_BIBLE.md, Mission data contract; DESIGN.md §4 and §7; MAP_DESIGN.html, ride-time targets
- **Missions:** all; named P01, C1_01, C4_03, C5_03, C5_05, E01, E04

**Story.** As a player, I want to hear about the next job from Mercy's people, find my way by the survey sheet, the road and what Rosa tells me, and come back from failure without being scolded, so that the valley feels known rather than marked up.

**Context.** Each record in `missions.json` has a place, window, prerequisites and `freeRoamAfter`: P01 keeps free roam inside Mercy; C4_03, C5_04, C5_05 and Chapter Six close it at Amos's arrest; E01 reopens it for Nell. `advanceDays` stops at the ceiling, the last day of the earliest-closing unfinished required window (1903-05-25 after C1_01). DESIGN.md forbids a minimap, compass clutter and markers over people; the map is a survey sheet with pencil routes. MAP_DESIGN.html sets canter targets from Mercy: Riggs Station 8 minutes, Lark Siding 5, Hollow Pass 4.

**Scope.**
- `UTNWKFreeRoamDirector`, a game-instance subsystem: scope, offers, safe points and closed-scope chaining.
- `UTNWKMissionStartAsset` per record: who offers it in person and where they wait, the start verb, an optional hour window, a pencil-note key and direction line IDs.
- `ATNWKRoadGraph`: roads, junctions and named landmarks (the water tower, Hollow Pass, Riggs Junction, the archive chimney), with route search.
- `UTNWKDirections`: authored, captioned lines through US-AUD-02 naming landmarks; a riding companion repeats the next turn at junctions (DLG-06, DLG-12, DLG-14).
- Survey-sheet data for US-UI-03: pencil notes, a pencilled route, and player marks (`FTNWKPlayerMark`) in the save's physical section.
- A road-follow assist for US-UI-05's riding setting through US-HOR-01's rider input, pace left to the player (HRS-08).
- Calendar: sleep, hour-window waits and free-roam midnights call `AdvanceDays`; at the ceiling the date holds.
- Failure: plain restart text, assist settings offered after three restarts from one checkpoint, and free-roam incapacitation returning to the last-safe save; scope edges are spoken turn-backs, never walls.

**Acceptance criteria.**
1. Given every golden save from P01 to E04, when offers resolve, then missions with an active anchor and pencil note equal `AvailableMissions` exactly.
2. Given the golden save after C1_01, when the player sleeps 100 times and rides through 100 midnights, then `StoryDate` stops at 1903-05-25, day and night continue, and C1_02, C1_03 and C1_04 stay offered.
3. Given 1,000 frames of free roam captured on the golden paths, when the interface audit runs, then no minimap, compass, waypoint, floating marker, ground line or meter appears, and the objective line shows only after a stage change or a touchpad press.
4. Given 20 first-time players in US-QA-04 sent from Mercy to Riggs Station, Lark Siding and Hollow Pass with only the sheet, directions and landmarks, then at least 16 reach each within 1.5 times its canter target.
5. Given an offer outside Mercy, then its direction line names at least two landmarks on the route, and a riding companion repeats the next turn within 60 m of each junction, at most once per junction.
6. Given saves after P01, C4_03, C5_05, C6_03 and E01, then `mercy` keeps the player in the settlement with a spoken turn-back and no wall; `closed` gives no free-roam control and starts the next required mission behind a cover; after E01 Nell rides the whole valley, and after E04 the date is unbounded.
7. Given each mission failure condition, then the restart text passes the wording lint and control returns within 3 s on the reference laptop; given free-roam incapacitation or an attack on a protected person, then play resumes within 12.75 s (85% of the 15 s load line) from a last-safe save at most 5 minutes old.
8. Given the golden-path gallop plugged in after 15 minutes, then director and assist cost at or under 0.1 ms average game thread, route search at or under 2 ms, and data at or under 12 MB.

**Technical approach.**
- The director reads `IStoryState`'s `FreeRoam`, `AvailableMissions` and `WhyNotStart`, and writes only `StartMission` through US-GPL-01 and `AdvanceDays`; zone arrivals reach the runtime through world-streaming's zone volumes, which own `enterZone` in the contracts table, so free roam cannot set a fact (D-WS-02).
- A start that moves the date uses US-UI-04's dated card; offers and anchors change out of sight or under cover (D-WS-04).
- At the ceiling the offering person comes looking for the protagonist through US-AI-03, with no timer, colour or urgency mark (D-CH-10).
- Closed scope chains missions behind covers with the whistle and free-roam spawns off: C4_03 into C4_04, C5_05 into C6_01.
- Safe points: arriving at a named place, completing a mission, and every 5 minutes without combat, a carry or a pending witness (US-NAR-03's `ISaveBlocker`). Free-roam failure follows `lastSafe` (D-WS-05) and the cover rises during the fall, so no death is shown (D-CH-08).
- Route search is A* over at most 2,000 nodes, only when the map opens or an offer is accepted.

**Budgets and headroom.**
- Budget: 0.12 ms of game thread, landing at or under 0.1 ms; 14 MB of the gameplay, script and interface line, landing at or under 12 MB.
- Capacity headroom: 104 start assets, 4,000 road nodes and 200 landmarks, twice today's; direction lines sized for 10 times the draft.
- Extension headroom: post-epilogue deliveries, new offerers, a covered train journey if the owner chooses fast travel, and new mark types are data.
- Schedule headroom: the high estimate of 10 covers a second wayfinding pass if criterion 4 fails, and boundary retuning after block-out.

**Test plan.**
- `TNWK.FreeRoam.OffersMatchAvailable`, `TNWK.FreeRoam.Ceiling` and the `TNWK.FreeRoam.NoHudMarkers` widget audit run in CI.
- A save matrix across every `freeRoamAfter` transition; a wording lint seeded with punitive strings; the wayfinding panel for criterion 4 runs on US-QA-04's protocol in the same round as the M2 slice playtest (US-GPL-18), with first-time players, and US-QA-01 profiles the gallop.

**Out of scope.**
- The sheet and journal (US-UI-03), covers (US-UI-04), checkpoint restore (US-GPL-01), the last-safe save (US-NAR-03), horses and companion follow (US-HOR-01, US-AI-03), free-roam activities (US-GPL-17); fast travel.

**Risks and open questions.**
- Risk: players get lost without markers. Mitigation: criterion 4 gates the story; companions repeat directions when asked.
- New detail for the writers to approve: who offers each mission and where, the turn-back lines and every direction line.
- Resolved 10 December 2026: `abandonMission` (companion missions only) is in the mission runtime API, so a failed companion mission can be abandoned as well as retried; the offer flow gains a decline that calls it.
- Open question for the owner: fast travel, and whether the sheet marks where the player stands.

## US-GPL-09: Chapter 1 missions: C1_02 to C1_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-06, US-CIN-03, US-AUD-04, US-AI-01, US-HOR-03, US-AI-03, US-UI-02, US-UI-04
- **Traces to:** INT-04, INT-09, INT-11, HRS-07, HRS-08, DLG-06, DLG-07, DLG-10, DLG-11, CIN-02, D-CH-08, D-CH-15, D-CH-16, D-WS-02, D-WS-04, D-WS-05; STORY_BIBLE.md, Chapter One; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md §4; MAP_DESIGN.html, mission locations
- **Missions:** C1_02, C1_03, C1_04, C1_05

**Story.** As a player, I want to load the Prices' wagon and let them go, hand Bea's receipt to a lawyer, rebuild Nell's press on the promised day or late, and watch Harker sit at Bea's table, so that Chapter One shows me that leaving can be a success and that Amos keeps a second secret.

**Context.** C1_01 ships in M2; this story scripts the other four Chapter One records in `world-state/data/missions.json`. C1_02 (5 to 25 May 1903) runs `load` (checkpoint), `road` and `farewell` with the dialogue choices `c1_02.wagon_lent` and `c1_02.farewell` (`honoured` or `pressured`); Nathan leaves either way. C1_03 (8 to 31 May) goes by train from Riggs Station to the contained Blackwater set for `pike` and `dane`, with `c1_03.dane_answer` (`limited_truth` or `lie`), and reveals `mercy.sale_defective` to the player, crew and Pike. C1_04 (10 May to 5 June) runs `scavenge` (checkpoint), `clean_type`, `assemble` and `print`; it has no choice, because `calendar.json`'s `promise.press_day`, due 20 May, sets `c1_04.press_promise` to `kept` or `late`. C1_05 (25 May to 10 June) runs `arrival`, `offer` and `negotiate` and establishes `harker.private_offer`. All four fail only on `protected_harmed`. None has a look lock in §4; each takes the chapter's free-roam weather.

**Scope.**
- C1_02: the belongings in mission set `M_C1_02_PriceMove`; paired carry of the tubs and bedstead with June (INT-04, INT-11) while Nathan carries one chair and talks (DLG-07); Amos drives the wagon, Archie in the bed (US-HOR-03), to the Price cottage by Riggs Station; `c1_02.farewell` on the road and `c1_02.wagon_lent` at the cottage; `LS_C1_02_Farewell` with Archie's drawing only when honoured.
- C1_03: riding talk with Bea and Nell (DLG-06, HRS-08); the train as a US-UI-04 "time passes" card; `LS_C1_03_Receipt` with the receipt and the recorded deed as US-UI-03 documents; Dane's office with `county_seat.warrant_board`; the choice.
- C1_04: opens on the on-time or late take; in the late take Nell has fitted the rollers, so `assemble` starts with that socket filled; the four parts and the draft's wagon spring in `M_C1_04_PressRepair`; cleaning, assembly and printing through US-GPL-06; the press held like P01's card and swapped into `L_Mercy_PressRoom` at `C1_04+`, when `L_Mercy_Unfinished` ends.
- C1_05: `M_C1_05_HarkerParty` with Harker, four escort men and their horses; handoffs (US-CIN-02) into `LS_C1_05_Terms` at Bea's table and `LS_C1_05_WaterTower` in the others' sightline; a US-GPL-08 start window of 11:00 to 13:00 for the draft's noon; no combat-tagged volume; the extension letter on `mercy.reading_room.notice_wall` at next entry.
- Greybox first (D-CH-16): mannequins, `TEMP_` scratch voice from the draft, and a block-out cottage, offices and water tower until production delivers the art, capture and voice.

**Acceptance criteria.**
1. Given the 16 combinations of `c1_02.wagon_lent`, `c1_02.farewell`, `c1_03.dane_answer` and `c1_04.press_promise`, when a bot plays C1_02 to C1_05 in a packaged build, then each mission completes and the journal matches the Node reference build event for event.
2. Given any combination, then `mercy.sale_defective` reaches the player, crew and Pike at C1_03's completion and `harker.private_offer` is established at C1_05's, identically in all 16, and the write guard reports zero writes outside the mission runtime.
3. Given each C1_02 combination, when Amos next enters Mercy, then `mercy.yard.wagon_2` and `mercy.reading_room.archie_drawing` show the variants `objects.json` resolves, the never-in-view log is empty, and the Prices reach the cottage in all four.
4. Given saves that start C1_04 on 20 May and 30 days later, then the on-time and late takes play, all four stages complete with holds or toggles and no failure state, and at the end fade the installed press lies within 0.5 cm and 1° of the assembled one.
5. Given C1_02's drive, when US-GPL-08's spawner asks for an encounter within 150 m of Archie, then every request is refused, and lint fails any C1_02 encounter asset naming `archie`.
6. Given C1_05, when the player draws, aims or shoves, then the act is recorded under `conduct.json`, harm to Harker or a resident restarts from mission start within 3 s behind a fade, and Harker leaves alive in every completed run.
7. Given the C1_05 yard and the C1_02 drive on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms and the director stays at or under 0.5 ms of game thread.

**Technical approach.**
- One `UMissionScriptAsset` per record (US-GPL-01); no mission-specific C++, and Blueprint only fires named triggers.
- Dialogue choices use US-UI-02's cards with no marked option (DLG-11); each calls `choose` once.
- The promise is read through `IStoryState`, never written; takes branch on it (DLG-10). Facts come only from `completeMission` (D-WS-02).
- The press swap uses `HoldVariant` and a matched transform under the Cover API (D-WS-04); Blackwater is prefetched behind the train card.

**Budgets and headroom.**
- Budget: scripts run inside US-GPL-01's 0.6 ms director share, landing at or under 0.5 ms (83%); mission sets planned at 1,200 actors and 60 MB inside US-WLD-04's ceiling; Blackwater loads in at most 12.75 s, 85% of the 15 s save-load line.
- Capacity headroom: bindings for 26 stages against 13, 32 interactables per set, and line tables for 40 times the draft's lines, the README's screenplay estimate.
- Extension headroom: the Price arc and E01 reuse the cottage, wagon and Blackwater sets; new choices and takes are data.
- Schedule headroom: the high estimate of 9 covers rebinding to the final screenplay, the Blackwater load and a second press-handover pass.

**Test plan.**
- `TNWK.Missions.C1.Combinations` runs the 16-way bot and parity check in CI; functional maps cover the press handover and spawner veto; US-QA-01 profiles criterion 7 nightly.

**Out of scope.**
- C1_01 (US-GPL-01 to US-GPL-03); the press (US-GPL-06); wagons (US-HOR-03); scene camera (US-CIN-03); art, capture, voice, music and screenplay.

**Risks and open questions.**
- Risk: art and capture arrive late. Mitigation: missions stay playable on greybox; Shipping lint fails any reachable `TEMP_` asset.
- Open question for the writers: the record keeps the wagon and farewell as two choices; the draft merges them. This story offers two.
- Open question for the producer: add US-HOR-03, US-AI-03, US-UI-02 and US-UI-04 to the map.
- New detail for the writers to approve: Harker's four escort men come from the draft.

## US-GPL-10: Chapter 2 missions: C2_01 to C2_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-02, US-AI-02, US-CIN-03, US-REN-04, US-HOR-02, US-GPL-03, US-HOR-03, US-AI-03, US-AUD-04, US-AI-01, US-UI-02, US-ANI-08, US-GPL-17
- **Traces to:** INT-09, INT-12, PHY-03, PHY-09, PHY-10, DLG-05, DLG-08, DLG-11, CLO-03, CLO-04, CIN-06, D-CH-08, D-CH-14, D-CH-15, D-WS-02, D-WS-04, D-WS-05; STORY_BIBLE.md, Chapter Two; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md §4
- **Missions:** C2_01, C2_02, C2_03, C2_04, C2_05

**Story.** As a player, I want to follow Nell to Bertha's door, return a stove to the family I took it from, lose my coat at cards, choose how to get the clerk's copies, and sit at the repaired table while Nell asks the one question, so that the relationship breaks on facts I never controlled.

**Context.** Chapter Two runs from 11 June to 10 July 1903. C2_01 (`visit`, `bertha`, `night`) establishes `bertha.recognized_amos`; its night replays P02's memory under `LO_Memory1891`, C2_02 (`load`, `deliver`), locked to 12:00 in flat overcast, writes on completion restitution against `harm.lindqvist_property` and a fund entry of minus $60. C2_03 (`fishing`, `cooking`, `supper`, `cards`), scripted 18:00 to 23:00, has no failure condition; afterwards Nell wears Amos's coat (CLO-03) and a lent wagon comes home. C2_04 (`find_clerk` checkpoint, `obtain`, `roster`) offers `social`, `burglary` and `interception`, fails on `witness_lost`, `amos_incapacitated` and `protected_harmed`, and establishes `nell.found_roster`. C2_05 (`table`, `answer`, `after`), scripted 19:30 to 22:00 under one lamp, has the untimed choice `c2_05.manner` (`plain` or `hedging`), reveals four `bc1891` facts and establishes `nell.surname` and `nell.moved_out`.

**Scope.**
- C2_01: Cinder Row in `M_C2_01_CinderRow` with laundry lines (CLO-04); Amos follows at Nell's pace; `LS_C2_01_WashHouse` with Bertha's held look (DLG-08); the corral at night with no music, and the insert as US-GPL-04's seeded playback of P02's frames.
- C2_02: the stove and tool crate on skids down a tailboard ramp, delivered through US-GPL-03's surface; Greta and Anders ask him to leave.
- C2_03: the fishing, cooking-contest and cards activities from US-GPL-17 placed as mission stages; supper with the Prices and four concurrent conversations (DLG-05); the coat hand, played whether or not the player stays; optional songs and hands; Rosa on the porch.
- C2_04: `find_clerk` in the contained Strawberry set; the approach committed by where the player goes, never a menu; persuasion in dialogue, a night burglary on US-AI-02's perception, or a controlled stop of the records wagon with US-GPL-02's kit; Moody as the escorted witness (PHY-09); every route ends on the roster close-up.
- C2_05: `LS_C2_05_Table` as a playable scene with one untimed choice and the camera on Nell through "I knew" (CIN-06); the coat laid on the table; look-only control in `after` while Nell carries her bedding out.
- Greybox and `TEMP_` assets first; production supplies Cinder Row, the claim, Strawberry, about 24 supper characters, capture and voice.

**Acceptance criteria.**
1. Given the three C2_04 approaches, both `c2_05.manner` values, staying for cards or not, and the three reference playthroughs, when a bot plays C2_01 to C2_05 in a packaged build, then every mission completes and the journal matches the Node reference build event for event.
2. Given any of those runs, then `bertha.recognized_amos`, `nell.found_roster`, `nell.surname` as Duarte, `nell.moved_out` and the four `bc1891` reveals are identical, come only from completion, and the write guard reports zero other writes.
3. Given C2_01's night, then the insert's frame hash equals P02's recorded insert, `LO_Memory1891` runs only during it, and lint finds no choice node in C2_01.
4. Given C2_02's completion, then exactly one fund entry of minus $60 and one restitution entry exist for it, the strongbox hand act writes nothing, no reward or trust entry follows, and the stove shows `in_use_smoking` at next entry.
5. Given C2_04 under each approach, then each ends on the roster close-up; when Moody is lost, the restart from `find_clerk` puts the player within 40 m of the loss in 3 s; and the burglary shows no meter, icon or cone.
6. Given C2_05 on both input devices, then the choice has no timer and no marked option, the camera holds on Nell from her question through "I knew", and both manners reach the same fixed lines and the coat on the table.
7. Given C2_03's supper with every resident and Archie seated, on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms, the director stays at or under 0.5 ms, and `M_C2_03_Sunday` holds no combat-tagged volume.

**Technical approach.**
- One `UMissionScriptAsset` per record (US-GPL-01); approach bindings call `chooseApproach` at the first committing act.
- C2_02's strongbox act is presentation only; the record's completion effect is the one fund write (D-WS-02).
- Fishing, the contest and cards are US-GPL-17 activity assets run as C2_03 stages; this story adds only the authored coat hand.
- Being seen in the burglary is a witness report under D-WS-05, never a fail. Nell's walk in C2_05 is authored.

**Budgets and headroom.**
- Budget: scripts land at or under 0.5 ms (83%) within US-GPL-01's 0.6 ms share; mission sets at or under 1,500 actors and 80 MB; Strawberry loads within 12.75 s.
- Capacity headroom: bindings for 34 stages against 17, six approaches against three, line tables for 40 times the draft, and a 48-seat supper.
- Extension headroom: the C2_03 activities are already free-roam data through US-GPL-17; the Bertha and subscriptions arcs reuse Cinder Row and Strawberry.
- Schedule headroom: the high estimate of 12 covers the three C2_04 approaches, burglary tuning and supper integration.

**Test plan.**
- `TNWK.Missions.C2.Combinations` and the insert frame-hash test in CI; a camera-rule capture for C2_05; US-QA-01 profiles the supper.

**Out of scope.**
- Concurrent talk and supper life (US-AUD-04, US-AI-01); the override (US-REN-04); art, capture, voice and screenplay.

**Risks and open questions.**
- Resolved 10 December 2026: C2_03's fishing, contest and cards moved to US-GPL-17, bringing this story from 8 to 6 likely.
- Open question for the producer: add US-GPL-03, US-HOR-03, US-AI-03, US-AUD-04, US-AI-01, US-UI-02 and US-ANI-08 to the map.
- Open question for the writers: `cards` is optional, yet the coat state follows completion; this story always plays the coat hand.
- New detail for the writers to approve: in `burglary` Amos takes the letter-books while Nell keeps Moody safe; in `interception` the wagon carries Moody's seized books. `moody` needs a `world.json` entry.
- Open question for rendering-lighting: the draft's afternoon contest sits outside the 18:00 lock.

## US-GPL-11: Chapter 3 missions: C3_01 to C3_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-03, US-HOR-03, US-CIN-03, US-WLD-04, US-GPL-02, US-AI-02, US-AI-03, US-HOR-02, US-GPL-04, US-GPL-07
- **Traces to:** INT-09, INT-12, PHY-03, PHY-04, PHY-09, HRS-05, HRS-06, HRS-07, DLG-06, DLG-11, D-CH-08, D-CH-10, D-CH-14, D-CH-15, D-WS-02, D-WS-04, D-WS-05; STORY_BIBLE.md, Chapter Three; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §7
- **Missions:** C3_01, C3_02, C3_03, C3_04, C3_05

**Story.** As a player, I want to ride as Nell on her own horse, count the hands that end the gang, get a family to Lark Siding through an ambush, hear what a truthful statement may cost Amos, and measure a doorway for Nell's table, so that Chapter Three proves a family can leave Mercy and that Rosa's way out is real.

**Context.** Chapter Three runs from 11 July to 15 August 1903. C3_01 (`ride`, `interview`, `decide`) is Nell's first playable mission, with Rosa, failing on `nell_incapacitated` and `protected_harmed`; it travels via Riggs Station to the contained Manzanita Post and Strawberry sets. C3_02 (`meeting`, `debate`, `vote`) has the dialogue choice `c3_02.amos_stance` and establishes `crew.voted_dissolution`. C3_03 (`escort`, `ambush` checkpoint, `arrive`) has two action choices, `c3_03.contribution` (the Haddons' $40, `returned` or `withheld`) and `c3_03.priority` (`people` or `cargo`), adds readiness on completion, establishes `altsite.established`, restarts from `ambush`, and is locked to 13:00 to 19:30, haze then clear, ambush at sunset. C3_04 (`pike`, `counsel`, `complaint`) establishes `amos.initial_statement`. C3_05 (`repair`, `measure`, `wagon`) establishes `rosa.escape_ready`. In §2, `L_Mercy_Slate` starts at C3_03, `L_AltSite_Claims` at `C3_03+`, and `L_Mercy_NewWindows` and `L_Road_EscapeWagon` at `C3_05+`.

**Scope.**
- C3_01: the switch to Nell behind a cover card, with US-GPL-07's controller, her own horse and tack (HRS-06) and her ledger journal (US-UI-03); riding talk with Rosa (DLG-06); Tomás Ortega's interview; `decide` as note slips sorted into "print" and "verify", writing nothing but the stage; control returns to Amos at completion.
- C3_02: `M_C3_02_Meeting` with chairs in a ring, Bea's spoon on the cup (INT-09), the choice, and hands raised and counted, Bea's last; Nell writes it down.
- C3_03: the Haddons' wagon escorted west; the $40 envelope given to Walt or Ida through US-GPL-03's surface, with `withheld` committed when Amos leaves Lark Siding without giving it; a sunset ambush where the first committing act decides `c3_03.priority`, getting Walt, Ida and Lucy under the wagon or pulling the crate clear; thieves who can surrender (US-AI-02); the burning crate as a one-zone US-GPL-04 burn.
- C3_04: Pike's and Lyle Tanner's offices in the Blackwater set; `LS_C3_04_Counsel` gives the capital warning plainly; Nell insists her mother's name leads.
- C3_05: window glazing as constraint-object work in `M_C3_05_Glazing`; measuring and the pencil note on the table's underside (INT-09); Rosa's packed wagon; the layer swaps at the end fade.
- Greybox and `TEMP_` assets first; production supplies Lark Siding, Manzanita Post, Nell's horse, the Haddons, capture and voice.

**Acceptance criteria.**
1. Given the eight combinations of `c3_02.amos_stance`, `c3_03.contribution` and `c3_03.priority`, and the generous, middling and careless playthroughs, when a bot plays C3_01 to C3_05 in a packaged build, then every mission completes and the journal matches the Node reference build event for event.
2. Given any of those runs, then `crew.voted_dissolution`, `altsite.established`, `amos.initial_statement` and `rosa.escape_ready` are identical and come only from completion, and the vote passes under both stances.
3. Given C3_01, then the player controls Nell on her own horse, Amos is absent from every mission space, the journal is Nell's ledger, and a throw or incapacitation restarts from mission start within 3 s behind a fade.
4. Given C3_03's ambush, when either priority is committed, then the mission reaches `arrive`; at the next entries the burnt crate or Lucy's sling shows as `objects.json` resolves; no prompt, outline, sound or rumble differs between options; and the crate's flame light comes only from the Fire System.
5. Given the ambush finished without a lethal act, then no `kill` is journalled; given harm to Walt, Ida or Lucy, then the mission restarts from `ambush`; and no C3_03 asset names `archie`.
6. Given C3_05's end fade, then `L_Mercy_NewWindows` and `L_Road_EscapeWagon` activate under cover within 1.5 s with their own lighting data, the never-in-view log is empty, and the pencil note reads "Measure the doorway first" at 20 px or more in the close camera.
7. Given the sunset ambush with six thieves, the wagon and team, three Haddons and four horses, on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms and the director stays at or under 0.5 ms.

**Technical approach.**
- One `UMissionScriptAsset` per record (US-GPL-01); C3_01's switch goes through US-GPL-07 and the Cover API.
- Both C3_03 choices use US-GPL-03's neutral surfaces; an omission commits only at an authored moment, so `withheld` is never a silent default.
- Horses fear gunfire and fire (HRS-05); the Haddons are protected residents and escape by US-AI-03's routes (D-CH-14).
- C3_04 has no choice: Amos authorises the first part in every route.

**Budgets and headroom.**
- Budget: scripts land at or under 0.5 ms (83%) within US-GPL-01's 0.6 ms share; the crate burn is one zone inside US-GPL-04's budgets; mission sets at or under 1,200 actors and 60 MB each; Manzanita Post and Blackwater load within 12.75 s.
- Capacity headroom: bindings for 30 stages against 15, both C3_03 choices with four options each, and line tables for 40 times the draft.
- Extension headroom: Nell's controller, horse and ledger carry into C6_02 and the epilogue; Lark Siding serves C5_02, E01 and E04 unchanged.
- Schedule headroom: the high estimate of 10 covers the character switch, ambush tuning at sunset and a lighting check of the new windows.

**Test plan.**
- `TNWK.Missions.C3.Combinations` and an option-neutrality scan of both C3_03 surfaces in CI; a functional map for the layer swap; US-QA-01 profiles the ambush.

**Out of scope.**
- Wagons, combat, the Fire System and journals (US-HOR-03, US-GPL-02, US-GPL-04, US-UI-03); art, capture, voice and screenplay.

**Risks and open questions.**
- Open question for the producer: add US-GPL-02, US-AI-02, US-AI-03, US-HOR-02, US-GPL-04 and US-GPL-07 to the map.
- Open question for the writers: Lucy's age is not stated; if she is a child, should she be in the ambush and carry an injury?
- Open question for world-streaming: `L_Mercy_Slate` starts at C3_03 while the slate variant reads `altsite.established`.
- New detail for the writers to approve: the note-slip sorting in `decide`.

## US-GPL-12: Chapter 4 missions: C4_01 to C4_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-05, US-GPL-03, US-ANI-06, US-CIN-03, US-GPL-06, US-REN-06, US-AI-03
- **Traces to:** PHY-03, PHY-06, PHY-08, PHY-09, INT-08, INT-09, DLG-11, D-CH-13, D-CH-14, D-CH-15, D-CH-16, D-WS-02, D-WS-04, D-WS-05; STORY_BIBLE.md, Chapter Four; WORLD_STREAMING_ARCHITECTURE.md §2, §4, §7
- **Missions:** C4_01, C4_02, C4_03, C4_04, C4_05

**Story.** As a player, I want Chapter Four to take me from a hungry town through a careful plan and a failed payroll job to a wet evening of washing and a night at the press, so that Bea's death and Nell's publication land as the crew's own consequences, never spectacle.

**Context.** The records in `world-state/data/missions.json` run from 16 August to 30 September 1903. Only C4_03 (`bea.died`) and C4_05 (`nell.published_names`, `evidence.copy_delivered`, four `bc1891.*` facts revealed to the public) establish facts. Outcomes are `c4_02.approach`, `c4_05.protect` and the `c4_03.injuries` freeze.

**Scope.**
- C4_01, 16 to 25 August: the shut store, Nathan's schedule, then Bea decides over Nell's objection (`shortage`, `plan`, `decide`); no choice or failure, so Amos cannot stop the job. `L_Mercy_Scarcity` [C4_01, C4_03+) shows from the start fade.
- C4_02, 20 August to 5 September, locked 05:30 to 07:00 in mist: Nathan's sketch at the Price cottage, then scouting with Silas; guards seen and the `evac_plan` route are pinned on the track plan, a US-UI-03 document. The approach is a two-line dialogue choice (`quiet` or `armed`, DLG-11); `signals` takes the equipment unseen or from the line crew by intimidation (PHY-03). Restart at `scout`.
- C4_03, 1 to 12 September, locked 15:00 to 17:00 in a breaking thunderstorm: the opening reads `c4_02.approach` (unalerted security at the switch stand, or alerted on the grade); checkpoints `reroute` and `gate`, then `workers` and `cash`, which Bea's death at the gate overtakes and Amos's "Leave it" closes. Crowd and reinforcement live in `M_C4_03_Payroll`. Restart at `gate`.
- C4_04, 2 to 15 September, locked 18:00 to 19:30, rain, full overcast: support-walk the wounded from Rosa's parked wagon to the cots (PHY-06), wash borrowed tack at the trough, hand belongings to Nell for her list (INT-09), then the meeting, where nobody starts until Tom taps Bea's cup. `L_Mercy_Aftermath` [C4_03+, C5_02+), cots from `c4_03.injuries`, `bea_hat`, and `M_C4_04_WhatCameBack` with the covered body, which no verb touches.
- C4_05, 8 to 30 September: a night print run, bundles addressed, then `protect`: riding out with the courier or holding the press room commits `c4_05.protect` by action. `M_C4_05_Handbill` hangs the handbill where `company_handbill_over` takes over at `C4_05+`. Restart at `protect`.
- Shared: C4_03's own acknowledgements up to severity 3 (D-WS-05), Archie's veto in combat-tagged spaces (D-CH-15), and five look cams.
- Production inputs: the Chapter Four screenplay, Sixmile Cut and aftermath art, captured performances and voice. Until then: blockout with authored LODs, scratch lines and `TEMP_` performances (D-CH-16); a `TEMP_` death is one held pose, never ragdoll.

**Acceptance criteria.**
1. Given the reference build's `generous`, `middling` and `careless` playthroughs replayed by a bot in a packaged build, then every stage, both C4_02 approaches and both `c4_05.protect` options complete, and the journal, `c4_03.injuries` included, matches event for event.
2. Given every route, when C4_03 and C4_05 complete, then `bea.died`, `nell.published_names` and `evidence.copy_delivered` hold with unchanged statements, the four reveals reach the public, and the write guard counts zero fact writes from scripts.
3. Given C4_05, when the player guards the press, guards the courier or idles 20 minutes, then the print and one independent copy both complete, no timer runs, and no lost envelope fails the mission.
4. Given C4_03, when the last worker passes the gate, then Bea's death plays once through the Scene API in under 6 s, at time dilation 1.0, with no ragdoll and no speech beyond her one authored line.
5. Given C4_04 on the Laptop preset, then no look override runs at any point and its look cam lands within OKLab 0.10 of the three colour-script targets.
6. Given C4_03 captures in SDR and HDR on Laptop and High covering every lightning event, when US-REN-06's analyser runs, then every capture passes.
7. Given each arrival in Mercy in Chapter Four, then layer, cot, hat and handbill changes occur only under cover with zero never-in-view violations, and no combat-tagged encounter can spawn Archie.
8. Given C4_03's densest storm frame on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms and the scripts stay inside US-GPL-01's 0.5 ms.

**Technical approach.**
- Scripts are `UMissionScriptAsset` data on US-GPL-01's nodes; facts come only from `completeMission` (D-WS-02).
- Bea is essential until her scene (D-CH-14, PHY-09); her death is a `UTNWKAuthoredDeath` from US-CIN-03 (PHY-08, D-CH-13).
- `c4_05.protect` commits at the yard gate, mounted beside the courier, or at the press-room door, with identical plain prompts; the untaken branch resolves by an authored route.
- C4_04's grief comes from its clock and weather lock, never a grade request.

**Budgets and headroom.**
- Budget: inside US-GPL-01's 0.5 ms game thread and US-GPL-05's 0.42 ms crisis share; script data at or under 40 MB of 48 MB (83%); each mission set under 3,000 actors and 150 MB, so swaps fit the 1.5 s cover.
- Capacity headroom: encounters for 24 workers and 16 security men, twice the planned crowd; line tables for ten times the draft.
- Extension headroom: new scenes, recipients and companion hooks are data; a new writer choice needs only a record change.
- Schedule headroom: the high estimate of 10 covers rework when final corridor art moves sight lines, and a second storm readability pass.

**Test plan.**
- `TNWK.C4.Playthroughs` and `TNWK.C4.FactsFixed` per change in CI; idle bots on C4_04 and C4_05.
- Nightly look cams; US-QA-03 runs the C4_03 analyser; US-QA-01 profiles the storm.

**Out of scope.**
- Corridor systems (US-GPL-05); the press (US-GPL-06); Tom calling later meetings (US-AI-01).

**Risks and open questions.**
- Open question for the producer: C4_05 needs US-GPL-06, the storm US-REN-06, and Bea's protection US-AI-03, none in the map's dependencies. If the high estimate holds, split C4_02 and C4_03 into their own story.
- Open question for the writers: Nathan's "the fourteenth" falls after C4_03's window, which closes on 12 September; the quiet plan says "at night" but C4_03 is locked to the afternoon; the bible names no C4_05 attacker.
- New detail for the writers to approve: the wounded come home on Rosa's wagon.
- Open question for `narrative-systems`: the C4_01 slate and C4_02 track plan lack `objects.json` entries, and C4_05 records no optional evidence, though the bible ties what is provable to it.

## US-GPL-13: Chapter 5 missions: C5_01 to C5_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 11 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-04, US-HOR-03, US-ANI-06, US-CIN-03, US-UI-04, US-GPL-03, US-GPL-02, US-AI-03
- **Traces to:** INT-06, INT-08, INT-13, INP-08, PHY-07, PHY-09, PHY-10, CIN-02, CIN-03, HRS-05, HRS-07, DLG-11, D-CH-14, D-CH-16, D-WS-02, D-WS-04; STORY_BIBLE.md, Chapter Five; STORY_BIBLE.md, Game structure and mission rules; WORLD_STREAMING_ARCHITECTURE.md §2, §6, §7
- **Missions:** C5_01, C5_02, C5_03, C5_04, C5_05

**Story.** As a player, I want to ride Rosa's way out and come back, seat every person before any furniture, open the door at Black Creek and walk to Dane's table myself, so that Amos's surrender is chosen in play and ends his free roam with nothing hidden.

**Context.** The records run from 1 October to 23 November 1903. Facts: `mercy.evacuated` (C5_02), `evidence.in_custody` (C5_03), `harker.taken_alive` (C5_04), `amos.surrendered` (C5_05). Outcomes: `c5_01.told_rosa`, `c5_02.cargo` within `c5_02.cargo_slots` (1 to 3, frozen at start), and an evidence entry from C5_03. C5_04 and C5_05 are `continuous`, C5_04 has `warnBefore`, and C5_05 advances the date to 18 January 1904.

**Scope.**
- C5_01, 1 to 20 October, free-roam autumn weather: see the packed wagon, ride part of the Hollow Pass road with Rosa, return; `c5_01.told_rosa` is a two-line dialogue choice (DLG-11). No failure.
- C5_02, 1 to 15 November, behind the dated card that brings winter, locked 10:00 to 15:00 in first snow: `seat_everyone` (checkpoint) on US-GPL-03's seating, children seated first with a guardian; `cargo` loads up to `c5_02.cargo_slots` piles; `convoy` takes Rosa's wagons to Lark Siding (HRS-07). `L_AltSite_Refuge` starts at C5_02; `L_Mercy_Evacuated` replaces the press room, windows, slate and aftermath at `C5_02+`. Restart at `seat_everyone`.
- C5_03, 5 to 20 November: hand each document to Dane, who signs for it (US-UI-03), plan the witnesses' travel with Pike and Nell, then agree terms in a scene with no immunity and no refusal.
- C5_04, 18 to 22 November, locked 22:00 to 02:00 in light, calm snow: ride to the archive; Amos may cross the yard gate by restraint or avoidance; at `doors` (checkpoint) Harker speaks and the only verb is `Drop`; then `lift_bar` (INT-06), `brace` (PHY-07) and `carry` (INT-08) on US-GPL-04's timeline. Rosa and Nell stop Harker in a US-CIN-03 scene; Amos never fights him. Horses refuse the fire (HRS-05). Restart at `doors`.
- C5_05, 18 to 23 November, locked 05:00 to 06:30, clear with ash fall: `dawn`, `belongings`, then `walk` as a playable scene (CIN-03) with the escape wagon visible and never reachable, and `table`, the gun laid down without a cut (CIN-02, PHY-10).
- Sequence: US-GPL-01's gate shows US-UI-04's warning naming the seven arcs that expire before C5_04; from Continue to C5_05's end there is no free roam or travel, and the 02:00 to 05:00 jump happens under one fade.
- Free roam ends: after `table` the date advances under Chapter Six's card straight into C6_01.
- Production inputs: the Chapter Five screenplay, archive, Lark Siding and Hollow Pass art, captured performances and voice. Until then: blockout with authored LODs, scratch lines and `TEMP_` performances (D-CH-16).

**Acceptance criteria.**
1. Given the reference build's `generous`, `middling` and `careless` playthroughs replayed by a bot in a packaged build, then every stage, both `c5_01.told_rosa` options and every cargo combination each readiness band allows complete, and the journal matches event for event.
2. Given every route, then `mercy.evacuated`, `evidence.in_custody`, `harker.taken_alive` and `amos.surrendered` hold with unchanged statements, Bertha survives, and the write guard counts zero fact writes from scripts.
3. Given C5_02 at each band, then every person is seated before `cargo` opens, no child is a pile, a withheld seat or a prompt subject, the convoy has no timer, and the season change completes behind the dated card within 8 s with zero never-in-view violations.
4. Given C5_04 at each band, when a bot never presses early, never releases, or idles 20 minutes per stage, then the rescue completes every time, and a full run passes on a DualShock 4 and on keyboard and mouse alone (INP-08).
5. Given C5_04 and C5_05 captures in SDR and HDR on Laptop and High, when US-REN-06's analyser runs, then every capture passes.
6. Given the warning accepted, when the player quits and reloads anywhere in C5_04 or C5_05, then play resumes at the last checkpoint inside the sequence and no free-roam, map or travel action is reachable.
7. Given the C5_05 walk, when input is released for 20 minutes, then the scene holds with no timeout; no input reaches the wagon or any exit; ten playbacks of the table moment are frame-identical in pose.
8. Given C5_05 complete, then the story date is 18 January 1904, the escape wagon variant is `absent`, and loading the next save starts C6_01 behind its chapter card.

**Technical approach.**
- Scripts are data on US-GPL-01's nodes; facts come only from `completeMission` (D-WS-02).
- C5_04's critical zones advance on stage events only, so INT-13 holds by construction; bands read through `IStoryState` choose routes and injury states.
- Harker and Bertha are essential (D-CH-14, PHY-09); a lethal state becomes US-AI-03's authored escape or a restart.
- The sequence lock is mission-director state, never story state; US-GPL-08 reads it to hide travel and free-roam starts.

**Budgets and headroom.**
- Budget: inside US-GPL-01's 0.5 ms game thread and US-GPL-04's fire shares; script data at or under 40 MB of 48 MB (83%); mission sets under 3,000 actors and 150 MB, swaps inside the 1.5 s cover.
- Capacity headroom: six wagons and 48 seats, twice the planned convoy; 16 people behind the archive door.
- Extension headroom: new cargo kinds and witnesses are data; a later-playthrough skip of the warning is one setting.
- Schedule headroom: the high estimate of 11 covers a fire re-tune on final archive art and a second snow-driving pass.

**Test plan.**
- `TNWK.C5.Playthroughs`, `TNWK.C5.NoTimingFail`, `TNWK.C5.SequenceLock` and a cargo matrix per band, in CI.
- US-QA-03 runs the analyser; US-QA-01 profiles the convoy and the door.

**Out of scope.**
- The Fire System (US-GPL-04); wagons (US-HOR-03); the warning screen (US-UI-04); C6_01 onward (US-GPL-14).

**Risks and open questions.**
- Open question for the producer: C5_02 needs US-GPL-03, the archive yard US-GPL-02, and escapes US-AI-03, none in the map's dependencies. If the high estimate holds, split C5_04 and C5_05 into their own story.
- Open question for `narrative-systems`: C5_03's record says county seat, but MAP_DESIGN.html and the draft say Riggs Station's freight shed; `objects.json` lacks the architecture's alternate-site cargo object, and `L_Mercy_Evacuated`'s left-behind piles depend on `c5_02.cargo`, which a layer cannot express.
- New detail for the writers to approve: who stands behind the archive door, proposed as Bertha and four clerks.

## US-GPL-14: Chapter 6 missions: C6_01 to C6_05

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-GPL-06, US-CIN-03, US-UI-03, US-UI-04
- **Traces to:** CIN-02, CIN-03, CIN-04, CIN-07, CLO-03, CLO-04, DLG-10, DLG-11, DLG-14, INT-09, INT-12, D-CH-07, D-CH-08, D-CH-13, D-CH-16, D-WS-02, D-WS-04; STORY_BIBLE.md, Chapter Six What He Says Under Oath; WORLD_STREAMING_ARCHITECTURE.md §2; DIALOGUE_DRAFT.md, Chapter Six
- **Missions:** C6_01, C6_02, C6_03, C6_04, C6_05

**Story.** As a player, I want Amos's last chapter to be five closed rooms where I speak, write, fold and listen, with no road, horse or gun, so that his testimony, Nell's negotiation and his death are things I take part in quietly and cannot bargain with.

**Context.** Every Chapter Six record has `freeRoamAfter` `closed`: the reference build refuses `advanceDays` and optional starts, and each `startMission` moves the date into the next window. All five are contained maps (zones `jail` and `county_seat`). C6_01's one choice, `c6_01.manner` (`plain` or `excuses`, as dialogue), changes only trust entries for Nell and Bertha; both establish `amos.testified`. C6_02 plays Nell and freezes `c6_02.mercy_status` on completion. C6_03 establishes `amos.convicted` and `harker.convicted`. C6_04 spans months, establishes `amos.letter_delivered` and jumps to 1904-07-14. C6_05 freezes `c6_05.visit_tone` at start (`warm`, `careful` or `formal`), establishes `amos.executed` and jumps to 1910-08-02.

**Scope.**
- Five `UMissionScriptAsset`s on US-GPL-01 with the record stage IDs, and mission sets `MS_C6_01_Courtroom`, `MS_C6_02_Receiver`, `MS_C6_03_Court` and `MS_C6_Cell`.
- A closed-roam chain on US-GPL-08's mission starts: each completion starts the next required mission behind US-UI-04's cover; a save between them resumes at that start.
- C6_01: a witness-stand playable scene (look, one verb) on US-CIN-03; the C2_04 duty roster as the same US-UI-03 exhibit; Nell leaves at one fixed line in both branches.
- C6_02: Nell lays out US-UI-03 documents chosen from `IStoryState` (subscriptions, contracts, receipts, settlement), never totals; a held pen stroke strikes the clause and cannot be refused.
- C6_03: sentencing with no gavel flourish, Harker's plainer and shorter; Bertha's line outside.
- C6_04: US-GPL-06's letter writer and paper tags for coat, cup, rule and pencil (CLO-03), between three `TimePasses` cards set like newspaper datelines.
- C6_05: US-CIN-03's variant visit, the cloth fold (CLO-04) and the non-interactive transition through US-CIN-02; completion under the Epilogue card.
- Grey-box maps, `TEMP_` blocking and `TEMP_VO_` lines (US-AUD-02) until production delivers art, capture, voice and score.

**Acceptance criteria.**
1. Given golden saves at C5_05 complete, when a bot plays C6_01 with `plain` and with `excuses`, then both reach `the_door` and establish `amos.testified`, Nell leaves at the same line, each journal matches the reference build's for that choice, and the two differ only in the choice and its trust entries.
2. Given every between-missions beat from C5_05 to C6_05, when loaded, then the next Chapter Six mission starts behind cover with no frame of free roam, and `WhyNotStart` for `A_GRAVES_1` reports free roam closed.
3. Given saves resolving each `c6_02.mercy_status` value, when C6_02 runs, then the receiver's variant matches the flag frozen at completion, the clause is always struck, and no document shows a sum, band, bar or score.
4. Given C6_04, when its four stages complete, then each card's date lies inside C6_04's window, completion sets 1904-07-14, and on the next entry to Mercy `mercy.press.amos_cup` and `mercy.reading_room.coat_hook` resolve `on_shelf` and `empty`.
5. Given C6_01 and C6_05 left idle for 20 minutes at every stage, then no timer runs, nothing is chosen or failed, C6_05 shows only the fold prompt, and after the fold there is no frame of player control, no combat or escape prompt, and time dilation stays 1.0.
6. Given each `c6_05.visit_tone` value, when `LS_C6_05_Visit` plays, then every fixed line plays in order, and the transition scene and its assets are identical across all three; asset lint fails any gallows, rope or body asset referenced by it.
7. Given the 18 combinations of `c6_01.manner`, `c6_02.mercy_status` and `c6_05.visit_tone`, when C6_05 completes, then the fact set is identical in all, the date is 1910-08-02, and the protagonist is Nell.
8. Given the C6_01 courtroom with 24 characters and the C6_05 cell, in a packaged build on the reference laptop plugged in after 15 minutes, then frames hold 30 fps with p99 within 33.3 ms, and the Epilogue card's swap stays within 8 s.

**Technical approach.**
- Scripts call only `startMission`, `reachStage`, `choose` and `completeMission`; facts come from completion (D-WS-02). The cup and coat hook reveal on the next entry to Mercy (D-WS-04).
- The receiver's variant needs the outcome before completion. Nothing in C6_02 writes to the tracks, so the freeze can move to `on: start`; until then the script reads a read-only preview and asserts it equals the frozen value.
- C6_04's journal date stays 1904-05-01 until the jump, because `advanceDays` is refused during a mission. Cards and the climbing window light read per-stage display dates from the script, submitted as a mission lock; the alternative is an optional `date` on record stages.
- The fold is US-ANI-07's `ATNWKClothProp` `Fold` verb, held or toggled (INT-12, D-CH-08), with subtitles on (DLG-14).
- The transition's train shot is framed away from Mercy, because `L_Mercy_Evacuated` spans to `C6_05+`.

**Budgets and headroom.**
- Budget: each script and mission set allocated 10 MB inside US-GPL-01's gameplay line, landing at or under 8.5 MB (85%); at most 12 live triggers per stage inside US-GPL-01's 0.5 ms; swaps inside the 1.5 s cover hold.
- Capacity headroom: scripts sized for eight stages and eight cards per mission, twice C6_04's; documents through the 10× text pipeline.
- Extension headroom: a `formal` take, more hearing days, new documents and fragments are data; scripts port to UE6 as data.
- Schedule headroom: the high estimate of 9 covers re-staging when capture replaces `TEMP_` blocking and the date or freeze contract changes.

**Test plan.**
- `TNWK.Missions.C6.Matrix` replays the 18 combinations against the Node reference; idle and early-release bots for AC 5.
- QA plays the chapter on the reference laptop with US-QA-01 telemetry and checks the E01 arrival's never-in-view log.

**Out of scope.**
- The letter writer and tags (US-GPL-06); performance and cloth (US-CIN-03, US-ANI-07); cards (US-UI-04); 1910 layers (US-WLD-02); C5_05 (US-GPL-13).

**Risks and open questions.**
- Open question for the producer: the cards need US-UI-04, not a map dependency.
- Open question for `narrative-systems`: move the `c6_02.mercy_status` freeze to start, and add stage dates for C6_04?
- Open question for the writers: what confirms the execution (any element is a New detail for the writers to approve), whether `formal` gets its own take, and how Amos is present for Bertha's line outside.

## US-GPL-15: Epilogue missions: E01 to E04

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-WLD-05, US-CIN-03, US-AI-01, US-GPL-06, US-GPL-02, US-AI-02, US-HOR-03, US-UI-04
- **Traces to:** CIN-02, DLG-06, DLG-10, HRS-06, HRS-07, HRS-08, INT-04, INT-06, INT-09, INT-11, PHY-03, PHY-09, D-CH-13, D-CH-14, D-CH-15, D-WS-02, D-WS-04; STORY_BIBLE.md, Epilogue The Names We Keep; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md §6
- **Missions:** E01, E02, E03, E04

**Story.** As a player, I want to arrive in 1910 as Nell with the post, finish her account, refuse Silas's errand and carry the old table through the doorway myself, so that the town I helped save, or lose, is lived in, and the evening goes on without Amos.

**Context.** C6_05 jumps the date to 1910-08-02, and with `amos.executed` the reference build makes Nell the protagonist. E01 (arrive, rounds) reopens free roam. Its place is "Mercy, or Lark Siding if Mercy was lost"; the 1910 layers start at `C6_05+`: `L_Mercy_1910_Coop`, `L_Mercy_1910_Lease` or `L_Mercy_1910_Lost` by `c6_02.mercy_status`, `L_AltSite_1910_Home` for `elsewhere`, `L_AltSite_1910_Village` otherwise, and `L_Valley_1910_Growth` always. E02 (interviews, verify, typeset, revise) establishes `nell.final_issue`. E03 (silas, deliver as checkpoint, recover) has approaches `persuade` and `confront`, failure on `nell_incapacitated` or `protected_harmed` restarting from `deliver`, and freezes `e03.silas` as `courier` or `rides_away`. E04 (doorway, places, supper) completes by setting `mercy.press.amos_cup` to `pencils_by_press`. In `objects.json` the table's card becomes `wooden_shim` from `amos.executed`, so the fitted repair is on the leg from the first 1910 entry.

**Scope.**
- Four script assets on US-GPL-01; mission sets `MS_E01_Post`, `MS_E02_PrintShop`, `MS_E03_Claim` and `MS_E04_Supper`, each placed at Mercy or Lark Siding by `c6_02.mercy_status`.
- E01: Nell rides beside Rosa's signed company wagon (HRS-07, HRS-08) with a riding conversation (DLG-06), then delivers letters by hand to the 1910 roster from US-AI-01; recipients and doors come from `IStoryState`, never a list of who was lost.
- Free roam as Nell after E01 through US-GPL-08: her horse (HRS-06), her ledger and the fund book.
- E02: interviews through the conversation director, verification marks in Nell's ledger (US-UI-03), then US-GPL-06's composing stick, proofs and Bertha's mark; names printed by the evidence band.
- E03: a ride to the claimants with risk and Nell's combat set from US-GPL-02; recovering the claimant's property; Silas protected and never a combatant.
- E04: P01's door kit; Nell lifts the pins (INT-06) while Archie, the apprentice, holds the weight (INT-04, INT-11); places set by hand for the people present; the cup to the press (INT-09); the handoff to supper with credits over live play (CIN-02).
- Grey-box 1910 layers with `TEMP_` signs and `TEMP_VO_` lines until production delivers art, capture, voice and music.

**Acceptance criteria.**
1. Given saves at C6_05 complete for each `c6_02.mercy_status`, when E01 starts behind the Epilogue card, then Nell arrives at Mercy for `cooperative` and `lease` and at Lark Siding for `elsewhere`, the active layers match the catalogue, the arrival line matches the variant, and the never-in-view log is empty.
2. Given E01 complete, then free roam is open as Nell with her horse and ledger, `A_GRAVES_1` or `A_GRAVES_2` is offered if unfinished, and with that arc open E02 starts only after the expiring-arc notice.
3. Given E02 at evidence low, mid and high, then the issue prints the names that band allows with Ada Duarte first, Bertha's mark always forces the bar line first, and every run establishes `nell.final_issue`.
4. Given E03 with each approach and each Silas trust band, then `e03.silas` matches the reference build, Silas never draws on Nell or enters a combat role, no duel encounter exists, and `archie` never spawns in a combat-tagged space.
5. Given E03 with Nell incapacitated during `deliver`, then the mission restarts from `deliver` behind cover within 3 s, with no death shown.
6. Given E04 in all three outcomes, then the table carries the wooden shim and never rocks, places are offered only for people `IStoryState` says are present, no place is offered for Amos, credits start while conversations and the press keep running, and the next entry resolves the cup as `pencils_by_press`, where Nell put it.
7. Given the 12 combinations of `c6_02.mercy_status`, `e03.approach` and the Silas trust band, when E04 completes, then the fact set is identical and the journal matches the reference build.
8. Given the E01 arrival with wagon and the E04 supper with seven characters, in a packaged build on the reference laptop plugged in after 15 minutes, then both hold 30 fps with p99 within 33.3 ms.

**Technical approach.**
- Location is data keyed on the outcome, so Lark Siding reuses each script's stages and anchors.
- The roster, recipients and places read `IStoryState` and US-AI-01's 1910 schedules; nothing is stored (D-WS-02).
- E03's confrontation is a conversation; Silas is protected, so a shot at him returns the fail result (PHY-09, D-CH-14).
- E04 reuses US-ANI-05's constraint objects; the lock is 19:30 to 21:30, clear, mirroring P01's composition.
- Season and growth come from US-WLD-05: late summer 1910, autumn for E03.

**Budgets and headroom.**
- Budget: each script and mission set allocated 12 MB, landing at or under 10 MB (83%) inside US-GPL-01's gameplay line; at most 16 live triggers and 8 hostiles in E03 inside US-GPL-01's 0.5 ms.
- Capacity headroom: 48 mail recipients and 16 places at the table, twice the planned roster; line data through the 10× text pipeline.
- Extension headroom: more deliveries, claims and post-credits errands as Nell are data on the same scripts.
- Schedule headroom: the high estimate of 10 covers building every stage twice (Mercy and Lark Siding) and E03 encounter tuning.

**Test plan.**
- `TNWK.Missions.Epilogue.Matrix` replays the 12 combinations against the Node reference; US-QA-02's sweep covers the 1910 layers.
- QA plays E01 and E04 in each outcome on the reference laptop with US-QA-01 telemetry.

**Out of scope.**
- Typesetting and proofs (US-GPL-06); credits interface (US-UI-04); 1910 layer content (US-WLD-02); the headstones arc (US-GPL-16).

**Risks and open questions.**
- Open question for the producer: E02 needs US-GPL-06, E03 US-GPL-02 and US-AI-02, E01 US-HOR-03, and the notice US-UI-04, none in the map dependencies.
- Open question for `narrative-systems`: E02 and E04 records give zone `mercy` only, and the table and cup objects live in zone `mercy`; how do they resolve at Lark Siding for `elsewhere`?
- Open question for the writers: is Silas at the E04 table when he takes courier work? What is the claimant's property? Either answer is a New detail for the writers to approve.
- Risk: the catalogue row and the pipeline's table states say "until E04" while `objects.json` shims from `amos.executed`; their owners should align the wording.

## US-GPL-16: Companion stories: eight optional arcs

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Should
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-AI-03, US-UI-03, US-HOR-03, US-GPL-06
- **Traces to:** DLG-10, DLG-11, HRS-07, HRS-08, INT-09, INT-12, PHY-03, D-CH-10, D-CH-15, D-WS-02, D-WS-04, D-WS-05; STORY_BIBLE.md, Optional companion stories; STORY_BIBLE.md, How attachment is earned; STORY_BIBLE.md, Game structure and mission rules
- **Missions:** C5_04, E02 (expiry gates); companion missions `A_ROSA_1` to `A_GRAVES_2`

**Story.** As a player, I want eight short companion stories about money, houses, recipes, letters and graves, so that I know these people better, while skipping any of them never costs me a fact, a scene or the ending.

**Context.** `arcs.json` lists eight arcs, two missions each, all with one stage: Rosa's tariff book (`A_ROSA_1` route, `A_ROSA_2` contract), the Price house (`A_PRICE_1` land, `A_PRICE_2` plan), Tom's bad recipe (`A_TOM_1` find, `A_TOM_2` cook), Silas's letters (`A_SILAS_1` letters, `A_SILAS_2` reply), Bertha's laundry (`A_BERTHA_1` document, `A_BERTHA_2` repair), Nell's subscriptions (`A_SUBS_1` stories, `A_SUBS_2` subscribers), the other side of the robbery (`A_GUARD_1` visit, `A_GUARD_2` help) and the missing headstones (`A_GRAVES_1` records, `A_GRAVES_2` families). Seven expire before C5_04 (windows end 1903-11-17); the headstones expire before E02, run to 1910-09-30 and are playable by `any`. No record establishes a fact; effects are ledger and fund entries only, such as $200 of legitimate freight income from `A_ROSA_2` and restitution against `harm.bertha_claim` and `harm.guard_injury`. The bible forbids a superior death scene or collectibles gating the ending.

**Scope.**
- Sixteen script assets on US-GPL-01, one per record, using its stage IDs.
- Rosa: a freight route ridden beside her wagon (HRS-07, HRS-08), then a shipper's office where the combat kit stays holstered.
- Prices: plots walked with June on the US-UI-03 map; Nathan's plan simplified by pencil on paper (INT-09).
- Tom: a conversation hunt at an old cook's camp, then cooking at Mercy's stove on US-AI-01's kitchen interactables.
- Silas: his sister's letters as US-UI-03 documents; the reply on US-GPL-06's letter writer with Silas's own fragments.
- Bertha: documenting the claim, then repairing her equipment; her choice sets contain no reconciliation option.
- Subscriptions: homestead conversations with Nell; signing named readers into the fund book.
- Guard: finding the man the crew hurt; the practical help he asks for, with no forgiveness required.
- Headstones: matching graves to records and confirming names with families, built for Amos in 1903 and Nell in 1910.
- Content lint and grey-box arc maps with `TEMP_VO_` lines until art, capture and voice arrive.

**Acceptance criteria.**
1. Given grey-box builds of all 16 missions, when a bot completes each, then its ledger and fund entries match the reference build, and content lint fails any optional record that establishes a fact or any required record listing an `A_` mission as a prerequisite.
2. Given saves generated for all 256 combinations of arcs complete and not started, when each plays from C5_04 to E04, then every required mission completes, the fact set at E04 is identical, and the ending is reachable with no arc complete.
3. Given those 256 saves, when Bea's death in C4_03 and the C6_05 transition play, then the same scene assets and takes are used, and scene-condition lint fails any condition reading an arc mission, an arc flag or an arc ledger source.
4. Given a save before C5_04 with each arc not started, half done and complete, when the warning is accepted, then exactly the open arcs expire, completed parts keep their entries, and the headstones stay open until the notice before E02.
5. Given `A_GRAVES_1` as Amos in 1903 and `A_GRAVES_2` as Nell in 1910, or both as either, then each completes with the protagonist's own journal and adds `names_restored`.
6. Given any later line that mentions an arc's payoff (Tom's stew in C6_05 and E04, Rosa's sign in E01), when lint runs, then each has a variant for the arc not done (DLG-10).
7. Given the Rosa office, Bertha's and the guard's missions, then no weapon can be raised in the office, no choice set offers reconciliation or forgiveness, and no arc encounter is combat-tagged with `archie` present.
8. Given `A_ROSA_1`'s wagon route with Rosa talking, in a packaged build on the reference laptop plugged in after 15 minutes, then the frame holds 30 fps with p99 within 33.3 ms.

**Technical approach.**
- Scripts write only through the mission runtime; payoffs reach later play as tracks, flags and variants (D-WS-02), revealed on the next entry (D-WS-04).
- Readers in the fund book show as names, never totals (D-CH-10).
- Proposed objects for visible payoffs, a New detail for the writers to approve: a repaired wagon in Mercy's yard, staked Price plot, a cottage built to Nathan's simplified plan, a better supper variant, and Bertha's own sign.

**Budgets and headroom.**
- Budget: each script and mission set allocated 4 MB, landing at or under 3.4 MB (85%) inside US-GPL-01's gameplay line; at most 8 live triggers per mission inside US-GPL-01's 0.5 ms game-thread landing; arcs add mission sets and variants only, never a span layer, so reveals stay inside the 1.5 s cover hold.
- Capacity headroom: 32 arcs and 64 missions in data, twice today's.
- Extension headroom: new arcs, 1910 errands and three-mission arcs are data.
- Schedule headroom: the high estimate of 10 covers the two-protagonist headstones, payoff objects arriving late from `narrative-systems`, and one arc gaining a second stage after writer review.

**Test plan.**
- `TNWK.Arcs.Combinations` over the 256 saves against the Node reference; lint with seeded bad records and lines.
- QA plays each arc on the reference laptop with US-QA-01 telemetry; US-QA-04's playtest asks whether each payoff was noticed on the next return.

**Out of scope.**
- The notices (US-UI-04); companions and Archie's exclusion (US-AI-03); wagons (US-HOR-03); payoff objects (`narrative-systems`) and their art (production).

**Risks and open questions.**
- Risk: a payoff goes unnoticed, breaking the bible's next-return rule. Mitigation: each payoff object sits on that companion's daily route (US-AI-01).
- Risk: arcs become richer than one stage. Mitigation: split into two four-arc stories past 8 likely; proposed to the producer.
- Open question for the producer: Rosa's route needs US-HOR-03, the reply US-GPL-06; neither is a map dependency.
- Open question for the writers: `A_SUBS_2` adds Nell trust, which can warm C6_05's tone; is that allowed?

## US-GPL-17: Free-roam activities: fishing, cards, contests, hunting, deliveries and claims

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-12 Campaign production: every mission on the systems
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-08, US-ANI-08, US-AI-04, US-HOR-02, US-GPL-02, US-UI-03
- **Traces to:** D-CH-08, D-CH-10, D-CH-13, D-WS-02, D-WS-04, D-WS-05, INT-01, INT-09, INT-12, HRS-05, HRS-09, DLG-05; STORY_BIBLE.md, C2_03; STORY_BIBLE.md, game structure (after the epilogue); STORY_BIBLE.md, restitution guardrails
- **Missions:** C2_03, E01, E02, E03, E04

**Story.** As a player, I want to fish at Sunday Pool, sit in on a hand of cards, help with a hopeless cooking contest, and, as Nell after the epilogue, hunt, carry deliveries and help claimants, so that ordinary life in the valley is something I do, not scenery, and the game keeps going after the story ends.

**Context.** The bible makes C2_03 "a required stretch of ordinary life": a fishing trip, a disastrous cooking contest and an evening of songs, cards and overlapping conversations. It also says that after the epilogue Nell can continue deliveries, claims, exploration and hunting. No story owned any of these. US-GPL-10 sat at the 8-week split limit carrying C2_03's fishing, contest and cards, and US-GPL-08 listed hunting, fishing and deliveries as out of scope. The bible's guardrails say restitution is not improved by unrelated fishing: activities must never feed a track, the ledger or the fund. This story builds the activities once, as data on the systems, and C2_03 and free roam both use them.

**Scope.**
- `UTNWKActivityAsset`, a data asset per activity with its verbs, interactables, holds, outcome rolls and spoken lines; `UTNWKActivityDirector`, a game-instance subsystem that starts, pauses and ends activities and hands control to and from US-GPL-08's free roam.
- Fishing: cast, wait, set and land with holds of 0.3 to 2.0 s or toggles and no fail state (D-CH-08, INT-12); fish species by place, season and hour; a caught fish is an item that can be kept, cooked by Tom or released.
- Cards: a table game built on US-ANI-08's tabletop objects, with companions and residents as players through the conversation director (DLG-05). Rules are an original, period-plausible game; no money changes hands with the protagonist, so cards can never become a resource loop.
- The cooking contest: Amos's chores as no-fail held actions; the result is authored per helper, never scored.
- Hunting (Nell, after E04, and Amos where free roam allows): tracking signs, a rifle from US-GPL-02, an authored clean kill on species from US-AI-04, and carrying game on the horse (HRS-09). No pelt grades, no quality stars, no perfect-kill rating.
- Deliveries and claims after E04: data-driven errands built on US-GPL-08's offers, carrying letters, goods or papers between named people and helping claimants named in E03 file their papers at the county seat.
- Lint rules: an activity asset cannot reference a track, the ledger, the fund or a fact.

**Acceptance criteria.**
1. Given C2_03 played with and without each optional activity, when the mission completes, then the journal matches the Node reference build exactly, and no track band, ledger entry or fund entry differs from a run with every activity skipped.
2. Given fishing with each hold setting and the toggle alternative, when a player holds the wrong length or leaves the controller for 2 minutes, then nothing fails, the line stays slack and the next input resumes; across 1,000 automated casts at Sunday Pool in summer, at least one species from the place's table lands.
3. Given a hand of cards with Nell and three residents in the C2_03 supper scene, when a conversation interrupts the hand, then the hand pauses at the current card and resumes after the conversation, and no prompt or panel shows a score, purse or meter.
4. Given hunting after E04, when the player shoots a deer from US-AI-04, then the death plays an authored clean animation (D-CH-13), nothing is graded or rated, and the carcass rides on the horse until delivered to the reading-room kitchen or a named household, after which it is gone.
5. Given a free-roam gunshot within 40 m of a horse, then the horse reacts through US-HOR-02's fear rules (HRS-05) exactly as for any other gunshot.
6. Given every post-epilogue delivery and claim, when a bot completes all of them, then each ends with an authored line from its recipient, no required fact or flag changes, and the errand list never runs dry before 20 errands.
7. Given C2_03's fishing and contest and the E04-onward valley, in a packaged build on the reference laptop plugged in after 15 minutes, then each holds 30 fps with p99 within 33.3 ms.

**Technical approach.**
- The activity director writes nothing to story state; it reads `IStoryState` for scope and protagonist and calls only US-GPL-01's mission stages when an activity is a stage of C2_03 (D-WS-02).
- Every activity is interactable data (INT-01, INT-09): the rod, the line, the cards, the contest pots and the game carcass are `UTNWKInteractableDefinition`s, so new activities need no code.
- Fish behaviour is a small simulation on the line, not an animal agent; species tables are data per place, season and hour, read from US-WLD-05's season.
- Conduct still applies: shooting near people or at a horse is judged by the one conduct rulebook (D-WS-05). Hunting never targets people.
- Errands are offers through US-GPL-08 and appear on arrival or under cover (D-WS-04).

**Budgets and headroom.**
- Budget: 0.15 ms of game thread allocated, landing at or under 0.13 ms with one activity running; 8 MB of the gameplay, script and interface line, landing at or under 6.8 MB.
- Capacity headroom: built for 16 activity types and 60 errands, twice what is planned; species and errand tables sized for 10 times today's text.
- Extension headroom: new activities (horse races, shooting at targets, a second card game) are data; species are rows; companions can join activities through the conversation director without new code.
- Schedule headroom: the high estimate of 9 covers a second pass on cards if playtests find the rules unclear, and tuning hunting so it never feels like a grading system.

**Test plan.**
- `TNWK.Activity.NoStoryWrites` replays C2_03 with every activity combination and compares the journal with the Node reference build.
- `TNWK.Activity.Fishing.Soak` runs 1,000 casts per place and season; a lint run seeds an activity that references a track and expects failure.
- US-QA-04 runs C2_03 and a post-epilogue hour with first-time players; US-QA-01 profiles both on the reference laptop.

**Out of scope.**
- Wildlife agents and their behaviour (US-AI-04); free-roam offers and wayfinding (US-GPL-08); C2_03's scenes and conversations (US-GPL-10); combat (US-GPL-02).

**Risks and open questions.**
- Risk: activities drift into a reward loop. Mitigation: lint forbids any write to tracks, the ledger, the fund or facts, and criterion 1 proves it per change.
- New detail for the writers to approve: the card game's rules and name, the fish species, who receives deliveries after E04, and which claimants Nell helps.
- Open question for the owner: should post-epilogue deliveries pay Nell anything? The default is no money at all, because no purse or economy exists.

## US-GPL-18: First slice missions: P01, P02 and C1_01

- **Department:** Gameplay and missions (`gameplay-missions`)
- **Epic:** EP-08 Missions and set-piece systems
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-01, US-GPL-02, US-GPL-03, US-GPL-07, US-GPL-08, US-ANI-05, US-ANI-08, US-CIN-02, US-AUD-04, US-AI-01, US-HOR-02, US-REN-04, US-UI-03
- **Traces to:** D-WS-02, D-WS-04, D-WS-05, D-CH-08, D-CH-13, D-CH-14, D-CH-16, INT-04, INT-05, INT-06, INT-09, PHY-03, PHY-04, DLG-05, CIN-02; STORY_BIBLE.md, P01, P02 and C1_01; CHARACTER_PIPELINE_REQUIREMENTS.md, P01 tests; WORLD_STREAMING_ARCHITECTURE.md §2 and §4
- **Missions:** P01, P02, C1_01

**Story.** As a first-time player, I want to carry the table into Mercy with Nell, ride to Riggs Station with Rosa and see what Amos did in 1891, then stop a cash coach and decide what happens to other men's wages, so that the first three missions play from start to finish and the M2 slice test has something real to test.

**Context.** The M2 exit says P01, P02 and C1_01 are playable end to end and the bible's slice test passes, but the readiness review (docs/backlog/REVIEW_READY_M1_M2.md, proposal 1) found that no story built them: US-GPL-01 makes grey-box scripts only, and the chapter stories start at C1_02. The records in `world-state/data/missions.json` set the shape. P01 (1903-04-18 to 04-24) runs `carry`, `doorway`, `level`, `supper` and `promise`, restarts from `carry`, and leaves free roam inside Mercy. P02 (04-20 to 04-30) runs `ride`, `roadside`, `mail`, `notice`, `memory` and `hide_reply`, with approaches `intimidate` and `restrained_fight`, establishes `mercy.eviction_served` and `amos.hid_reply`, and restarts from `roadside`. C1_01 (05-01 to 05-15) runs `plan`, `ride`, `stop_coach`, `allocate` and `supper`, with approaches `switchback` and `roadblock`, the choice `c1_01.wage_packets` (`returned` or `kept`), and restarts from `stop_coach`. The M1 prototype already proves P01's carry, doorway and supper handoff (P01 tests T1 to T10); this story turns them into missions.

**Scope.**
- Full `UTNWKMissionScriptAsset`s for P01, P02 and C1_01 on US-GPL-01: objectives, triggers, encounters, checkpoints, mission sets and restart rules matching the records.
- P01: the table carry with Nell (INT-04, INT-05), lifting the hinge pins (INT-06), the folded card under the short leg (INT-09, US-ANI-08), the supper handoff (US-CIN-02) and the promise of a press day.
- P02: the ride with Rosa (US-HOR-02), the roadside confrontation on US-GPL-02's restrained kit (PHY-03, PHY-04), the mail stop, the notice, the 1891 memory and hiding the reply.
- The 1891 memory as a recorded `TEMP_` playback (D-CH-16) under an interim `LO_Memory1891` that art direction approves, inside the `memory_1891` contained map; the final values and the Fire System's seeded replay stay with US-GPL-04 and US-REN-04 in M3. A content and photosensitivity notice comes before it.
- C1_01: the plan at Bea's table, the ride, both approaches to the coach, the wage envelopes on US-GPL-03's allocation, and the supper menu that follows the choice at once.
- The M2 slice playtest moved here from US-QA-04, run by qa-performance with US-QA-04's protocol.

**Acceptance criteria.**
1. Given a new game, when a bot plays P01, P02 and C1_01 with every approach and both wage choices in a packaged build on the reference laptop, then every combination completes, and the journal matches the Node reference build event for event.
2. Given each failure condition in the three records, when it fires, then play restarts from the record's `restartFrom` stage behind a cover within 3 s, with no death shown and no change to a fact.
3. Given P01, when the player plays it with a DualShock 4 and again with keyboard and mouse, then P01 tests T1 to T10 pass as written in `docs/qa/P01_TEST_PROCEDURES.md`.
4. Given P02's memory, when it plays, then it is preceded by the notice, uses only `LO_Memory1891` as a look override, passes the Flash Governor's check in SDR and HDR, shows Amos barring the door, hesitating and breaking the bar, and offers no choice and no dialogue option.
5. Given C1_01 with `returned` and with `kept`, when the supper starts, then the menu is beans or meat and coffee at once, and on the next arrival in Mercy the strongbox and fund jar show the choice, never in view (D-WS-04).
6. Given the M2 slice playtest with at least 20 first-time players, when they finish C1_01, then the slice test's pass marks (proposed 16 and 14 of 20) are met or the failures are filed against named stories.
7. Given the three missions played back to back plugged in after 15 minutes, then each holds 30 fps with p99 frame time within 33.3 ms on the reference laptop.

**Technical approach.**
- Scripts are data on US-GPL-01; every write goes through the mission runtime API, so the missions cannot set a fact directly (D-WS-02).
- P02's roadside uses US-GPL-02's surrender and witnesses; conduct goes through the one rulebook (D-WS-05), and Rosa and Amos are essential with authored escapes (D-CH-14).
- The memory is a separate contained map entered and left under cover, so its look lock never touches the valley's lighting.
- Free roam after each mission follows `freeRoamAfter` through US-GPL-08: Mercy only after P01, open after P02 and C1_01.

**Budgets and headroom.**
- Budget: inside gameplay's 2.0 ms game-thread share, the three scripts land at or under 0.3 ms at any moment; script data at or under 6 MB of the gameplay, script and interface line, designed under 7 MB.
- Capacity headroom: the script assets carry twice the stages and triggers these records need, so the writers can add beats without new code.
- Extension headroom: P02's interim memory swaps for the M3 seeded replay without changing the script; a third road approach is one more encounter asset.
- Schedule headroom: the high estimate of 10 covers a second playtest round if the slice test fails, and rework if the interim memory is not approved.

**Test plan.**
- `TNWK.Slice.Combinations` replays every approach and choice combination headless against the Node reference build.
- The P01 procedures in `docs/qa/P01_TEST_PROCEDURES.md`, the slice playtest under US-QA-04's protocol, and US-QA-01's profiling of the back-to-back run.

**Out of scope.**
- The final 1891 memory, its look values and the Fire System replay (US-GPL-04, US-REN-04, M3); the chapter missions from C1_02 on (US-GPL-09); free-roam activities (US-GPL-17).

**Risks and open questions.**
- Risk: the interim memory is not approved and the slice cannot run P02 to the end. Mitigation: the owner may reword the M2 exit so P02 cuts to a `TEMP_` card at the memory.
- Open question for the writers: the dialogue draft offers three ways to clear the road in P02 (intimidate, pay a token, fight), while the record has two approaches; either the draft or `missions.json` changes.
- Open question for the owner: the slice test's pass marks and who may take part in playtests.
