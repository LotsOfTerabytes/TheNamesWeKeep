# Horses and wagons stories

Owned by the `horses-wagons` agent. The department makes horses persistent characters rather than vehicles (D-CH-09): named horses whose identity, tack and bond live in the world state, motion-matched quadruped locomotion with the rider seated on it, bond and fear shown only through behaviour (D-CH-10), companions riding close enough to talk, and Rosa's freight wagons with real teams whose seats set the C5_02 evacuation. It keeps to the principals' horses and Rosa's teams on one skeleton and one locomotion set, because the horse system is the pipeline's largest single cost.

## US-HOR-01: Horse identity, locomotion and rider sync

- **Department:** Horses and wagons (`horses-wagons`)
- **Epic:** EP-06 Horses and wagons
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 6 / 8 / 12 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-01, US-ANI-03, US-NAR-02
- **Traces to:** HRS-01, HRS-02, HRS-03, HRS-06, HRS-09, HRS-10, CLO-02, CLO-05, RIG-02, CAP-05, INP-05, INP-08, D-CH-03, D-CH-09, D-CH-16, D-CH-17; CHARACTER_PIPELINE_REQUIREMENTS.md §8; WORLD_STREAMING_ARCHITECTURE.md §8; MAP_DESIGN.html, ride-time targets
- **Missions:** P02, C1_01, C3_01, C3_03, C5_01, C5_02, C5_04, C5_05

**Story.** As a player, I want Amos's and Nell's horses to stay the same animals, moving on four real feet over the valley's slopes with their riders seated, so that P02 and C3_01 feel like riding with someone, not a vehicle, at 30 fps on the reference laptop.

**Context.** D-CH-09 makes horses characters with persistent coat, markings, tack, bond and health; the visual requirements ask that Nell's horse in C3_01 differ from Amos's in coat and tack. Horses are the pipeline's largest single cost (§12), so this story keeps to the principals' horses and Rosa's teams on one skeleton (RIG-02). The save schema reserves `physical.entities` for horses, never read by story conditions; their changing state lives there. No horse code exists.

**Scope.**
- `UTNWKHorseIdentity` data asset per named horse, keyed by a stable id (`horse.amos`, `horse.nell`, `horse.rosa_saddle`, `horse.rosa_draught_1` to `horse.rosa_draught_6`): owner, name key, coat, markings, tack.
- `FTNWKHorseRecord` (tack, bond, health, stamina, where it was left), saved in `physical.entities` through narrative-systems; `UTNWKHorseRegistrySubsystem` holds records and spawns actors.
- `ATNWKHorse` with one Pose Search database for walk, trot, canter, gallop, turns, stops, backing and rearing, and four-hoof Control Rig placement.
- A rider layer pinning pelvis to saddle, feet to stirrups and hands to reins; mount and dismount from both sides.
- Layered coat material, a modular period tack kit, and saddlebags with sockets for Nell's papers and Rosa's tariff book.
- Riding cloth setups (CLO-02) for Amos's canvas coat, Bea's oilskin and the split riding skirt, with character-animation.
- Test map `TM_Horse_Slopes` (slopes 0 to 25°, steps, a ford) and the golden-path gallop profile.

**Acceptance criteria.**
1. Given a save made with Nell's horse wearing her saddlebags and document roll, when it is loaded and a C3_01 scene plays, then coat, markings and every tack piece match the pre-save state in play and in the scene.
2. Given `TM_Horse_Slopes` in a packaged build on the reference laptop, when an automated rider drives every gait up, down and across a 20° slope, then planted-hoof slide is at or under 2 cm per stance in 99% of stances.
3. Given the same runs with Amos riding, when sampled each frame, then his pelvis stays within 2 cm of the saddle at every gait, turn, stop and backing, and he mounts and dismounts from both sides with foot slide at or under 2 cm.
4. Given 20 playtesters shown Amos's, Nell's and Rosa's saddle horses at 20 m in silhouette, when asked whose horse each is, then at least 18 name every owner correctly.
5. Given Amos in his canvas coat, Bea in her oilskin and Nell in a split riding skirt, when each canters for 60 s, then no garment passes through horse or saddle in any 1080p capture frame.
6. Given the golden-path gallop from Mercy over the pass to the mail-stop road with Rosa alongside, when it runs plugged in after 15 minutes, then p99 frame time is at or under 33.3 ms, no frame exceeds 66.7 ms, and horse work stays within the budget below.
7. Given a DualShock 4 only, then keyboard and mouse only, when a tester rides the P02 route, then every control works, pace is held by trigger depth or a held key, never tapped, and the light bar keeps one colour.

