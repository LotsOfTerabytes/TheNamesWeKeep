# AI and behaviour stories

Owned by the `ai-behaviour` agent. The department makes Mercy feel lived in by people with their own work, meals and moods, on the same interactable data the player uses; makes fights legible and restrained, with surrender that persists and witnesses that report through the one conduct rulebook; and keeps the story's survivors alive by authored escapes or checkpoint restarts, never visible invulnerability, with Archie kept out of every combat space by systems rather than by mission design alone.

## US-AI-01: Mercy daily life: schedules and routines on shared interactables

- **Department:** AI and behaviour (`ai-behaviour`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-02, US-NAR-02, US-WLD-02, US-ANI-08
- **Traces to:** INT-09, INT-10, INT-11, CLO-03, RIG-06, DLG-05, D-CH-04, D-WS-04; STORY_BIBLE.md "How attachment is earned"; STORY_BIBLE.md "Choices the game remembers"; WORLD_STREAMING_ARCHITECTURE.md, Performance targets; `world-state/data/reactions.json`; `world-state/data/objects.json`
- **Missions:** P01, C1_01, C2_03, C2_05, C3_02, C4_04, C5_02, E01, E04

**Story.** As a player, I want Mercy's residents to keep their own work, meals and moods through the days and seasons, on the same benches, tubs, stove, press and trough I use, so that ordinary life in Mercy becomes something I want to come back to.

**Context.** Attachment rests on repeated action: Bea calls meetings with a spoon on a cup, and after her death nobody knows who should begin (C4_04) until Tom does it himself. Consequences show as behaviour: a person refuses to share a meal. `reactions.json` already holds `ack.supper.refusal` and `ack.mercy.talk`; `objects.json` resolves supper seats and Nell's coat. INT-11 requires residents to use the player's interactable data; RIG-06's test is the C2_03 supper with every resident present at 30 fps.

**Scope.**
- `UTNWKResidentRoster`: who lives in Mercy by beat and fact (the Prices for `[P01, C1_02)`, the Haddons for `[P01, C3_03)`, Bea until `bea.died`, then the 1910 roster per ending), evaluated from `IStoryState`, never stored.
- `UTNWKScheduleAsset` per resident: blocks in game hours per season, each with an activity, a place and a fallback. The first data set covers 1903 and 1910 using work the bible names (Tom at the stove, Nell at the accounts and later the press, Rosa at the wagons, June at the tubs); anything else is tagged "New detail".
- `UTNWKRoutineBehaviorDefinition`: Smart Object slots bound to US-ANI-02 interactables; `UTNWKResidentStateTree` with schedule, meal, meeting, reaction and idle branches.
- `UTNWKMealDirector` (calls, seats from `Resolve`, serve, eat, linger, clear) and `UTNWKMeetingCaller` (Bea's spoon on the cup, INT-09; nobody from `bea.died` to the end of C4_04; Tom with Bea's cup after).
- `UTNWKStoryReactionTable` mapping reaction IDs and story conditions to behaviour; `UTNWKWardrobeAsset` per resident with a set per season and a cold set for C5, overridden by story garment states (CLO-03).
- Significance tiers, and test maps `TM_AI_MercyDay` and `TM_AI_Supper`.

**Acceptance criteria.**
1. Given any beat from P01 to C5_02 and one game day (48 real minutes) in a packaged build, when the routine log is read, then every rostered resident performs every block on a Smart Object bound to interactable data, with no slot claimed twice and nobody off the roster present.
2. Given the player using an interactable a resident's block needs, when the block starts, then the resident takes its fallback within 2 s without pushing or clipping; an interrupted resident sets down what it holds and resumes later (INT-10).
3. Given C2_03's supper on the reference laptop, plugged in after 15 minutes, with nine at the table, three extra agents in the yard as a worst case (the Haddons at C2_03: New detail for the writers to approve) and four conversations running, when it plays to cards, then it holds 30 fps, residents stay at or under 1.7 ms and all AI at or under 2.55 ms of game thread at p99, and seats match `Resolve`.
4. Given a golden save where `ack.supper.refusal` plays on entering Mercy, when supper is next called, then exactly one resident eats standing apart from Amos, and loading the save twice gives the same resident and place.
5. Given beats either side of `bea.died`, when a meeting is called, then Bea taps the spoon before C4_03, residents gather and nobody begins until C4_04's meeting stage, and Tom taps Bea's cup after C4_04.
6. Given dates across 1903, when residents are watched for a game day, then each wears its season's set, Nell wears Amos's coat exactly while `Resolve` on `npc.nell.coat` says so, and the never-in-view log shows no garment change in view (D-WS-04).
7. Given 20 agents in `TM_AI_MercyDay` and a fixed route, when tiers are logged, then agents within 15 m update every frame, agents beyond at 4 Hz on screen and 1 Hz off screen, agents off screen beyond 120 m do not tick, and a thawed agent stands where its schedule puts it, unseen.

**Technical approach.**
- UE 5.8 Smart Objects and StateTree on ordinary characters; about 20 people do not justify Mass Entity.
- A schedule is a pure function of resident, story date, clock minute and story state, so thaw, load and tests agree; a seed from date and resident varies order and duration within 20%. Moods come from `Fact`, `Outcome` and `Band`; actors store nothing about the player's acts.
- Listens to `OnBeatChanged`, `OnOutcomeSet` and `OnDateChanged`; roster and wardrobe changes apply only out of view or at spawn. No press slot exists until C1_04.
- Conversations come from the director (US-AUD-03, US-AUD-04); this story decides who stands near whom, and `ack.mercy.talk` pauses ambient talk within 6 m of Amos. Detail per tier is US-ANI-07's.

**Budgets and headroom.**
- Budget: the department's 3.0 ms of the 20 ms game thread covers all AI and navigation, companions and wildlife included (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director): residents get 2.0 ms, landing at or under 1.7 ms, a share they hold only when no fight runs (in a fight inside Mercy residents shelter at their far tier and combat takes the 2.0 ms); with companions (US-AI-03) and wildlife (US-AI-04) the department lands at or under 2.55 ms (85%) at the supper. Navigation and Smart Object data stay at or under 0.1 GB of a proposed 0.12 GB share of the 0.4 GB physics and navigation line.
- Capacity headroom: 40 scheduled agents per settlement, 24 seats at one meal and 400 Smart Object slots, at least twice today's plan.
- Extension headroom: Lark Siding and 1910 Mercy reuse the assets; rain routines slot in once a weather contract exists; new activities are new Smart Objects.
- Schedule headroom: the high estimate of 10 covers Smart Object maturity in 5.8 and a second optimisation pass on the supper.

**Test plan.**
- `TNWK.AI.Schedule.Determinism`: 1,000 random beat, date and minute samples match across runs and after save and load.
- Functional tests in `TM_AI_MercyDay` for criteria 1, 2 and 7; US-QA-01's harness profiles `TM_AI_Supper` for criterion 3.
- Golden saves drive criteria 4 and 5; US-WLD-03's never-in-view log proves criterion 6; a lint rule fails Smart Objects naming a missing interactable.

**Out of scope.**
- Lines and conversation scheduling (US-AUD-03, US-AUD-04); interactables (US-ANI-02); detail scaling (US-ANI-07); authored scenes (US-CIN-01).
- Companions and essential escapes (US-AI-03); combat and witnesses (US-AI-02).

**Risks and open questions.**
- Risk: the supper exceeds the laptop's CPU. Mitigation: listeners outside the focused conversation drop a tier.
- Risk: routines read as clockwork. Mitigation: the date seed varies them.
- Open question for the writers: are the Haddons at C2_03's supper (New detail), and who refuses the meal in `ack.supper.refusal`?
- Resolved 10 December 2026: the clock comes through the Atmosphere inputs, which now list ai-behaviour as a consumer, and pending acknowledgements through `IStoryState`'s `PendingAcks`. Proposed by the technical director, not yet in the contract: an `OnAckRaised(ackId)` event, so residents need not poll; until then they read `PendingAcks` on zone entry.

## US-AI-02: Combat AI, surrender and witnesses

- **Department:** AI and behaviour (`ai-behaviour`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-04, US-NAR-05, US-GPL-02
- **Traces to:** PHY-03, PHY-04, PHY-05, PHY-08, PHY-11, DLG-12, D-CH-10, D-CH-13, D-WS-01, D-WS-05; STORY_BIBLE.md "Game structure and mission rules"; `world-state/data/conduct.json`; `world-state/data/reactions.json`
- **Missions:** P02, C1_01, C2_04, C3_03, C4_02, C4_03, C4_05, C5_04, E03

**Story.** As a player, I want opponents who read my threat and my restraint, back down, surrender or run as readily as they fight, and stay surrendered, so that I can finish a fight without killing and the story accounts for everyone I faced.

**Context.** The bible allows avoidance, intimidation, retreat or lethal force where credible; surrendered enemies remain people the story can account for; free-roaming crime uses the same witness consequences as missions. PHY-03 requires a non-lethal C1_01; PHY-04 requires surrender to hold and be tracked. C4_03 sets robbers, security men and trapped workers against each other. `conduct.json` has a `surrendered` victim class, and the Node `recordConduct` takes an act, victim, zone, witnesses and identification. Gameplay owns encounters, spawns and the combat kit; this story owns how agents behave inside them.

**Scope.**
- `UTNWKCombatantComponent` and a combat StateTree with readable postures: hold, warn, draw, fight unarmed, fire, retreat, surrender and flee.
- `UTNWKThreatReader`: danger from drawn weapons, aim, distance, numbers, cover and injury; restraint from a holstered weapon, open hands, the intimidate verb and a warning shot.
- `UTNWKEncounterRoleAsset`, set per role by gameplay: lethal permission, resolve, retreat point, surrender threshold and group.
- Persistent surrender: class becomes `surrendered`, the pose holds, weapons are never retaken, and the person is journalled with an encounter-scoped ID such as `enc.c1_01.coach.2`.
- `UTNWKWitnessSubsystem` and `UTNWKConductReporter`: perception of acts, witness lists, identification and the `recordConduct` call.
- Group profiles for C4_03's crew, security and workers with a line-of-fire veto near workers; a C1_01 guard profile (planning case: four guards; gameplay sets the count); test maps `TM_AI_Coach` and `TM_AI_ThreeGroups`.

**Acceptance criteria.**
1. Given `TM_AI_Coach` with the C1_01 guard profile, when the player uses only intimidation, shove, disarm, tackle and restrain, then the encounter completes with no lethal action in 20 of 20 runs, every guard ends surrendered, restrained or fled, and reviewers at 10 m name each guard's state from video in 9 of 10 clips with no on-screen indicator.
2. Given a surrendered guard, when gunfire continues for 10 minutes and the player leaves and returns within 60 m, then the guard keeps a surrender pose, never takes a weapon or rejoins the fight, and the journal holds the guard's encounter-scoped ID.
3. Given a surrendered agent, when the player assaults or kills them, then `recordConduct` receives the class `surrendered` and the C++ assessment matches the Node build's (severity 2 and 4).
4. Given the same act with the same witnesses in free roam and in a mission, when the reports are compared, then `witnesses` and `identified` are identical and no mission data enters the witness computation (D-WS-05).
5. Given a civilian robbed in Mercy by day, seen by Nell at 25 m and an unnamed traveller at 30 m, when it is reported, then the witnesses are `nell` and one encounter-scoped ID, `identified` is `named`, and `ack.nell.names_it` plays on the next entry to Mercy; harming the traveller later adds an act and never removes the first.
6. Given `TM_AI_ThreeGroups` (planning case: 6 security, 4 crew, 10 workers), when the player opens the service gate, then workers move toward it within 3 s, no agent fires on a line passing within 1 m of a worker, and playtesters name each group from movement alone at 20 m in 9 of 10 trials.
7. Given 16 agents engaged on the reference laptop, plugged in after 15 minutes, when the fight runs, then combat agents stay at or under 1.7 ms and all AI and navigation, companions and wildlife included, at or under 2.55 ms of game thread at p99, at most 6 bodies run full physical animation (PHY-11), and every systemic death is an authored fall under 3 s with no slow motion (D-CH-13).

**Technical approach.**
- UE AI Perception with time-sliced queries capped at 24 line traces a frame; EQS for cover and retreat on US-GPL-02's cover points; StateTree for decisions.
- Escalation moves one step at a time, each with a posture and a bark request (DLG-12) at least 0.8 s apart, and never beyond the player's step unless the role's lethal permission allows. No detection meter, awareness icon or slow motion (D-CH-10).
- `UTNWKWitnessRules`: sight 40 m by day, 15 m at night; `named` when a witness is in `world.json`'s `public` group, `description` when an unnamed witness saw an unmasked Amos within 20 m, else `none`. The report is made when the act is perceived; actors keep nothing afterwards.
- Until narrative-systems decides on a dedicated record, a surrender is written as `threaten` against the person's class at that moment, so every surrendered person exists in the journal (D-WS-01). Hit reactions and falls come from US-ANI-04.

**Budgets and headroom.**
- Budget: inside the 3.0 ms AI allocation (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director), combat gets 2.0 ms and lands at or under 1.7 ms with 16 agents, perception and EQS under 0.8 ms of that; combat, companions (US-AI-03) and wildlife (US-AI-04) together land at or under 2.55 ms, with animals within 150 m of combat dropped to their far tier; data under 4 MB inside AI's 14 MB share of the gameplay, script and interface line.
- Capacity headroom: 32 combatants per encounter, twice C4_03's planning case; 64 surrendered people tracked per encounter; witness lists of 16.
- Extension headroom: roles, groups and lethal rules are data; the rail corridor (US-GPL-05) and C5_04 reuse the profiles; a dedicated surrender act needs only a reporter change.
- Schedule headroom: the high estimate of 10 covers playtest tuning of the threat read and a second pass on perception cost.

**Test plan.**
- Automated `TM_AI_Coach` runs with a scripted non-lethal player for criterion 1, and a 10-minute soak for criterion 2.
- `TNWK.AI.Conduct.Parity` sends 500 generated acts through the reporter and compares with the Node build for criteria 3 to 5.
- A 10-player playtest with video review by `qa-performance` for the readability parts of criteria 1 and 6; US-QA-01 profiles criterion 7.

**Out of scope.**
- The combat kit, cover data, encounters and spawns (US-GPL-01, US-GPL-02); the C4_03 corridor and gate (US-GPL-05, M4, which reuses these profiles).
- The conduct rulebook (US-NAR-05); active ragdoll (US-ANI-04); companions, essential escapes and Archie (US-AI-03); Bea's authored death (cinematics).

**Risks and open questions.**
- Risk: the threat read feels arbitrary. Mitigation: every step is telegraphed and tuned in playtests.
- Risk: perception cost spikes in C4_03. Mitigation: workers use hearing only.
- Open question for narrative-systems: should surrender be its own act in `conduct.json`?
- Open question for gameplay-missions: what are C4_03's final agent counts?

## US-AI-03: Companions, essential characters and Archie's exclusion

- **Department:** AI and behaviour (`ai-behaviour`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-GPL-01, US-HOR-02
- **Traces to:** D-CH-13, D-CH-14, D-CH-15, PHY-06, PHY-09, INT-08, INT-11, HRS-05, D-WS-04; STORY_BIBLE.md "Game structure and mission rules"; STORY_BIBLE.md "Ending and consequences"; `world-state/data/world.json`; `world-state/data/conduct.json`
- **Missions:** P01, P02, C1_01, C2_03, C3_03, C4_03, C4_05, C5_02, C5_04, E03

**Story.** As a player, I want companions who walk at my pace and fight with restraint, and the people the story needs to survive by believable means, with Archie never in harm's way, so that the fixed survivors stay fixed without breaking the illusion.

**Context.** The bible says essential people survive through authored escape routes, not invulnerability; losing a required witness during an escort restarts from a checkpoint; attacks on protected residents fail and restart. Bertha, Nell, Rosa, Nathan, June, Archie and Tom always survive; Bea dies only by her authored death in C4_03. `world.json` gives every named person a protection class, and the Node `recordConduct` returns a failure with a restart rule (`checkpoint` or `lastSafe`) and records nothing when the victim is protected.

**Scope.**
- `UTNWKCompanionComponent` and StateTree: follow slots on foot (beside at 1.5 to 2.5 m, single file through doorways), pacing to the player's gait, and joining two-person interactions (INT-11); in fights, US-AI-02's crew profile.
- `UTNWKEssentialSubsystem`: every principal and resident plus mission-flagged required witnesses; it intercepts lethal outcomes before any death performance.
- Escapes along gameplay's `UTNWKEscapeRoute` markers or a computed fallback: crawl to cover, helped away by a companion (INT-08), or withdraw on horseback (HRS-05). An escaped character stays out of that encounter.
- Restarts through the mission scripting API (US-GPL-01) for a lost escort witness, a missing route, a second lethal state or a player attack on a protected person.
- `UTNWKCombatSpaceSubsystem`: authored encounter volumes plus dynamic spaces (60 m spheres around combatants and 5 m capsules along fired lines to 150 m, kept 30 s after the last event); it answers `CanStartCombatAt` for gameplay's free-roam spawner.
- Archie's rules: spawn veto, a navigation filter, evacuation with a guardian, shelter volumes, a restart failsafe, and a lint rule through US-TLS-02's framework. Test maps `TM_AI_Follow`, `TM_AI_Essential` and `TM_AI_Archie`.

**Acceptance criteria.**
1. Given `TM_AI_Follow` (400 m with two doorways, a footbridge and a slope), when the player walks, runs, stops and doubles back, then a companion matches each gait change within 0.5 s, holds its slot within 1 m once the player is steady, and never blocks a doorway or approach point for more than 1 s.
2. Given Rosa, Nell or a required witness taking lethal harm from a non-player source, when it happens, then the character plays an incapacitation, never a death, and within 8 s withdraws out of the combat space and out of view, or the mission restarts from the nearest checkpoint during an escort or with no route; in 200 runs none dies or rejoins that encounter.
3. Given the player striking or shooting Nell, Rosa, Tom, June or a resident, in a mission or free roam, when it lands, then the restart begins with the cover up within 0.2 s, no death shows and nothing is journalled; a carry bump (P01 test T6) never triggers it.
4. Given any combat space, when Archie's spawn is requested inside it or within 40 m, then it is vetoed and logged; his paths never cross it; free-roam hostile spawns within 150 m of him are refused; and lint fails any mission data placing him in an encounter with a combat volume, naming both.
5. Given Archie near combat that starts within 60 m, when 100 seeded runs play, then he and the nearest adult guardian reach a point outside the space or a shelter volume within 10 s, no hostile enters an occupied shelter, and if neither is reachable the last-safe restart triggers first; he never vanishes in view.
6. Given Bea in C4_03 before her authored death, when lethal harm reaches her from any source, then she escapes like any principal, her death plays only from the cinematics scene (D-CH-13), and after `bea.died` she leaves the essential set.
7. Given C1_01 with Bea, Rosa and Silas fighting beside the player on the reference laptop, plugged in after 15 minutes, when the encounter completes, then no companion fires on a surrendered or fleeing person, the essential and combat-space subsystems cost at most 0.3 ms of game thread at p99, and it holds 30 fps.

**Technical approach.**
- Follow predicts the player 0.6 s ahead and assigns the nearest free slot, so companions never cross in front.
- In the damage pipeline, a hit that would take an essential character to zero becomes an incapacitation event, so hit reactions and injury postures (PHY-06) still show harm; injuries persist only where mission data authors them.
- Combat spaces are a navigation area blocked in Archie's query filter plus an overlap test on every spawn; shelter volumes are carved out of any space.
- Nobody despawns in view (D-WS-04). The rules key on the person ID `archie`, so they hold at 13 in 1910.

**Budgets and headroom.**
- Budget: a 0.5 ms share of the 3.0 ms AI allocation (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director), landing at or under 0.4 ms of game thread at p99 with four companions (80%); it runs beside residents or combat, never instead of them; data under 4 MB inside AI's 14 MB share of the gameplay, script and interface line.
- Capacity headroom: eight companions at once, twice C4_03's four; 40 essential IDs against 18 named people; 16 concurrent combat spaces.
- Extension headroom: new essential people come from protection classes; new escapes (by wagon, US-HOR-03) are data; Nell's 1910 companions reuse everything.
- Schedule headroom: the high estimate of 9 covers escape routes in confined spaces (the payroll train, the archive) and follow tuning.

**Test plan.**
- `TNWK.AI.Essential.NoDeath` (200 lethal events per principal) for criteria 2 and 6; `TNWK.AI.Protected.Restart` against the Node `recordConduct` for criterion 3.
- `TNWK.AI.Archie.SpawnVeto`, `.PathFilter` and `.Evacuation` and a seeded failing mission record for criteria 4 and 5.
- Recorded routes on both input devices for criterion 1; video review that nobody shrugs off harm; US-QA-01 profiles criterion 7.

**Out of scope.**
- Riding formation and horse fear (US-HOR-02); the carry partner (US-ANI-05); body carry (US-ANI-06).
- Checkpoints, restart rules and encounter volumes (US-GPL-01); the cover screen (US-UI-04); combat profiles (US-AI-02).

**Risks and open questions.**
- Risk: repeated escapes read as invulnerability. Mitigation: an escaped character stays out; a second lethal state restarts.
- Risk: confined maps lack escape routes. Mitigation: checkpoint restarts there.
- Resolved 10 December 2026: the AI behaviour API (combat spaces, the essential set, encounter roles, surrender state, follow orders, Archie's exclusion) is in the contracts table. US-AI-02 publishes its combat-profile interface in its first week, and this story builds against it with a test provider; US-AI-02 is an integration dependency that gates sign-off of criterion 7, not the start, so it stays out of the map's start dependencies.

## US-AI-04: Valley wildlife: animals, seasons and reactions

- **Department:** AI and behaviour (`ai-behaviour`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-HOR-01, US-WLD-01, US-WLD-05
- **Traces to:** D-CH-03, D-CH-13, D-CH-17, HRS-05, HRS-10, PHY-11; WORLD_STREAMING_ARCHITECTURE.md §2; MAP_DESIGN.html, Mercy valley zones; STORY_BIBLE.md, after the epilogue
- **Missions:** all; named C2_03, C5_02, E01, E04

**Story.** As a player riding the valley, I want birds lifting off the creek, deer at the tree line at dusk and the odd coyote that makes my horse shy, changing with the season, so that the valley is alive between missions and hunting after the epilogue has something to find.

**Context.** The valley is about 4 km by 3 km with HLOD mountains beyond, and the reference laptop has a fixed AI budget. No story owned animals. HRS-05 needs predators to scare horses, and US-GPL-17's hunting and fishing need species to exist. US-AI-01 owns Mercy's residents; this story owns everything that is not a person or a horse. Seasons come from the story date through US-WLD-05, so the same meadow has fawns in June 1903 and tracks in snow after C5_02's first snowfall. Restraint applies here as well: animal deaths are authored and clean (D-CH-13), and wildlife never becomes a spectacle of suffering.

**Scope.**
- `UTNWKWildlifeDirector`, a world subsystem that spawns and despawns wildlife around the player from `UTNWKWildlifeTable` data per zone, habitat, season, hour and weather.
- Three tiers: near agents (within 120 m) with full behaviour and motion-matched locomotion reusing US-HOR-01's quadruped pipeline for deer and coyotes; mid agents (120 to 400 m) on cheap state machines with baked animation; far flocks and herds as Mass entities or vertex-animated instances with no behaviour.
- Species for M2: mule deer, pronghorn, jackrabbit, coyote, mountain lion (rare, high country only), magpie, crow, red-tailed hawk, ducks on the creek and fish shadows in Sunday Pool. Each is a data row.
- Behaviours: graze, flee, freeze, alert, flock, scavenge and, for predators, stalk and retreat. Predators never attack people; they make horses shy (HRS-05) and leave.
- Reactions to gunshots, galloping horses, wagons, fire and people, with flee directions away from roads and Mercy.
- Exclusion volumes around Mercy, Lark Siding, mission sets and scenes, so no animal wanders into a story scene unless a scene asks for one.
- Authored deaths for huntable species, used by US-GPL-17 (D-CH-13).

**Acceptance criteria.**
1. Given a 15-minute gallop on the golden valley path, plugged in after 15 minutes in a packaged build on the reference laptop, then the frame holds 30 fps with p99 within 33.3 ms, and wildlife uses at or under 0.29 ms of game thread at p99 and at or under 0.38 ms of GPU.
2. Given the same meadow at 1903-06-15 and at 1903-12-01, when the director resolves its table, then the species and herd sizes differ as the table says, and no summer-only species appears after C5_02's first snow.
3. Given a coyote or mountain lion within 30 m of the player's horse, then the horse reacts through US-HOR-02's fear rules (HRS-05) and the predator retreats within 10 s without attacking any person or horse.
4. Given a gunshot, then every animal within 150 m flees away from the sound within 1 s, and birds take off as a flock rather than one by one.
5. Given any active scene, mission set or exclusion volume, then no wildlife agent enters it across 1,000 automated scene starts.
6. Given 200 near, mid and far animals in view at once, when the director runs, then no more than 12 run full behaviour, and switching tier never pops inside the view frustum within 60 m.
7. Given a huntable animal killed in free roam, then its death is the authored clean animation with physics settling only after it (D-CH-13), and no grade, rating or star appears.

**Technical approach.**
- Near agents use StateTree with a small perception set (sight cone, hearing radius) and the shared navigation mesh; flight paths for birds are splines with avoidance.
- Mid and far tiers run in Mass, with significance from distance and view, so cost scales with what the player can see (PHY-11's idea of a fixed full-behaviour count).
- Spawn points are baked per World Partition cell with the PCG foliage pass, so streaming a cell brings its spawn data; nothing is saved except the last hour's kills, so an animal killed in a place does not respawn in view.
- Tables read the season and date through US-WLD-05 and the hour through the Atmosphere Director's clock; weather lowers activity in rain and snow.
- Deer and coyote locomotion reuses US-HOR-01's quadruped motion-matching databases with their own clips (D-CH-03); birds and rabbits use baked animation.

**Budgets and headroom.**
- Budget: a 0.35 ms share of the 3.0 ms AI allocation (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director), landing at or under 0.29 ms, and in a fight at or under 0.15 ms because animals within 150 m of combat drop to their far tier; GPU 0.45 ms of the 7.0 ms base pass, landing at or under 0.38 ms on the Laptop preset; 60 MB of memory split as 24 MB of the animation line, 30 MB of the geometry line and 6 MB of AI's gameplay-line share, each landing at 85% (20.4, 25.5 and 5.1 MB).
- Capacity headroom: tables and spawn data built for 24 species and 400 tracked animals, twice today's plan.
- Extension headroom: new species, habitats, a fishing simulation's fish shadows and seasonal migrations are table rows; a High-preset density boost changes counts, never the look.
- Schedule headroom: the high estimate of 9 covers retargeting quadruped clips if US-HOR-01's skeleton does not fit deer cleanly, and a second Mass profiling pass on Iris Xe.

**Test plan.**
- `TNWK.Wildlife.SeasonTables` checks species per date across the calendar; `TNWK.Wildlife.SceneExclusion` starts every scene 1,000 times with wildlife seeded nearby.
- A predator-and-horse functional test drives criterion 3; US-QA-01 profiles the golden gallop for criteria 1 and 6.

**Out of scope.**
- Hunting, fishing and the activities around them (US-GPL-17); horses (US-HOR-01, US-HOR-02); domestic animals in Mercy, such as chickens and dogs, which US-AI-01 places as part of daily life.

**Risks and open questions.**
- Risk: Mass and StateTree together exceed the share on Iris Xe. Mitigation: the far tier falls back to vertex-animated instances with no simulation.
- New detail for the writers to approve: the species list and whether a mountain lion belongs in this valley at all.
- Answered by the technical director: yes in free roam, where residents are mostly out of range; in a fight, animals within 150 m of combat drop to their far tier so the department stays at or under 2.55 ms (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed and awaiting the owner).
