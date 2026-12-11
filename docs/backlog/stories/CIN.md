# Cinematics stories

Owned by the `cinematics` agent. The department runs every story scene in engine, in real time, with the gameplay characters, their costumes and the current world state (D-CH-07): Sequencer scenes on possessed gameplay characters, prestreaming, seamless handoffs between play and scene at P01, C5_05, C6_05 and E04, playable scenes, variant performances from one scene asset, camera language enforced by tools, deterministic physics inside scenes, authored deaths, pause everywhere and skip on later playthroughs. It owns the Scene API in the contracts table and consumes `IStoryState`, the Cover API, the layer and variant resolver, the conversation director API and the Atmosphere Director.

## US-CIN-01: Real-time story scenes on live world state

- **Department:** Cinematics (`cinematics`)
- **Epic:** EP-09 Story scenes
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-01, US-AUD-03, US-ANI-01, US-UI-04, US-WLD-03, US-REN-01
- **Traces to:** D-CH-07, D-WS-04, D-CH-05, CIN-01, CIN-05, CIN-08, DLG-01, DLG-09; CHARACTER_PIPELINE_REQUIREMENTS.md §7; CHARACTER_PIPELINE_REQUIREMENTS.md §11; WORLD_STREAMING_ARCHITECTURE.md §2 (change policy); WORLD_STREAMING_ARCHITECTURE.md §4 (override registry, mission locks); WORLD_STREAMING_ARCHITECTURE.md, Performance targets
- **Missions:** all

**Story.** As a player, I want every story scene to play in the engine with the people, clothes, objects and light I just saw in play, starting without a hitch, so that a lent wagon missing from the yard is missing from the supper that follows.

**Context.** D-CH-07 rules out pre-rendered story video, and CIN-01's acceptance test is the lent wagon: `mercy.yard.wagon_2` in `world-state/data/objects.json` shows `absent_lent` while `c1_02.wagon_lent` is true and C2_03 is not complete. D-WS-04 says scene dressing reads the state when its scene starts. CIN-05 asks for zero frames over budget in a scene's first 2 s; CIN-08 asks for full facial detail on speakers, background dropping first. The P01 supper (seven residents, two kerosene lamps, the scripted 16:30 to 20:30 clock) is the first real scene. No scene code exists; US-ENG-01 reserves the module `TNWKCinematics`.

**Scope.**
- `UTNWKSceneDirector`, a world subsystem implementing the Scene API: play, hold and release a scene by ID; report start, line-gate and end events to the mission scripting API.
- `UTNWKSceneDefinition`, a primary data asset per scene (`SC_P01_Supper` first): mission ID, Level Sequence, cast bindings, the object IDs and outcome keys it reads, conversations, prestream set, cover policy, speaker sections.
- `FTNWKSceneSnapshot`: `CurrentBeat`, `StoryDate`, `Outcome` per listed key and `Resolve` per listed object, read once from `IStoryState` at scene start.
- Live gameplay pawns possessed through Sequencer binding overrides, carrying outfits, wetness and snow into the scene.
- `UTNWKScenePrestreamer`: streaming sources at every camera position, texture view hints, async loads of animation, face and prop assets, and the scene's pipeline-state cache entries.
- Speaker face priority published to character detail scaling; until US-ANI-07 lands, a minimal path forces face LOD0 on speakers and halves non-speakers' update rate.
- Cover holding: a scene starting behind a chapter card, fade or "months pass" card takes its snapshot only after the swap reports done.
- Scene lint rules (supplied to US-TLS-02) and `TEMP_Map_YardScenes` with `SC_Test_YardSupper` and `SC_Test_YardCover`.

