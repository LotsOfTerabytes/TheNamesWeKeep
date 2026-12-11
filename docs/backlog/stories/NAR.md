# Narrative systems and world state stories

Owned by the `narrative-systems` agent. The department builds the code that remembers everything: the read-only `IStoryState` every other team reads, the C++ port of the append-only journal and its rules (facts, outcomes, bands, the calendar, world-object variants), save format 1, the mission runtime that is the only way gameplay writes story state, and the conduct rulebook that treats missions and free roam the same. The Node build in `world-state/` is the rule of record; every story here is measured against its answers.

## US-NAR-01: Read-only story-state interface and debug beat picker

- **Department:** Narrative systems and world state (`narrative-systems`)
- **Epic:** EP-02 Story state and persistence
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 2 / 3 / 5 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-WS-01, D-WS-02, D-WS-03, D-WS-04, D-CH-10; WORLD_STREAMING_ARCHITECTURE.md §1; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; WORLD_STATE.html, Decisions
- **Missions:** all (the first deliverable uses P01 and C4_04)

**Story.** As an engineer in world-streaming, rendering-lighting or cinematics, I want one read-only `IStoryState` in the engine from M0, answered from snapshots exported by the Node reference build, so that Mercy's yard can switch between P01 and C4_04 on the reference laptop and every consumer codes against the final interface months before the C++ core lands.

**Context.** The world architecture's first deliverable needs a debug beat picker that sets `CurrentBeat` to P01 or C4_04, and any beat between, through the reference build or a stub of it. US-WLD-02, US-WLD-04, US-REN-01 and US-CIN-01 depend on this story; the C++ core (US-NAR-02) arrives in M1. `world-state/data` holds 52 mission records, 34 facts, 23 flags and 24 world objects with 66 variants; `world-state/test/helpers.js` holds the three playthroughs (generous, middling, careless). Node has no notion of a beat, while WORLD_STREAMING_ARCHITECTURE.md §1 calls it a mission ID plus "between missions". This story defines it once, in Node first: the running required mission (phase `Running`), or else the latest completed required mission (phase `After`); a running companion mission counts as `After`. `Running(X)` orders before `After(X)`, before `Running(next)`, so a span `[C1_04, …)` is not active after C1_03.

**Scope.**
- `IStoryState`, a native `UINTERFACE` in the `TNWKStory` module with const queries only: `CurrentBeat()` returning `FStoryBeat` (mission, phase, ordinal), `StoryDate()` returning `FStoryDate`, `Fact(FName)` and `Outcome(FName)` returning `TOptional<FStoryValue>`, `Resolve(FName ObjectId)` returning the variant id and asset name, and `Band(FName Track, FName Person)` returning `EStoryBand`. Events `OnBeatChanged`, `OnOutcomeSet` and `OnDateChanged`.
- `UTNWKStorySubsystem`, a `UGameInstanceSubsystem` implementing the interface over a swappable `IStoryBackend`; the M0 backend is `FSnapshotStoryBackend`.
- A proposed Node tool, `world-state/tools/export-beats.js` (built-ins only, no arguments), and a `beat()` reader in `world-state/src/rules.js` with its own test. It writes `world-state/exports/beat-snapshots.json`: for each profile, each of the 36 required missions in both phases (216 snapshots), plus override sets for the first deliverable (`c1_01.wage_packets` kept and returned, `c1_02.wagon_lent` true and false, `c4_03.injuries` few, some and many). Each snapshot holds beat, date, chapter, protagonist, facts, outcomes, bands, the arcs that would expire before the next required mission, and the resolved variant of all 24 objects.
- The debug beat picker: a Slate panel in Development and Test builds, compiled out of Shipping, listing beats in the bible's order, the three profiles and the exported overrides; console commands `tnwk.Story.Beat`, `tnwk.Story.Profile`, `tnwk.Story.Outcome` and `tnwk.Story.Dump` for QA automation and US-QA-02.

**Acceptance criteria.**
1. Given the packaged Development build of the yard map on the reference laptop, when the picker sets P01 and then C4_04, then `StoryDate` reads 1903-04-18 and then 1903-09-02, and `Resolve` returns `folded_card`, `empty`, `half` and then `folded_card`, `bea_hat`, `low` for `mercy.table.short_leg`, `mercy.reading_room.bea_peg` and `mercy.fund_jar`.
2. Given every snapshot in the export, when the automation test `TNWK.Story.Stub.Parity` asks every fact, outcome, band and object through `IStoryState`, then every answer equals the exported value, with zero mismatches.
3. Given any beat change, when consumers listen, then within the same game-thread frame `OnDateChanged` fires once if the date moved, `OnOutcomeSet` once per changed outcome, and `OnBeatChanged` last and exactly once, so a listener on the beat sees final outcomes.
4. Given an override combination the export does not hold, when the picker or a console command asks for it, then it is refused with a list of the exported combinations; the stub never guesses an answer.
5. Given a Shipping build, when CI inspects its symbols and runs the console, then the picker, the console commands and every write path into the subsystem are absent.
6. Given the yard map on the reference laptop plugged in after 15 minutes, when 1,000 mixed `Fact`, `Outcome` and `Resolve` queries run in one frame, then they cost at most 0.2 ms of game thread, and loading the snapshot file costs at most 30 ms and 8 MB in a Development build.
7. Given `world-state/data` has changed since the export was made, when the editor starts or CI runs, then the editor warns with the command to regenerate and CI fails if the regenerated file differs from the committed one.

