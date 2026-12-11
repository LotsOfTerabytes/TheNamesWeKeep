# Character, animation and physics stories

Owned by the `character-animation` agent. The department makes hands land exactly on things and weight read in the body, on one human and one horse skeleton standard: retargeting for the 13 principals, grip poses and physics bodies, the interactable data every department reads, motion-matched locomotion with motion warping and hand IK, the in-house active-ragdoll balance layer, paired carry with doorway fit and constraint objects, body carry, and the detail scaling that keeps faces and cloth inside the reference laptop's budgets.

## US-ANI-01: Shared skeletons, retargeting and grip poses

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** RIG-01, RIG-02, RIG-03, RIG-05, CAP-02, CAP-03, D-CH-01, D-CH-11, D-CH-16, D-CH-17; CHARACTER_PIPELINE_REQUIREMENTS.md §3.1, §3.3, §11
- **Missions:** all

**Story.** As an animator, I want one human skeleton, one horse skeleton, a retarget profile for each of the 13 principals, seven named grip poses and a physics body set on every character, so that any captured clip plays on Archie, Tom and Nathan alike and every later system (IK, carry, ragdoll, horses) builds on one standard instead of thirteen.

**Context.** The cast in VISUAL_REQUIREMENTS.html ranges from Archie at 116 cm to Nathan at 188 cm, with Tom short and heavy-set and Harker tall and straight. RIG-01 requires their proportions to come from retargeting, not separate skeletons; RIG-02 asks the same of a saddle horse and Rosa's draught horses. Every interaction in the catalogue (CHARACTER_PIPELINE_REQUIREMENTS.md §10) ends in a hand holding something, so the grip poses of RIG-03 are the vocabulary the interactable data (US-ANI-02) refers to. P01 starts with `TEMP_` library motion (D-CH-16); the skeleton must accept it now and the capture libraries of D-CH-11 later. Only the empty `TNWKAnimation` module from US-ENG-01 exists.

**Scope.**
- `SK_Human_Base`: one skeleton asset with fixed joint names, 3-joint fingers on both hands, twist joints on forearms and upper arms, and an IK goal hierarchy (hands, feet, held-prop attach point). Joint names are frozen in `HumanJointNames.json` and checked by lint.
- `SK_Horse_Base`: one skeleton for saddle and draught horses, with saddle and harness attach sockets for `horses-wagons`.
- `IKRig_Human` and `IKRig_Horse` with chains for spine, neck, arms, legs and fingers; `RTG_Human_FromCapture` and `RTG_Horse_FromCapture` for importing capture from performer skeletons.
- Thirteen retarget profiles, `RTP_Amos` to `RTP_Harker`, holding bone-length scales, pelvis height, hand size and IK offsets; one per horse type (`RTP_Horse_Saddle`, `RTP_Horse_Draught`).
- `UTNWKGripPose` data assets for the seven grips: edge, bar, round handle, cloth pinch, envelope, small pin, body support. Each holds per-finger curl curves, a palm contact frame and finger contact points, mirrored for the left hand.
- Physics assets `PA_Human_Base` and `PA_Horse_Base` with capsules and joint limits from `DA_JointLimits`, generated per principal by `UTNWKPhysicsAssetBuilder` from the retarget profile.
- Test maps `TM_Grips` (dimension-accurate props, CAP-02) and `TM_JointLimits`.

**Acceptance criteria.**
1. Given the 40-clip reference set authored on `SK_Human_Base`, when the `TNWK.Anim.RetargetAll` test plays it on all 13 principals, then no principal needs any asset other than its retarget profile, and planted feet stay within 2 cm of their source contact positions scaled by leg length.
2. Given the horse reference set (walk, trot, canter, gallop, stop, turn), when it drives the saddle horse and the draught horse through their profiles, then both play with no per-horse clip edits and no hoof sinks more than 2 cm below the ground plane.
3. Given each of the seven grip poses and its matching test prop in `TM_Grips`, when posed on Archie, Nell, Amos and Tom and captured at 1080p, then the collision probe reports no finger penetrating the prop by more than 2 mm, and an animation reviewer signs off all 28 captures.
4. Given every principal's physics asset, when the ragdoll is dropped 1 m onto `TM_JointLimits` 100 times with random starting poses, then no joint settles beyond the limits in `DA_JointLimits` and no two bodies interpenetrate by more than 1 cm.
5. Given a skeletal mesh or animation, when content lint runs, then a skeleton other than the two base skeletons, a renamed joint, or a `TEMP_` asset referenced from a shipping map fails with the rule name, the asset path and the fix.
6. Given the packaged Laptop build of `TM_Grips` with all 13 principals and both horse types loaded, when measured on the reference laptop, then skeletons, profiles, physics assets and the grip library use at most 34 MB.

**Technical approach.**
- All principals share the one `SK_Human_Base` asset, so clips play directly; bone translation retargeting is set per joint (animation-scaled pelvis, skeleton-relative limbs). The profile's IK offsets are consumed by the hand and foot IK in US-ANI-03, which removes the residual error that proportion changes leave.
- Archie's proportions sit outside what translation retargeting can carry cleanly. For him the IK Retargeter bakes his clip subset offline from `RTP_Archie`, generated by tool and never hand-edited, which keeps RIG-01's "profiles only" rule.
- Grip poses are curve data evaluated in an animation node `FAnimNode_TNWKGrip`, blendable per hand and per finger, with no clip per prop.
- Physics assets are generated, so a change to `DA_JointLimits` reaches all 15 bodies in one rebuild.

**Budgets and headroom.**
- Budget: at most 34 MB resident, 85% of a 40 MB share: 24 MB in the 0.5 GB animation line and 16 MB in the 0.4 GB physics line (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits); no runtime retarget cost on the laptop, because profiles act through translation retargeting and IK budgeted in US-ANI-03.
- Capacity headroom: the profile and builder handle 26 human profiles and 6 horse types (2× today) and 14 grip poses with no schema change.
- Extension headroom: new grips, new principals, secondary residents on generic body-type profiles, and a UE6 port (data assets and IK Rig only, no Blueprint logic) need no rework.
- Schedule headroom: the high estimate of 9 covers a second pass on Archie's baked retarget and a re-cut of finger joints if the first grip review fails.

**Test plan.**
- Automation tests `TNWK.Anim.RetargetAll`, `TNWK.Anim.HorseRetarget` and `TNWK.Anim.JointLimitDrop` run in CI per change (US-TLS-02).
- The grip probe exports penetration depth per finger per pose; QA attaches the 28 captures to the story.
- QA measures memory in the packaged Laptop build with US-QA-01's harness on the reference laptop.
- A seeded renamed joint and a seeded `TEMP_` reference prove the lint rule fails as intended.