**Acceptance criteria.**
1. Given a save at beat C2_01 with `c1_02.wagon_lent` true, when `SC_Test_YardSupper` plays in the yard, then the second wagon is absent in every shot; given the same save with the flag false, it is present; checked in a packaged build.
2. Given any scene, when `IStoryState` raises `OnOutcomeSet` while the scene plays, then no actor in the scene changes visibility, mesh or transform before the scene ends, and the change lands only under the next cover or out of sight.
3. Given the P01 supper triggered 20 times from different player positions on the reference laptop, plugged in after 15 minutes, in a packaged build, when the first 2 s of each scene are captured, then no frame exceeds 33.3 ms on the game thread, render thread or GPU.
4. Given the P01 supper on the Laptop preset, when any of the seven residents speaks, then that speaker's face renders at LOD0 with the full facial rig for the whole line, and the scene holds 30 fps with p99 frame time within 33.3 ms.
5. Given any scene asset, when content lint runs, then a light outside the lamp library, a post-process volume, a camera setting other than focus, aperture and focal length, or a grade or exposure override fails; only `LO_Memory1891` may be requested, in P02 and C2_01.
6. Given `SC_Test_YardCover` switching the yard from P01 to C4_04 behind a chapter card, when the scene starts, then its first frame shows C4_04 dressing and cover lasted at most 1.5 s.
7. Given the `TNWKCinematics` module, when CI checks run, then it has no dependency on the mission runtime write API, and no Level Sequence plays voice except through the conversation director.

**Technical approach.**
- Possessables for cast; spawnables only for scene-only props, and lint fails a spawnable tagged with an object ID from `objects.json`.
- The snapshot is taken after `startMission` returns, so freeze points such as `c6_05.visit_tone` are set; conditions read the snapshot, never live queries.
- Line-gated dialogue: a `UTNWKConversationTrack` section starts a conversation and holds the timeline until the director reports the line done, so localised voice of any length fits.
- Practical lamps are lamp-library actors the Atmosphere Director registers; mission locks come from the mission; overrides are registry requests.
- Prestream starts when the mission script arms a scene and aims to finish 2 s before the earliest trigger.

