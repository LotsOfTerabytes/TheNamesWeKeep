# QA, performance and certification stories

Owned by the `qa-performance` agent. The department measures every budget on the real reference laptop, every night, plugged in after warm-up, the way players will run the game; checks every beat and outcome combination for layer, variant and never-in-view faults; certifies photosensitivity, accessibility and the input matrix before M3 closes; and runs the playtest programme with informed consent and minimal data. It signs off acceptance criteria for every department; departments own the fixes, and `tools-pipeline` runs the jobs whose thresholds this department owns.

## US-QA-01: Performance automation on the reference laptop

- **Department:** QA, performance and certification (`qa-performance`)
- **Epic:** EP-11 Quality, performance and certification
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-TLS-02, US-ENG-03
- **Traces to:** D-CH-17, D-WS-07, PHY-11, HRS-10, CIN-08; WORLD_STREAMING_ARCHITECTURE.md §8; WORLD_STREAMING_ARCHITECTURE.md, Performance targets; WORLD_STREAMING_ARCHITECTURE.md, Risks; CHARACTER_PIPELINE_REQUIREMENTS.md §1; CHARACTER_PIPELINE_REQUIREMENTS.md §9 (P01 test T10)
- **Missions:** all

**Story.** As a QA lead, I want every budget in the world architecture measured each night on the reference laptop, plugged in and thermally settled, so that a change that costs a frame on Iris Xe is flagged the morning after it lands instead of at a milestone.

**Context.** The world architecture sets the Laptop budgets: nine GPU rows in 33.3 ms with a 4.8 ms headroom line, game and render threads at most 20 ms, RHI 12 ms, 2,500 draw calls, 2.5 million triangles, p99 within 33.3 ms, no traversal frame over 66.7 ms, the process under 10 GB, and five load times. Short tests lie on a 28 W laptop, so budgets are measured after 15 minutes plugged in (20 for character-pipeline tests). Section 8 names three golden paths: a gallop from Mercy over the pass to the mail-stop road, the Chapter 4 rail corridor at train speed, and Mercy at night with every lamp lit. US-ENG-04 and US-REN-05 depend on this harness. The only measurement today is `world-state/tools/bench.js` (D-WS-07). US-TLS-02 runs the jobs; this story owns what is measured and the thresholds.

**Scope.**
- `UTNWKPerfRunSubsystem` in `TNWKTests`, Test builds only: warm-up runner, collectors, result writer.
- `UTNWKGoldenPathAsset` data assets (spline, speed, preset, clock, weather, beat) for `GP_Gallop_MercyToMailStop`, `GP_Rail_Corridor20` and `GP_Mercy_NightLamps`. At M0 they run over the engine-gate benchmark scene: the gallop at a 15 m/s placeholder until US-HOR-01 records a ride, the rail path at 20 m/s with the predictive source. Real content replaces each proxy under the same name, so history continues.
- A load-time suite for the five events in the Load times table, and a weekly battery run.
- `perf_thresholds.json`, owned by QA, plus `DT_GpuBudgetRows` and `DT_MemoryPlanRows` mapping engine stats to the architecture's rows.
- A nightly report with per-change regression flags, and a lab runbook pinning BIOS, driver, Windows build, power mode, 50% panel brightness and room temperature.

