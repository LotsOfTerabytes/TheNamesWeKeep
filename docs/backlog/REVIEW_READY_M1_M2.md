# Definition of Ready review: M1 and M2 stories

**Reviewer:** `technical-director` (contracts and budgets; Definition of Ready items 1 to 6 checked as far as a desk review allows; `qa-performance` still signs the acceptance-criteria half of item 5).
**Date:** 10 December 2026. **Status:** review complete; story-text fixes and the budget tables applied the same day (see "Applied" below). Every decision is still a proposal awaiting its owner.
**Scope:** the 28 M1 and 20 M2 stories in the story map of `docs/backlog/README.md` (US-GPL-18, added after this review, was not reviewed).
**Sources:** `docs/backlog/README.md`, `docs/backlog/stories/*.md`, `AGENTS.md`, `CLAUDE.md`, `docs/WORLD_STREAMING_ARCHITECTURE.md` (Performance targets), `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`.

The review below is kept as written on 10 December 2026. The "Applied" section records what was changed afterwards, with the producer's agreement for story-file text; README.md, STATUS.md and the story map were not touched by this agent.

---

## Applied, 10 December 2026

**Already done by the orchestrator before this pass (not redone here):** US-GPL-18 "First slice missions: P01, P02 and C1_01" (decision 1) in the map and `GPL.md`; in the contracts table, `IStoryState` gained `Value(name)`, `PendingAcks` and `Knows(knower, fact)` (8b), the mission runtime API gained `abandonMission` (8f) and lists ai-behaviour for `recordConduct` only (8a, as a consumer row in place of a separate `IConductSink` contract) and world-streaming for `enterZone` from zone volumes (8h, but with world-streaming, not gameplay-missions, owning the volumes), the Atmosphere inputs list ai-behaviour and audio-dialogue (8c), and a new AI behaviour API row exists (8e).