**Out of scope.**
- Hand and foot IK at runtime, motion matching and motion warping (US-ANI-03); the facial rig at runtime (US-ANI-07).
- Horse locomotion, rider sync and riding cloth (US-HOR-01); capture sessions and the shoot list (art and capture, outside this backlog).

**Risks and open questions.**
- Risk: translation retargeting leaves Tom's arms short of the table's handles. Mitigation: test his IK offsets first.
- Risk: `TEMP_` library motion uses a different finger layout. Mitigation: `RTG_Human_FromCapture` maps it on import; nothing downstream sees the source skeleton.
- Open question for art: confirm the 38 in table top from the P01 sketch, since the test props are built to it; the 34 in doorway is already fixed by CAP-02.

## US-ANI-02: Interactable data model and authoring tools

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-01
- **Traces to:** D-CH-04, D-CH-08, INT-01, INT-11, INT-12, INT-14, CAP-02, CAP-03, INP-02, INP-04; CHARACTER_PIPELINE_REQUIREMENTS.md §4, §10, §11; DESIGN.md (context prompt)
- **Missions:** all

**Story.** As a designer, I want every usable object to describe its own handles, approach points, verbs, hold timings, carrier slots, mass and constraints as data, edited and validated in the editor, so that P01, C5_04 and E04 reuse one carry, door and set-down behaviour and I can add a new object without asking for code.

**Context.** D-CH-04 makes interactions data on each object, not per-mission script. The same data is the "Interactable data" contract in the backlog README: `ui-ux` reads verbs and hold timings for prompts (US-UI-01), `gameplay-missions` drives verbs from scripts and allocation (US-GPL-03, US-GPL-06), `ai-behaviour` runs residents' routines on it through Smart Objects (US-AI-01, INT-11), and `horses-wagons` uses its carrier slots for cargo (US-HOR-03). The illustrative record for `prop_table_reading_room` in CHARACTER_PIPELINE_REQUIREMENTS.md §4 is the starting schema. Prompts follow DESIGN.md: plain verbs, a hold ring with a default of 0.8 s adjustable from 0.3 to 2.0 s, a toggle alternative, never a moral label.

**Scope.**
- `UTNWKInteractableDefinition` (primary data asset): id, verbs with hold timing class, handles (bone, grip pose from US-ANI-01, position, hand side, allowed approach cone), approach points, one or two carrier slots each with its own handles and a paired-clip reference (CAP-03), mass in kg, size class (small, two-handed, long, heavy-long, person), constraints, named states and fit rules.
- `UTNWKHandleComponent`: a scene component that binds a definition to an actor and registers Smart Object slots generated from its carrier slots and approach points.
- `UTNWKInteractableSubsystem`: spatial queries (`FindNearby`, `GetAvailableVerbs`, `ClaimSlot`, `ReleaseSlot`) and the event stream `OnInteractionStarted`, `OnInteractionStable`, `OnInteractionInterrupted`, `OnInteractionCompleted`, `OnLoadBlocked`, `OnConstraintReleased`, used for prompts, barks and rumble (INP-04).
- `DA_VerbTable`: the verbs in the interface spec (`Carry`, `Turn`, `Lift the pins`, `Lift the bar`, `Brace`, `Drop`, `Set down`, `Fold`, `Walk`), each with its default button role (INP-02) and a mandatory flag used by INT-13.
- An editor mode, `Interactable Editor`: gizmos for handles and approach points, a preview mannequin at each approach point holding the chosen grip, a two-carrier preview, and a "test carry" button that spawns the object in `TM_InteractSandbox`.
- Validation in the editor on save and as content-lint rules (US-TLS-02).
- Data for the M1 objects: the P01 table, the reading-room door with two hinge pins, the playing card, a crate and the C5_04 bar in grey-box.

**Acceptance criteria.**
1. Given three designers new to the tool and its one-page guide, when each authors a two-handed crate (two handles, one approach point, `Carry` and `Set down`, 30 kg) and carries it in `TM_InteractSandbox`, then each finishes in under 30 minutes (INT-01).
2. Given the P01 table, door, pins and card and the C5_04 bar, when built from data alone, then the validator passes all five and a code search finds no C++ or Blueprint that names a specific prop id.
3. Given a definition with a missing grip pose, a verb outside `DA_VerbTable`, a hold outside 0.3 to 2.0 s, a two-carrier slot without a paired-clip reference, a mass of zero, or a failure outcome on a mandatory verb, when saved or linted, then the save warns and CI fails with the rule name, the asset and the fix.
4. Given the player standing at the P01 table, when US-UI-01 calls `GetAvailableVerbs`, then it returns the verbs with the player's current hold time and toggle setting in under 0.05 ms per call, and returns nothing for a verb whose preconditions fail, so no prompt is ever shown greyed out.
5. Given a bench, a washtub, the stove and a press placeholder with Smart Object slots generated from their definitions, when a scripted AI agent claims each slot, then it approaches and places its hands from the same definition the player uses (INT-11), with no NPC-only data.
6. Given `TM_InteractSandbox` stocked with 400 interactables, when profiled in the packaged Laptop build on the reference laptop, then the subsystem's game-thread time is at most 0.17 ms per frame and its memory at most 8.5 MB.

**Technical approach.**
- Definitions are primary data assets loaded through the Asset Manager; actors hold a soft reference, so a hundred benches share one definition.
- Smart Objects provide claiming and AI discovery; the Handle component adds what Smart Objects lack: grip poses, two-carrier slots, mass and constraints.
- Runtime state (current state name, which slot is claimed, last stable state for INT-10) lives on the component, never in the definition, and is saved through the physical snapshot of the save format (D-WS-06) as named fields.
- Hold timings are classes, not seconds: the definition says "primary hold" and the player's setting supplies 0.3 to 2.0 s, so accessibility settings apply everywhere at once (D-CH-08).
- Assist mode (INT-14) reads an `AssistSnap` block on each definition: approach snap radius and auto-alignment, executed in US-ANI-05.