**Acceptance criteria.**
1. Given a packaged Test build on the reference laptop plugged in, when the nightly job starts, then it plays the golden-path loop for 15 minutes (20 for character-pipeline runs), discards that warm-up, and records that the GPU clock varied under 5% over its last 2 minutes.
2. Given each golden path, when measured, then the report shows the nine GPU rows, thread times, draw calls, triangles, p99 and worst frame, and pacing, each marked pass, warn (above 85% of allocation) or fail (above allocation).
3. Given any golden path, when run, then peak process memory, committed memory plus shared GPU allocations, is reported against 10 GB and each category against the memory plan; above 10 GB fails, above a category's plan warns.
4. Given the load-time suite, when run, then shader preparation is timed with pipeline and driver shader caches cleared, cold boot after a reboot, and each of the five events is the median of three runs against the Laptop column.
5. Given two nightly results, when a metric worsens beyond its noise band (twice the standard deviation of the last ten nights, at least 0.3 ms or 100 MB), then the report flags it with that night's changes, and a bisect names the responsible change within one working day.
6. Given the weekly battery run from full charge, when unplugged, then the game offers Lowest, and with it accepted the 30 fps cap holds with p99 within 33.3 ms for 30 minutes (the battery half of P01 test T10); Laptop on battery is reported, not gated.
7. Given results from a machine whose fingerprint is not a registered reference unit, or with less than the required warm-up, when uploaded, then the store rejects them as evidence for any laptop budget.
8. Given the same path with collectors on and off, when compared, then the harness adds under 0.3 ms game thread and 0.2 ms GPU at p50.

**Technical approach.**
- CPU timings from the CSV profiler and Unreal Insights; GPU passes from RDG stat scopes mapped to the nine rows, with unmapped scopes in an `Unassigned` row that fails above 0.5 ms.
- Pacing from PresentMon, outside the process: a frame shown for other than two 60 Hz refreshes is a miss; at most 0.5% misses per path, never two in a row.
- Memory from LLM tags, `GetProcessMemoryInfo` and `IDXGIAdapter3::QueryVideoMemoryInfo` for shared GPU segments.
- Paths inject input through the input layer, so player code runs; weather and AI use a fixed seed. Each result carries the platform subsystem's power source, thermal state and driver version.

**Budgets and headroom.**
- Budget: collectors at most 0.3 ms game thread, 0.2 ms GPU and 150 MB in Test builds, reported nightly; the run uses at most 2 h 30 min of a 6-hour laptop window, leaving the rest for US-REN-05 and US-QA-02.
- Capacity headroom: six golden paths (2× today), a floor-machine profile, four lab machines, and three years of history at 10× today's metric count.
- Extension headroom: new paths, the floor laptop at M4, a High reference PC, per-mission runs for P01, C5_04 and CIN-08 scenes; PresentMon and the JSON store are engine-independent, so a UE6 port keeps history.
- Schedule headroom: the high estimate of 9 covers coarse GPU timestamps on Iris Xe drivers and building proxy paths before content exists.

**Test plan.**
- A seeded change adding 1 ms to the base pass and 200 MB of textures must be flagged and bisected the next night.
- Ten unchanged nights set the noise band; monthly, one frame per path is cross-checked in Intel Graphics Performance Analyzers.
- A workstation upload and a 5-minute run prove the rejection rule; every sign-off links its nightly run ID.

**Out of scope.**
- CI and job scheduling (US-TLS-02); pacing, XeSS and shader precache (US-ENG-03); the engine-gate decision (US-ENG-04); look cams (US-REN-05); the sweep (US-QA-02).

**Risks and open questions.**
- Question for the owner: can the project buy two dedicated Dell Latitude 5540 units of the same configuration (nightly and bisect), keeping the owner's machine as the calibration reference? Which machine is the High reference PC?
- Windows Update can replace the pinned driver; the runbook blocks it and a weekly run tests the current driver.
- Battery cycles wear the battery; replace it below 80% health.

## US-QA-02: Beat × outcome sweep

- **Department:** QA, performance and certification (`qa-performance`)
- **Epic:** EP-11 Quality, performance and certification
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-WLD-02, US-WLD-04, US-REN-05, US-WLD-03, US-NAR-02
- **Traces to:** D-WS-01, D-WS-03, D-WS-04, D-WS-06; WORLD_STREAMING_ARCHITECTURE.md §1; WORLD_STREAMING_ARCHITECTURE.md §2; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md, First deliverable: Mercy's yard in two states; WORLD_STREAMING_ARCHITECTURE.md, Milestones
- **Missions:** all; the first deliverable covers P01, C4_04 and every beat between them

**Story.** As a QA lead, I want every beat and outcome combination loaded, resolved and checked every night, so that Mercy never shows two states at once, never shows the wrong variant, and never changes in front of the player, from the raw pine of P01 to the 1910 endings.