**Technical approach.**
- Actors are views: they read records on spawn and write back on stabling, hitching and saving.
- Motion matching (D-CH-03) with inertialisation, stride and orientation warping against slide; leg IK from four ground traces and pelvis pitch to slope. Saddle and draught horses share the database by retarget.
- Gait speeds are data (walk 1.7, trot 3.5, canter 6.0, gallop 13 m/s to start), tuned so a no-stop canter from Mercy to Riggs Station takes 8 minutes. Above 10 m/s the horse feeds world-streaming's predictive source.
- Coats are one layered material with markings masks; tack shape carries the silhouette. New detail (pipeline §8, awaiting writers): Amos's dun gelding with plain worn tack, Nell's chestnut mare with paper-cut saddlebags and a waxed-canvas document roll, Rosa's sorrel and bay draught horses. Names stay empty text keys.
- Tack comes from 1903 photographs and catalogues against the period checklist (HRS-09), never from another game.
- Until CAP-05 is decided, `TEMP_` library clips (D-CH-16) fill the same database, so the swap is data only.

**Budgets and headroom.**
- Budget: for two ridden horses with riders at full update, from WORLD_STREAMING_ARCHITECTURE.md's CPU allocation and shared-line splits (proposed by technical-director): 1.0 ms of horses' 1.3 ms game-thread line, 1.5 ms of the worker line, 0.9 ms GPU in the 7.0 ms base pass, 64 MB of the 0.5 GB animation line and 96 MB of texture pool, each landing at or under 85% (0.85 ms, 1.28 ms, 0.77 ms, 54.4 MB and 81.6 MB). Horses beyond 40 m update at quarter rate; riding cloth obeys CLO-05.
- Capacity headroom: registry and records sized for 32 named horses, over twice the 14 planned; the database for twice today's clips.
- Extension headroom: gaits, tack, coats and horses are data; a UE6 port touches C++ and data assets only; records key on owner, leaving room for co-op.
- Schedule headroom: the high of 12 covers a late CAP-05 decision forcing a second database build and a second riding-cloth pass.

**Test plan.**
- `TNWK.Horses.RecordRoundTrip` round-trips records through golden saves, and a lint flags persistent fields on horse actors (criterion 1).
- `TNWK.Horses.HoofSlide` and `TNWK.Horses.RiderPelvis` (criteria 2 and 3).
- QA runs the silhouette test in US-QA-04 playtests, cloth captures with character-animation, the nightly gallop in US-QA-01's harness and device passes with light-bar logging (criteria 4 to 7).

**Out of scope.**
- Bond, fear, whistle, throws and formation (US-HOR-02); wagons and teams (US-HOR-03); the skeleton, physics layer and cloth scaling (US-ANI-01, US-ANI-04, US-ANI-07); predictive streaming (US-WLD-01).

**Risks and open questions.**
- Risk: Nell's chestnut and Rosa's sorrel read alike at 20 m. Mitigation: tack silhouette carries ownership; art may revisit one coat.
- Risk: the likely estimate sits at the split limit. Seam: identity and tack, then locomotion and rider.
- Open questions: real horse capture or hand-keyed (CAP-05), for the owner; horse names and the coat and tack new details, for the writers.
- For the producer: saving records needs US-NAR-03 and riding input US-ENG-05 (both M1); both are requested in the map, and the critical path does not change.