**Budgets and headroom.**
- Budget: at most 0.17 ms game thread and 8.5 MB, 85% of a proposed 0.2 ms and 10 MB allocation inside the 20 ms game-thread line and the 0.6 GB gameplay line of WORLD_STREAMING_ARCHITECTURE.md.
- Capacity headroom: built and profiled for 400 interactables in a loaded area, 2× the about 200 planned for Mercy; definitions hold up to 8 carrier slots and 32 handles, though today's maximum is 2 and 4.
- Extension headroom: new verbs, size classes, constraint types and states are data rows; a co-op build can claim slots per player because claims carry an owner.
- Schedule headroom: the high estimate of 8 covers a rewrite of the editor gizmos if the 30-minute designer test fails the first time.

**Test plan.**
- Automation `TNWK.Interact.Schema`, `TNWK.Interact.Validate` (one seeded bad asset per rule) and `TNWK.Interact.SmartObjectParity`.
- QA runs and times the three-designer session for criterion 1 and records the times.
- US-QA-01's harness profiles `TM_InteractSandbox` on the reference laptop.

**Out of scope.**
- Prompt drawing, symbols and settings screens (US-UI-01, US-UI-05); residents' schedules (US-AI-01); carry, fit and constraint behaviour (US-ANI-05).

**Risks and open questions.**
- Risk: Smart Object claiming changes between 5.8.x patches. Mitigation: all calls go through `UTNWKInteractableSubsystem`, so a patch touches one class.
- Contract note for `technical-director`: the event stream feeds barks (DLG-12) and rumble, so `audio-dialogue` and `engine-platform` should be added as consumers of the interactable data contract.

## US-ANI-03: Locomotion and approach: motion matching, motion warping and hand IK

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-01, US-ANI-02
- **Traces to:** D-CH-03, INT-02, INT-03, INT-07, RIG-03, DLG-07, CIN-02; CHARACTER_PIPELINE_REQUIREMENTS.md §4, §11
- **Missions:** all

**Story.** As a player, I want Amos to walk up to the table, plant his feet where they belong and close his hands on its edge without sliding or floating, and then to move like a man carrying 45 kg, so that every interaction in the game feels physical and the weight of a thing reads in his body.

**Context.** D-CH-03 sets motion matching for human locomotion. INT-03 forbids sliding into place (foot slide at most 2 cm per step), INT-02 requires hands within 1 cm of handles in 99% of frames, and INT-07 requires load to change gait: empty-handed, carrying envelopes (C1_01), carrying the table (P01, E04), carrying a person (C5_04). The P01 carry crosses 25 m of uneven yard. Inertialised locomotion is also what US-CIN-02 blends into for seamless handoffs (CIN-02). Skeletons, grip poses and profiles come from US-ANI-01; handles and approach points from US-ANI-02.