**Technical approach.**
- Identifiers are the data's own ids (`bea.died`, `c1_01.wage_packets`, `c6_02.mercy_status`, `mercy.fund_jar`). The CamelCase keys in WORLD_STREAMING_ARCHITECTURE.md §1 are illustrations; no mapping layer is built.
- `FStoryValue` is a tagged union of bool, integer, name and name list (multi choices such as `c5_02.cargo`). `FStoryDate` stores a day number and formats as Node's `YYYY-MM-DD`.
- Backends publish an immutable `TSharedRef<const FStoryView>`; the subsystem diffs old and new views to fire events, and the M1 core reuses that code. Worker threads read the shared view.
- Blueprint glue gets a read-only `UStoryStateLibrary`. Debug writes go through `FStoryDebugAccess`, compiled out of Shipping.
- Bands serve conditions in code; no shipping interface may display them (D-CH-10).

**Budgets and headroom.**
- Budget: at most 0.2 ms of game thread in a worst-case frame of 1,000 queries and under 0.02 ms in a normal frame; no render-thread cost; the snapshot set at most 8 MB in Development only (about 0.44 MB of JSON today), inside the 0.6 GB gameplay, script and interface line; nothing in Shipping.
- Capacity headroom: the export and the indices handle 104 missions, 48 objects and six profiles, twice today's content, without code changes.
- Extension headroom: new profiles and override sets are lines in the export tool; new read queries (`Chapter`, `Protagonist`, `Knows`) add to the interface without breaking consumers; the M1 core replaces the backend with no consumer change; the subsystem reads authoritative state, so co-op can sit behind it.
- Schedule headroom: the high estimate of 5 covers agreeing the beat definition with world-streaming and landing the Node change through its validator and tests.

**Test plan.**
- `TNWK.Story.Stub.Parity` over every snapshot; `TNWK.Story.Events.Order` stepping through all 42 beat states from P01 to C4_04, forwards and backwards.
- A CI step reruns `export-beats.js` and diffs the output; Node's tests cover `beat()`.
- QA drives the first-deliverable switch with `tnwk.Story.Beat` on the reference laptop and records query cost.

**Out of scope.**
- The C++ rules and the journal (US-NAR-02); saves (US-NAR-03); writes from gameplay (US-NAR-04).
- Activating layers and holding cover during a swap (US-WLD-02, US-WLD-03); importing `world-state/data` into data assets (US-TLS-01).

**Risks and open questions.**
- Risk: world-streaming reads `[from, to)` differently at the `After` phase. Mitigation: world-streaming and `technical-director` agree the ordering before code starts.
- Risk: consumers bake in stub-only answers. Mitigation: the M1 core must pass the same parity test.
- Question for `technical-director`: should the contract also expose `Chapter`, `Protagonist` and `Knows(knower, fact)`? Dialogue (DLG-10) needs them, and they are pure reads in Node.

## US-NAR-02: World-state core in C++ with golden parity

- **Department:** Narrative systems and world state (`narrative-systems`)
- **Epic:** EP-02 Story state and persistence
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-01, US-TLS-01
- **Traces to:** D-WS-01, D-WS-02, D-WS-03, D-WS-04, D-WS-07, D-CH-01, D-CH-10; WORLD_STATE.html, Decisions; WORLD_STREAMING_ARCHITECTURE.md §1; STORY_BIBLE.md, Mission data contract; STORY_BIBLE.md, Choices the game remembers
- **Missions:** all

**Story.** As an engineer in any department that reads the story, I want the world-state core running in C++ inside the game and giving exactly the Node reference build's answers, so that every fact, outcome, band, variant and ending the player meets in the engine is the one the writers tested, at no cost the laptop can feel.

**Context.** D-WS-01 makes story state one append-only journal, D-WS-02 computes facts from completed missions so nothing can set one, and D-WS-03 makes `world-state/src` the reference. On the reference laptop's CPU (Core i7-1370P, Node 24, 10 December 2026) `world-state/tools/bench.js` replays the generous campaign's 488 events in 0.06 ms, resolves all 24 objects on arrival in 0.44 ms and loads its 53 KB save in 1.22 ms. The Node suite holds 58 tests. This story replaces US-NAR-01's stub behind the same `IStoryState`, reading the data assets US-TLS-01 imports.