**Context.** The world architecture's risk table says state combinations multiply, and answers with one span layer per actor, exclusivity groups and a CI sweep of every beat × outcome; M4's exit is a clean sweep. The catalogue has 17 span layers in 8 groups and 3 season layers; `world-state/data/objects.json` holds 24 world objects and decides which variant shows (D-WS-03), through `World.resolve` in `world-state/src/world.js`, with three full playthroughs and a golden save, `slice-wages-kept.json`. Data Layers differ between editor and runtime (UE-294749), so checks run in packaged builds. Places change only on arrival, never in view (D-WS-04).

**Scope.**
- `sweep-cases.js` in the game repository's QA tools (Node, no packages), reading `world-state/` read-only: for each beat in the bible's order and each between-missions state, it finds the outcome keys referenced by any layer predicate or variant condition, takes their reachable values from the Node reference, and writes `sweep_cases.json` with each case's journal and expected variant per object.
- An independent layer evaluator that reads the layer catalogue data asset and computes the expected active set from spans and predicates, without the World State Director's code.
- `ATNWKSweepRunner` in a packaged Test build: loads each case through the debug beat picker, waits for the director to settle, asserts, and writes `sweep_report.json`.
- A membership commandlet over the World Partition map, and transition walks: a bot crosses Mercy while beats change under cover and outcomes are set in free roam.
- Outcome-state look cams: one capture per visible outcome state through US-REN-05's tool, added to the 36-tile report.
- Growth: M1 covers the yard layers (`L_Mercy_Unfinished`, `L_Mercy_PressRoom`, `L_Mercy_OldWindows`, `L_Mercy_NewWindows`, `L_Mercy_Aftermath`, `S_Leaf`) and the card, Bea's hat and the fund jar; M2 adds valley and season layers; M4 the full catalogue, alternate site and 1910 outcomes.

**Acceptance criteria.**
1. Given the M1 yard map in a packaged build, when the sweep runs P01, C4_04 and every beat between them, then in every case the active layers equal the independent evaluator's set and no exclusivity group has two active layers.
2. Given the Node reference at the same content version, when every object in `objects.json` is resolved in every case, then the engine's `Resolve(objectId)` returns the same variant as `World.resolve`; a mismatch fails the nightly naming the object, case and both answers.
3. Given the World Partition map, when the membership commandlet runs, then every actor outside the base tier belongs to exactly one span layer, season layer or mission set, and any actor in two fails with its name and layers.
4. Given scripted walks switching between P01 and C4_04 behind cover and setting an outcome in free roam, when run on the reference laptop, then the never-in-view log records no change inside the frustum within 60 m and each cover swap completes within 1.5 s.
5. Given any case saved and reloaded, when compared, then layers and variants are recomputed identically and the save holds no layer or variant state.
6. Given US-REN-05's look cams on the Laptop preset on the reference laptop, when the sweep captures, then P01 and C4_04 land within OKLab 0.10 per band of their targets with no override active, and each outcome-dependent look cam is captured once per visible outcome state.
7. Given seeded faults (an overlapping span in one group, a variant condition changed only in Node, an actor in two layers, a swap forced in view), when the sweep runs, then each fault is caught and named.
8. Given the full catalogue and `objects.json` at the current content version, plus US-TLS-01's 10× synthetic set, when the generator runs, then it covers every beat and every reachable value of every referenced outcome key, and the logic pass finishes within 2 hours on CI agents.

**Technical approach.**
- Reachable values come from the Node reference: the three playthroughs plus deviations flipping one choice at a time. Unreachable values are listed, not swept, so writers see dead branches.
- Exhaustive within a beat over the keys referenced at that beat; keys never referenced together are swept independently, which keeps M4 under 20,000 cases.
- Logic cases run on CI agents in packaged builds; walks and captures run on the reference laptop.
- The runner reads only the resolver contract and `IStoryState`, and writes story state only by loading a case journal.