## US-HOR-02: Horse behaviour: bond, fear, whistle and riding in formation

- **Department:** Horses and wagons (`horses-wagons`)
- **Epic:** EP-06 Horses and wagons
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-HOR-01
- **Traces to:** HRS-04, HRS-05, HRS-08, DLG-06, D-CH-08, D-CH-10, D-CH-14, INP-04, INP-05, PHY-09, INT-12; CHARACTER_PIPELINE_REQUIREMENTS.md §8; CHARACTER_PIPELINE_REQUIREMENTS.md §6; WORLD_STREAMING_ARCHITECTURE.md §7
- **Missions:** P02, C1_01, C3_01, C3_03, C4_05, C5_04

**Story.** As a player, I want a horse I have groomed, fed and calmed to come from farther and stand steadier, and my companion to ride close enough to talk, so that bond and roadside conversation are things I see and hear, never a number.

**Context.** HRS-04 asks for bond through behaviour; D-CH-10 forbids any meter and INP-05 the light bar as one. HRS-05 asks for fear of gunfire, fire and predators, and for throws, with essential riders protected (D-CH-14). HRS-08 holds companions within DLG-06's 12 m range; C3_01's ride with Rosa rhymes P02's. C5_04's test is that horses refuse the archive fire and must be led or tied. The Fire System arrives in M3 (US-GPL-04), so this story builds against a stimulus interface and a test fire. US-AI-03 and US-AUD-04 build on it.

**Scope.**
- `UTNWKHorseBondComponent`: a hidden value in the horse record (US-HOR-01), raised by grooming, feeding, calming and time ridden; `UTNWKBondCurves` maps it to whistle range, response latency and fear threshold.
- Groom, feed, calm, lead and tie as interactables on the horse and on hitching rails.
- `UTNWKWhistleSubsystem`: the horse paths to its rider on a horse navigation agent.
- `UTNWKHorseFearComponent` reading `UTNWKHorseStimulusSource` components (gunfire, fire, predator) in tiers: alert, balk, shy, bolt, rear, throw.
- `UTNWKThrowSafety`: a landing probe and the protected-rider rule.
- `UTNWKRideFormationComponent`: abreast, single-file and beside-a-wagon slots, speed matching and range events.
- Test maps `TM_Horse_Fear` (gunfire emitters, a test fire, a predator marker) and `TM_Ride_Formation` (a 3 km route with a narrow trail).