**Scope.**
- `FStoryContent`: immutable, indexed content with compiled conditions, loaded through one loader from US-TLS-01's data assets in game or from `world-state/data` JSON in the harness.
- `FStoryJournal`: the 13 event types and versions of `EVENT_VERSIONS` in `world-state/src/world.js`, append-only; the one sanctioned truncation is the checkpoint restart US-NAR-04 exposes.
- `FStoryProjection`, a port of `project.js`: unknown event types and missions become warnings, never errors.
- `FStoryRules`, a port of `rules.js` and `assess` from `conduct.js`: facts, knows, mission status, protagonist, harms, capped restitution, scores with per-chapter caps, bands, the ten named values, conditions, freeze points, the ceiling and pending acknowledgements.
- `FStoryCalendar`: `advanceDays` stopping at the ceiling, `chapterForDate` and seasons from `world-state/data/calendar.json`; free roam never passes an unresolved required event.
- `FStoryWorld`: the port of `World` with the calls the playthroughs use and the reads `whyNotStart`, `available`, `expiringArcs`, `ceiling` and `resolve`. US-NAR-04 and US-NAR-05 wrap them as the engine's write API.
- `FStoryJournalBackend` behind `IStoryState`, replacing the stub; the beat picker now replays call scripts to the chosen beat.
- A proposed Node tool, `world-state/tools/export-parity.js`, recording every public call of the three playthroughs and, after each, a canonical digest: date, chapter, protagonist, active mission and stage, mission statuses, facts, flags, global and trust bands, values, resolved variants, pending acknowledgements, available missions and the ceiling.

**Acceptance criteria.**
1. Given the three exported playthroughs, when `TNWK.Story.Parity.Campaign` replays them in C++, then after every call the digest is byte-identical to Node's, the final journals serialise to identical canonical JSON, and the endings resolve to `1910_cooperative`, `1910_lease` and `1910_abandoned`.
2. Given every golden save in `world-state/fixtures/saves/` (today `v1/slice-wages-kept.json`), when its journal is projected in C++, then facts, flags, bands, values and all 24 variants match Node's digest, including `mercy.strongbox` at `packets_name_up`, `fund.balance` 121 and `warrants.count` 1.
3. Given the 25 tests in `facts.test.js`, `variants.test.js` and `calendar.test.js`, when ported as automation tests, then all pass with Node's expected values, including `advanceDays(100)` stopping at 1903-05-25 after C1_01.
4. Given the public headers of `TNWKStory`, when CI scans them, then no function writes a fact; and given a journal with a forged `FactSet` event, when projected, then it is dropped with a warning and `nell.surname` stays `Duarte`.
5. Given a Shipping build on the reference laptop plugged in after 15 minutes, when the generous journal is replayed 101 times, then the median is at most 0.05 ms; resolving all 24 objects on arrival takes at most 0.37 ms; one append with incremental projection takes at most 0.02 ms.
6. Given the stub is removed, when the automation tests of US-WLD-02, US-WLD-04, US-REN-01 and US-CIN-01 and `TNWK.Story.Stub.Parity` run against the core, then all pass unchanged.
7. Given a synthetic journal ten times the generous campaign (4,880 events), when it is replayed, then it takes at most 0.5 ms and the core holds at most 4 MB.

**Technical approach.**
- The core depends only on the engine's `Core` module and builds into a low-level test executable, so parity runs in seconds per change.
- One canonical JSON writer, ported from `canonical()` in `save.js`: keys sorted by UTF-16 code unit, numbers as ECMAScript `Number.prototype.toString`, strings escaped as `JSON.stringify`. US-NAR-03's checksum shares it.
- Dates are day numbers, with formatting tested across 1900 to 2100.
- `project` is a left fold, so an append applies one event; full replay happens only on load and restart.
- Node re-projects to the zone's last arrival for each `nextEntry` object; the port freezes one view per zone at each `ZoneEntered`, so resolving all objects is one pass (D-WS-04).
- `pendingAcks` sorts stably, as Node's does. Each function names its Node origin (`rules.js:score`) in a comment.

**Budgets and headroom.**
- Budget: replay at most 0.05 ms and resolve-all at most 0.37 ms, about 85% of Node's measured figures; under 0.01 ms per frame on average on the golden paths; at most 4 MB of memory inside the 0.6 GB gameplay, script and interface line.
- Capacity headroom: 104 missions, 48 objects and 46 flags (twice today), and a journal ten times the generous campaign within 0.5 ms.
- Extension headroom: new event types arrive with versions and upcasters; new value names, condition kinds and tracks are data plus one function; the `Core`-only core ports to UE6 untouched; the journal replicates as appends for a co-op host.
- Schedule headroom: the high estimate of 10 covers number-formatting and escaping bugs in the canonical writer and one Node rule change landing mid-port.