**Budgets and headroom.**
- Budget: sweep hooks compile out of Shipping; in Test builds the per-case assertion pass is at most 2 ms game thread; laptop time is at most 60 minutes a night inside the 6-hour window shared with US-QA-01 and US-REN-05.
- Capacity headroom: sized for 34 span layers in 16 groups, 48 world objects, 104 beats (the 36 required and 16 companion missions, doubled) and 40,000 cases.
- Extension headroom: new outcome keys, layers, seasons and companion missions are data; the runner works unchanged as a listen server if co-op authority is ever added.
- Schedule headroom: the high estimate of 9 covers editor and runtime Data Layer differences and reachability generation.

**Test plan.**
- The seeded-fault suite runs on every change to the runner, the generator or the catalogue.
- The golden save and the three playthrough end states run as fixed cases every night.
- QA signs off criteria 1, 2 and 4 with the first-deliverable report, and criterion 8 on the data that exists in M1; the clean full sweep over the M4 content is M4's exit, run with this story's tools.

**Out of scope.**
- The clean full sweep over every built span layer and variant, which is M4's exit criterion and is signed at M4 with this story's generator and runner, not as a criterion of this M1 story.
- The resolver and span layers (US-WLD-02), variants and mission sets (US-WLD-04), the change policy and its violation log (US-WLD-03), C++ golden parity of the core (US-NAR-02), and look-cam capture and the report page (US-REN-05).

**Risks and open questions.**
- Resolved 10 December 2026: US-WLD-03 and US-NAR-02, which supply the never-in-view log and engine-side resolution, are in the map's dependencies.
- Overlap with US-REN-05 on the 36-tile report: this story adds outcome-state tiles only.
- Node and engine content can drift: each case records both content versions and refuses to compare different ones.

## US-QA-03: Photosensitivity and accessibility certification

- **Department:** QA, performance and certification (`qa-performance`)
- **Epic:** EP-11 Quality, performance and certification
- **Milestone:** M3
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-REN-06, US-UI-05, US-GPL-04, US-UI-02
- **Traces to:** D-CH-08, D-CH-10, D-CH-18, INP-01, INP-03, INP-05, INP-06, INP-07, INP-08, INP-09, INT-12, INT-13, DLG-11, DLG-14; WORLD_STREAMING_ARCHITECTURE.md §7; DESIGN.md §2, §3, §7, §8; CHARACTER_PIPELINE_REQUIREMENTS.md §4; CHARACTER_PIPELINE_REQUIREMENTS.md §9
- **Missions:** P01, P02, C2_05, C4_03, C5_02, C5_04, C6_01, C6_05; the accessibility checks cover all

**Story.** As a player with photosensitive epilepsy, low vision, limited hand strength or a different controller, I want the game certified before release so that the storm, the fire and the 1891 memory are safe to watch and every mission can be finished with the input I use.

**Context.** M3's exit criterion is that P02, C4_03 and C5_04 captures pass in SDR and HDR on Laptop and High. The Flash Governor (US-REN-06) applies ITU-R BT.1702-3 thresholds at runtime; WORLD_STREAMING_ARCHITECTURE.md §7 also requires an offline Harding-style analyser before each milestone, with any failure blocking it. AGENTS.md makes accessibility required: no button-mashing, holds adjustable and offered as toggles, no timed choices in C2_05, C6_01 or C6_05, subtitles on by default, no interface text below 20 px at 1080p judged at 60 cm, never below 17 px. DESIGN.md lists the contrast pairs and asks for checks at 50% panel brightness. The input matrix follows D-CH-18 and the `INP-*` requirements.

**Scope.**
- Capture rig: deterministic fixed-step frame dumps (33.3 ms) from a packaged Test build, plus one real-time capture-card recording per mission per milestone; SDR and HDR10 (PQ) at worst-case brightness settings; Laptop on the reference laptop with an external HDR10 display, High on the High reference PC.
- Analyser runs in Harding FPA or PEAT, and `bt1702_check`, a project counter over the same frames, used for HDR if the analyser lacks HDR input and to cross-check.
- A screen census: an automated walk through every menu, prompt, subtitle, document and journal state at 1920×1080 and 1366×768 and each text-size setting, logging rendered glyph heights and sampled contrast.
- Lint rules supplied to US-TLS-02: hold timings and toggles in interactable data, no repeated-press triggers in Enhanced Input, no timeout on choices in the three missions.
- The input-matrix runbook and a per-milestone certification report.