**Acceptance criteria.**
1. Given Amos's horse at bond 0.2 and at 0.9, when the player whistles from 50 m to 400 m and a pistol then fires 20 m away, then the high-bond horse comes from at least 250 m and the low-bond from at most 100 m, and the high-bond horse holds in 8 of 10 trials while the low-bond shies in 8 of 10.
2. Given a sweep of bond from 0 to 1, when screen, audio, rumble and light bar are recorded, then nothing signals bond, fear, health or stamina as a number, bar, colour or cue, and rumble and light bar are identical at every value.
3. Given the test fire (and C5_04's archive once US-GPL-04 lands), when a rider steers at it from any direction at any bond, then the horse refuses inside 30 m in 50 of 50 runs, and the player continues by leading or tying it, with no failure state.
4. Given 1,000 seeded throws on terrain with ledges, deep water, a rail line and a fire edge, when each triggers, then no rider with a protection value in `world-state/data/world.json` reaches a lethal state; an unsafe landing becomes a rear, and every thrown rider stands up through active-ragdoll recovery.
5. Given Nell as player and Rosa riding `TM_Ride_Formation`, when the player goes walk, trot, canter, gallop and walk, then Rosa stays within 12 m for 95% of the route, closes any unforced gap within 8 s, and range events fire at 12 m out and 10 m back in, never twice within 1 s.
6. Given a DualShock 4, then keyboard and mouse, when a tester grooms, feeds, calms, leads, ties and whistles, then every hold adjusts from 0.3 to 2.0 s, works as a toggle, and nothing needs rapid tapping.
7. Given eight horses spooking at gunfire in a packaged build on the reference laptop, when they react together, then bond, fear and formation logic stay within 0.3 ms of game thread.

**Technical approach.**
- Bond lives only in the horse record in `physical.entities` and never feeds a track, flag or outcome. Principals' horses keep a floor of 0.3, so neglect never strands the player.
- Bond shows on continuous curves: a high-bond horse walks to the player at the Mercy corral, steadies sooner and answers the reins faster (0.6 s latency at bond 0, 0.25 s at 1); whistle range runs 80 m to 300 m.
- Fear integrates stimulus intensity and falloff against bond-scaled thresholds. Fire above a set intensity is a hard balk at any bond: C5_04's rule. Gunfire comes from the combat kit's noise events, predators from authored markers.
- Throw safety refuses a landing with a drop over 1.5 m, water deeper than 0.5 m, a fire zone or a train due within 10 s. A rider still nearing a lethal state raises `OnProtectedRiderEndangered` for ai-behaviour's escapes (US-AI-03) and checkpoint restarts (PHY-09).
- A whistled horse never appears in view; one left six game hours returns to its stabling out of sight.
- Formation predicts the leader 0.5 s ahead and may go one gait faster to close a gap; narrow trails switch to single file. Range events carry distance and both gaits so the director can pause, resume and set voice effort (DLG-06).

**Budgets and headroom.**
- Budget: 0.3 ms of horses' 1.3 ms game-thread line (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation) for bond, fear and formation across eight horses, designed to land at 0.25 ms; no GPU cost beyond US-HOR-01; under 1 KB per horse in the save.
- Capacity headroom: 64 simultaneous stimulus sources, four times C3_03's ambush; formation for eight riders, twice C1_01's four.
- Extension headroom: stimuli (thunder, a train whistle), bond actions, formation shapes and temperament are data; co-op could add a leader.
- Schedule headroom: the high of 9 covers formation tuning on valley roads and a pass after the M3 fire lands.

**Test plan.**
- `TNWK.Horses.Bond`, `TNWK.Horses.Fear`, `TNWK.Horses.ThrowSafety` and `TNWK.Horses.Formation` run nightly (criteria 1, 3, 4 and 5); a recorder covers the bond sweep (criterion 2).
- QA repeats criterion 3 in the C5_04 prototype at M3; device passes use ui-ux's checklist (criterion 6); profiling uses US-QA-01's harness (criterion 7).

**Out of scope.**
- The conversation director and riding voices (US-AUD-04); noise events (US-GPL-02); essential escapes (US-AI-03); the Fire System (US-GPL-04); wildlife AI; wagons in formation (US-HOR-03).

**Risks and open questions.**
- Risk: C5_04's refusal is proven on the real fire only in M3. Mitigation: the stimulus interface is fixed now and the test fire matches the Fire System's zone intensities.
- Open question for the owner: can a named horse die in free roam? Until decided, named horses are injured, flee and come home.
- Open question for ui-ux: verb text for groom, feed, calm, lead, tie and whistle, which `DESIGN.md` does not list yet.

## US-HOR-03: Wagons, teams and seat capacity

- **Department:** Horses and wagons (`horses-wagons`)
- **Epic:** EP-06 Horses and wagons
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-HOR-01, US-ANI-04
- **Traces to:** HRS-07, HRS-08, RIG-02, PHY-07, INT-07, INT-11, INP-04, INP-07, INP-08, DLG-06, D-CH-04, D-CH-07, D-CH-10, D-CH-18; CHARACTER_PIPELINE_REQUIREMENTS.md §8; CHARACTER_PIPELINE_REQUIREMENTS.md §10; WORLD_STREAMING_ARCHITECTURE.md §5; MAP_DESIGN.html, ride-time targets
- **Missions:** P02, C1_02, C3_03, C3_05, C5_01, C5_02, C5_05, E01

**Story.** As a player, I want to drive Rosa's loaded wagons with two- and four-horse teams up and down the valley road and through first snow, and to see every person seated before any cargo goes on, so that C5_02's evacuation is a real load on real horses whose capacity my earlier repairs changed.

**Context.** Rosa is the crew's freight driver and co-owner of its wagons. Wagons carry P02 (Rosa drives, Amos rides alongside, per the dialogue draft), C1_02 (a lent wagon is missing until C2_03), C3_03 (a household's life on one wagon), C3_05 to C5_05 (the escape wagon), C5_02 (evacuation in snow) and E01 (arrival by freight wagon). In `world-state/src/rules.js`, `readiness.seats` is 12 plus 4 per `wagon_repaired` entry, chalked on `mercy.slate`; `c5_02.cargo_slots` freezes at C5_02's start at 1 to 3, and its description says people always fit. HRS-07's test is a loaded four-horse wagon on the valley road with no team sliding or wagon jitter.