**Test plan.**
- CI runs `export-parity.js`, then the C++ harness; the first mismatch reports the call index and the digest path.
- A nightly fuzz job replays 1,000 seeded random legal call sequences generated in Node.
- `TNWK.Story.Bench` mirrors `tools/bench.js` in a Shipping build on the reference laptop; QA records the numbers on the story.
- `content.test.js` stays Node-only, run by US-TLS-01's validator step.

**Out of scope.**
- Save files, checksums and migrations (US-NAR-03); the engine write API, failure and restart, reason codes and the warning gate (US-NAR-04); conduct writes and witnesses (US-NAR-05).
- Importing data and running the validator (US-TLS-01); span layers (US-WLD-02).

**Risks and open questions.**
- Risk: the port finds a bug in Node. Mitigation: fix Node first, with `node world-state/tools/validate.js` and the Node tests passing, regenerate the exports, then port; the two never diverge.
- Risk: double arithmetic in Node differs from integer arithmetic in C++. Mitigation: amounts are whole numbers by validation; the port uses 32-bit integers with overflow checks and the fuzz job compares every value.
- Answered by `technical-director`, 10 December 2026: per-zone frozen views are acceptable, because parity is judged on answers and digests (D-WS-03), not memory layout; criterion 7's 4 MB ceiling still binds.

## US-NAR-03: Save system format 1

- **Department:** Narrative systems and world state (`narrative-systems`)
- **Epic:** EP-02 Story state and persistence
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 3 / 5 / 7 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-02
- **Traces to:** D-WS-01, D-WS-02, D-WS-04, D-WS-06, D-WS-07, HRS-01; WORLD_STREAMING_ARCHITECTURE.md §1; WORLD_STREAMING_ARCHITECTURE.md, Load times; WORLD_STREAMING_ARCHITECTURE.md, First deliverable; WORLD_STATE.html, Decisions
- **Missions:** all

**Story.** As a player, I want to save and load and find Mercy exactly as I left it, and to have an old or damaged save either load or explain itself in plain words, so that months of choices survive a laptop that sleeps, crashes or runs out of battery.

**Context.** D-WS-06 fixes save format 1: journal plus physical snapshot, checksum, one-step migrations and permanent golden saves. `world-state/schema/save.schema.json` and `world-state/src/save.js` are the reference; `world-state/fixtures/saves/v1/slice-wages-kept.json` is the first golden save. The world architecture saves story state, clock, weather and surface accumulation, derives layers and variants, asks in its first deliverable's criterion 7 that a load recomputes the same layers, variants, weather and wetness, and loads a valley save in 15 s. HRS-01 keeps a horse's coat, markings, tack, bond and health. US-WLD-06 needs this story for `Wetness` and `SnowAmount`.

**Scope.**
- `FStorySaveCodec`: format 1 exactly as the schema, with a derived `summary` that is never trusted and a `sha256:` checksum over the canonical JSON of every other field.
- `ISaveContributor`: a key matching `^[a-z0-9_.]+$` and one versioned JSON object. Reserved keys: `world.clock` (day count, game minute), `world.weather` (state, transition, seed), `world.surface` (`Wetness`, `SnowAmount`), `horse.<name>` and `prop.<id>`; the player's zone, position, rotation and mount go in `physical.player`. All fit format 1's `entities` pattern, so the format does not change.
- `UTNWKSaveSubsystem`: 12 manual slots, 3 rotating autosaves, a quicksave and a last-safe save, as `.tnwksave` files in the project's local app data saved-games folder, each with a `.bak`.
- Autosave on `BeginCover` from the Cover API at mission start and completion, checkpoints, sleep and chapter cards, unless an `ISaveBlocker` (combat, a carry) objects. Free-roam safe points refresh the last-safe save that US-NAR-05 restarts from.
- Node's load order: checksum, refuse newer, migrate one step at a time, keep unknown fields in `ext`, upcast events, drop non-journal types, renumber, apply `aliases`, project, then restore contributors before streaming.
- A golden-save manifest: CI loads every file in `world-state/fixtures/saves/` per change and fails if one is edited or deleted.