**Acceptance criteria.**
1. Given captures of the P02 memory, the C4_03 storm and the C5_04 fire in SDR and HDR on Laptop and High at maximum brightness settings, when analysed, then there are zero failures; any failure blocks M3.
2. Given the same captures, when `bt1702_check` and the Flash Governor log are compared with the analyser, then all three agree on every window that came within one flash of the limit, and Lowest shows no Governor breach.
3. Given the screen census, when run, then no text is below 20 px at 1080p or 17 px at 1366×768, and five readers at 60 cm from the reference laptop read a sample of every text role without error.
4. Given the DESIGN.md contrast pairs and subtitles over C5_02 snow and the C6_05 July cell, when measured from captures and with a colorimeter at 50% and 100% panel brightness, then text holds at least 4.5:1 and the 85% scrim applies over bright frames.
5. Given all interactable data and input mappings, when linted, then every hold adjusts from 0.3 to 2.0 s and has a toggle, no action needs repeated presses, and C5_04 completes with toggles on and by a player who never releases or presses early.
6. Given a fresh profile, when a story scene plays, then subtitles show with speaker names and story-critical sounds are captioned; given choices in C2_05, C6_01 and C6_05, when left idle for 10 minutes, then they remain and nothing has chosen.
7. Given the DualShock 4 over USB and Bluetooth in Steam and non-Steam builds, and keyboard and mouse with no controller connected in both, when P01 tests T1 to T8 run, then all pass; C5_04 completes on keyboard and mouse; the touchpad alone opens, reads and closes the journal, map and a document; prompts never show the wrong symbol set; the light bar never changes with game state.

**Technical approach.**
- Worst case means the SDR paper-white and HDR peak-brightness settings at maximum and exposure adaptation at its fastest preset value.
- `bt1702_check` converts frames to display luminance from real nits in HDR, applies the 20 cd/m² rule below 160 cd/m² and the saturated-red rule, and slides a 640×360 window.
- Glyph heights come from the Slate font cache at draw time, not from widget properties, so scaling bugs show.
- The light bar is verified by logging every HID output report the input layer sends during a scripted session with combat, injury and choices.

**Budgets and headroom.**
- Budget: certification runs on Test builds and adds nothing to Shipping; census hooks stay under 0.2 ms game thread; laptop time is at most 3 hours per milestone run, outside the nightly window.
- Capacity headroom: the census and lints scale to 2× today's screens, interactables and missions; 10× today's subtitle lines.
- Extension headroom: new missions, DualSense or Xbox controllers, more languages and later analyser revisions are new matrix cells or capture lists.
- Schedule headroom: the high estimate of 10 covers analyser licensing, HDR capture on the laptop, and one re-run after a fix.

**Test plan.**
- Seeded faults: a 4 Hz full-screen flicker, a 16 px label, a timed choice in C6_01, a three-press action; each must fail.
- Captures and analyser reports are archived with build IDs as certification evidence.
- The certification report is re-run whenever fire, lightning, exposure or interface code changes, and at M4.

**Out of scope.**
- The Flash Governor itself (US-REN-06), settings and remapping screens (US-UI-05), the input layer (US-ENG-05), subtitles (US-UI-02).

**Risks and open questions.**
- Question for the owner: the reference laptop's panel is SDR; is HDR offered on the Laptop preset at all? If not, Laptop HDR captures drop.
- Harding FPA is commercial; PEAT's licence terms and HDR support must be confirmed before choosing.
- Note for the producer: C5_04 captures need US-GPL-04 and subtitles need US-UI-02; neither is in this story's map dependencies.
- C2_05, C6_01 and C6_05 are content after M4; at M3 the lint and component test certify, and the missions are re-certified when built.