**Budgets and headroom.**
- Budget: scene director and Sequencer evaluation at most 1.25 ms of the 20 ms game thread with eight bound characters (83% of a 1.5 ms share of cinematics' 1.8 ms game-thread line, WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); no GPU pass of its own; at most two scene sets resident, 51 MB of animation and face data each, 102 MB in all, 85% of a 120 MB share of the 0.5 GB animation line (Shared-line splits), with US-CIN-03's baked caches inside each set.
- Capacity headroom: definitions, snapshot and bindings sized for 250 scenes (about 100 planned), 16 bound characters per scene (the largest planned is about 10) and 1,000 line gates per scene.
- Extension headroom: new missions add a definition asset; new outcome keys and objects need no code; companion missions use the same Scene API; a UE6 port touches only the Sequencer adaptor class.
- Schedule headroom: the high estimate of 10 covers binding overrides misbehaving with motion-matched pawns on 5.8.x and a second prestream pass after the first laptop profile.

**Test plan.**
- Automation `TNWK.Cinematics.Snapshot` plays the test scenes on `world-state` golden saves and compares resolved variants with the Node reference.
- QA runs AC 3 and AC 4 with US-QA-01's harness; a debug view shows speakers and face LOD.
- Lint seeds prove AC 5 and AC 7 fail as intended.

**Out of scope.**
- Seamless handoffs (US-CIN-02); playable scenes, variants, camera rules, deaths, pause and skip (US-CIN-03).
- Face detail scaling (US-ANI-07); cover screens (US-UI-04); layer swaps (US-WLD-03).

**Risks and open questions.**
- Risk: without per-scene lights, lamp-lit faces go flat on integrated graphics. Mitigation: use `LP_SpeakerFill` from US-REN-02's lamp library, requested through the Scene API; it is unshadowed and rendering-lighting sets its values.
- Risk: the minimal face path diverges from US-ANI-07. Mitigation: same speaker-set interface; deleted when US-ANI-07 lands.
- Resolved 10 December 2026: US-UI-04, US-WLD-03 and US-REN-01 are in the map's dependencies.

## US-CIN-02: Seamless handoffs between play and scene

- **Department:** Cinematics (`cinematics`)
- **Epic:** EP-09 Story scenes
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-CIN-01, US-ANI-03
- **Traces to:** CIN-02, CIN-05, PHY-01, D-CH-07, D-CH-18, P01 test T7, P01 test T10; CHARACTER_PIPELINE_REQUIREMENTS.md §7; CHARACTER_PIPELINE_REQUIREMENTS.md §9; CHARACTER_PIPELINE_REQUIREMENTS.md §11
- **Missions:** P01, C5_05, C6_05, E04

**Story.** As a player, I want control to pass into a story scene and back without a load screen, fade or camera cut, so that P01's shim flows straight into supper, Amos's walk in C5_05 stays one unbroken act, the folded cloth in C6_05 leads into the end of his story, and the E04 meal keeps going while the credits roll.

**Context.** CIN-02 names four seamless moments: P01 (the shim into supper), C5_05 (the walk to Dane and laying the gun on the table), C6_05 (folding the cloth, then the non-interactive transition) and E04 (credits while the meal continues). Camera blends from the gameplay camera take 0.5 to 1.5 s and poses blend by inertialisation; the acceptance test is no frame above budget and no visible pose pop. P01 test T7 is the M1 proof: after the shim the camera blends into supper with no cut, fade or hitch, and control returns at its end. US-CIN-01 provides possession and prestreaming; US-ANI-03 provides motion matching, motion warping and inertialisation.

**Scope.**
- `UTNWKHandoffController`: hand-in (play to scene) and hand-out (scene to play) for any scene marked seamless in its definition.
- `FTNWKCameraBlendPolicy`: blend time from the angle and distance between the live gameplay view and the scene's entry camera, clamped to 0.5 to 1.5 s, with a collision-swept path and an authored alternate entry camera.
- Pose handoff: entry marks reached by motion warping from wherever the player stops, then inertialised blends into the scene's animation; on hand-out, inertialised blends back to motion-matched locomotion.
- Input handoff: gameplay input is suspended at hand-in and restored at hand-out through the input layer, with the gameplay camera reset to the scene's final view direction.
- P01's handoff: the card shim's completion event starts `SC_P01_Supper`; at its end Amos returns to play in the reading room.
- Grey-box `TEMP_` rehearsals of the other three handoff shapes, in `TEMP_Map_Handoffs`: a scene that hands control out for a walk and takes it back at a mark (C5_05), a fold interaction ending in a non-interactive scene (C6_05), and a scene handing out to live play with an interface overlay running (E04).

**Acceptance criteria.**
1. Given P01 in a packaged build on the reference laptop, plugged in after 20 minutes, when the shim completes, then the camera blends into supper with no cut, fade or load screen, control returns at the scene's end, and P01 test T7 passes on a DualShock 4 and on keyboard and mouse.
2. Given 20 P01 handoffs started from player positions spread around the table, when frame times are captured from 1 s before hand-in to 3 s after it, and the same around hand-out, then no frame exceeds 33.3 ms.
3. Given any handoff, when joint positions are recorded per frame, then no joint moves more than 5 cm further between two frames than its previous frame-to-frame motion predicts.
4. Given any start view, when the blend time is computed, then it lies between 0.5 and 1.5 s, and no sampled point of the camera path lies inside world collision.
5. Given each of the three grey-box rehearsals, when each runs 20 times, then AC 2 to AC 4 hold, and the C6_05 rehearsal reaches its non-interactive scene with no frame of player control after the fold completes.
6. Given a seamless scene whose prestream is not complete at its trigger, when the player reaches the trigger, then the handoff waits in play until assets are resident, at most 3 s, and never starts with a fade or a missing asset.

**Technical approach.**
- Sequencer camera cut sections with blend-in from the gameplay view target; the controller owns blend timing so it can be adaptive rather than fixed per asset.
- Inertialisation nodes in the shared animation blueprint, requested by the controller with 0.2 to 0.4 s blend times, so the handoff costs no extra pose evaluation beyond one frame.
- The mission scripting API reports the trigger event; the Scene API `HandOff` call carries the scene ID and the entry-mark set.
- Lint rule: a scene marked seamless may not contain a fade track or a camera cut at its first or last frame.
- E04's credits are drawn by `ui-ux` over live play; this story hands out to play with conversations still running through the conversation director.

**Budgets and headroom.**
- Budget: the handoff controller at most 0.25 ms of game thread during a blend (83% of a proposed 0.3 ms allocation); evaluating two camera views during a blend costs no GPU, because only one renders.
- Capacity headroom: the controller supports any number of seamless scenes and up to 16 characters inertialising at once; four moments are required today.
- Extension headroom: new seamless moments in companion missions need only a definition flag; riding handoffs can add a horse entry mark without changing the controller.
- Schedule headroom: the high estimate of 9 covers camera collision in the cramped reading room and a second tuning pass of blend times with art direction.

**Test plan.**
- Automation `TNWK.Cinematics.HandoffPop` runs AC 3 on all four maps with recorded input.
- QA runs AC 1 and AC 2 with US-QA-01's harness on both input devices and on battery as P01 test T10 asks.
- A fuzz test drives 200 random start views for AC 4.

**Out of scope.**
- The C5_05 walk's input rules, C6_05's variants and E04's credits interface (US-CIN-03, US-UI-04); the real C5_05, C6_05 and E04 scenes are content work checked later against these rules.

**Risks and open questions.**
- Risk: motion warping across a long residual distance looks like sliding. Mitigation: entry windows of 0.5 m and 30°; outside them the scene waits for the player to come closer.
- Open question for the owner: in E04, what happens if the player leaves the table before the credits end? The visual requirements say no cut to black until the player leaves the table, and that free roam continues as Nell.

## US-CIN-03: Playable scenes, variant performances and camera language

- **Department:** Cinematics (`cinematics`)
- **Epic:** EP-09 Story scenes
- **Milestone:** M3
- **Priority:** Must
- **Estimate:** 6 / 8 / 12 engineer-weeks (low / likely / high)
- **Depends on:** US-CIN-02, US-ANI-04, US-ANI-07, US-UI-05, US-GPL-01, US-ANI-08
- **Traces to:** CIN-03, CIN-04, CIN-06, CIN-07, CIN-08, PHY-08, PHY-10, PHY-11, D-CH-08, D-CH-10, D-CH-13, DLG-11; CHARACTER_PIPELINE_REQUIREMENTS.md §5; CHARACTER_PIPELINE_REQUIREMENTS.md §7; WORLD_STREAMING_ARCHITECTURE.md §4
- **Missions:** P02, C2_05, C4_03, C5_04, C5_05, C6_05, E04

**Story.** As a player, I want to walk Amos to Dane's table myself, see Nell's last visit shaped by what passed between them, and trust that the camera stays on Nell when he says "I knew", so that the story's hardest moments are carried by play and by restraint rather than by spectacle.

**Context.** The bible makes the C5_05 walk voluntary: declining pauses the scene, with no concealed escape. CIN-04 builds C6_05's variants from one asset; `world-state/data/outcomes.json` freezes `c6_05.visit_tone` at C6_05 start as warm, careful or formal. CIN-06 tool-checks three shots: C2_05 holds on Nell through "I knew" with no prop cut-ins, P02's memory stays at Amos's height, C5_04 opens on P02's framing. PHY-10 asks for ten frame-identical playbacks of the C5_05 table moment. PHY-08 and D-CH-13 make Bea's death in C4_03 one authored performance under 6 s, no time scaling; C6_05's transition confirms the execution without showing it. CIN-07 asks for pause everywhere and skip on later playthroughs.

**Scope.**
- `UTNWKPlayableSceneComponent` with one verb, walk: progress along an authored path driven only by stick or key deflection toward the table; releasing it holds the scene; an auto-walk toggle for players who cannot hold.
- Variant takes: a `UTNWKStoryCondition` on Sequencer sections reading the snapshot, so `LS_C6_05_Visit` carries chair marks and delivery takes for each `c6_05.visit_tone` value in one asset.
- Camera rules as data assets checked in editor, in CI and at runtime: hold on a subject between line events, eye-height lock, framing match, follow from behind without cuts.
- Determinism: baked Chaos caches for authored props (the gun on Dane's table, the folded cloth), fixed-step seeded simulation elsewhere, scene time as the only clock.
- `UTNWKAuthoredDeath` assets and lint for deaths, gallows and burning people in scenes.
- Pause handling for Sequencer, blends, inertialisation and scene voice; a profile-level seen-scenes record and skip to the next choice or the scene end.

**Acceptance criteria.**
1. Given the grey-box C5_05 scene, when 10,000 random input sequences on DualShock 4 and keyboard and mouse are replayed, then Amos never leaves the path corridor, progress never decreases, releasing all input holds him within 0.5 s, and the only completion is the gun laid on the table.
2. Given saves with `c6_05.visit_tone` warm, careful and formal, when `LS_C6_05_Visit` plays, then each shows its own chair distance and delivery from the same asset, every fixed line plays in the same beat order, and lint fails a variant that drops or reorders a beat.
3. Given C2_05 in any language, when "I knew" plays, then no camera cut and no prop cut-in occurs from that line's start until Nell stands, and Nell stays the framed subject throughout.
4. Given P02's memory and C5_04's opening, when the rules run, then every memory camera sits within 3 cm of Amos's eye height, and C5_04's first frame matches the P02 reference framing within 5 cm, 1° and 1 mm focal length; art direction signs off each listed shot.
5. Given ten playbacks of the C5_05 table moment on the Laptop preset, when joint transforms are compared, then they are identical, and High matches Laptop within 1 mm at shared sample times.
6. Given C4_03's grey-box scene, when Bea's death plays, then the performance lasts under 6 s, global time dilation stays 1.0, physics settles the body only after the performance ends, and no scene contains a slow-motion track, a gallows or a burning person.
7. Given every grey-box scene above, when pause is pressed at 50 random times including mid-blend, then scene time, voice and camera stop and resume with no joint pop and audio within 10 ms of its paused point.
8. Given a scene already seen to its end on this Windows profile, when the player holds skip, then a non-interactive span lands on its end state, choices and playable verbs are never skipped, and the save journal equals a full playback's.

**Technical approach.**
- The walk verb projects input onto the path tangent, clamping negatives to zero; look input turns head and camera within 25° yaw and 10° pitch.
- Variant beats share line-database beat IDs; the validator compares beat lists across conditions.
- At runtime a hold rule suppresses cuts and extends the shot, so localised voice cannot push a cut into the window.
- Skip uses the player's hold timing and a fade of at most 1.0 s, the one fade a player request may add.
- The full CIN-08 profile of every signature mission's grey-box scene runs here, with US-ANI-07's detail scaling.

**Budgets and headroom.**
- Budget: walk verb and runtime rules at most 0.25 ms of game thread (83% of a 0.3 ms share inside US-CIN-01's 1.5 ms, WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); baked caches at most 8 MB per scene inside US-CIN-01's 51 MB set; seeded bodies count against PHY-11's six full-physics bodies.
- Capacity headroom: rule assets for 250 scenes; variant conditions on any outcome key, with up to five values per key where today's largest has three.
- Extension headroom: new verbs (carry, look at) join the playable-scene component; new camera rule types plug into the validator without changing existing rules.
- Schedule headroom: the high estimate of 12 covers Sequencer conditions maturing late on 5.8.x and Chaos cache determinism work with `character-animation`.

**Test plan.**
- Nightly automation runs AC 1, AC 5 and AC 7; lint seeds prove AC 2, AC 4 and AC 6.
- QA records AC 3 in every shipped subtitle language and AC 8 on a fresh and a seasoned profile.

**Out of scope.**
- Final scene content, capture and the confirming beat of C6_05's transition (writers and art direction).
- Settings screens for skip and auto-walk (US-UI-05).

**Risks and open questions.**
- Open question for the writers: CIN-04 names two deliveries but the freeze has three values; does formal get its own take or share careful's?
- Open question for the writers: what in C6_05's transition confirms the execution? Any confirming element they add is a New detail.
- Open question for the owner: does "later playthrough" mean a scene seen once on this profile, or a completed game?
- Note for the producer: this story is at the 8-week limit and also uses US-ANI-04, US-ANI-07, US-UI-05 and US-GPL-01.