**Acceptance criteria.**
1. Given `v1/slice-wages-kept.json`, when the packaged build loads it, then `c1_01.wage_packets` is `kept`, `mercy.strongbox` is `packets_name_up`, `warrants.count` is 1, `fund.balance` is 121, the player knows `bc1891.amos_barred_exit`, `horse.amos` has coat `bay`, and there are no warnings.
2. Given the three playthroughs saved by C++ with a fixed `savedAt` and `build`, when Node's `checksumOf` reads the same file, then the checksums are identical, Node's `loadSave` accepts the C++ file and the C++ build accepts Node's.
3. Given a resealed save carrying a `facts` field, a forged `FactSet` event or a summary dated 1910-08-02, when it loads, then `nell.surname` stays `Duarte`, the date comes from the journal, and no layer, variant, fact or band is read from the file.
4. Given the yard at C4_04 in rain with `Wetness` 0.7 at 18:40 game time, when it is saved and loaded in the packaged build on the reference laptop, then the same span layers, variants, weather state, `Wetness`, `SnowAmount` and clock (to the game minute) return, and a test horse contributor's coat, markings and tack are unchanged; US-HOR-01 criterion 1 proves real horses in M2.
5. Given a save with one byte changed, a truncated file or format 2, when it loads, then it is refused with Node's plain message, the backup and previous autosave are offered, and nothing crashes; given the process killed during 100 writes, then the previous save always loads.
6. Given a test migration from 1 to 2 registered, when the golden save loads, then it migrates one step with the warning "migrated save format 1 to 2"; a gap is refused as `migration`; a mission renamed through `aliases` still loads complete.
7. Given the generous save (53 KB, 488 events) on the reference laptop plugged in after 15 minutes, then the world-state work of a load is at most 1.1 ms and saving costs at most 1 ms of game thread; and given a save made in the first deliverable's 2 km valley slice, then load to playable takes at most 12.75 s against the 15 s line.