## US-QA-04: Playtest programme

- **Department:** QA, performance and certification (`qa-performance`)
- **Epic:** EP-11 Quality, performance and certification
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 2 / 3 / 5 engineer-weeks (low / likely / high)
- **Depends on:** US-ANI-05, US-CIN-02
- **Traces to:** INP-02, HRS-06, D-CH-10; CHARACTER_PIPELINE_REQUIREMENTS.md §9 (P01 test T9); STORY_BIBLE.md, First playable slice
- **Missions:** P01, P02, C1_01

**Story.** As a producer, I want a repeatable playtest programme with informed consent and minimal data, so that P01 test T9 and the bible's slice test tell us whether first-time players understand Nell and Amos and want to come back to Mercy, before the later tragedy is built on that attachment.

**Context.** P01 test T9 passes when at least 18 of 20 first-time players finish without instruction in under 6 minutes and can say something specific about how Amos and Nell get on; it is part of M1's exit. INP-02 asks that playtesters find each P01 verb without a prompt after first use. The bible's First playable slice section asks whether players can explain who Nell is, what Amos did, why Mercy matters and what their decision cost someone, and whether they want to return; that test is part of M2's exit and runs in US-GPL-18 on this story's protocol. Nothing exists yet.

**Scope.**
- Protocol documents: screener, informed-consent form carrying the "unofficial fan concept" line, moderator script with no hints, intervention log, debrief questions, a scoring rubric whose model answers the writers approve.
- `UTNWKPlaytestSubsystem`, compiled only into a Playtest configuration: logs session start at first control, the start of the supper handoff (P01 test T7) as "finished", prompts shown per verb, and pauses, to a local file with no network.
- A results store with a field allow-list, and an audit script that fails on any field outside it.
- Rounds: T9 with 20 players on the M1 P01 prototype, at least 5 on keyboard and mouse. The same protocol, consent form and results store serve the M2 slice round, which US-GPL-18 runs.

**Acceptance criteria.**
1. Given the P01 prototype in a packaged build on the reference laptop, warmed for 20 minutes, when 20 first-time players play under the protocol, then at least 18 both finish in under 6 minutes and say something specific about how Amos and Nell get on, scored by two raters with a third resolving disagreements.
2. Given a moderator intervention of any kind, when logged, then that player counts as not finishing without instruction.
3. Given the session logs, when analysed, then the report shows, per P01 verb, how many players used it without a prompt after first use (INP-02).
4. Given any participant, before play, then they have signed a consent form stating what is recorded, why, who sees it, how long it is kept and that they may stop or withdraw without reason; screen, voice and face recording are each separate opt-ins; a participant who declines recording still plays and counts.
5. Given the results store, when audited, then it holds only a participant code, the screener answers the test needs, timings, event logs, scores and anonymised answers; contact details sit with the recruiter and are deleted within 30 days; recordings are deleted after 90 days, or within 7 days of withdrawal.
6. Given the T9 round, when the report is published, then it lists each P01 verb's discovery rate and every moderator intervention, within 5 working days of the last session.

**Technical approach.**
- Participants are adults who have not seen the build, the dialogue draft or the bible; codes like `PT-014` link records.
- Playtest builds are non-Steam, so no account data is touched; the log holds no hardware IDs, user names or addresses.
- The debrief never asks players to rate Amos morally or score a relationship, keeping the no-meter rule in research too.

**Budgets and headroom.**
- Budget: the playtest subsystem stays under 0.1 ms game thread and 20 MB, so the session still meets P01 test T10's frame rate on the Laptop preset.
- Capacity headroom: protocol and store built for 40 players per round (2×) and 10× today's free-text answers.
- Extension headroom: the same kit serves the P02 and C5_04 prototypes, the HRS-06 silhouette test, accessibility sessions and remote sessions.
- Schedule headroom: the high estimate of 5 covers a legal review of the consent form and one re-run if T9 fails.