**Scope.**
- `ATNWKWagon`: chassis physics, four wheels with suspension, a steered front axle, a brake lever, mass from load, and state in `physical.entities` (`wagon.rosa_1`, `wagon.rosa_2`).
- `UTNWKTeamController` for pairs and four-horse teams (leaders and wheelers) on US-HOR-01's database, with draught gaits limited by load and grade.
- Harness: pole, neck yoke, eveners and traces as constraints, with bone-driven straps.
- Driving: a driver-seat interactable, Rosa's AI driving on road splines, and player driving on both devices.
- `UTNWKWagonLoadout`: seat and cargo slots as interactable data from `readiness.seats` and `c5_02.cargo_slots`, placed by a convoy table.
- The wagon as a US-HOR-02 formation member.
- Test maps `TM_Wagon_Grades` (a rutted 12% grade, the steepest planned road section) and `TM_Wagon_Snow`.

**Acceptance criteria.**
1. Given a four-horse team pulling a wagon loaded to 1,800 kg on `TM_Wagon_Grades`, when it climbs and descends 20 times under AI and player driving, then no hoof slides more than 2 cm per stance, the chassis never departs more than 1 cm from its smoothed path between frames, and the team never overruns the pole.
2. Given C5_02's `SnowAmount` on the Mercy-to-Lark Siding road, when a loaded convoy drives it 50 times, then no wagon is stuck for more than 10 s, and ruts and hoofprints stay in the deformation target for the rest of the convoy.
3. Given saves with zero and two `wagon_repaired` entries, when C5_02 starts, then the convoy offers exactly 12 and 20 seat slots, matching the slate, every person on the evacuation roster has a seat before any cargo slot opens, and cargo slots equal `c5_02.cargo_slots`.
4. Given wagons in any mission, when they are on screen, then no number, bar or colour shows seats, load or capacity; counts appear only as chalk on Mercy's slate.
5. Given P02's ride stage with Rosa driving and Amos riding, when the player changes between walk, trot and canter, then the wagon stays within 12 m for at least 95% of the stage, Rosa's hands hold the lines within 1 cm, and range events reach the conversation director.
6. Given a DualShock 4 only, then keyboard and mouse only, when a tester drives the C5_02 route, then steering, pace, brake and stop all work, pace is held rather than tapped, and every control remaps.
7. Given a convoy of three wagons, ten draught horses and 20 seated people in snow in a packaged build on the reference laptop after 15 minutes, when it drives, then p99 frame time is at or under 33.3 ms and wagons and teams stay within the budget below.