**1. Budget rebalance (decisions 3, 4 and 6), in the stories:**
- Translucency: US-WLD-06 weather 1.2 ms (landing 1.0) everywhere, capped at 0.5 ms (landing 0.42) under a Fire System lock; US-GPL-04 fire 2.5 ms (landing 2.1) under the C5_04 lock only. The line now fits: 3.0 ms in both cases.
- Shadows: US-GPL-04's separate 2.0 ms shadow claim is withdrawn; fire's shadowed keys take slots from US-REN-02's pool of four inside its 1.4 ms (US-REN-02 budget, US-GPL-04 budget and AC 7). Shadows stay at 4.25 ms.
- Effects memory: weather 24 MB (landing 20.4), fire 60 MB (landing 51; US-GPL-04 AC 7 now checks it), ambient 16 MB. The line fits at 100 MB.
- Animation memory: US-ANI-01 24 MB (plus 16 MB in physics), US-ANI-03 110, US-ANI-06 32, US-ANI-08 40, US-CIN-01 120 (two 51 MB sets landing at 102; US-CIN-03's caches inside), US-GPL-02 40, US-HOR-01 64, US-AI-04 24. 454 MB allocated, 46 MB unallocated, every story landing at 85%.
- AI game thread: residents (US-AI-01) or combat (US-AI-02) 2.0 ms each, landing 1.7, never both at full; companions (US-AI-03) 0.5, landing 0.4; wildlife (US-AI-04) 0.35, landing 0.29, and 0.15 in a fight with animals within 150 m of combat at their far tier; reserve 0.15. A valley fight lands at 2.25 ms and the supper at 2.39 ms, both under 2.55. US-AI-01 AC 3 and US-AI-02 AC 7 now state both the share and the department figure.
- US-AI-04: game thread landing 0.29 ms, GPU 0.38 ms in the base pass (AC 1 updated), memory split 24 MB animation, 30 MB geometry, 6 MB gameplay tables.
- Also: US-HOR-01 (named lines, 64 MB), US-HOR-03 (game thread 0.8 and workers 1.2 split, GPU in the base pass, 40 MB of geometry), US-ANI-07 (human skinning only; 1.2 ms supper, 0.45 ms gallop), US-REN-04 (0.35 ms allocated, landing 0.3), US-UI-01 (1.0 ms HUD and subtitles, landing 0.8; 150 MB interface share), US-UI-03 (100 MB paper share), US-WLD-02 and US-WLD-04 (the 700 MB resident-layer cap), US-WLD-03 (cover swaps targeted at 1.24 s), US-WLD-01 (environment base-pass and draw-call shares), and US-ENG-05, US-REN-01, US-AUD-01, US-HOR-02, US-CIN-01, US-CIN-03 and US-GPL-01 now cite the CPU table.

**2. WORLD_STREAMING_ARCHITECTURE.md, Performance targets** (budget tables only; rebuilt with `node tools/render-world.js`):
- New "CPU allocation on the reference laptop": game thread by department, the worker-thread line (10 ms), off-frame threads, render and RHI thread lines with engine-platform as owner, draw calls by owner, and the base pass by scenario (gallop, supper, C5_02 convoy) with world-streaming owning the 3.0 ms environment share. The proposed AI 3.0, audio 1.0 and horses 1.0 (in a 1.3 ms horses line) are confirmed as proposals; cinematics is 1.8 ms (US-CIN-01's 1.5 plus US-CIN-02's 0.3), gameplay 2.0, engine and unowned work 4.0. All twelve shares at once total 19.35 ms, so every golden path lands under 17 ms.
- New "Shared-line splits on the reference laptop": translucency, shadows, post, effects memory, animation memory, geometry, the resident-layer cap, physics and navigation, and the gameplay, script and interface line (decision 5, with interactable data's 10 MB and AI's 14 MB added).
- Load times: a proposed "Checkpoint restart behind a fade: 3 s" row and the measuring points of decision 10.
- All marked "Proposed by technical-director, 10 December 2026; awaiting the owner."

**3. "Ready with fixes" text changes applied** to US-ENG-05, US-NAR-02 (question answered), US-NAR-03, US-NAR-04, US-NAR-05, US-WLD-02 (AC 4 replaced; the dedicated-server check is a non-gating nightly test), US-WLD-03, US-WLD-04, US-REN-02 (`LP_SpeakerFill` added), US-REN-04, US-ANI-01, US-ANI-03, US-ANI-05, US-ANI-07, US-ANI-08, US-GPL-01, US-GPL-02, US-GPL-07, US-GPL-08 (AC 7 at 12.75 s; `abandonMission`; zone arrivals through world-streaming's volumes, matching the contract), US-AUD-01 to US-AUD-05, US-CIN-01, US-UI-01, US-UI-03, US-UI-04, US-UI-05 (AC 1; the camera-settings request from US-GPL-07 as a review note), US-TLS-01, US-HOR-01, US-HOR-03, US-AI-01, US-AI-03 and US-AI-04. Stale risk notes that the 10 December map and contract updates resolved are marked "Resolved".

**4. Criteria moved to their own milestone:**
- US-WLD-06: AC 6 and AC 7 (snow accumulation, melt, ruts) moved to "Out of scope" for a new M2 snow story; a new AC 6 tests the Fire System lock cap in M1; re-estimated 4 / 6 / 9.
- US-QA-04: AC 6 (slice test) replaced with the T9 report criterion; the slice round is US-GPL-18's.
- US-REN-05: AC 1, 3, 4 and 7 now cover every built cam (P01 and C4_04 in M1); the other 34 pass in the stories that build their maps.
- US-QA-02: AC 8 runs on the current catalogue plus US-TLS-01's 10× synthetic set; the clean full sweep is M4's exit, run with its tools.
- US-GPL-03: AC 5 and AC 6 run on the grey-box `TM_C5_02_Convoy`; US-GPL-13 integrates C5_02 in M5.

**5. Render:** `node tools/render-backlog.js` reports "76 stories in 13 departments; 474 engineer-weeks likely (328 to 694); words per story 925 to 1740" and wrote `docs/BACKLOG.html` and `docs/BACKLOG.csv`. `docs/MISSION_BUILD_SHEETS.md` was not regenerated (outside this pass's scope); run `node tools/build-mission-sheets.js`.

## What remains

**For the producer (story map, README.md):**
- Add the new M2 world-streaming snow story split from US-WLD-06 (snow accumulation, melt, deformation, the C5_02 ruts test; proposed 2 / 3 / 5), depending on US-WLD-06 and US-WLD-05; make US-HOR-03 depend on it and on US-ENG-05 (decision 14). Until then snow accumulation has no owner and US-HOR-03's AC 2 and AC 7 cannot be signed.
- Start dependencies requested: US-NAR-03 (add US-UI-04), US-NAR-05 (add US-NAR-03), US-UI-04 (add US-NAR-01), US-AUD-01 and US-AUD-02 (add US-NAR-01), US-AUD-03 (add US-ANI-02), US-AUD-04 (add US-ANI-05, US-ANI-07), US-HOR-01 (add US-ENG-05, US-NAR-03), US-UI-05 (add US-NAR-02), US-QA-04 (add US-UI-02).
- Decide decision 7 (integration dependencies: US-AUD-01 on US-REN-01 and US-ANI-02, US-AUD-03 on US-ANI-03 and US-ANI-05, US-AI-03 on US-AI-02); the story text already describes them that way.
- Name the owner of `LO_Memory1891`'s final values in M3 (US-REN-04's open question); decisions 12, 13 and 15 (P01 gaps in M1, single-player authority, milestone capacity).
- Contract items still open: `OnAckRaised(ackId)` on `IStoryState` (8d), engine-platform as a consumer of interactable data for rumble (8g), `LP_SpeakerFill` through the Scene API (8i), and `FundEntries()` once narrative-systems adds it to Node. The `enterZone` row now gives zone volumes to world-streaming, unlike proposal 8h; the stories follow the table, and gameplay-missions should confirm it no longer calls `enterZone` itself.

**For the owner:** decisions 2 to 6, 9, 10 and 11 (the CPU table, shared-line splits and load-time definitions are proposals in the architecture doc); who may playtest and under which data-protection law (blocks US-QA-04's consent form and the M1 exit); real horse capture or hand-keyed (CAP-05, before US-HOR-01 starts); `failure.restartFrom` or the latest checkpoint (blocks US-GPL-01 AC 1 and AC 3 and US-GPL-18); fast travel (before US-GPL-08 starts); the store (US-ENG-05 AC 2); the C5_02 convoy length (US-HOR-03).

**For the writers:** the Haddons at C2_03 and who refuses the meal (US-AI-01); whether Bea answers a killing in C1_01 (US-GPL-02, needed for the M2 slice); the slice thresholds (US-QA-04, US-GPL-18); horse names, coats and tack and Rosa's wagons (US-HOR-01, US-HOR-03); the wildlife species list (US-AI-04); the fund-book handover (US-UI-03); Markdown or Fountain (US-AUD-02); the C2_03 singer (US-AUD-05).

**For departments:** world-streaming corrects the fund jar's "material parameter" wording in WORLD_STREAMING_ARCHITECTURE.md §2 (US-WLD-04); narrative-systems adds `FundEntries()` to Node (US-UI-03) and confirms the weather entity names (US-WLD-06); ui-ux accepts or declines the camera settings requested by US-GPL-07; gameplay-missions confirms US-GPL-18's 3 s restart and 6 MB script share against the new tables (not reviewed here).

**Not yet re-reviewed:** US-GPL-18 against the Definition of Ready, and US-HOR-03 and US-AI-02, which were "Not ready"; US-AI-02's contract gap is closed, US-HOR-03 waits on the snow story.

---

## Summary

| Milestone | Stories | Ready | Ready with fixes | Not ready |
|---|---|---|---|---|
| M1 | 28 | 6 | 20 | 2 (US-WLD-06, US-QA-04) |
| M2 | 20 | 3 | 15 | 2 (US-HOR-03, US-AI-02) |
| **Total** | **48** | **9** | **35** | **4** |

Ready: US-NAR-02, US-REN-01, US-ANI-02, US-ANI-04, US-CIN-02, US-UI-02, US-WLD-05, US-HOR-02, US-AUD-05. Most of the 35 "Ready with fixes" need only text edits, stale notes closed, or a dependency added by the producer.

Mechanical checks passed for all 48: ID, title, milestone and dependencies in each story file match the story map; every dependency is in the same or an earlier milestone; every likely estimate is 8 engineer-weeks or under; every story has 6 to 8 acceptance criteria and the four headroom bullets.

**Top problems**

1. **The M2 exit cannot be met as the backlog stands.** M2 requires "P01, P02 and C1_01 playable end to end; the bible's slice test passes", but no story builds those three missions as finished content (US-GPL-01 makes grey-box scripts, US-GPL-09 starts at C1_02), and P02's 1891 memory depends on M3 work: the Fire System's seeded playback (US-GPL-04), `LO_Memory1891`'s final values (no owner, per US-REN-04) and the memory camera rule (US-CIN-03). See proposed decision 1.
2. **Shared budget lines are over-allocated where stories meet.** Translucency: US-WLD-06 takes 1.2 ms and US-GPL-04 takes 2.5 ms of a 3.0 ms line. Effects memory: 24 MB plus 85 MB against 100 MB. Shadows: US-REN-03's 2.85 ms plus US-REN-02's 1.4 ms plus US-GPL-04's 2.0 ms against 5.0 ms. Animation memory: 478 MB of 500 MB allocated by M2, 538 MB with US-AI-04 and 578 MB at M3. AI game thread: US-AI-02 lands at 2.55 ms, and with US-AI-03's 0.5 ms and US-AI-04's 0.35 ms on top, a valley fight needs 3.4 ms of the 3.0 ms allocation. All of these collide in C5_04 or in combat. See decisions 3 to 6.
3. **The CPU has no allocation table.** Stories propose game-thread shares (AI 3.0 ms, audio 1.0 ms, cinematics 1.5 ms, horses 1.0 ms) that nobody has confirmed. There is no worker-thread line, even though the 28 W shared power means worker time costs GPU clock. No story allocates the render thread, the RHI thread or the 2,500 draw calls. At the gallop, systems claim 4.7 ms of the 7.0 ms base pass, leaving about 2.3 ms for terrain, rocks, HLOD and buildings, and nobody owns that share. See decision 2.
4. **Five stories have acceptance criteria that belong to a later milestone, so they cannot be signed done in their own.** US-WLD-06 (M1) carries the M2 snow criteria and sits at the split limit. US-QA-04 (M1) carries the M2 slice test. US-REN-05 (M1) expects 36 look cams when two maps exist. US-QA-02 (M1) expects the full M4 content. US-GPL-03 (M2) defers its C5_02 integration to M4.
5. **Contract gaps.**
   - ai-behaviour writes conduct (`recordConduct`, US-AI-02) without being a consumer of the mission runtime API.
   - `IStoryState` lacks `Value`, `PendingAcks` and `Knows`, which exist in `world-state/src/world.js` and which US-HOR-03, US-UI-03 and US-AI-01 need.
   - ai-behaviour and audio-dialogue read the game clock and weather but are not consumers of the Atmosphere inputs.
   - No AI behaviour API exists (combat spaces, the essential set, encounter roles).
   - Two owners are proposed for the zone volumes that call `enterZone`.
   - `abandonMission` now appears in `world.js` but not in the contract.
   - Nine dependencies the departments asked for are still missing from the map. Adding them literally would push the M1 critical path from 36 to about 48 likely weeks. See decisions 7 and 8.

**Owner answers that block a start or a milestone exit:**
- US-QA-04: who may playtest, and under which jurisdiction's data-protection law. The consent form needs this, and P01 test T9 is part of the M1 exit.
- US-HOR-01: real horse capture or hand-keyed animation (CAP-05).
- US-GPL-01 and US-NAR-04: whether a restart uses `failure.restartFrom` or the latest checkpoint reached, which differs in P01, P02 and C4_03, two of them slice missions.
- US-GPL-08: fast travel.

**Schedule.** M1 sums to 115 / 168 / 247 engineer-weeks (low / likely / high), a schedule risk of 79 weeks. M2 sums to 89 / 130 / 188, a risk of 58. Within each milestone, the longest chain of dependencies is:
- M1: US-AUD-01 > US-AUD-02 > US-AUD-03 > US-CIN-01 > US-CIN-02 > US-QA-04, 36 weeks likely and 53 high.
- M2: US-HOR-01 > US-HOR-02 > US-AUD-04 > US-GPL-08, 28 weeks likely and 41 high.

The 20% unallocated rule cannot be checked because no milestone states team capacity (decision 15).

---

## Budget roll-up per scenario

Allocations and landings are as the stories state them. Where a story gives only a ceiling, it is treated as its landing, and a share it calls "proposed" is counted as proposed. Lines are those of WORLD_STREAMING_ARCHITECTURE.md, Performance targets.

### Scenario A: M1 yard supper (P01, shim to supper handoff, seven residents, four live conversations, C4_04 rain state for weather)

**GPU, Laptop preset, 33.3 ms**

| Line | Budget | Claims (allocation / landing) | Landing total | Verdict |
|---|---|---|---|---|
| Depth and base pass | 7.0 | US-ANI-07 skinning 1.2 / 1.02 (M2; M1 runs untiered); US-WLD-05 foliage 2.0 / 1.7 (M2; `S_Leaf` in M1); US-GPL-07 dithered camera fades 0.18 / 0.15 | 2.87 | OK, but 3.6 ms of environment geometry has no owner |
| Shadows | 5.0 | US-REN-03 cascades 2.85; US-REN-02 four shadowed lamps 1.4 | 4.25 (85%) | OK |
| GI and AO | 5.0 | US-REN-03 4.25 | 4.25 (85%) | OK |
| Sky, clouds, fog | 2.5 | US-REN-01 2.1, which includes US-REN-02's 0.3 ms of sky-light slices | 2.1 (84%) | OK |
| Translucency, Niagara, fire, precipitation | 3.0 | US-WLD-06 rain 1.2 / 1.0 | 1.0 | OK in M1; conflicts at C5_04 (see below) |
| Local lights, unshadowed | 1.5 | US-REN-02 1.27 | 1.27 (85%) | OK |
| Post, Flash Governor, XeSS | 4.0 | US-ENG-03 XeSS 1.7; US-REN-04 0.3; US-REN-06 0.085 (M3) | 2.09 | OK; engine post has no stated share |
| Interface | 0.5 | US-UI-01 0.30; US-UI-02 0.10 | 0.40 (80%) | OK |
| Headroom | 4.8 | Test-build collectors: US-QA-01 0.2, US-ENG-04 0.1 | — | Say whether collectors are measured inside the frame (decision 2) |

**Game thread, 20 ms (85% landing line 17 ms)**

| Item | Allocation / landing |
|---|---|
| Engine floor, empty packaged map (US-ENG-01) | 2.0 |
| Pacer, input (US-ENG-03 0.1, US-ENG-05 0.15 / 0.12) | 0.25 |
| Story reads (US-NAR-01, US-NAR-02) | 0.03 |
| Streaming average, never-in-view tracker, weather (US-WLD-01 1.5 with a 3.0 peak, US-WLD-03 0.15, US-WLD-06 0.1) | 1.75 |
| Atmosphere director, clock (US-REN-01 0.2, US-REN-02 0.05) | 0.25 |
| Interactables, locomotion and IK (US-ANI-02 0.2 / 0.17, US-ANI-03 0.5 / 0.42) | 0.7 |
| Player controller and camera (US-GPL-07 0.3 / 0.25) | 0.3 |
| Audio (US-AUD-01 0.45 / 0.38, US-AUD-03 0.25 / 0.2) | 0.7 |
| Scenes and handoff blend (US-CIN-01 1.5 / 1.25, US-CIN-02 0.3 / 0.25) | 1.8 |
| HUD, subtitles, cover idle (US-UI-01 0.5, US-UI-02 0.3, US-UI-04 0.05) | 0.85 |
| **M1 total** | **8.63 allocated (43%)**; Test builds add 0.4 (US-QA-01, US-QA-04) |
| M2 additions at the same supper: AI 3.0 / 2.55 (US-AI-01), US-AUD-04 0.3 / 0.255, US-ANI-08 0.3 / 0.25 | **12.23 allocated (61%)** |

The total is OK on paper. However, the engine floor was measured on an empty map, so per-actor ticks, character movement, physics synchronisation and garbage collection for nine characters are unowned. Worker threads: US-ANI-03 2.0 and US-ANI-04 2.0 in M1, then US-ANI-07 cloth 1.5 and faces 1.0 and US-ANI-08 0.5 in M2, for 7.0 ms summed with no line to check it against.

**Memory**: see the shared table below; the supper is not the memory worst case.

### Scenario B: M2 golden gallop (Mercy over the pass to the mail-stop road, Amos and Rosa mounted, riding conversation, wildlife, seasonal foliage, P02 mission running)

**GPU, Laptop preset, 33.3 ms**

| Line | Budget | Claims | Landing total | Verdict |
|---|---|---|---|---|
| Depth and base pass | 7.0 | US-WLD-05 foliage 2.0 / 1.7; US-ANI-07 skinning 1.2 / 1.02; US-HOR-01 0.9 / 0.77 (no line named); US-AI-04 0.45 / 0.4 (no line named); US-GPL-07 fades 0.18 / 0.15 | 4.04 (4.73 allocated) | **Warn.** About 2.3 ms remain for terrain, rocks, HLOD and buildings at 15 m/s, and nobody owns that share. It is unclear whether US-ANI-07's skinning includes horses |
| Shadows | 5.0 | US-REN-03 cascades 2.85 (daylight, no lamps) | 2.85 | OK |
| GI and AO | 5.0 | US-REN-03 4.25 | 4.25 | OK |
| Sky | 2.5 | US-REN-01 2.1 | 2.1 | OK |
| Translucency | 3.0 | US-WLD-06 up to 1.0; horse dust (`DustAmount`) has no owner | 1.0 | OK; dust unowned |
| Local lights | 1.5 | US-REN-02 (few by day) | ≤1.27 | OK |
| Post | 4.0 | as Scenario A | 2.09 | OK |
| Interface | 0.5 | US-UI-01, US-UI-02 | 0.40 | OK |

**Game thread, 20 ms**

| Item | Allocation |
|---|---|
| Engine floor, pacer, input | 2.25 |
| Story reads | 0.03 |
| Streaming 1.5 (peak 3.0), tracker 0.15, season 0.05, weather 0.1 | 1.8 |
| Atmosphere and clock | 0.25 |
| Interactables and locomotion | 0.7 |
| Horses: US-HOR-01 1.0 (two ridden horses), US-HOR-02 0.3 | 1.3 |
| AI 3.0 (US-AI-03 Rosa 0.5 share, US-AI-04 0.35 share, US-AI-01 residents out of range) | 3.0 |
| Gameplay: US-GPL-01 0.6, US-GPL-07 0.3, US-GPL-08 0.12 | 1.02 |
| Audio 1.0 (US-AUD-01 0.45 including US-AUD-05's 0.1, US-AUD-03 0.25, US-AUD-04 0.30) | 1.0 |
| HUD, subtitles, cover | 0.85 |
| **Total** | **12.2 allocated (61%); 13.7 at the streaming peak (69%)** |

The total is OK on paper, but none of the department shares has been confirmed. Worker threads: US-ANI-03 2.0, US-ANI-07 2.5 and US-HOR-01 1.5, plus US-ANI-04 2.0 on a throw, for 6.0 to 8.0 ms summed with no line.

### Memory, worst of both scenarios (process 10 GB; QA soak warns at 8.5 GB)

| Line | Plan | Claims (M1 and M2 unless marked) | Allocated | Verdict |
|---|---|---|---|---|
| Texture pool | 1.5 GB | US-HOR-01 96 MB; US-WLD-06 snow 64 MB | 160 MB | OK |
| Geometry | 0.8 GB | US-HOR-03 40 MB of wagon meshes (no line named) | 40 MB | Name the line |
| Render targets | 0.5 GB | US-REN-04 LUTs 2 MB | 2 MB | OK |
| Shadow maps | 0.2 GB | US-REN-03 0.17 | 85% | OK |
| GI data | 0.4 GB | US-REN-03 0.34 | 85% | OK |
| Particles and effects | 0.1 GB | US-WLD-06 24 MB; US-GPL-04 85 MB (M3) | **109 MB at C5_04** | **Over** (snow and fire are both resident in C5_04) |
| World, actors, layers | 1.5 GB | US-WLD-01 1.275 landing, holding every span layer (each up to 127.5 MB), the season layer 127.5, two mission sets 255, prefetch 120 and variants 20 | 1.275 | **Warn.** At C4_04, five layers in span at the per-layer cap plus sets and prefetch total about 1.03 GB before the base tier. Nothing caps the sum (decision 9) |
| Animation | 0.5 GB | US-ANI-01 up to 40 (split with physics); US-ANI-03 120; US-ANI-08 40; US-CIN-01 150; US-GPL-02 48; US-HOR-01 80; US-AI-04 up to 60 (meshes, animation and tables); US-ANI-06 40 (M3) | **478 MB in M2 without US-AI-04 (96%), up to 538 with it, 578 at M3** | **Over** (decision 4) |
| Audio | 0.5 GB | US-AUD-01 0.425, including US-AUD-02, US-AUD-04 and US-AUD-05 | 85% | OK |
| Physics and navigation | 0.4 GB | US-ANI-04 40; US-AI-01 navigation 120; US-ANI-01 share | ≤0.2 GB | OK |
| Gameplay, script, interface | 0.6 GB | Interface 150 (proposed by US-UI-01); paper 100 (US-UI-03; inside or outside the interface share is unstated); US-GPL-01 60, US-GPL-03 18, US-GPL-07 8, US-GPL-08 14; narrative 9 (plus 8 in Development only); US-TLS-01 4; US-ENG-05 8; US-AI-02 and US-AI-03 8 | 379 MB in M2 (63%); 459 MB at M4 (77%) | OK, once the paper share is placed (decision 5) |
| Streaming and I/O | 0.5 GB | US-WLD-01 0.425 | 85% | OK |
| Engine and code | 1.2 GB | US-ENG-01 1.02, including US-ENG-03 64 MB and US-ENG-06 16 MB | 85% | OK |

### Load and cover times

| Event | Line | Claims | Verdict |
|---|---|---|---|
| Cold boot to playable | 35 s | US-ENG-03 29.7 s; US-UI-05 title interactive in 15 s; US-TLS-01 0.1 s; US-ENG-06 0.4 s | OK; define "playable" (title menu, or in the world after Continue) |
| Load a save in the valley | 15 s | US-NAR-03 12.75 s; US-GPL-08 AC 7 and US-NAR-05 AC 2 say "within 15 s" | **Fix**: those two criteria sit at 100% of the line |
| Swap behind a cover | 1.5 s | US-WLD-03 1.275 s plus US-UI-04's one-frame reveal (33 ms) = 1.308 s | **Warn: 87%**; the measuring points are undefined (decision 10) |
| Chapter-card season change | 8 s | US-WLD-05 6.8 s | OK |
| Checkpoint restart | none | US-GPL-01 and US-GPL-08 3 s; US-NAR-04 2 ms of world-state work | No line exists (decision 10) |

### Shared-line conflicts outside the two scenarios (M3 stories against M1 and M2 allocations)

- **Translucency at C5_04**:
  - US-WLD-06: "at most 1.2 ms of the 3.0 ms translucency line … so fire keeps 1.8 ms".
  - US-GPL-04: "2.5 ms of the 3.0 ms translucency line allocated to fire and smoke (light snow keeps 0.5 ms)".
  - Together they claim 3.7 ms of 3.0. Decision 3.
- **Shadows at C5_04**: US-REN-02's 1.4 ms plus US-REN-03's 2.85 ms already land at 85% of 5.0 ms, and US-GPL-04 adds 2.0 ms. Decision 3.
- **AI in a valley fight**: US-AI-02 lands at 2.55 ms with 16 agents. US-AI-03 (0.5 ms share) and US-AI-04 (0.35 ms share) run alongside it. Decision 6.

## M1 stories

Each entry gives a verdict, exact fixes (quoted text followed by its replacement) and blocking questions with who answers them. "Stale" marks a risk note the 10 December map or contract update already resolved; close it so the next reader isn't misled. The department makes story-text fixes in its own file; the producer makes map fixes.

### US-ENG-05 Input platform layer: Ready with fixes
- AC 2: "Given a Steam build with Steam Input on, when" → "Given a Steam build with Steam Input on (a Steamworks test app until the owner decides the store), when".
- Budget: the 0.15 ms game-thread allocation is confirmed in decision 2.
- Blocking: none for the start. Owner: Steam, another store or both (this sets AC 2 and the primary INP-06 path); DualSense and Xbox support.
- Note: 1,612 words against the 1,100 target; trim when convenient.

### US-NAR-02 World-state core in C++: Ready
- Answer to its question for the technical director: per-zone frozen views are acceptable under the parity rule. Parity is judged on answers and digests (D-WS-03), not memory layout, and the 4 MB ceiling in AC 7 still binds.
- Sequencing: AC 6 runs the tests of US-WLD-02, US-WLD-04, US-REN-01 and US-CIN-01, so sign it off late in M1.

### US-NAR-03 Save system format 1: Ready with fixes
- Map (producer): add US-UI-04 to "Depends on". Both are M1, and US-UI-04 depends only on US-ENG-01.
- AC 4: "and the horse's coat, markings and tack are unchanged." → "and a test horse contributor's coat, markings and tack are unchanged; US-HOR-01 AC 1 proves real horses in M2."
- Risks: "and criterion 4 is signed off when US-WLD-06 lands." → "and criterion 4 is signed off with test contributors; US-WLD-06 AC 2 proves the real weather contributor." US-WLD-06 depends on this story, so the current wording creates an acceptance loop.
- Blocking: none. Owner (non-blocking): cloud saves; 12 manual slots.

### US-WLD-02 World State Director and span layers: Ready with fixes
- AC 4 (the dedicated-server session) sets M1 exit work for an extension the game does not ship. Move it to the test plan as a nightly check that does not gate, and replace it with: "4. Given a layer-state write from any object other than the Director in a Development build, when it runs, then an `ensure` fires naming the caller, and the layer state is unchanged." (decision 13).
- Note: 1,655 words.

### US-WLD-03 Change policy and never-in-view: Ready with fixes
- Budget: "cover swaps targeted at 1.275 s, 85% of 1.5 s" → "cover swaps targeted at 1.24 s, so that with US-UI-04's one-frame reveal the cover lands at or under 1.275 s, 85% of 1.5 s".
- AC 1: "the cover releases within 1.5 s every time." → "the cover releases within 1.5 s every time, measured from the first fully opaque presented frame to the first reveal frame (decision 10)."
- Blocking: none. Writers (non-blocking): whether C6_04's "months pass" cards need layer changes.

### US-WLD-04 State variants and mission sets: Ready with fixes
- Risks (stale): "Open question for the technical director: something must append `ZoneEntered` …" → "Resolved 10 December 2026: `enterZone` is in the mission runtime API. Gameplay-missions owns the zone volumes and this department lints the 60 m rule (proposed decision 8h)."
- Risks: answer the producer question: `objects.json` decides which variant shows (CLAUDE.md), so the jar is three meshes. World-streaming, as owner of WORLD_STREAMING_ARCHITECTURE.md, corrects its "material parameter" wording and rebuilds the page.
- Budget: "with at most two sets resident." → "with at most two sets resident, inside US-WLD-01's 1.275 GB world line and the resident-layer cap of decision 9."

### US-WLD-06 Weather Controller and surface accumulation: Not ready
- AC 6 and AC 7 begin "In M2:", so this M1 story cannot be signed done in M1. It also sits at the split limit (5 / 8 / 12). Split it (producer): move AC 6 and AC 7, together with snow accumulation, melt and deformation, into a new M2 world-streaming story (ID from the producer) that depends on US-WLD-06 and US-WLD-05. Re-estimate the rain-and-wetness half, roughly 4 / 6 / 9. US-HOR-03 then depends on the new story.
- Budget: "so fire keeps 1.8 ms for C5_04" → "and under any lock with an active Fire System zone (C5_04) weather is capped at 0.5 ms, landing at or under 0.42 ms, so fire keeps 2.5 ms (decision 3)".
- Blocking: narrative-systems confirms the names of the physical-snapshot entities before AC 2. Owner (non-blocking, default in place): architecture open question 3.

### US-REN-01 Atmosphere Director and MPC_World: Ready
- The 0.2 ms game-thread share is confirmed (decision 2). Its contract gains ai-behaviour and audio-dialogue as read-only consumers of the clock and weather (decision 8c); the story text does not change.

### US-REN-02 Solar model, light units, lamps: Ready with fixes
- Budget: append "Fire System `LP_FireSource` shadow casters take slots from the same pool of four on the Laptop preset and are costed inside this 1.4 ms shadowed share (decision 3)."
- Scope: add `LP_SpeakerFill`, an unshadowed preset requested through the Scene API and set only by this department, inside the 1.27 ms unshadowed line (decision 8i; it answers US-CIN-01's risk).
- Risks: "Open question for the owner (architecture open question 2): is the 48-minute day right for suppers at the table?" → "Answered: the owner fixed 48 real minutes per game day (CLAUDE.md item 5); missions lock or script the clock, as P01 does."
- Blocking: none. Engine-platform: the Lowest light cap of 24.

### US-REN-04 Grading stack and override registry: Ready with fixes
- Budget: "tone mapping and LUT at or under 0.3 ms of the 4.0 ms post line (a share proposed here; …)" → "tone mapping and LUT allocated 0.35 ms of the 4.0 ms post line, landing at or under 0.3 ms (…)". The current line states no 85% landing.
- Out of scope: "Final `LO_Memory1891` values and the 1891 memory set (M3, with the memory map)" → "Interim `LO_Memory1891` values approved by art direction for the M2 slice; final values and the 1891 memory set in M3 (owner per decision 1)".
- Blocking: the producer names the owner of the memory's tuning (decision 1).

### US-REN-05 Look-cam conformance: Ready with fixes
- AC 1: "then it captures all 36 look cams at 1920 × 1080" → "then it captures every look cam whose map exists (P01 and C4_04 in M1) at 1920 × 1080, marks the rest not built,".
- AC 4: "a crash, black frame or missing cam turns the nightly red." → "a crash, a black frame or a missing cam in a map that exists turns the nightly red."
- Blocking: none. Art direction: the key-band reading.

### US-ANI-01 Shared skeletons and grip poses: Ready with fixes
- Budget: "85% of a 40 MB share proposed inside the 0.5 GB animation and 0.4 GB physics lines" → "85% of a 40 MB share: 24 MB in the 0.5 GB animation line and 16 MB in the 0.4 GB physics line (decision 4)".
- Risks: CAP-02 already gives the 34 in doorway; art confirms only the 38 in table top.

### US-ANI-02 Interactable data model: Ready
- Its contract note is taken up in decision 8g (engine-platform added as a consumer of the interactable data contract, for rumble). The story text does not change.

### US-ANI-03 Locomotion, motion warping and hand IK: Ready with fixes
- Budget: "databases within 120 MB of the 0.5 GB animation line." → "databases at most 93.5 MB, 85% of a 110 MB share of the 0.5 GB animation line (decision 4)."
- Blocking: none for the start (`TEMP_` motion). Owner: the P01 capture stage and date before final tuning.

### US-ANI-04 Active-ragdoll balance layer: Ready
- The 2.0 ms of physics and worker time waits on the worker-thread line in decision 2. The six-slot rule is consistent with US-ANI-05, US-GPL-02, US-AI-02 and US-CIN-03.

### US-ANI-05 Paired carry, doorway fit, constraints: Ready with fixes
- Risks (stale): "Open question for the producer: the rest of INT-09 (envelopes, type, the gun on Dane's table, the cup) has no story owner yet." → "Resolved 10 December 2026: US-ANI-08 (M2) owns the rest of INT-09."

### US-GPL-07 Player character controller and camera: Ready with fixes
- Risks (stale): "Open question for technical-director: a player pawn and camera contract …" → "Resolved 10 December 2026: the player pawn and camera contract is in the contracts table."
- Risks: send the request for US-UI-05 to add FOV, distance, invert X and auto-recentre to ui-ux as a review note. This story stays as written.

### US-AUD-01 Audio engine and soundscape: Ready with fixes
- Map (producer): add US-NAR-01 (M0). Treat US-REN-01 and US-ANI-02 as integration dependencies under decision 7; adding them as start dependencies would push the M1 critical path to about 48 likely weeks.
- Risks: "the producer is asked about US-NAR-01, US-REN-01 and US-ANI-02." → "US-NAR-01 is in the map; US-REN-01 and US-ANI-02 are integration dependencies (decision 7), so AC 4 and AC 5 are signed after both land."
- Contract: audio-dialogue becomes a consumer of the Atmosphere inputs (decision 8c).
- Blocking: owner, Wwise licence terms by the end of the week-one spike (D-CH-06 stays Proposed until then). Writers: the badly closing door (New detail).

### US-AUD-02 Line database and import: Ready with fixes
- Map (producer): add US-NAR-01 (M0); the critical path does not change.
- Risks: "the producer is asked about adding US-NAR-01." → "US-NAR-01 is in the map."
- Blocking: none. Writers: Markdown or Fountain (default: import the draft's Markdown now and add a Fountain importer if chosen). Owner: which languages ship.

### US-AUD-03 Conversation director: Ready with fixes
- Map (producer): add US-ANI-02 (M1; it finishes by week 12, before US-AUD-02, so the path does not change). Treat US-ANI-03 and US-ANI-05 as integration dependencies (decision 7).
- AC 1: "Given P01 test T5 in a packaged build on the reference laptop," → "Given P01 test T5 in a packaged build on the reference laptop, driven by US-ANI-02 interactable events until US-ANI-05's carry lands, with final sign-off on the P01 prototype,".
- Risks: replace "none is a map dependency, and the producer is asked to add them." with "US-ANI-02 is in the map; US-ANI-03 and US-ANI-05 are integration dependencies (decision 7)."

### US-CIN-01 Real-time story scenes: Ready with fixes
- Budget: "at most two scene sets resident, 64 MB of animation and face data each, 128 MB in all, 85% of a proposed 150 MB share" → "at most two scene sets resident, 51 MB of animation and face data each, 102 MB in all, 85% of a 120 MB share (decision 4)".
- Risks (stale): "Note for the producer: this story also uses US-UI-04, US-WLD-03 and US-REN-01 …" → "Resolved 10 December 2026: added to the map."
- Risks: speaker fill: "ask `rendering-lighting` for a speaker fill inside the Atmosphere Director" → "use `LP_SpeakerFill` from the lamp library through the Scene API (decision 8i)".

### US-CIN-02 Seamless handoffs: Ready
- Owner (non-blocking): E04, if the player leaves the table before the credits end.

### US-UI-01 Prompts and device symbols: Ready with fixes
- Budget: "inside a proposed 150 MB interface share of the 0.6 GB "Gameplay, script and interface" line (the split goes to `technical-director`)" → "inside the 150 MB interface share of the 0.6 GB gameplay, script and interface line (decision 5); paper screens have a separate 100 MB share".
- Budget: add "HUD and subtitles together allocated 1.0 ms of game thread, landing at or under 0.8 ms" so the 0.5 ms ceiling has an allocation (decision 2).
- Blocking: none. Owner: how many prompts may show at once (DESIGN.md); outlines on carry partners.
- Note: 1,713 words.

### US-UI-02 Subtitles, captions, choices: Ready
- Owner (non-blocking, default yes): subtitles during C5_05 and C6_05's hidden-interface moments. Writers: whether choice wording in Nell's missions is in Nell's voice.

### US-UI-04 Cover screens: Ready with fixes
- Map (producer): add US-NAR-01 (M0).
- AC 2: "then each cover lasts at most 1.5 s beyond its fade" → "then each cover lasts at most 1.5 s from its first fully opaque presented frame to its first reveal frame, reveal latency included (decision 10)".
- Risks: "the producer is asked to add US-NAR-01." → "US-NAR-01 is in the map."
- Blocking: none (`TEMP_` text). Writers: the dateline's place name and the warning's wording.

### US-TLS-01 World-state import: Ready with fixes
- AC 1: "Given content 0.1.0," → "Given the current content version (0.1.2 in `world-state/data/world.json` on 10 December 2026; the orchestrator is changing it),".
- Decision 11 takes up its proposals: generated `/Game/WorldState/` assets kept out of Git, and a `contentVersion` bump per merge to main.
- Note: 1,642 words.

### US-QA-02 Beat × outcome sweep: Ready with fixes
- AC 8: "Given the full M4 content, when the generator runs," → "Given the full catalogue and `objects.json` at the current content version, plus US-TLS-01's 10× synthetic set, when the generator runs,".
- Risks (stale): "Note for the producer: the never-in-view log comes from US-WLD-03 …" → "Resolved 10 December 2026: US-WLD-03 and US-NAR-02 are in the map."

### US-QA-04 Playtest programme: Not ready
- AC 6 is the M2 slice test inside an M1 story, and no story builds the slice (top problem 1). Move AC 6 and the slice round to the M2 slice story in decision 1, or to a new M2 QA story (producer). Replace AC 6 with: "6. Given the T9 round, when the report is published, then it lists each P01 verb's discovery rate and every moderator intervention, within 5 working days of the last session."
- Map (producer): add US-UI-02 (M1; T8 and T9 need subtitles). US-AUD-03 already comes in through US-CIN-02.
- Risks (stale): the line "Note for the producer: T9 needs the M1 P01 prototype … the map lists no dependencies." → "US-ANI-05 and US-CIN-02 are in the map; US-UI-02 is requested."
- **Blocking: the owner must say who may play and under which jurisdiction's data-protection law before the consent form (AC 4, AC 5) can be written. T9 is part of the M1 exit.** Owner and writers: the slice thresholds (16 and 14 of 20), needed in M2.

## M2 stories

### US-NAR-04 Mission runtime: Ready with fixes
- Risks (stale): "Question for `technical-director`: add it, called by gameplay-missions' zone volumes." → "Resolved 10 December 2026: `enterZone` is in the contract; gameplay-missions owns the zone volumes (decision 8h)."
- Scope: `abandonMission` appears in `world-state/src/world.js` as of today. If narrative-systems confirms it is intended (the orchestrator is editing world-state), add it to the scope and to the mission runtime API (decision 8f). That answers US-GPL-08's question.
- **Blocking for US-GPL-01, not for this story: owner and writers decide whether restarts use `failure.restartFrom` or the latest checkpoint reached (they differ in P01, P02 and C4_03).** The port follows Node until then.

### US-NAR-05 Conduct and acknowledgements: Ready with fixes
- Map (producer): add US-NAR-03 (M1); it already notes its use of the last-safe save.
- AC 2: "the game returns to the last-safe save within the 15 s load line" → "the game returns to the last-safe save within 12.75 s, 85% of the 15 s load line".
- Risks: "Question for `technical-director`: split `recordConduct` into the narrow `IConductSink` and add ai-behaviour as its consumer." → "Proposed by the technical director (decision 8a): `IConductSink`, owned by narrative-systems, with gameplay-missions and ai-behaviour as consumers."
- Writers (non-blocking; the default stands): whether an acknowledgement waits for the next arrival.

### US-WLD-05 Season Controller and baked foliage: Ready
- Its foliage share (2.0 ms allocated, 1.7 ms landing), season-layer memory and 6.8 s change time all sit inside their lines. Writers and narrative-systems (non-blocking): November as autumn in `calendar.json` against a winter valley from C5_02. Art: when `S_Snowpack` starts.

### US-ANI-07 Faces, cloth and update rates: Ready with fixes
- Budget: "character skinning at most 1.02 ms GPU" → "human character skinning at most 1.02 ms GPU (horses are costed in US-HOR-01)".
- Risks (stale): "Open question for `technical-director`: add `character-animation` as a consumer of the conversation director API and the variant resolver." → "Resolved 10 December 2026: both contracts list character-animation."
- The cloth and face worker time waits on decision 2's worker line. Writers (non-blocking): the number of residents at the C2_03 supper (24 is the planning figure).

### US-ANI-08 Small hand work: Ready with fixes
- Budget: "clips and grips at most 34 MB of the 0.5 GB animation line." → "clips and grips at most 34 MB, 85% of a 40 MB share of the 0.5 GB animation line (decision 4)."
- Risks (stale): "Open question for the writers: in C3_05, does the player write …" → "Answered from the bible (AGENTS.md, 10 December 2026): the player, as Amos, writes it while Nell watches."
- M1 dependency on this story: decision 12 accepts `TEMP_` hand animation for P01's cups and spoon in M1.

### US-HOR-01 Horse identity, locomotion, rider sync: Ready with fixes
- Map (producer): add US-ENG-05 and US-NAR-03 (both M1; the critical path does not change).
- Budget: "0.9 ms GPU, 80 MB of the animation line" → "0.9 ms GPU in the 7.0 ms base pass, 64 MB of the animation line (decision 4)". Name the line now; decision 4 sets the figure.
- Risks (stale): "For the producer: saving records needs US-NAR-03 and riding input US-ENG-05, neither in the map's dependencies." → "Requested; both M1."
- **Blocking: before the start, the owner decides between real horse capture and hand-keyed animation (CAP-05). It changes the locomotion approach and the high estimate.** Writers: horse names, and coat and tack (New detail for the writers to approve).

### US-HOR-02 Horse behaviour: Ready
- Owner (non-blocking; the default is injured, flees and comes home): can a named horse die in free roam? ui-ux: verb text for groom, feed, calm, lead, tie and whistle.

### US-HOR-03 Wagons, teams and seats: Not ready
- AC 2 and AC 7 need snow accumulation and deformation, which today sit in US-WLD-06's "In M2" criteria with no story to depend on. Map (producer): add a dependency on the new snow story from US-WLD-06's split (decision 14), plus US-ENG-05 for driving input.
- Budget mixes threads: "proposed 2.0 ms of game thread and worker time for wagons, harness and teams in the C5_02 convoy, landing at 1.7 ms" → "proposed 0.8 ms of game thread, landing at or under 0.68 ms, and 1.2 ms of animation and physics workers, landing at or under 1.02 ms, for wagons, harness and teams in the C5_02 convoy". Also "40 MB for wagon and harness meshes" → "40 MB of the 0.8 GB geometry line for wagon and harness meshes".
- Contract: seat counts read `Value("readiness.seats")` (decision 8b). Risks: "ask narrative-systems for a value query the slate also needs." → "`Value(name)` is added to `IStoryState` (decision 8b)."
- Owner (needed before AC 2 and AC 7 are tuned, not before the start): keep the 15-minute snow convoy, shorten the road, or allow a ride cut in C5_02. Writers: how many wagons Rosa owns, and her bay pair (New detail for the writers to approve).

### US-AI-01 Mercy daily life: Ready with fixes
- AC 3: "the three Haddons in the yard as a worst case" → "three extra agents in the yard as a worst case (the Haddons at C2_03: New detail for the writers to approve)".
- Risks: "Open question for `technical-director`: the contracts table gives this department no time-of-day clock and no event for played acknowledgements; both are needed." → "Proposed by the technical director: the clock through the Atmosphere inputs (decision 8c) and `OnAckRaised` in `IStoryState` (decision 8d)."
- Budget: the 3.0 ms AI allocation is confirmed as the whole department's (decision 6). Writers: who refuses the meal in `ack.supper.refusal`.

### US-AI-02 Combat AI, surrender, witnesses: Not ready
- **Contract:** AC 3 ("`recordConduct` receives the class `surrendered`") and the witness reports write story state, but ai-behaviour is not a consumer of the mission runtime API. `IConductSink` (decision 8a) must be in the README contracts table before the start.
- **Budget over its allocation in a valley fight:** "inside the proposed 3.0 ms department allocation, combat lands at or under 2.55 ms (85%) with 16 agents" → "inside the 3.0 ms AI allocation, combat, companions (US-AI-03) and wildlife (US-AI-04) together land at or under 2.55 ms with 16 agents; animals within 150 m of combat drop to their far tier (decision 6)". AC 7: "AI and navigation stay at or under 2.55 ms of game thread at p99" → "AI and navigation, companions and wildlife included, stay at or under 2.55 ms of game thread at p99".
- Questions (non-blocking): narrative-systems, whether surrender is its own act in `conduct.json`; gameplay-missions, C4_03's final agent counts (the planning case stands).

### US-AI-03 Companions, essentials, Archie's exclusion: Ready with fixes
- Map: don't add US-AI-02 as a start dependency. It would lengthen the M2 critical path to 36 likely weeks (US-NAR-04 > US-NAR-05 > US-GPL-02 > US-AI-02 > US-AI-03 > US-GPL-08). Build against the AI behaviour API (decision 8e), which US-AI-02 publishes in its first week; US-AI-02 is an integration dependency (decision 7).
- Risks: "Open question for the producer: this story needs US-AI-02's combat profiles, and gameplay needs an AI behaviour API (combat spaces, the essential set, encounter roles) missing from the contracts table." → "Proposed by the technical director: the AI behaviour API contract (decision 8e); US-AI-02 is an integration dependency."

### US-AI-04 Valley wildlife: Ready with fixes
- Budget: the GPU landing is 89% of its allocation and the game thread 86%. "a 0.35 ms share of the proposed 3.0 ms AI allocation, landing at or under 0.3 ms; GPU 0.45 ms allocated, landing at or under 0.4 ms on the Laptop preset; 60 MB of memory for meshes, animation and tables, landing at or under 51 MB" → "a 0.35 ms share of the 3.0 ms AI allocation, landing at or under 0.29 ms; GPU 0.45 ms of the 7.0 ms base pass, landing at or under 0.38 ms; 60 MB split as 24 MB of animation, 30 MB of geometry and 6 MB of gameplay tables, each landing at 85%". AC 1: "at or under 0.3 ms of game thread at p99 and at or under 0.4 ms of GPU" → "at or under 0.29 ms of game thread at p99 and at or under 0.38 ms of GPU".
- Answer to its question for the technical director: yes in free roam. In combat, decision 6 applies.
- Writers: the species list and the mountain lion (New detail for the writers to approve).

### US-GPL-01 Mission scripting toolkit: Ready with fixes
- AC 2: "Given grey-box scripts for the 36 required missions," → "Given grey-box scripts generated from the 36 required mission records (stage graphs only, no encounters, scenes or dressing),". This keeps it clear of US-GPL-09 to US-GPL-15.
- Risks (stale): "Open question for the producer: the gate needs US-UI-04, not in this story's dependencies on the map." → "Resolved 10 December 2026: in the map."
- **Blocking before AC 1 and AC 3 are built:** the owner and writers decide between `restartFrom` and the latest checkpoint (see US-NAR-04). Owner (non-blocking): whether the continuous-sequence warning can be skipped on later playthroughs.
- The 3 s restart gets a load-time line in decision 10.

### US-GPL-02 Restraint-first combat kit: Ready with fixes
- Budget: "combat animation data at or under 40 MB of a 48 MB share" → "combat animation data at or under 34 MB of a 40 MB share (decision 4)".
- Risks (stale): "Open question for the producer: conduct recording needs US-NAR-05, not in this story's dependencies on the map." → "Resolved 10 December 2026: in the map."
- Writers (needed for the M2 slice, not for the start): does Bea answer a killing in C1_01?

### US-GPL-03 Physical allocation: Ready with fixes
- AC 5: "Given C5_02 at each readiness band," → "Given the grey-box test map `TM_C5_02_Convoy` with US-HOR-03's convoy at each readiness band,". AC 6: "Given the convoy leaves," → "Given the test convoy leaves,". C5_02 itself is scripted in M5 (US-GPL-13), so this story can close in M2.
- Risks: "Open question for the producer: this story uses US-HOR-03's seats and US-WLD-04's variants, neither in its map dependencies; the C5_02 integration lands in M4 while the row says M2, so a split may be cleaner." → "Resolved: both dependencies are in the map; the C5_02 proof runs on the test map in M2, and US-GPL-13 integrates it."
- Writers (non-blocking): partial envelope returns (this would need a new outcome in `missions.json`).

### US-GPL-08 Free roam: Ready with fixes
- AC 7: "then play resumes within 15 s from a last-safe save" → "then play resumes within 12.75 s (85% of the 15 s load line) from a last-safe save".
- Risks: "no runtime call abandons a companion mission" → "`abandonMission` is in `world.js`; it joins the contract if narrative-systems confirms (decision 8f)".
- AC 4 uses US-QA-04's players: schedule it with the M2 slice round (decision 1).
- **Blocking before the start: the owner decides on fast travel (it touches arrival-time reveals, D-WS-04, and load times). The default for M2 is no fast travel.** Writers: who offers each mission and where, the turn-back lines and every direction line (New detail for the writers to approve).

### US-AUD-04 Concurrent, riding and working talk: Ready with fixes
- Map (producer): add US-ANI-05 (M1) and US-ANI-07 (M2). US-ANI-07 runs in parallel with US-HOR-01 > US-HOR-02 (7 weeks against 14), so the path does not change.
- Risks: "neither a map dependency; the producer is asked to add them." → "both requested in the map."
- Owner (non-blocking): pausing riding talk at a gallop; three conversations plus a murmur bed as the fallback.

### US-AUD-05 Score and music director: Ready
- Optional cleanup: "Risk: gait (US-HOR-01), covers (US-UI-04) and handoffs (US-CIN-02) are not map dependencies" is stale; all three are in the map. Writers: who sings at the C2_03 supper (New detail for the writers to approve). Owner: public-domain songs (default no).

### US-UI-03 Paper interfaces: Ready with fixes
- Budget: "at most 85 MB of a proposed 100 MB paper share" → "at most 85 MB of a 100 MB paper share in the 0.6 GB gameplay, script and interface line, resident only while a paper screen is open (decision 5)".
- Contract: `FundEntries()` is not in `world-state/src/world.js`. Narrative-systems adds it to Node first (D-WS-03), then to `IStoryState` (decision 8b).
- Writers: Tom keeps the fund book from C4_04 and Nell from E01 (New detail for the writers to approve). Owner (non-blocking): the pencil cross on the map.
- Note: 1,472 words.

### US-UI-05 Front end, settings, accessibility: Ready with fixes
- Map (producer): add US-NAR-02 (M1).
- AC 1: "then the table matches the variants resolved by the C++ core for each save," → "then every title-table object with an entry in `objects.json` (Amos's cup among them) shows the variant the C++ core resolves for each save,". No place-setting objects exist yet.
- Risks: "the producer is asked to add it" → "requested in the map".
- Narrative-systems and writers (needed before place settings are added, not for the start): who is present at the title table.
- P01 test T8 belongs to the M1 exit, but this player-facing screen is M2. Decision 12 covers T8 in M1.

## Proposed decisions

All are proposals. Each names who decides, and none is decided by this review. Budget figures, once accepted, go into WORLD_STREAMING_ARCHITECTURE.md through its owner and are rebuilt with `node tools/render-world.js`. Contract changes go into the README contracts table through the producer, with a note to every consumer.

1. **Build the M2 slice explicitly.** Add an M2 story, "Slice missions: P01, P02 and C1_01" (gameplay-missions, with cinematics and audio-dialogue; ID from the producer). It would cover full scripts, encounters, scenes and the return supper; P02's 1891 memory as a recorded `TEMP_` playback under an interim `LO_Memory1891` approved by art direction; and the M2 slice playtest moved out of US-QA-04. Final memory values and the Fire System's seeded playback stay in M3, with a named owner (US-REN-04 asks for one). The alternative is to reword the M2 exit so that P02 runs to the memory and cuts on a `TEMP_` card. Decides: the producer for the story; the owner for any change to the M2 exit wording.
2. **CPU and base-pass allocation table on the reference laptop.** Decides: the owner, on this proposal.
   - **Game thread (20 ms):**
     - engine and unowned work (actor ticks, movement, physics synchronisation, garbage collection, including US-ENG-01's 2.0 ms floor): 4.0
     - platform (US-ENG-03, US-ENG-05): 0.25
     - narrative: 0.1
     - world streaming: 2.0, with US-WLD-01's 3.0 ms peak allowed only under cover or for one frame in 30
     - rendering control: 0.3
     - animation and interaction: 1.8
     - horses and wagons: 1.3 riding, 2.1 in the C5_02 convoy
     - AI: 3.0
     - gameplay: 2.0 at any moment
     - audio: 1.0
     - cinematics: 1.8 (US-CIN-01 1.5 plus US-CIN-02's blend 0.3; US-CIN-03 sits inside US-CIN-01's share)
     - interface: 1.0
     
     Not every share runs at once. Each golden path must measure at or under 17 ms (85%), and US-QA-01 already marks warn above 85%.
   - **Worker threads:** a summed line of 10 ms per frame: US-ANI-03 2.0, US-ANI-04 2.0, US-ANI-07 2.5, US-ANI-08 0.5, US-HOR-01 1.5, US-HOR-03 1.2, reserve 0.3. Engine-platform logs package power on the golden paths, so worker time that lowers the GPU clock shows up.
   - **Render thread and draw calls:** engine-platform owns render-thread and RHI reporting. The 2,500 draw calls split as environment and HLOD 1,500, foliage 300, characters and horses 300, effects 100, interface 50 and reserve 250.
   - **Base pass (7.0 ms) by scenario:**
     - gallop: environment 3.0 (world-streaming), foliage 2.0, horses 0.9, wildlife 0.45, characters 0.45, camera fades 0.18
     - supper: environment 3.0, foliage 0.8, characters 1.2, camera fades 0.18, reserve 1.8
     
     US-ANI-07's 1.2 ms becomes the dense-scene figure.
   - **Collectors:** in Test builds, US-QA-01's and US-ENG-04's collectors are measured inside the frame and come out of the 4.8 ms headroom, never out of a department's line.
3. **Translucency, shadows and effects memory at C5_04.** Decides: the owner, with rendering-lighting, world-streaming and gameplay-missions.
   - Everywhere except under a Fire System lock: weather 1.2 ms, other Niagara (dust, chimney smoke, birds) 0.5 ms, hearth and lamp fire 0.3 ms, 1.0 ms spare.
   - Under the C5_04 lock: fire 2.5 ms and weather 0.5 ms, with nothing else.
   - Fire's shadowed lights take slots from US-REN-02's pool of four and are costed inside its 1.4 ms, so US-GPL-04's separate 2.0 ms shadow claim is withdrawn.
   - Effects memory (100 MB): weather 24 MB, fire 60 MB (landing 51 MB), other 16 MB.
   - US-GPL-04 (M3) needs a matching review note.
4. **Animation memory split (0.5 GB).** Decides: the owner.
   - Shares: skeletons and grips 24 MB (US-ANI-01), locomotion databases 110 (US-ANI-03), injury 32 (US-ANI-06), small hand work 40 (US-ANI-08), two scene sets 120 (US-CIN-01, with US-CIN-03's caches inside), combat 40 (US-GPL-02), horses 64 (US-HOR-01), wildlife 24 (US-AI-04).
   - That totals 454 MB, with 46 MB unallocated, and each story lands at 85% of its share.
   - Alternative if horses or scenes cannot fit: raise the animation line to 0.6 GB and lower the CPU reserve from 0.8 GB to 0.7 GB. That keeps 10 GB but thins the reserve.
5. **Gameplay, script and interface memory split (0.6 GB).**
   - Shares: interface in play 150 MB (US-UI-01, US-UI-02, US-UI-04, US-UI-05); paper screens 100 MB, resident only while open (US-UI-03); gameplay-missions 180 MB (US-GPL-01 60, US-GPL-03 18, US-GPL-07 8, US-GPL-08 14, US-GPL-05 48, US-GPL-06 24, US-GPL-17 8); narrative 16; input 8; tools 4; AI 12; reserve 130.
   - Menus and paper screens get 5 ms of GPU while world rendering is frozen.
   - Decides: the owner.
6. **AI department allocation.** 3.0 ms of game thread covers all of ai-behaviour, companions and wildlife included. Every scenario lands at or under 2.55 ms: the supper (US-AI-01 with companions), a fight (US-AI-02, US-AI-03 and US-AI-04 together, with animals within 150 m of combat at their far tier) and free roam. Decides: the owner, on this proposal.
7. **Integration dependencies.** A story may start against a published contract with a test provider, so a dependency on the provider gates acceptance sign-off, not the start. The producer marks such entries in a story's Risks section ("Integration: US-…") so that the renderer's "Depends on" field keeps only start dependencies.
   - This covers US-AUD-01 (US-REN-01, US-ANI-02), US-AUD-03 (US-ANI-03, US-ANI-05) and US-AI-03 (US-AI-02).
   - It keeps the M1 critical path at 36 likely weeks instead of about 48, and M2's at 28 instead of 36.
   - Decides: the producer.
8. **Contract changes.** Each needs a note to every consumer. The technical director proposes; the producer edits the table.
   - **a.** `IConductSink` (owner narrative-systems; consumers gameplay-missions and ai-behaviour): `recordConduct` only, split from the mission runtime API.
   - **b.** `IStoryState` adds `Value(name)`, `PendingAcks()` and `Knows(knower, fact)`, matching `world.js`. `FundEntries()` follows once narrative-systems adds it to Node. `Score` stays internal and never crosses the interface, so no consumer can draw a meter.
   - **c.** Atmosphere inputs and `MPC_World` add ai-behaviour and audio-dialogue as read-only consumers of the clock, weather and location volume.
   - **d.** `IStoryState` adds the event `OnAckRaised(ackId)`.
   - **e.** AI behaviour API (owner ai-behaviour; consumers gameplay-missions and cinematics): combat spaces, the essential set, encounter roles, surrender state, and Archie's exclusion queries.
   - **f.** The mission runtime API adds `abandonMission` if narrative-systems confirms it is intended in `world-state/src/world.js`.
   - **g.** Interactable data adds engine-platform as a consumer (rumble).
   - **h.** Gameplay-missions owns the zone volumes and is the only caller of `enterZone`; world-streaming lints that every `nextEntry` object sits at least 60 m inside its zone.
   - **i.** `LP_SpeakerFill` joins the lamp library (rendering-lighting), requested through the Scene API, unshadowed and inside US-REN-02's 1.27 ms.
9. **Cap on resident layer data.** Span layers, season layers, mission sets and prefetch resident together are capped at 700 MB inside US-WLD-01's 1.275 GB world line. US-WLD-02 lints it per beat, and US-QA-02's sweep reports the worst beat. Decides: the owner, with world-streaming.
10. **Load-time definitions and a new line.**
    - A cover lasts from the first fully opaque presented frame to the first reveal frame, reveal latency included: at most 1.5 s, landing at 1.275 s.
    - Add "Checkpoint restart behind a fade: 3 s (laptop), landing 2.55 s".
    - "Cold boot to playable" means launch to the title menu being interactive, after shader preparation.
    - Decides: the owner.
11. **Generated world-state assets.** Imported assets under `/Game/WorldState/` stay out of Git and are rebuilt from the JSON, with aliases as `[CoreRedirects]`. `contentVersion` is bumped on every merge to main that changes content (US-TLS-01). Decides: the owner (the source-control policy is the owner's).
12. **P01 gaps in M1.**
    - P01's supper cups and spoon run on `TEMP_` hand animation in M1, and US-ANI-08 replaces them in M2.
    - P01 test T8 is signed in M1 through US-ENG-05's hold and toggle settings, exposed in a Development options panel that ui-ux builds inside US-UI-01. The player-facing screen stays US-UI-05 in M2.
    - Decides: the producer.
13. **Single-player authority.** Dedicated-server and client checks (US-WLD-02 AC 4) run as non-gating nightly extension tests, not as M1 acceptance criteria. Decides: the producer, with world-streaming.
14. **Split US-WLD-06.** Rain, wetness and the Weather Controller stay in M1. Snow accumulation, melt and deformation become a new M2 world-streaming story (ID from the producer) that depends on US-WLD-06 and US-WLD-05; US-HOR-03 depends on the new story. Decides: the producer.
15. **Milestone capacity.** The producer states team capacity in engineer-weeks per milestone, so the 20% unallocated rule can be checked. M1 is planned at 168 likely weeks (247 high), M2 at 130 (188). Decides: the producer, with the owner for staffing.

---

**Status:** review complete, 10 December 2026; fixes applied the same day as recorded under "Applied" at the top. README.md, STATUS.md, AGENTS.md and the story map were not changed by this agent. `docs/WORLD_STREAMING_ARCHITECTURE.html`, `docs/BACKLOG.html` and `docs/BACKLOG.csv` were rebuilt by their scripts. Nothing was published; the published world-architecture artifact is now behind its local page.