**Test plan.**
- A dry run with two team members checks timings, logs and the audit script before recruiting.
- The audit script runs after every session; withdrawal deletion is tested with a dummy record.

**Out of scope.**
- Building the P01 prototype and slice content (other departments); fixes that playtests reveal (owning departments).
- The M2 slice playtest of P01, P02 and C1_01 with its pass marks (US-GPL-18, M2, on this story's protocol).

**Risks and open questions.**
- Question for the owner: who may play an unofficial fan concept built in Rockstar's world, invited friends only or the public, and in which jurisdiction, which sets the data-protection law for the consent form?
- Question for the owner and writers: approve the proposed slice thresholds (16 and 14 of 20); the bible sets none.
- Note for the producer: US-ANI-05 and US-CIN-02 are in the map (US-AUD-03 comes in through US-CIN-02); T8 and T9 also need subtitles, so US-UI-02 (M1) is requested. The slice test moved to US-GPL-18.
- Blocking for the M1 exit: the owner's answer on who may play and under which law is needed before the consent form (criteria 4 and 5) can be written, and T9 is part of the M1 exit.

## US-QA-05: Full-campaign regression and release sign-off

- **Department:** QA, performance and certification (`qa-performance`)
- **Epic:** EP-11 Quality, performance and certification
- **Milestone:** M5
- **Priority:** Must
- **Estimate:** 5 / 7 / 11 engineer-weeks (low / likely / high)
- **Depends on:** US-QA-02, US-QA-03, US-QA-04, US-ENG-06, US-GPL-09, US-GPL-10, US-GPL-11, US-GPL-12, US-GPL-13, US-GPL-14, US-GPL-15, US-GPL-16
- **Traces to:** D-CH-14, D-CH-16, D-CH-17, D-CH-18, D-WS-04, D-WS-06, INP-06, INP-08, INP-09; WORLD_STREAMING_ARCHITECTURE.md §7; WORLD_STREAMING_ARCHITECTURE.md, Performance targets; STORY_BIBLE.md, Epilogue The Names We Keep
- **Missions:** all

**Story.** As a QA lead, I want the whole campaign from P01 to E04 played by machines every night and by people on the reference laptop before release, so that no outcome combination, save, patch or long session can stop a player from reaching Mercy in 1910.

**Context.** M5's exit needs every required mission completing in every outcome combination, a new player finishing P01 to E04 without a blocking defect, and a release build that installs, updates and reports crashes. The bible targets 24 to 30 hours. `world-state/test/helpers.js` plays the campaign under three `PROFILES` (generous, middling, careless) that end on `1910_cooperative`, `1910_lease` and `1910_abandoned`; `world-state/fixtures/saves/v1/slice-wages-kept.json` is the first golden save. The 36 required missions hold 52 checkpoints, counting mission starts. This story runs the US-QA-01 to US-QA-04 kits on the finished game.

**Scope.**
- `ATNWKCampaignRunner` in `TNWKTests`: plays each mission by autoplay through the input layer with a profile's choices, travels between missions under cover, and records facts, outcomes and every `Resolve(objectId)` per mission in `campaign_report.json`.
- `campaign-expect.js` (Node, no packages): runs `runCampaign` for each profile and one-choice deviation and writes the expected state after every mission.
- Sweep extension in `sweep-cases.js`: every scripted mission's start, checkpoints and completion across each reachable value of the keys it reads; mission-set lifecycle; all 36 look cams per visible outcome state.
- `save_corpus/`: saves at all 52 checkpoints per profile from every shipped build, kept permanently.
- Soak scenarios `SOAK_FreeRoam8h`, `SOAK_MissionChain8h` (C3_01 to C4_05 on loop) and `SOAK_SaveLoad200`.
- The human playthrough plan, the severity scale, `release_bar.json` and `release_signoff.json`.

**Acceptance criteria.**
1. Given a packaged Test build, when the runner plays P01 to E04 under generous, middling, careless and every one-choice deviation, then every required mission completes, the state after each mission equals `campaign-expect.js`, facts are identical across all runs, and each profile ends on its ending.
2. Given the extended sweep, when run on the release candidate, then every scripted mission shows zero layer or variant mismatches, zero never-in-view violations (D-WS-04), mission sets present only inside their mission, and every look cam within OKLab 0.10 per band.
3. Given each profile, when saved at each of the 52 checkpoints, quit to the front end and reloaded, then journal, layers, variants, clock, weather and wetness match, each valley load is within 15 s, and every save in `save_corpus/` plus the golden save loads in the release candidate and the runner continues it to E04.
4. Given each soak on the reference laptop, plugged in after 15 minutes, when it runs 8 hours, then peak process memory stays under 10 GB with no category above its plan, growth after the first hour stays under 50 MB per hour, p99 frame time in the last hour stays within 33.3 ms, and nothing crashes.
5. Given three human playthroughs on the reference laptop, one by a first-time player under US-QA-04's consent protocol, when played P01 to E04, then each finishes with zero blocking defects, and every required mission is completed at least once on the DualShock 4 and once on keyboard and mouse.
6. Given the release candidate, when US-QA-03's certification reruns, then P02, C4_03 and C5_04 pass in SDR and HDR on Laptop and High; the census and lints pass on every M5 screen; choices in C2_05, C6_01 and C6_05 wait 10 idle minutes; and the DualShock 4 over USB and Bluetooth, Steam and non-Steam, and keyboard and mouse each pass P01 tests T1 to T8 and complete C5_04.
7. Given the defect database at release candidate, when checked against `release_bar.json`, then there are zero S1 defects, at most 10 S2 each with an owner-signed waiver and none in P01, C5_04, C5_05, C6_05 or E04, at most 75 S3, and no `TEMP_` asset is reachable (D-CH-16).
8. Given `release_signoff.json`, when QA signs, then each M5 exit criterion and each criterion above links evidence from a registered reference unit with build ID and content version, and any later change voids it until the 4-hour regression subset passes.

**Technical approach.**
- Severity: S1 blocking (crash, hang, lost progress or save, a contradicted story fact, a photosensitivity failure, a mission unfinishable on one supported input, a meter on screen, Archie in a combat space); S2 major (a budget overrun, a wrong variant, a change in view, a missing subtitle); S3 minor; S4 cosmetic. Crashes stay S1 until fixed.
- Human sessions last at most 2.5 hours, two a day, so a playthrough takes 10 to 12 sessions; defects count from minute zero; each session's first 15 minutes are tagged warm-up and never used as perf evidence.
- Older saves reach each later build through D-WS-06's one-step migrations.

**Budgets and headroom.**
- Budget: hooks compile out of Shipping; runner and soak collectors stay under 0.3 ms game thread and 100 MB in Test builds; soaks warn at 8.5 GB, 85% of the 10 GB limit; logic runs take at most 3 hours of CI agents a night; laptop work runs outside the nightly window.
- Capacity headroom: sized for 104 beats, six profiles, 40,000 sweep cases and 10× today's save corpus.
- Extension headroom: companion arcs, DualSense or Xbox controllers, the floor laptop and a UE6 port become profiles, matrix cells or corpus entries.
- Schedule headroom: the high estimate of 11 covers unstable autoplay in long missions and one full re-certification after a late fix.

**Test plan.**
- Seeded faults: a broken variant condition in C3_03, a save that drops wetness, a 100 MB-per-hour leak, a timed choice in C6_01 and a `TEMP_` mesh; each must fail.
- The 4-hour subset: P01, P02, C1_01, C5_04, C6_05 and E04 under all three profiles.

**Out of scope.**
- Mission fixes (US-GPL-09 to US-GPL-15), installer and patching (US-ENG-06), the Governor and certification tools (US-REN-06, US-QA-03).

**Risks and open questions.**
- Note for the producer: generous plays every companion arc, needing US-GPL-16 (Should, not a dependency); until it lands generous runs without arcs.
- Note for the producer: three playthroughs need about 100 tester hours outside this estimate.
- Question for the owner: approve the S2 and S3 limits; any public release still needs legal advice first.