**Scope.**
- Pose Search databases on `SK_Human_Base`: `PSD_Human_Free`, `PSD_Human_LoadLight`, `PSD_Human_LoadHeavy`, `PSD_Human_LoadLong` and `PSD_Human_CarryPerson`, with terrain-tagged sets for slopes up to 25 degrees, steps and uneven ground.
- `UTNWKLocomotionComponent`: trajectory prediction from stick or keys, database selection by load class, and modifiers (stride scale, stance width, top speed cap) read from the held object's mass and size class.
- `UTNWKApproachComponent`: picks the best approach point, plans the last 1.5 m, and uses Motion Warping (skew-warp and orientation warp) on start, stop and turn-in clips so the feet arrive on the approach point.
- `CR_TNWK_FullBodyIK`: Control Rig full-body IK that places both hands on handles with the grip pose's palm frame, keeps feet on terrain by ground trace, and honours the profile's IK offsets.
- A hand-locked upper-body layer for gestures, so DLG-07's talking-while-working gestures never take a hand off a handle.
- Measurement probes `FootSlideProbe` and `HandHandleProbe`, used by tests in this story and US-ANI-05.
- `TM_Approach` (random start grid around five objects) and `TM_YardTerrain` (a grey-box of the Mercy yard's 25 m route, a 20-degree slope and two steps).

**Acceptance criteria.**
1. Given 200 automated approaches to the table, a hinge pin, the bar, a crate and a bench from random starts 2 to 8 m away at any angle, when each approach completes, then no step's foot slide exceeds 2 cm (INT-03).
2. Given a 1,000-run automated single-carrier carry of the crate across `TM_YardTerrain`, when `HandHandleProbe` samples every frame, then hand-to-handle error is at most 1 cm in 99% of frames and never above 3 cm (INT-02).
3. Given Amos empty-handed, carrying envelopes, carrying one end of the table, and carrying a 70 kg test dummy, when walking the same route, then stride is at least 15% shorter and stance at least 10% wider with the table than empty-handed, the dummy forces a walk, and at least 5 of 6 reviewers name the load from a silhouette-only clip (INT-07).
4. Given the 20-degree slope, the two steps and the uneven yard, when walking, running and carrying, then no foot penetrates or floats more than 2 cm in 99% of frames.
5. Given starts, stops and 180-degree turns at walk and run on all 13 principals, when profiled, then no joint jumps more than 5 cm between consecutive frames beyond the clip's own motion.
6. Given 12 characters at full update and 24 at reduced update in the packaged Laptop build on the reference laptop, when profiled after 20 minutes plugged in, then locomotion, warping and IK together cost at most 1.7 ms on worker threads and 0.42 ms on the game thread.

**Technical approach.**
- Pose Search with inertialisation for all free locomotion; state machines only inside authored interactions (D-CH-03).
- Load modifiers are curves keyed by mass per carrier, so a heavier future object needs no new code; the carried-person database is selected by size class, not by mission.
- Motion Warping windows are authored on the approach clips; the component computes warp targets from the approach point and the handle's approach cone.
- IK solves after motion matching and before physical animation (US-ANI-04), so the balance layer chases a pose that already holds the handle.
- Update rate optimisation (URO) reduces distant characters' evaluation; the rate tiers are set by US-ANI-07's detail director.

**Budgets and headroom.**
- Budget: at most 1.7 ms worker and 0.42 ms game thread, 85% of a 2.0 ms worker share and a 0.5 ms share of animation's 1.8 ms game-thread line (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); databases at most 93.5 MB, 85% of a 110 MB share of the 0.5 GB animation line (Shared-line splits).
- Capacity headroom: profiled with 36 animated characters, 2× the about 18 expected in Mercy's yard at once; databases hold 2× the M1 clip count without a schema change.
- Extension headroom: injury gaits (US-ANI-06), new load classes, ice and snow terrain tags for C5_02, and horse rider sync (US-HOR-01) plug in as databases and modifiers.
- Schedule headroom: the high estimate of 10 covers a second tuning pass with real capture replacing `TEMP_` clips, which changes database coverage.

**Test plan.**
- Automation `TNWK.Anim.ApproachSlide` (criterion 1), `TNWK.Anim.CarryHands1000` (criterion 2) and `TNWK.Anim.PosePop` (criterion 5) run nightly on the reference laptop (US-TLS-02).
- QA runs the silhouette review for criterion 3 with six reviewers and records the answers.
- US-QA-01's harness profiles the 36-character scene in the packaged build.

**Out of scope.**
- Paired carry and partner prediction (US-ANI-05); physical reactions (US-ANI-04); injury gaits and body carry (US-ANI-06); horse locomotion (US-HOR-01).

**Risks and open questions.**
- Risk: `TEMP_` library motion lacks heavy-load coverage, so the database jumps between poses. Mitigation: hand-keyed heavy-carry cycles as `TEMP_` stopgaps until the P01 capture session.
- Open question for the owner: which capture stage and when for the P01 interaction library (CHARACTER_PIPELINE_REQUIREMENTS.md §13, question 3); this story's final tuning waits on it.

## US-ANI-04: Active-ragdoll balance layer

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 6 / 8 / 12 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-01
- **Traces to:** D-CH-02, D-CH-13, PHY-01, PHY-02, PHY-05, PHY-07, PHY-11, RIG-05, P01 test T6; CHARACTER_PIPELINE_REQUIREMENTS.md §5, §12
- **Missions:** P01, C1_01, C3_03, C4_03, C4_05, C5_04

**Story.** As a player, I want a bump into Nell or the doorframe to make us stagger and catch ourselves, a shove to move the torso while the feet keep walking, and a body to lean away from heat, so that bodies feel like they have weight and balance without ever turning into dolls.

**Context.** D-CH-02 sets an in-house active-ragdoll layer on engine physics, built to the behaviour bar Euphoria set; Euphoria is not used. PHY-01 asks for per-region physics strength changed at runtime without pops, PHY-02 for stumble and recovery with falls only above a force threshold, PHY-05 for varied, never-lethal hit reactions, PHY-07 for bracing (heat, a door, wind, a moving wagon), and PHY-11 for a budget of 6 full physical bodies on the reference laptop. P01 test T6 needs a hard bump to cause a stumble and recovery, not a fall. CHARACTER_PIPELINE_REQUIREMENTS.md §12 names this layer's instability as a risk and prescribes per-region limits with a fallback to pure animation. D-CH-13 forbids performing a death with physics. Physics bodies come from US-ANI-01.

**Scope.**
- `UTNWKBalanceComponent` built on the Physics Control component: per-region strength for seven regions (head and neck, spine, pelvis, each arm, each leg) in three modes: full animation, partial physics, full simulation.
- `DA_StrengthProfile` assets (walking, carrying, braced, stumbling, hit, settling), blended over a minimum of 0.1 s.
- A balance controller: centre of mass against the support polygon with a capture-point estimate; when the capture point leaves the polygon it requests a recovery step, chosen from `PSD_Human_Stumble` and placed by foot IK.
- Thresholds in `DA_BalanceTuning`: stumble, stagger and fall impulses per size class, tuned so a fall needs force above the threshold.
- Hit reactions parameterised by location (12 zones), direction and force, with a seeded variation so no two reactions repeat; non-lethal hits never enter full simulation.
- `UTNWKBraceComponent`: heat shielding from any actor tagged as a heat source (the Fire System in US-GPL-04; a test heat volume now), pushing against a door, leaning into wind from `WindDir` and `WindStrength` in `MPC_World`, steadying on a moving platform.
- `UTNWKPhysicalAnimBudget`: slot manager with per-preset counts (Laptop 6, High 12, Lowest measured in M4), priority by role (player, carry partner, carried person, nearest threat); unslotted characters use animation-only hit reactions.
- Fallback: joint error above 15 cm for 3 frames, or solver divergence, blends that character to pure animation over 0.2 s and logs it.
- A death guard: full simulation on a character in a lethal state is refused unless the Scene API supplies an authored-death token (`SettleAfterAuthoredDeath`), so physics only settles a body after an authored death.

**Acceptance criteria.**
1. Given 1,000 random runtime strength changes across all regions on each of the 13 principals, when profiled, then no joint jumps more than 5 cm between frames beyond the animation's own motion (PHY-01).
2. Given the P01 grey-box carry, when an automated test bumps the partner or the doorframe 200 times at forces below the fall threshold, then at least 95% end in a stumble and recovery step and none in a fall (PHY-02, P01 test T6).
3. Given impulses above the fall threshold on flat ground, when applied 100 times, then every one falls and rises through an authored get-up, and none below the threshold falls.
4. Given twenty sampled hit reactions on one character, when compared by pose distance, then no two are identical and none enters full simulation (PHY-05).
5. Given the C5_04 grey-box with a test heat source, when a character comes within 2 m, then heat shielding begins within 0.5 s; given `WindStrength` above its brace threshold, then characters lean into `WindDir` (PHY-07).
6. Given ten characters requesting physical animation in the packaged Laptop build on the reference laptop, when profiled after 20 minutes plugged in, then exactly 6 hold slots, the layer costs at most 1.7 ms of physics and worker time, and no frame exceeds 33.3 ms (PHY-11).
7. Given an injected instability, when the fallback triggers, then the character is on pure animation within 0.2 s with no joint pop above 5 cm, and the event is logged.
8. Given a request to fully simulate a character in a lethal state without an authored-death token, when made, then it is refused and logged (D-CH-13).

**Technical approach.**
- Physics Control drives joint targets from the post-IK pose (US-ANI-03); strength is a spring and damping pair per region, interpolated, never stepped.
- Recovery steps are motion-matched, not procedural only, so they read as a person catching themselves rather than a robot.
- Slots are granted by priority each 0.25 s; a character losing its slot blends out over 0.3 s outside the camera's attention area.
- The layer exposes a seed and a record-and-replay hook so US-CIN-03 can make scene physics deterministic (PHY-10) without changing this component.

**Budgets and headroom.**
- Budget: at most 1.7 ms physics and worker time for six bodies, 85% of a proposed 2.0 ms allocation inside the thread lines of WORLD_STREAMING_ARCHITECTURE.md; at most 34 MB of the 0.4 GB physics line.
- Capacity headroom: slot manager and profiles tested with 12 bodies on High and 20 requesting characters, 2× the laptop count and request load.
- Extension headroom: combat moves (US-GPL-02), surrender poses (US-AI-02), wagon bracing (US-HOR-03) and new strength profiles are data; the slot count per preset is a number, not code.
- Schedule headroom: the high estimate of 12 reflects that this is the riskiest in-house system in the pipeline; it covers a second balance-controller iteration after T6 tuning.

**Test plan.**
- Automation `TNWK.Phys.StrengthPop`, `TNWK.Phys.BumpRecover200`, `TNWK.Phys.FallThreshold`, `TNWK.Phys.HitVariety`, `TNWK.Phys.Fallback` and `TNWK.Phys.DeathGuard` run nightly on the reference laptop.
- QA reviews recorded stumbles from P01 test T6 at full screen and signs off.
- US-QA-01's harness profiles criterion 6 in the packaged build.

**Out of scope.**
- Authored deaths and deterministic scene physics (US-CIN-03); combat moves (US-GPL-02); surrender and essential escapes (US-AI-02, US-AI-03); body carry and injury (US-ANI-06).

**Risks and open questions.**
- Risk: the laptop's shared 28 W means physics time steals GPU clock. Mitigation: worker time is budgeted and slots drop before frame rate does.
- Risk: the layer looks stiff against the Euphoria-era bar. Mitigation: start in P01, harden in the C5_04 prototype.

## US-ANI-05: Paired carry, doorway fit and constraint objects

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 8 / 11 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-02, US-ANI-03, US-ANI-04
- **Traces to:** INT-04, INT-05, INT-06, INT-09, INT-10, INT-13, INT-14, INP-04, D-CH-04, D-CH-08, P01 test T1, P01 test T2, P01 test T3, P01 test T4; CHARACTER_PIPELINE_REQUIREMENTS.md §4, §9
- **Missions:** P01, C1_04, C5_04, E04

**Story.** As a player, I want to carry the table with Nell across the yard, meet the doorway, turn the table and still fail, lift the hinge pins, take the door off and get the table through, so that the opening teaches working a problem out by hand, with another person.

**Context.** P01 tests T1 to T4 are the core of the M1 exit: paired carry across 25 m (INT-04, partner lag at most 150 ms), doorway fit with reactions within 0.3 s and a `Turn` verb (INT-05), the door's hinge pins as separate physical objects and the door as a carryable a partner steadies (INT-06), and the short leg rocking until the folded card stops it. The same constraint-object system must lift the C5_04 bar out of its iron stirrups, and E04 repeats the doorway with the apprentice holding the weight. INT-10 requires safe set-down on interruption and resume from the last stable state; INT-13 requires that mandatory rescues cannot be failed by timing; INT-14 asks for an assist mode. Data comes from US-ANI-02, locomotion and IK from US-ANI-03, stumbles from US-ANI-04.

**Scope.**
- `UTNWKCarryComponent` and `ATNWKCarriedLoad`: the load is a physics body held by soft constraints to each carrier's hand goals, with mass from the definition.
- `UTNWKCarryPartnerPredictor`: predicts the player's path 0.3 s ahead from input and the motion-matching trajectory, and drives the partner's locomotion to match.
- Fit: a swept test of the load's bounds along the predicted path; on contact or predicted contact both carriers stop, shift grip and raise `OnLoadBlocked` for a bark. `Turn` tilts the load up to 60 degrees or rotates it; fit rules come from the definition.
- `UTNWKConstraintObject` types: hinge pin (`Lift the pins`, becomes a small physical object), door leaf (carryable once both pins are out, with a steadying slot and a lean target), bar in stirrups (`Lift the bar`, heavy two-handed), short leg (states `rocking` and `shimmed`).
- The P01 small hand work from INT-09: pin lifting and folding and placing the card, with camera-close versions.
- Interrupt and resume: a stable-state snapshot, a safe set-down search within 1 m, `Drop` only on the player's choice.
- A mandatory flag: no timer, no failure outcome; releasing a hold pauses progress and never resets it below the last stable state (INT-13).
- Assist mode: approach snap, auto-alignment, and auto-walk along the authored route while one input is held (INT-14).
- Rumble event hooks for INP-04 (load meets frame, pin comes free, bar leaves stirrups).
- `TM_P01_Carry` grey-box: yard, 34 in doorway with lift-off hinges, table, card; and `TM_C5_04_Bar`.

**Acceptance criteria.**
1. Given 100 recorded-input runs of the 25 m yard carry with Nell as partner, when probed every frame, then hand-to-handle error is at most 1 cm in 99% of frames and partner lag is at most 150 ms in every frame after the 0.5 s start blend (P01 test T1).
2. Given 100 doorway approaches at varied angles with the door on, when the table meets the frame, then it never penetrates the frame by more than 0.5 cm, both carriers react within 0.3 s, `Turn` tilts it, and it still does not fit (P01 test T2).
3. Given two held `Lift the pins` interactions, when both complete, then two pins exist as physical objects, Nell steadies the door and it leans against the wall; and `TM_C5_04_Bar` lifts the bar with the same classes and no bespoke script (P01 test T3).
4. Given the table through the doorway and set down, when observed over 50 runs, then the short leg visibly rocks until the folded card is placed and stops it in every run (P01 test T4).
5. Given a carry interrupted mid-yard by a threat, a scene trigger or the player, when the load is set down, then its impact speed is under 0.3 m/s, and on resume it is within 1 cm of where it was set down, in the same state (INT-10).
6. Given a mandatory interaction and a test bot that never releases early, releases at random or waits ten minutes, when run 100 times each, then all runs complete (INT-13).
7. Given assist mode on, when each M1 interaction (carry, `Turn`, pins, door, card, bar) is attempted on a DualShock 4 and on keyboard and mouse, then each completes with one held input (INT-14).
8. Given `TM_P01_Carry` in the packaged Laptop build on the reference laptop, when profiled after 20 minutes plugged in, then carry, fit and constraint logic cost at most 0.42 ms of game thread.

**Technical approach.**
- Contextual Animation Scenes align the two carriers at pick-up and set-down; between them the soft constraint and the predictor, tuned in T1 before anything else, do the work.
- Fit uses a swept box against the doorway's collision built from CAP-02 dimensions, so the in-game failure matches the stage prop.
- Constraint objects are Chaos constraints toggled by verbs; releasing a pin swaps a constraint for a free body.

**Budgets and headroom.**
- Budget: at most 0.42 ms game thread, 85% of a proposed 0.5 ms allocation; the two carriers' physical bodies count against US-ANI-04's six slots.
- Capacity headroom: built for four-carrier slots and three simultaneous carries, 2× today's two-carrier, one-carry maximum (C5_02 cargo).
- Extension headroom: new constraint types (latches, wagon tailgates), more carriers and new fit reactions are data.
- Schedule headroom: the high estimate of 11 covers partner-prediction tuning, the pipeline's top named risk for P01.

**Test plan.**
- Automation `TNWK.Carry.Yard100`, `TNWK.Carry.Doorway100`, `TNWK.Carry.Pins`, `TNWK.Carry.ShortLeg50`, `TNWK.Carry.Interrupt` and `TNWK.Carry.NoFailBot` run nightly.
- QA runs criteria 1 to 4 and 7 by hand on both input devices for P01 test T8.

**Out of scope.**
- Prompts (US-UI-01); the bark lines (US-AUD-04); body carry (US-ANI-06); the C5_04 mission itself and the rest of INT-09's small hand work in later missions.

**Risks and open questions.**
- Risk: the 0.3 s reaction feels late in play. Mitigation: predicted contact starts the reaction before contact.
- Resolved 10 December 2026: US-ANI-08 (M2) owns the rest of INT-09 (envelopes, type, the gun on Dane's table, the cup).

## US-ANI-06: Body carry and assisted walking

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M3
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-04, US-ANI-05
- **Traces to:** INT-07, INT-08, INT-10, INT-13, PHY-02, PHY-06, D-CH-08, D-CH-13, CAP-03; CHARACTER_PIPELINE_REQUIREMENTS.md §4, §5, §10; WORLD_STREAMING_ARCHITECTURE.md §7
- **Missions:** C4_03, C4_04, C5_04

**Story.** As a player, I want to help a limping survivor walk, carry someone who cannot stand, and carry an unconscious person out through a doorway and down two steps, with their head and limbs held, so that the C5_04 rescue is about care and effort, and no person is ever handled like a sack.

**Context.** INT-08 requires cradle, shoulder and support-walk carries chosen by context: conscious and able to walk (support-walk), conscious and unable (cradle), unconscious (shoulder). Carried bodies never flop as ragdolls. PHY-06 requires injury states (limp, protecting a wound, needing a shoulder) shown on the C4_04 cots and the C5_04 survivors, set by preparation and conduct. INT-13 makes the C5_04 carry impossible to fail by timing. WORLD_STREAMING_ARCHITECTURE.md §7 says smoke density per burn zone drives the carry speed of rescued people; that comes from the Fire System (US-GPL-04), which depends on this story, so this story exposes the input and tests it with a debug volume. The world object `mercy.reading_room.cots` in `world-state/data/objects.json` sets how many cots C4_04 shows.

**Scope.**
- `UTNWKBodyCarryComponent` with three carry types, paired clips for pick-up, carry and set-down (CAP-03), and a designer override per person.
- `ETNWKInjuryState` on every human: none, limp, protecting a wound, needs a shoulder, unable to walk, unconscious; set by mission scripts through the interactable data contract.
- Injury locomotion databases `PSD_Human_Limp`, `PSD_Human_GuardWound` and `PSD_Human_SupportWalk`, plugged into US-ANI-03.
- Carried-body strength profiles: partial physics with strength floors on neck, spine and limbs, so head and limbs stay supported; full simulation is never allowed while carried.
- A person-as-interactable definition (size class person) with carrier slots for each carry type, and a cot definition with lie-down and help-up slots for C4_04.
- `SetEnvironmentSlowdown(Density)`: scales carry speed from 100% at density 0 to 60% at density 1, with a floor so the rescue always completes.
- `TM_BodyCarry`: a doorway, two steps and a debug smoke volume; `TM_C4_04_Cots` with the three cot variants.

**Acceptance criteria.**
1. Given each carry type with Amos carrying five test bodies from 50 kg to Tom's build, when each crosses the doorway and descends two steps 50 times, then no limb interpenetrates by more than 1 cm and the probe never finds the head or a limb unsupported (INT-08).
2. Given 1,000 body-carry runs including interrupted ones, when monitored, then the carried body never enters full simulation and every interruption ends in a set-down, not a drop (INT-10).
3. Given each injury state, when a carry starts, then the context rule picks the matching carry type in every case, and a designer override wins.
4. Given `TM_C4_04_Cots` with the `cots_many`, `cots_some` and `cots_few` variants, when injury states are set from the debug panel, then limping, wound-guarding and needing-a-shoulder are each visibly distinct, and the player can help a person up from a cot and walk them (PHY-06).
5. Given smoke density stepped from 0 to 1 in the debug volume, when carrying, then speed eases between 100% and 60% within 0.5 s and never falls below the floor; the carrier always walks (INT-07).
6. Given a test bot that never releases early, releases at random or waits ten minutes, when it runs every C5_04 carry type 100 times, then every run completes (INT-13).
7. Given `TM_BodyCarry` with six physical bodies in the packaged Laptop build on the reference laptop, when profiled after 20 minutes plugged in, then body carry costs at most 0.25 ms of game thread and the physics layer stays inside US-ANI-04's 1.7 ms.

**Technical approach.**
- The carried person is a character, not a prop: their own locomotion is replaced by the paired clip, then the balance layer adds partial physics above the strength floors.
- Pick-up uses US-ANI-05's alignment; set-down chooses a clear spot within 1.5 m.
- The carried person takes one of the six physical-body slots with top priority after the player, so the slot manager drops a bystander first.
- Injury states are inputs, never story reads: this department does not read story state; mission scripts set the state.

**Budgets and headroom.**
- Budget: at most 0.25 ms game thread, 85% of a proposed 0.3 ms allocation; physics within US-ANI-04's six slots; injury databases at most 27.2 MB, 85% of a 32 MB share of the 0.5 GB animation line (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits).
- Capacity headroom: tested with 12 people needing help in one space, 2× the largest planned C5_04 count.
- Extension headroom: new carry types (a child carried by hand for Archie), stretchers and wagon loading for C5_02 are data.
- Schedule headroom: the high estimate of 9 covers retuning strength floors after the real C5_04 capture.

**Test plan.**
- Automation `TNWK.BodyCarry.Doorway`, `TNWK.BodyCarry.NeverRagdoll`, `TNWK.BodyCarry.ContextRule`, `TNWK.BodyCarry.Smoke` and `TNWK.BodyCarry.NoFailBot` run nightly.
- QA reviews every carry type at full screen for dignity and support, with the cinematics lead.

**Out of scope.**
- The Fire System and smoke values (US-GPL-04); deciding injury counts from preparation and conduct (gameplay-missions); authored deaths (US-CIN-03).

**Risks and open questions.**
- Risk: strength floors make carried bodies look stiff. Mitigation: floors per region, tuned against capture.
- Open question for the writers: who in C5_04 is conscious, unable or unconscious; this story builds all three.

## US-ANI-07: Character detail scaling: faces, cloth and update rates

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-01, US-ENG-02
- **Traces to:** RIG-04, RIG-06, CLO-01, CLO-03, CLO-04, CLO-05, DLG-09, DLG-05, CIN-08, D-CH-12, D-CH-17, D-WS-04; CHARACTER_PIPELINE_REQUIREMENTS.md §3.1, §3.2, §6, §7
- **Missions:** C2_01, C2_03, C2_05, C6_04, C6_05, all

**Story.** As a player on the reference laptop, I want the people talking to me to have full, living faces and Amos's coat to swing as he walks, while people across the yard cost almost nothing, so that the C2_03 supper with everyone present holds 30 fps and the coat Nell wins still looks like his.

**Context.** RIG-06 gives full facial rig only to speakers in story scenes and within 5 m, with simpler faces and lower update rates beyond; its test is the C2_03 supper with every resident present and four conversations running (DLG-05) at 30 fps. RIG-04 and D-CH-12 (proposed) set one facial rig standard; DLG-09 needs captured faces for story scenes and audio-driven lip sync for systemic lines on that rig. CLO-01 lists the long garments: Amos's canvas coat, Bea's oilskin, Harker's frock coat, split riding skirts and ankle skirts. CLO-05 simulates only principals' long garments within 15 m and cloth props in use. CLO-03 covers the coat's states, already modelled in `world-state/data/objects.json` as `npc.nell.coat` and `mercy.reading_room.coat_hook`. CLO-04 asks for the C6_05 cloth to fold into the same shape every time.

**Scope.**
- `UTNWKDetailDirector`: assigns each character a tier every 0.25 s by role and distance. Hero: speaker in a scene or within 5 m, full face, full update. Near (5 to 15 m): lip-sync face LOD, 30 Hz. Mid (15 to 40 m): blink and jaw only, 15 Hz. Far: no face, 7.5 Hz. Tiers per preset from `DA_CharacterDetailBudgets`.
- Facial runtime on the D-CH-12 standard: face LODs, playback of captured face animation and of lip-sync curves delivered with each line, the same curves driving any principal's face.
- Chaos Cloth setups for the five garment families, with a bone-driven fallback that blends in beyond 15 m.
- `UTNWKGarmentStateComponent`: Amos's coat worn, carried, worn by Nell, laid on the table, on the hook, and among returned belongings; swaps only when off screen or under cover (D-WS-04).
- `ATNWKClothProp` with a `Fold` verb: the C6_05 food cloth, the C2_05 bedding and the C2_01 laundry.
- `TM_C2_03_Supper`: 24 characters, 4 scripted concurrent conversations, a 48-character stress variant.

**Acceptance criteria.**
1. Given one captured line and one lip-sync curve, when played on all 13 principals, then each face performs it with no per-character edit, and reviewers pass systemic lines at 60 cm (RIG-04, DLG-09).
2. Given `TM_C2_03_Supper` in the packaged Laptop build on the reference laptop, plugged in after 20 minutes, when four conversations run for 10 minutes, then the build holds 30 fps with p99 frame time within 33.3 ms (RIG-06).
3. Given scripted camera paths, when tiers are logged, then every speaker in a scene and every speaker within 5 m is at Hero tier in every frame.
4. Given each long garment, when walking, running, sitting and kneeling, then the penetration probe finds no leg poke-through and a 1080p review passes (CLO-01).
5. Given a 10-minute route in the valley test map, when Amos is on screen within 15 m, then his coat simulates in every frame, and the switch to bone-driven cloth beyond 15 m moves no cloth vertex more than 2 cm in one frame (CLO-05).
6. Given each coat state, when set from a world-state flag in the test map, then the state appears, and a swap requested while the coat is in view waits until it is off screen or covered (CLO-03).
7. Given 100 folds of the C6_05 cloth, when the fold ends, then every vertex is within 2 mm of the target shape (CLO-04).

**Technical approach.**
- Update rate optimisation sets animation rate per tier; faces use the rig's LODs, and Hero faces are capped at four on the laptop, with background detail dropping before faces (CIN-08).
- The fold simulates during the gesture and blends to an authored target over its last 0.5 s, so the end shape is fixed.
- Garment states are named on the character's data asset; the world-state variant id is applied through the variant system, never chosen here.

**Budgets and headroom.**
- Budget: cloth at most 1.28 ms worker, faces at most 0.85 ms worker, human character skinning at most 1.02 ms GPU (horses are costed in US-HOR-01), each 85% of allocations of 1.5 ms, 1.0 ms and 1.2 ms in WORLD_STREAMING_ARCHITECTURE.md's worker line and 7.0 ms base pass (CPU allocation and base-pass split); 1.2 ms is the dense-scene figure for the supper, and at the gallop characters get 0.45 ms, landing at or under 0.38 ms.
- Capacity headroom: the 48-character stress variant is 2× the supper test; 8 simulated garments, 2× the expected peak.
- Extension headroom: new tiers, presets, garments and cloth props are data; riding setups (CLO-02) reuse the runtime.
- Schedule headroom: the high estimate of 10 covers a D-CH-12 rig change if the proposal is rejected.

**Test plan.**
- Automation `TNWK.Detail.Tiers`, `TNWK.Cloth.Fold100` and `TNWK.Cloth.StateSwap` run nightly; US-QA-01 profiles criteria 2 and 5.

**Out of scope.**
- Riding cloth (US-HOR-01); conversations (US-AUD-04); residents' routines (US-AI-01).

**Risks and open questions.**
- Open question for the writers: how many residents are at the C2_03 supper; 24 is a planning figure.
- Resolved 10 December 2026: the conversation director API and the layer and variant resolver both list character-animation as a consumer.

## US-ANI-08: Small hand work: envelopes, type, cups and tabletop objects

- **Department:** Character, animation and physics (`character-animation`)
- **Epic:** EP-05 Hands and bodies
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 6 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-02, US-ANI-03
- **Traces to:** INT-02, INT-09, INT-10, INT-11, INT-14, RIG-03, CAP-02, CAP-04, DLG-14, PHY-10, CIN-02, D-CH-04, D-CH-08, D-CH-16; CHARACTER_PIPELINE_REQUIREMENTS.md §4, §10
- **Missions:** P01, P02, C1_01, C1_04, C3_02, C3_05, C4_04, C5_05, E02, E04

**Story.** As a player, I want Amos's fingers to close on a wage envelope, a piece of type, Bea's spoon, a pencil and his gun exactly where they are, and everything set on a table to rest on it, not in it, so that the story's small acts hold up at full screen on the reference laptop.

**Context.** INT-09 asks for a full-screen close version of each small action. US-ANI-05 builds the pins and the P01 card; AGENTS.md records that nothing owns the rest: named wage envelopes sorted by hand (C1_01) and a reply hidden in the coat lining (P02); type cleaned (C1_04) and set in a composing stick (E02); pencil on the underside of a table (C3_05); a spoon tapped on a tin cup to call a meeting (C3_02, and C4_04, after which Tom takes it up); the gun laid on Dane's table (C5_05); places set and Amos's cup used for pencils (E04) (`mercy.press.amos_cup` in `objects.json`). DIALOGUE_DRAFT.md's P01 supper has Bea tap her spoon on her cup, and US-AUD-01 needs that sound to match C4_04's. Consumers: US-GPL-03, US-GPL-06, US-CIN-01, US-CIN-03, US-AI-01 (`UTNWKMeetingCaller`) and US-AUD-01 (`DA_SignatureSound`).

**Scope.**
- Six grip poses added to the `UTNWKGripPose` library (13 of its 14-pose capacity): fingertip pinch, spoon, pencil, cup wrap, pistol lay and composing stick.
- `FAnimNode_TNWKFingerContact`: after US-ANI-03's hand IK, solves each finger to the grip's contact points on the object's collision, correcting at most 1.5 cm over the clip.
- `UTNWKSmallHandComponent`: pick-up, hold, hand-to-hand transfer, two-handed holds (bundle and envelope, stick and type, cup and spoon, rule and pencil) and release.
- `UTNWKPlacementSurfaceComponent` and `UTNWKPlacementSolver`: named slots (place settings, the gun's mark, the cup's spot by the press, C4_04 inventory spots) and free placement between them.
- `OnSmallContact` (object id, contact tag, speed, location) on US-ANI-02's event stream, and a `CloseView` framing block per definition for the gameplay camera and scenes.
- `DA_VerbTable` rows `Sort`, `Clean`, `Set`, `Tap`, `Mark`, `Lay down`, `Place`, `Stow`, and a promptless start through the Scene API for C5_05, where walking is the only prompt.
- Definitions for every object; `TM_SmallHands` with CAP-02 props; `TM_SmallHands_Supper`, 24 seated characters holding cups.

**Acceptance criteria.**
1. Given each action (sort an envelope, stow it, clean type, set a line, mark with the pencil, tap the spoon, lay the gun, place a cup) on Amos, Nell, Bea and Tom in its close camera at 1080p, when probed every frame, then no finger penetrates the object by more than 2 mm, fingertips stay within 3 mm of their contact points in 99% of contact frames, and an animation reviewer signs off every capture (INT-09).
2. Given 500 automated pick-ups across all objects, when logged, then no object moves before two fingers are within 2 mm of it, and a held object never drifts more than 2 mm from its grip frame.
3. Given 1,000 randomised placements on the reading-room table already holding 12 objects, when each settles, then nothing penetrates the table or another object by more than 1 mm, nothing falls off, and every object rests within 0.5 s and within 5 mm of its target.
4. Given 200 spoon taps each by Bea, Tom and the player, when logged, then exactly one `OnSmallContact` fires per visible contact, in the same frame, and none fires without contact.
5. Given ten playbacks of the C5_05 lay started through the Scene API, when the gun comes to rest, then its transform is identical every time and matches the pose US-CIN-03 bakes (PHY-10).
6. Given an action interrupted by a threat, a scene trigger or the player, when it later resumes, then the object was set on the nearest valid surface, never dropped, and sorted envelopes and set type are unchanged (INT-10).
7. Given idle, early-release and random-release bots, and assist mode on a DualShock 4 and on keyboard and mouse, when every action runs 100 times, then all complete with no timing window, and with one held input under assist (D-CH-08, INT-14).
8. Given `TM_SmallHands_Supper` with four characters contact-solving, in the packaged Laptop build on the reference laptop plugged in after 20 minutes, then small hand work costs at most 0.25 ms of game thread and 0.42 ms of worker time.

**Technical approach.**
- Clips come from CAP-04's coached sessions, hand-keyed `TEMP_` clips until then (D-CH-16); the contact node removes residual error only.
- Contact solving runs for at most four characters, in a close camera or within 5 m; others hold the grip curve.
- Placement sweeps the footprint against neighbours, lowers kinematically, then settles in physics for at most 0.3 s; in scenes it yields a fixed rest pose for baking.
- Residents use these definitions through Smart Objects: Bea, Tom and the player tap one spoon (INT-11).
- No story-state reads: missions and scenes say which seats to set.

**Budgets and headroom.**
- Budget: at most 0.25 ms game thread and 0.42 ms worker, 85% of a proposed 0.3 ms and 0.5 ms allocation inside WORLD_STREAMING_ARCHITECTURE.md's thread lines; clips and grips at most 34 MB, 85% of a 40 MB share of the 0.5 GB animation line (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits).
- Capacity headroom: eight full solvers and 48 grip-only holders tested, 2× today's peak; surfaces hold 64 slots and 128 free objects.
- Extension headroom: the C2_03 cards, C6_04 belonging tags and new small props are data, not code.
- Schedule headroom: the high estimate of 8 covers a second contact pass once captured clips replace `TEMP_` ones, and re-tuning the settle after the C5_05 bake.

**Test plan.**
- `TNWK.SmallHands.ContactProbe`, `TNWK.SmallHands.NoTelekinesis`, `TNWK.SmallHands.Placement1000`, `TNWK.SmallHands.SpoonEvents`, `TNWK.SmallHands.GunDeterminism`, `TNWK.SmallHands.Interrupt` and `TNWK.SmallHands.NoFailBot` run nightly on the reference laptop.
- QA reviews captures at full screen; US-QA-01 profiles criterion 8.

**Out of scope.**
- Pins and card (US-ANI-05); allocation writes and envelope text (US-GPL-03); press logic and the typesetting task (US-GPL-06); the C5_05 walk and baked cache (US-CIN-03); the spoon's sound and caption (US-AUD-01, US-UI-02); the coffee pour and liquids.

**Risks and open questions.**
- Risk: small props shimmer at 720p internal in close cameras. Mitigation: `rendering-lighting` reviews `CloseView` framings at the first capture.
- Answered from the bible (AGENTS.md, 10 December 2026): in C3_05 the player, as Amos, writes "Measure the doorway first" while Nell watches.