**Technical approach.**
- Files are UTF-8 JSON with two-space indentation like `make-fixture.js`; the checksum covers canonical form (US-NAR-02's writer), so whitespace never matters.
- SHA-256 comes from Windows CNG (`BCryptHash`), wrapped so a UE6 port can swap it.
- The game thread copies the journal and contributor objects; a worker hashes, writes `<slot>.tmp`, flushes, moves the old file to `.bak` and renames with write-through.
- An entity with no contributor on load is carried untouched into the next save, so a newer build's data survives an older build.
- Autosaves are throttled to one per 60 s of real time, except at chapter cards and mission completion.

**Budgets and headroom.**
- Budget: at most 1.1 ms of world-state work per load (85% of the 1.3 ms figure in D-WS-07), at most 1 ms of game thread and 5 ms of one worker per save, at most 2 MB in flight, and valley load to playable at most 12.75 s (85% of 15 s).
- Capacity headroom: a journal ten times the generous campaign (about 530 KB) loads in at most 11 ms, and the registry takes 64 entity keys, twice the planned contributors.
- Extension headroom: new physical state is a new contributor; format 2 is a migration plus a golden save; cloud sync can copy the self-contained files; a co-op host saves the same journal.
- Schedule headroom: the high estimate of 7 covers atomic-write edge cases on Windows, antivirus file locks and late contributor delivery.

**Test plan.**
- All 10 tests of `save.test.js` ported as `TNWK.Save.*` automation tests; the golden manifest runs per change in CI.
- A cross-check job writes saves in C++ and loads them in Node, and the reverse.
- Fault injection flips bytes, truncates files and kills the process mid-write 100 times.
- QA runs criterion 4 and the load timing on the reference laptop with US-QA-01's harness.

**Out of scope.**
- Weather and surface simulation (US-WLD-06); horse identity (US-HOR-01); cover screens (US-UI-04); the load menu and slot screens (US-UI-05).
- Restart from a mission checkpoint (US-NAR-04).

**Risks and open questions.**
- Risk: autosave at cover points needs the Cover API from US-UI-04, which the story map does not list as a dependency; both are M1, and the producer is asked to add it. Until it lands, autosave hooks the runtime's mission events directly.
- Risk: US-WLD-06 and US-HOR-01 deliver their contributors after this story. Mitigation: test contributors stand in, and criterion 4 is signed off with test contributors; US-WLD-06 criterion 2 proves the real weather contributor, so the two stories never wait on each other.
- Question for the owner: are cloud saves through a storefront wanted, and are 12 manual slots right?

## US-NAR-04: Mission runtime

- **Department:** Narrative systems and world state (`narrative-systems`)
- **Epic:** EP-02 Story state and persistence
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 3 / 5 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-02, US-TLS-01
- **Traces to:** D-WS-01, D-WS-02, D-WS-03, D-WS-07, D-CH-14, PHY-09; STORY_BIBLE.md, Mission data contract; STORY_BIBLE.md, Game structure and mission rules; STORY_BIBLE.md, Optional companion stories; WORLD_STATE.html, Decisions
- **Missions:** all

**Story.** As a mission designer working through gameplay-missions' toolkit, I want one runtime that starts, advances, branches, fails and completes every mission exactly as its record says, so that all 36 required and 16 companion missions play in the bible's order, choices stay irreversible, and nothing done in free roam can skip past the story.

**Context.** The bible's mission data contract asks for one record per mission; `world-state/schema/mission.schema.json` is that contract and `world-state/data/missions.json` holds 52 records with 135 stages, 16 checkpoint stages, 12 irreversible choices and approaches in P02, C1_01, C2_04, C4_02 and E03. Five freeze points read the tracks once (`c4_03.injuries`, `c5_02.cargo_slots`, `c6_02.mercy_status`, `c6_05.visit_tone`, `e03.silas`); one promise, the press day, is judged when C1_04 starts. C5_04 carries `warnBefore`, C5_04 and C5_05 are continuous, eight missions close free roam, and three authored jumps move the date (C5_05 to 1904-01-18, C6_04 to 1904-07-14, C6_05 to 1910-08-02). US-NAR-02 computes all of this; this story makes it the engine's only write path for gameplay, as the contracts table's mission runtime API.

**Scope.**
- `IMissionRuntime` on `UTNWKMissionRuntimeSubsystem`: `StartMission`, `ReachStage`, `Choose`, `ChooseApproach`, `CompleteMission`, `FailMission`, `AddLedger`, `AddFund`, `AdvanceDays`, `EnterZone` (called only from world-streaming's zone volumes) and `AbandonMission` (companion missions only, matching `abandonMission` in `world-state/src/world.js`), each returning `FStoryResult` (success, or an error code with Node's message), never asserting in Shipping.
- `WhyNotStart` with reason codes beside Node's text: `AlreadyComplete`, `Expired`, `MissionRunning`, `NeedsPrerequisites`, `FreeRoamClosed`, `WindowClosed` and `WouldPassCeiling`, each with its ids or dates; `Available` for the map and journals (US-UI-03).
- The continuous-sequence gate: for a record with `warnBefore`, `RequestStart` raises `OnStartNeedsWarning` with `ExpiringArcs`; the mission starts only on `ConfirmStart` from US-UI-04's warning, and declining changes nothing.
- Failure and restart: `FailMission(reason)` checks the reason against the record's `failure.conditions`, truncates the journal to the latest checkpoint and raises `OnStateReplaced` with the restart stage; US-GPL-01 restores physical state there. Essential characters' escapes (D-CH-14, PHY-09) end in this call when an escort fails.
- Events for the toolkit: `OnMissionStarted`, `OnStageReached` and `OnMissionCompleted`, besides the `IStoryState` events.
- A start-up check that every stage, choice and approach a mission script names exists in its record, feeding US-GPL-01's lint.
- A module rule in US-ENG-01's `Build.cs` checker: only `TNWKMissions` and this department's debug tools may link `IMissionRuntime`.

**Acceptance criteria.**
1. Given the three playthroughs driven through `IMissionRuntime`, when US-NAR-02's harness compares them, then every digest matches Node after every call and all 36 required missions complete in date order in each profile.
2. Given C5_05 complete, when `StartMission(C6_05)` is called, then it returns `NeedsPrerequisites` naming C6_04 and C6_02; `AdvanceDays(1)` returns `FreeRoamClosed`; and `WhyNotStart` for `A_GRAVES_1` includes free roam closed.
3. Given `c1_01.wage_packets` chosen, when it is chosen again, chosen while another mission runs, or the mission completes with a choice unmade, then each call is refused with its code and the flag never changes; `c5_02.cargo` refuses more options than `c5_02.cargo_slots` allows.
4. Given C5_03 complete with `A_ROSA_1` done, when C5_04 is requested, then the warning lists `arc.rosa_tariff` and `arc.price_house` but not `arc.headstones`; declining leaves the journal length unchanged; confirming starts C5_04, `A_ROSA_2` becomes expired and `A_ROSA_1` stays complete.
5. Given C1_01 at `stop_coach` with a killing recorded after it, when `FailMission(amos_incapacitated)` is called, then it returns `stop_coach`, the conduct record is gone, `OnStateReplaced` fires once, and the call takes at most 2 ms on the reference laptop.
6. Given the careless profile's 30 free-roam days before C1_04, when C1_04 starts, then `c1_04.press_promise` is `late` and Nell's trust score is -1.
7. Given the reference laptop plugged in after 15 minutes, then each write costs at most 0.05 ms of game thread and `WhyNotStart` for all 52 missions at most 0.2 ms.
8. Given a module outside `TNWKMissions` that includes `IMissionRuntime`, when CI runs the `Build.cs` checker, then the change fails with the module name.

**Technical approach.**
- The subsystem is the only holder of a non-const `FStoryWorld`; `IStoryState` keeps reading the published view.
- Freeze points, promises, authored jumps and arc expiry stay in the core, so parity covers them; the runtime adds gates, codes, events and checks.
- `FStoryResult` errors log once per call site per session.
- Mission time is authored: while a mission runs `AdvanceDays` is refused, and the clock may be locked by the mission script (US-GPL-01).
- Restart truncation is the journal's one sanctioned exception to append-only, and it fires `OnStateReplaced` so consumers re-read rather than trusting deltas.

**Budgets and headroom.**
- Budget: at most 0.05 ms per write and 0.2 ms for every `WhyNotStart`, at most 2 ms per restart, and at most 2 MB for loaded records, inside the 0.6 GB gameplay, script and interface line.
- Capacity headroom: 104 missions, 270 stages, 32 checkpoints, 24 choices and 10 freeze points, twice today's records, with no code change.
- Extension headroom: new failure conditions and approaches are schema enums plus records; Nell's post-epilogue deliveries and claims become optional records; new gates (another `warnBefore`) need data only; the API never assumes one local player.
- Schedule headroom: the high estimate of 8 covers the restart rule below and the warning handshake with US-UI-04.

**Test plan.**
- The parity harness extended to drive the runtime; `calendar.test.js` and the irreversible-choice tests in `facts.test.js` ported against `IMissionRuntime`.
- Functional tests on a test map: decline and accept the C5_04 warning; fail C1_01 at `stop_coach` and confirm the physical restore through US-GPL-01's checkpoint.
- QA times writes and restarts in a Shipping build on the reference laptop.

**Out of scope.**
- The designer toolkit, objectives, triggers and physical checkpoint restore (US-GPL-01); the warning screen (US-UI-04); allocation interactions that call `AddLedger` and `AddFund` (US-GPL-03).
- Conduct writes and acknowledgements (US-NAR-05).

**Risks and open questions.**
- Open question for the owner and writers: Node restarts from the latest checkpoint reached, but each record also names `failure.restartFrom`, and they differ in P01 (`carry` against `supper`), P02 (`roadside` against `ride`) and C4_03 (`gate` against `reroute`). The port follows Node until this is decided, and any change lands in Node first.
- Resolved 10 December 2026: the mission runtime API now carries `enterZone`, called only from world-streaming's zone volumes, and `abandonMission` for companion missions, which answers US-GPL-08's question.
- Risk: US-UI-04 builds the C5_04 warning in M1, before this M2 story. Mitigation: `ExpiringArcs` is a read in US-NAR-02's core and in US-NAR-01's snapshots, so the screen can be built early; only the gate lands here.

## US-NAR-05: Conduct, witnesses and owed acknowledgements

- **Department:** Narrative systems and world state (`narrative-systems`)
- **Epic:** EP-02 Story state and persistence
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 2 / 4 / 6 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-04
- **Traces to:** D-WS-05, D-WS-01, D-WS-02, D-CH-10, D-CH-14, PHY-04, PHY-09; STORY_BIBLE.md, Game structure and mission rules; STORY_BIBLE.md, Choices the game remembers; WORLD_STATE.html, Decisions
- **Missions:** all

**Story.** As a player, I want every violent or criminal act to count the same whether a mission asked for it or not, and to be answered by the people of Mercy, so that Amos can never become an unacknowledged serial murderer between scenes and nobody is shown a morality meter.

**Context.** The bible says free-roaming crime carries the same witness and relationship consequences as missions, attacks on protected residents fail and restart, and surrendered enemies remain people the story accounts for (PHY-04). D-WS-05 makes that one rulebook. `world-state/data/conduct.json` defines seven acts, six victim classes, three protected classes, severities 0 to 4, an acknowledgement threshold of 2, county warrants, witness trust, gossip at severity 3, and harms restitution may repay but never profit from. `world-state/data/reactions.json` holds five acknowledgements on two triggers, arrival in Mercy and a required mission's start, each with a fallback; C1_01, C4_03 and C5_04 acknowledge their own conduct up to severities 2, 3 and 3. Node passes 13 tests in `conduct.test.js`. US-NAR-02 ports `assess` for projection; this story builds the write path, the contract with AI witnesses (US-AI-02) and the hand-off of owed scenes.

**Scope.**
- `IConductSink::RecordConduct(FConductReport)`: act, victim (person id or class), zone, witnesses and identification (`none`, `description`, `named`). One report per act per victim, made when the act happens.
- Classification from `world-state/data/world.json`: a protected victim records nothing and returns a failure with restart `checkpoint` in a mission (handled through `FailMission`) or `lastSafe` in free roam (US-NAR-03's last-safe save).
- The witness contract with US-AI-02: witnesses are trust people (nell, rosa, bea, tom, silas, nathan, june, bertha) or role ids from data (`coach_guard`, `coach_driver`); AI perception decides identification by its own rules and reports it with the act, never afterwards. Combat detection in US-GPL-02 calls the same sink.
- `OnAcknowledgementDue(ReactionId, Items)`, raised when a trigger consumes pending items, for the conversation director and the scene system to play the authored scene from `reactions.json`.
- Reads for consumers: `PendingAcks` and the value `warrants.count`, which county lawmen and `county_seat.warrant_board` use.
- A conduct log panel in Development builds only; nothing in Shipping shows severity, trust or warrants as numbers or bars (D-CH-10).

**Acceptance criteria.**
1. Given the same civilian killing in the valley, witnessed and named by Rosa, recorded during C1_01 and again in free roam after it, when both are assessed, then the results are identical (severity 4, warrant, Rosa's trust -3), and an exhaustive Node export of every act, class, identification and witness combination matches C++ exactly.
2. Given an assault on Nell in free roam, when it is reported, then nothing is journaled and the game returns to the last-safe save within 12.75 s, 85% of the 15 s load line; given a killing of June during C1_02, then the mission restarts from its checkpoint.
3. Given a civilian killing witnessed by Nell and an unwitnessed worker assault after C1_01, when Amos next arrives in Mercy, then `ack.nell.names_it` and then `ack.mercy.talk` are raised, `PendingAcks` is empty and Nell's trust score is -3; given an assault and no visit to Mercy, starting C1_02 raises `ack.companion.remark`.
4. Given a severity-3 killing during C1_01, when C1_01 completes, then one item stays pending beyond the mission's own limit of 2 and `ack.supper.refusal` plays on arrival in Mercy.
5. Given the C1_01 robbery reported by US-AI-02 with `coach_guard` as witness and `description`, when C1_03 is reached, then `warrants.count` is 1 and the warrant board resolves to `mercy_descriptions`; the same act in `memory_1891` or `high_country` raises no warrant.
6. Given a civilian robbed in free roam after C2_02, then restitution drops by 3 until that person is repaid and never rises above where it started, and five rob-and-repay cycles leave it unchanged; given a worker assaulted during C4_03 after an armed C4_02, then `c4_03.injuries` is `many` and the cots resolve to `cots_many`.
7. Given a gunfight that reports 100 acts in one frame on the reference laptop, then each report costs at most 0.03 ms of game thread, and `PendingAcks` over 1,000 recorded items at most 0.1 ms.
8. Given the 13 tests of `conduct.test.js`, when ported as `TNWK.Conduct.*` automation tests, then all pass with Node's values.

**Technical approach.**
- `assess` takes a struct with no mission field, so mission context cannot reach it, matching Node's deliberate strip.
- The sink validates acts, classes, zones and identification against content; a malformed report never reaches the journal.
- Reactions run inside the core (one authored scene per arrival, then the fallback), so parity covers which scene plays; the runtime only raises the event.
- Surrendered people report as class `surrendered` (PHY-04); essential characters are principals and protected, so harming one becomes a restart or an authored escape (PHY-09), never a recorded death.

**Budgets and headroom.**
- Budget: at most 0.03 ms per report and 0.1 ms for `PendingAcks` at 1,000 items; at most 1 MB at 10,000 items, inside the 0.6 GB gameplay, script and interface line; no per-frame cost when nothing happens.
- Capacity headroom: 10,000 conduct items in one save, ten times a heavy free-roam campaign, replay in at most 5 ms; twice today's acts, classes and reactions need no code change.
- Extension headroom: new acts, classes, jurisdictions and triggers (another town's arrival) are data rows; new reactions are authored records; witness ids grow with the cast.
- Schedule headroom: the high estimate of 6 covers settling the witness contract with ai-behaviour and the timing of owed scenes with audio-dialogue and cinematics.

**Test plan.**
- The 13 Node conduct tests ported; the exhaustive assessment table exported by a Node script and compared per change in CI.
- Functional tests with US-AI-02's witnesses on the M2 valley map: a seen and an unseen robbery, a surrender, an attack on a resident.
- QA times a 100-act gunfight on the reference laptop.

**Out of scope.**
- Perception and identification rules (US-AI-02); detecting acts in combat (US-GPL-02); playing acknowledgement scenes (US-AUD-03, US-CIN-01); last-safe save mechanics (US-NAR-03).

**Risks and open questions.**
- Resolved 10 December 2026: the contracts table lists ai-behaviour as a consumer of the mission runtime API for `recordConduct` only, so witnessed acts arrive through this story's sink; `IConductSink` stays the narrow C++ interface behind that call.
- Open question for the writers: Node records an acknowledgement when the trigger fires; if the player rides away before the scene plays, should the scene wait for the next arrival? Until decided, consumers must play it during that arrival.
- Risk: this story uses US-NAR-03's last-safe save, which the story map does not list as a dependency; it is M1, so the order holds, and the producer is asked to add it.