**Technical approach.**
- The wagon is a Chaos rigid body at a fixed 60 Hz substep with raycast wheels; Chaos Vehicles is tried in week one and dropped if its engine-and-gearbox model fights a horse-drawn load. Rolling resistance reads `Wetness` and `SnowAmount` from `MPC_World`; wheels and hooves stamp world-streaming's deformation target.
- One-way coupling prevents jitter: horses stay animation-driven, traces pull the wagon through damped springs, and pole, breeching and brake hold it on descents. No impulse passes from wagon to horse.
- The team controller sets one gait with phase offsets per horse; a loaded climb caps it at a walk with the pull pose leaned in.
- Each seat is interactable data (D-CH-04): an approach point, a seated pose and 70 kg of mass. Residents board through ai-behaviour's routines on the same data (INT-11); seated people lean with the chassis (PHY-07).
- The loadout reads `readiness.seats` and `c5_02.cargo_slots` through `IStoryState` and never computes capacity. The convoy table puts 12 seats on two wagons and each further 4 on a bench module or a repaired wagon. A content lint fails the build if the C5_02 roster exceeds 12, so children are never the price of a missed side task.
- A wagon whose variant is absent (`mercy.yard.wagon_2` while lent) has no drivable actor, and scenes read the same state.
- Proposed defaults for the input layer: DualShock 4 left stick steers, R2 depth sets pace, L2 brakes, Circle held stops; keyboard A and D steer, W and S change pace one gait per press, Space held brakes. Rumble carries wheel jolts only (INP-04).

**Budgets and headroom.**
- Budget: for wagons, harness and teams in the C5_02 convoy, 0.8 ms of game thread (horses' line rises to 2.1 ms in the convoy), landing at or under 0.68 ms, and 1.2 ms of the worker line for animation and physics, landing at or under 1.02 ms (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation); draught horses beyond 25 m at half-rate update; seated people on a pose layer, not motion matching; 0.6 ms GPU in the 7.0 ms base pass, landing at or under 0.5 ms; 40 MB of the 0.8 GB geometry line for wagon and harness meshes, landing at or under 34 MB.
- Capacity headroom: loadout and convoy table sized for six wagons and 48 seats, over twice the 20 today's data allows; teams of up to six horses.
- Extension headroom: the 1910 company wagon, C2_04's records wagon, new cargo piles, surfaces and a buggy are data; co-op could seat a second driver.
- Schedule headroom: the high of 10 covers a week-one switch away from Chaos Vehicles and tuning snow resistance on the real road.

**Test plan.**
- `TNWK.Wagons.Grade` and `TNWK.Wagons.Snow` run nightly on the reference laptop (criteria 1 and 2).
- `TNWK.Wagons.Loadout` loads golden saves at zero and two repairs and compares slots with the Node build's `readiness.seats` and `c5_02.cargo_slots` (criterion 3).
- A screen audit of every wagon mission (criterion 4); the P02 ride with formation logs (criterion 5); device passes (criterion 6); US-QA-01's harness (criterion 7).

**Out of scope.**
- C5_02's script, roster and cargo choices (US-GPL-01, US-GPL-03); the slate (US-UI-03); snow accumulation and deformation (the M2 snow story split from US-WLD-06, ID from the producer); the conversation (US-AUD-04).

**Risks and open questions.**
- Risk: Lark Siding's 5-minute target is at a canter; a loaded convoy in snow at about 2 m/s takes around 15 minutes. Open question for the owner: keep that drive, shorten the road, or allow a ride cut in C5_02?
- Resolved 10 December 2026: `IStoryState` now has `Value(name)`, so seat counts read `Value("readiness.seats")`, as the slate does.
- Open question for the writers: how many wagons Rosa owns and her bay pair (New detail, pipeline §8).
- Note for the producer: criteria 2 and 7 need snow accumulation and deformation, which move from US-WLD-06 to a new M2 snow story; this story should depend on that story and on US-ENG-05 (driving input). Until both are in the map, criteria 2 and 7 run on `TM_Wagon_Snow` with a scripted `SnowAmount` and a stub deformation target.
