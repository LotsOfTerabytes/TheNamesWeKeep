# P01 prototype test procedures and reference-laptop capture protocol

**Project:** The Names We Keep (working title; unofficial fan concept, not affiliated with Rockstar Games)
**Owner:** `qa-performance` (US-QA-01, US-QA-04; sign-off for every M1 acceptance criterion)
**Version:** 0.1 draft, 10 December 2026
**Status:** Written before the build exists. Nothing here has been run, and no number in this file is a measurement. Values marked *Proposed (QA)* are thresholds this department owns and will calibrate against the first ten nightly runs; values marked *To confirm* depend on another department's deliverable or on the tool's help output on the reference laptop.

**Sources:** `docs/CHARACTER_PIPELINE_REQUIREMENTS.md` §1, §4, §5, §6, §7, §9 (tests T1 to T10); `docs/WORLD_STREAMING_ARCHITECTURE.md` (Performance targets, First deliverable, §7, §8); `docs/backlog/README.md` (M1 exit, Definition of Done); `docs/backlog/stories/QA.md` (US-QA-01, US-QA-04); `ANI.md` (US-ANI-03, US-ANI-04, US-ANI-05); `CIN.md` (US-CIN-02); `UI.md` (US-UI-01, US-UI-02); `AUD.md` (US-AUD-03); `GPL.md` (US-GPL-07); `ENG.md` (US-ENG-03, US-ENG-05); `docs/HANDOFF.md` §6; `docs/M0_PREREQUISITES.md`; `DESIGN.md` §4.

**Story facts.** This document adds no story fact. It describes tests of the P01 scene as the story bible and the character pipeline already state it (Amos and Nell carry a secondhand table, it will not fit the doorway, they take the door off, a folded playing card fixes the short leg, supper follows). The T9 rubric's model answers are left to the writers.

## Contents

1. Capture protocol for the reference laptop
2. Shared set-up for every P01 test
3. Test procedures T1 to T10
4. M1 exit sign-off checklist
5. Results templates
6. Gaps in the source documents

---

## 1. Capture protocol for the reference laptop

### 1.1 What counts as evidence

A result is evidence for a laptop budget only when **all** of these are true. Anything else is a diagnostic run and is labelled `DIAG` in its file name (US-QA-01 criterion 7).

| Condition | Required value | Source |
|---|---|---|
| Machine | A registered reference unit: Dell Latitude 5540, Core i7-1370P, Intel Iris Xe, 2 × 16 GB at 5200 MT/s (dual channel), 1920×1080 60 Hz internal panel, NVMe SSD | D-CH-17; `M0_PREREQUISITES.md` inventory |
| Operating system | Windows 11 Pro build 26200 (record the full build and the last cumulative update) | `M0_PREREQUISITES.md` |
| Graphics driver | **32.0.101.7077** (measurement driver). A run on any other driver is `DIAG` unless it is part of a declared re-baseline, run before and after | `HANDOFF.md` §6 item 3 |
| Engine | UE **5.8.4**, changelist 58902052; never the side-by-side 5.9.0 install | `HANDOFF.md` §6 item 3 |
| Build | Packaged **Test** configuration, Win64, from CI (US-TLS-02), with a build ID and a content version. Development or editor (PIE) runs never count. Shipping cannot host the harness, so Test is the evidence configuration; a Shipping spot check is optional and reported only | README Definition of Done 3; US-QA-01 scope |
| Preset | **Laptop**: 1920×1080 output, 1280×720 internal, XeSS (TSR only where the build reports XeSS unavailable; record which) | `WORLD_STREAMING_ARCHITECTURE.md`, Presets; US-ENG-03 criterion 2 |
| Power | Plugged in to the Dell charger supplied with the unit; battery at 80% or more at start | Laptop rules |
| Warm-up | **20 minutes** of continuous play for every P01 (character-pipeline) run; **15 minutes** for the world architecture's first-deliverable criterion 6. The warm-up is discarded. GPU clock varied less than 5% over the last 2 minutes of warm-up | T10; README Definition of Done 4; US-QA-01 criterion 1 |
| Input | Driven through the input layer (recorded-input replay or a human), never by teleporting the pawn | US-QA-01 technical approach |

### 1.2 Machine state checklist (before every evidence session)

Record each item in the run header (section 5.1). The lab runbook (US-QA-01 scope) pins the values; until the runbook exists, these are the *Proposed (QA)* settings.

1. **BIOS and firmware:** record the BIOS version from `msinfo32`. Do not update it during a milestone.
2. **Dell thermal profile:** record the Dell Power Manager (or Dell Optimizer) thermal setting; proposed *Optimized*, the factory default, because players run it.
3. **Windows power mode:** proposed *Balanced* (the default), plugged in. Record it. Do not use *Best performance* for evidence unless the runbook adopts it, because players' machines ship on *Balanced*.
4. **Display:** internal panel only, 1920×1080 at 60 Hz, scale as the owner uses it (record the percentage), panel brightness 50%, HDR off, no external monitor attached (an external display changes the presentation path).
5. **Drivers and updates:** Intel driver 32.0.101.7077 confirmed in Device Manager; Windows Update paused for the session; no pending reboot.
6. **Background load:** close all applications; pause cloud sync (OneDrive and similar); no scheduled antivirus scan in the window; Focus Assist or Do Not Disturb on; no browser; Steam closed for non-Steam builds.
7. **Physical:** lid open, laptop on a hard flat surface with vents clear, room temperature 20 to 25 °C measured with a thermometer and recorded.
8. **Fresh boot:** reboot, wait 5 minutes for start-up tasks to settle, then start the build.
9. **Storage:** at least 50 GB free on C: (record it).
10. **Shader cache:** for frame-rate runs, the game has already completed its first-launch shader preparation on this build and driver (US-ENG-03). Load-time runs follow their own cache rule (US-QA-01 criterion 4).

### 1.3 Launching the build

The harness (US-QA-01, `UTNWKPerfRunSubsystem`) owns the launch line. Until it exists, launch by hand as follows. Every option below must be confirmed against UE 5.8.4 and the project's own command-line switches (*To confirm*, engine-platform).

```text
TheNamesWeKeep.exe <P01 map> -windowed=0 -fullscreen -ResX=1920 -ResY=1080
    -csvGpuStats -tnwkrunid=<RunID>
```

- **Fullscreen and presentation:** use the game's fullscreen mode. PresentMon's `PresentMode` column must read a hardware independent-flip mode. A `Composed: Flip` mode adds latency and can hide or create pacing faults; record it and mark the run `DIAG` until engine-platform confirms which mode the shipping configuration uses.
- **Preset:** set Laptop in the game's settings or by the preset switch US-ENG-02 provides; confirm in the on-screen debug readout or log that the preset, internal resolution and upscaler are as section 1.1 requires before the warm-up starts.
- **Beat:** set with the debug beat picker (US-NAR-01), see section 2.2.
- **XeSS off check:** `-tnwknoxess` forces TSR (US-ENG-03 criterion 2). Use it only for the TSR comparison run, never for the main evidence run.

### 1.4 PresentMon capture (frame pacing, outside the process)

PresentMon measures presentation from outside the game, so it is the authority for frame rate and pacing (US-QA-01 technical approach).

- **Executable:** portable PresentMon **2.6.1**, installed at `C:\Users\jesse.russell\AppData\Local\TheNamesWeKeep\Tools\PresentMon\2.6.1\PresentMon-2.6.1-x64.exe`, release hash and Intel signature checked (`M0_PREREQUISITES.md`).
- **Elevation:** the non-elevated capture preflight failed with *trace access denied* (`docs/backlog/STATUS.md`, M0 preflight). Run the capture from an elevated prompt, or have the owner add the QA account to the Windows *Performance Log Users* group. This is an owner action on the owner's machine; QA does not change it.
- **Documented options used.** PresentMon 2.x's console application documents these options; the exact spelling and behaviour **must be confirmed against `PresentMon-2.6.1-x64.exe --help` on the laptop** before the first evidence run, and the confirmed help text saved beside the evidence as `presentmon_help_2.6.1.txt`:

| Option | Use here |
|---|---|
| `--process_name TheNamesWeKeep-Win64-Test.exe` | Capture only the game process (confirm the packaged executable's real name; Test builds usually carry the configuration in the file name) |
| `--output_file <path>.csv` | Write the CSV to the evidence folder (section 1.7) |
| `--delay <seconds>` | Optional: start recording after a delay. Not used for warm-up, because the warm-up is defined by the harness, not by wall-clock guesswork |
| `--timed <seconds>` | Stop recording after the measurement window (for example `--timed 600` for a 10-minute window) |
| `--terminate_after_timed` | Exit PresentMon when the timed capture ends, so an unattended run cannot leave a trace session open |
| `--no_console_stats` | Keep the console quiet during the run (optional) |
| `--stop_existing_session` | Clear a stale trace session left by a crashed earlier run (confirm the 2.6.1 name) |

Example, to be confirmed on the laptop before use:

```text
PresentMon-2.6.1-x64.exe --process_name TheNamesWeKeep-Win64-Test.exe
    --output_file C:\TNWK_QA\Evidence\M1\<RunID>\<RunID>_presentmon.csv
    --timed 600 --terminate_after_timed --no_console_stats
```

- **Start order:** start the game, complete the warm-up, then start PresentMon so its file covers only the measurement window. The harness writes a `MEASURE_START` bookmark and log line at the same moment; the analysis aligns PresentMon's timestamps with it.
- **Columns:** PresentMon 2.x writes a newer metric set by default and offers a legacy (version 1) column set behind an option. The analysis script reads columns **by header name** and records the header row in the result, so either set works. The script needs, under whichever names 2.6.1 uses: the present-to-present interval (legacy `MsBetweenPresents`), the display-to-display interval (legacy `MsBetweenDisplayChange`), `PresentMode`, `SyncInterval`, `AllowsTearing`, dropped or not displayed frames, and GPU busy time if present.
- **Overhead:** PresentMon's own cost on this laptop is unmeasured. Before M1 sign-off, run the T10 path once with and once without PresentMon and record the difference in GPU and game-thread time from the in-process CSV; if it exceeds 0.2 ms GPU at p50, report it on the result.
- **Do not** leave PresentMon running between sessions, and stop only the PresentMon process this session started.

### 1.5 In-process captures: CSV profiler and Unreal Insights

Two different in-process captures, used for two different jobs.

**A. CSV profiler (verdict run, every evidence session).** The harness starts and stops the engine's CSV profiler at `MEASURE_START` and `MEASURE_END` (console `CsvProfile Start` and `CsvProfile Stop`; GPU stats need `-csvGpuStats` and a Test target that allows GPU profiling, for example `bAllowProfileGPUInTest`; *To confirm*, engine-platform). It supplies game, render and RHI thread times, draw calls, triangles, the GPU stat scopes the harness maps to the nine Laptop rows (`DT_GpuBudgetRows`, with unmapped scopes in `Unassigned`), and the per-system stats each M1 story names. Memory comes from LLM tags, `GetProcessMemoryInfo` and `IDXGIAdapter3::QueryVideoMemoryInfo` (US-QA-01). Each CSV row also carries the platform subsystem's power source, thermal state (`Warm`, `Throttled`; US-ENG-03) and driver version.

**B. Unreal Insights (attribution run, separate session).** Insights tracing adds cost, so a trace is **never** the frame-rate verdict. Run it as a separate `DIAG` session after the evidence run, on the same build and path, to attribute any warn or fail to a system:

```text
TheNamesWeKeep.exe <P01 map> -trace=cpu,gpu,frame,bookmark,log -statnamedevents
    -tracefile=C:\TNWK_QA\Evidence\M1\<RunID>\<RunID>_insights.utrace
```

Channel names and switches follow UE 5.8.4's trace documentation and must be confirmed there and in the Test target's trace settings (*To confirm*, engine-platform). Add `memory` only for a memory investigation, because it is the heaviest channel. Open the file in the UE 5.8.4 Insights tool, not 5.9.0's.

**C. Harness overhead.** US-QA-01 criterion 8: collectors add under 0.3 ms game thread and 0.2 ms GPU at p50. The M1 sign-off cites the nightly run that proved it.

### 1.6 Metrics and how they are computed

All metrics are computed over the measurement window only (after warm-up). "Frame" means one presented frame of the game process. A **warn** passes the gate but is flagged on the nightly report and the sign-off; only a **fail** blocks.

| Metric | Definition | Pass | Warn | Fail |
|---|---|---|---|---|
| Average fps | Frames presented ÷ window length in seconds, from PresentMon | 29.9 to 30.1 *(Proposed (QA); the cap makes 30.0 the only correct value)* | — | below 29.9, or above 30.1 (cap not holding) |
| p99 frame time | 99th percentile of the present-to-present interval | ≤ 33.3 ms + 1.0 ms timer tolerance (34.3 ms) *(QA reading of "p99 within 33.3 ms", matching US-ENG-03's 1 ms band)* | — | above 34.3 ms |
| Worst frame | Largest present-to-present interval | ≤ 66.7 ms | — | any frame above 66.7 ms |
| Missed refresh | A frame displayed for other than two 60 Hz refreshes (display interval not 33.3 ms ± 1 ms) | ≤ 0.3% of frames and never two in a row | above 0.3% up to 0.5%, never two in a row (US-QA-01's limit is 0.5%) | above 0.5%, or two in a row |
| Early frame | Any present-to-present interval near 16.7 ms (under 25 ms) | zero (US-ENG-03 criterion 1) | — | any |
| Pacing band | Share of present intervals within 33.3 ms ± 1 ms | ≥ 99.5% *(Proposed (QA))* | 99.0% to 99.5% | below 99.0% (US-ENG-03 criterion 1's floor) |
| Frame-time variance | Standard deviation of present-to-present intervals | ≤ 1.0 ms *(Proposed (QA))* | 1.0 to 2.0 ms | above 2.0 ms |
| Work time | Engine frame time excluding the cap wait (game, render, RHI and GPU, each separately) | inside the budgets below | above 85% of a budget | above a budget |
| Tearing | `AllowsTearing` and present mode | no tearing in any frame | — | any torn present |

Budgets the work time is checked against (Laptop preset, reference laptop):

| Item | Budget | Warn above | Source |
|---|---|---|---|
| GPU: depth and base pass | 7.0 ms | 5.95 ms | Architecture GPU table |
| GPU: shadows | 5.0 ms | 4.25 ms | same |
| GPU: GI and AO | 5.0 ms | 4.25 ms | same |
| GPU: sky, clouds and fog | 2.5 ms | 2.13 ms | same |
| GPU: translucency, Niagara, fire, precipitation | 3.0 ms | 2.55 ms | same |
| GPU: local lights (unshadowed) | 1.5 ms | 1.28 ms | same |
| GPU: post, Flash Governor and XeSS | 4.0 ms | 3.4 ms | same |
| GPU: interface | 0.5 ms | 0.43 ms | same |
| GPU: total used | 28.5 ms (33.3 less the 4.8 ms headroom line) | 24.2 ms | same |
| GPU: `Unassigned` scopes | 0.5 ms | — | US-QA-01 |
| Game thread | 20 ms | 17 ms | Architecture CPU section |
| Render thread | 20 ms | 17 ms | same |
| RHI thread | 12 ms | 10.2 ms | same |
| Draw calls per frame | 2,500 | 2,125 | same |
| Triangles per frame after culling | 2.5 million | 2.125 million | same |
| Peak process memory (committed plus shared GPU) | under 10 GB, each category within the memory plan | a category above its plan, or above 8.5 GB total | Memory plan; US-QA-01 criterion 3 |

Per-system budgets that the P01 runs also report (each story's own allocation; measured plugged in after 20 minutes):

| System | Budget | Story |
|---|---|---|
| Locomotion, warping and IK (12 full, 24 reduced characters) | 1.7 ms worker, 0.42 ms game thread | US-ANI-03 criterion 6 |
| Active ragdoll (6 slots of 10 requests) | 1.7 ms physics and worker; no frame over 33.3 ms | US-ANI-04 criterion 6 |
| Carry, fit and constraint logic | 0.42 ms game thread | US-ANI-05 criterion 8 |
| Conversation director (supper, four conversations) | 0.2 ms game thread | US-AUD-03 criterion 8 |
| Handoff controller during a blend | 0.25 ms game thread | US-CIN-02 budget |
| Player controller, focus and camera | 0.25 ms game thread average; fades 0.15 ms GPU | US-GPL-07 criterion 8 |
| Prompts and objective line; high-contrast outline | 0.15 ms GPU each; HUD 0.5 ms game thread | US-UI-01 criterion 8 (measured after 15 minutes in that story) |
| Input layer | 0.12 ms game thread; HID thread 0.2 ms per poll | US-ENG-05 criterion 8 |
| Playtest subsystem (Playtest configuration only) | 0.1 ms game thread, 20 MB | US-QA-04 budget |

### 1.7 Evidence files, naming and storage

**Run ID:** `<YYYYMMDD>-<HHMM>_<BuildID>_<Test>_<Input>_<Power>_r<NN>`, for example `20270118-0930_CL000412-Test_T10_DS4USB_AC_r01`. `DIAG` replaces `r<NN>` for diagnostic runs.

| Field | Values |
|---|---|
| `<Test>` | `T1` … `T10`, `FD1` … `FD7` (the first-deliverable criteria), `WARMUP` |
| `<Input>` | `DS4USB`, `DS4BT`, `KBM`, `TOUCH`, `REPLAY` (recorded input), `BOT` (automation) |
| `<Power>` | `AC` or `BAT` |

**Files per run** (all in one folder named by the run ID):

| File | Contents |
|---|---|
| `<RunID>_header.json` | The run header (section 5.1): machine fingerprint, BIOS, Windows build, driver, power mode, Dell thermal profile, brightness, room temperature, build ID, content version, preset, upscaler, input device and connection, tester code, warm-up start and end, GPU clock stability figure |
| `<RunID>_presentmon.csv` | PresentMon capture of the measurement window |
| `<RunID>_csvprofile.csv` | Engine CSV profiler output |
| `<RunID>_insights.utrace` | Only for `DIAG` attribution runs |
| `<RunID>_video.mp4` | Screen recording where a test asks for one (internal QA staff only; never playtesters, see T9). Recorded with the game's own Test-build frame dump or an external capture device, never with an on-laptop encoder during an evidence run, because encoding costs GPU time |
| `<RunID>_probes.csv` | Probe output named by the test (hand-to-handle error, partner lag, joint pops, reaction times) |
| `<RunID>_result.json` | Computed metrics, each marked pass, warn or fail, plus the threshold version from `perf_thresholds.json` |
| `presentmon_help_2.6.1.txt` | Saved once per machine; linked from every run |

**Where it goes.** Until US-TLS-02's result store exists, evidence lives on the reference laptop under `C:\TNWK_QA\Evidence\M1\<RunID>\` (*Proposed (QA)*; outside the repository so the Git working tree stays clean and nothing binary lands in `docs/`) and is copied to the CI artifact store when it exists. Large files are never committed to the documentation folder.

**What goes in `docs/backlog/STATUS.md`.** QA does not edit other departments' rows; each department writes its own row. QA hands each owner a one-line evidence string for the Evidence column, in the form STATUS.md asks for (build, machine and numbers):

```text
<RunID>; build <BuildID>, content <ver>; Latitude 5540 #<unit>, drv 32.0.101.7077, AC, 20 min; T10: 30.0 fps, p99 33.9 ms, worst 41.2 ms, misses 0.1%, SD 0.6 ms, GPU 24.1/28.5 ms, GT 11.2 ms, 6.3 GB; QA sign-off <date>
```

(The numbers in this example are placeholders, not measurements.) A story moves to *accepted* only after QA signs every criterion with such a string.

---

## 2. Shared set-up for every P01 test

### 2.1 Build and map

- **Build:** the packaged Test build named on the run header, Laptop preset, section 1.1 conditions. Automation companions (the `TNWK.*` tests each story names) run nightly in the same packaged build on the reference laptop through US-TLS-02; the manual procedures below add the human and input-device evidence those cannot give.
- **Map:** the P01 prototype as CHARACTER_PIPELINE_REQUIREMENTS.md §9 defines it: the Mercy reading room and its yard in grey-box, one 34 in doorway with a door on lift-off hinges, one table (38 in top, one short leg), one playing card, Amos (player) and Nell (AI partner) on the shared skeleton with `TEMP_` motion and voice (D-CH-16), the conversation `conv_p01_doorway_bicker` (at least three beats with bridge lines), and the supper scene `SC_P01_Supper`. US-ANI-05 builds the grey-box as `TM_P01_Carry`; US-GPL-07 calls it "the P01 prototype map". Which map is the M1 evidence map is not yet stated (see section 6).
- **Route marks:** the build must carry visible debug marks (Test builds only) for the 25 m carry start, the doorway approach line and the set-down area inside the reading room, so runs are comparable. *To confirm*, character-animation.

### 2.2 Debug beat and world state

1. From the front end or the console, set the beat with the debug beat picker (US-NAR-01): `tnwk.Story.Beat P01` (argument format *to confirm*, narrative-systems).
2. Run `tnwk.Story.Dump` and save its output as `<RunID>_story.txt`. Check: beat P01, phase `Running`; default profile; no outcome overrides.
3. Confirm the P01 world state from the first-deliverable table: season profile Spring; clock scripted 16:30 to 20:30; weather Clear; active layers `L_Mercy_Unfinished`, `L_Mercy_OldWindows`, `S_Leaf`; no look override active. Record the clock at start.
4. Confirm the table's short-leg state is `rocking` and the card is not yet placed.
5. Use a **fresh profile** for any test that checks defaults (T8 subtitles, hold time 0.8 s, toggles off). The profile location is *to confirm* (ui-ux, engine-platform); deleting it is a QA action on the test account only.

### 2.3 Test-build overlays and probes

Overlays change the frame, so they are **off** for every T10 and FD6 run and **on** only for functional runs that need them.

| Overlay or probe | Owner | Used by |
|---|---|---|
| `HandHandleProbe`, `FootSlideProbe` | US-ANI-03 | T1, T4 |
| Partner-lag probe | US-ANI-05 | T1 |
| Contact and reaction log (`OnLoadBlocked` timestamps, reaction start) | US-ANI-05 | T2, T6 |
| Balance log (stumble, fall, fallback events, slot holders) | US-ANI-04 | T6, T10 |
| `tnwk.dlg.debug` (conversations, beats, phrase marks, gaze) and the director log | US-AUD-03 | T5 |
| Handoff log (hand-in, blend time, hand-out, control release) and joint-pop recorder | US-CIN-02 | T7 |
| Input-device log (`OnInputDeviceChanged`, hold start and complete times, HID output reports including light bar and rumble) | US-ENG-05 | T8 |
| Never-in-view overlay | US-WLD-03 | FD2 |

### 2.4 Input devices

| Cell | Hardware | Connection | Notes |
|---|---|---|---|
| `DS4USB` | DualShock 4, first model (CUH-ZCT1) and second model (CUH-ZCT2) | USB cable | Keyboard untouched for the whole run (INP-01) |
| `DS4BT` | Same two controllers | Bluetooth, paired in Windows | Same |
| `KBM` | Laptop keyboard and an external USB mouse; touchpad for menus | — | **No controller connected**: unplug and switch off or unpair every DS4 first (INP-08) |
| `TOUCH` | Laptop touchpad only | — | Menus, journal, map, documents (INP-09); not a P01 gameplay cell |

- **Builds:** M1 signs the **non-Steam** build (INP-06 requires a DS4 to work there). Steam-build cells wait for the owner's distribution decision (`HANDOFF.md` §6 item 4) and are recorded as *not applicable at M1* until then.
- **DualShock 4 roles** (INP-02 default layout): left stick moves, right stick looks; **Cross** holds the primary verb (`Carry`, `Lift the pins`); **Circle** sets down or backs out (`Set down`); **Square** turns or adjusts a load (`Turn`); **Triangle** works doors; **Options** pauses; touchpad opens the journal and map. The full layout is fixed in the P01 prototype; QA records the build's actual layout in the run header.
- **Keyboard and mouse roles:** the default keyboard layout is not written down yet (INP-08 asks for its own default layout; DESIGN.md gives E, F and R only as examples). Steps below name the **role** (`[Primary]`, `[Set down]`, `[Turn]`, `[Door]`, `[Pause]`) and the tester presses whatever key the prompt shows, recording it. Mouse look is raw with no acceleration by default (US-GPL-07 criterion 7).

### 2.5 Runs per cell and verdicts

- **Manual runs:** each manual procedure runs **3 times per input cell** (`DS4USB` with each controller model counts as one cell using both controllers across the runs; `DS4BT`; `KBM`). *Proposed (QA).*
- **Automated runs:** counts are those in each story (for example 100 carry runs, 200 bumps). Automation results come from the nightly run whose ID the sign-off links.
- **Verdict:** a test passes only when every cell passes and its automation companion passes on the same build. One failing run fails the cell. A re-run after a fix repeats the whole cell, not the failed run alone.
- **Defects:** filed against the owning department's story, with the run ID. QA signs; departments fix.

### 2.6 Recording people

QA staff screen recordings for these procedures are internal evidence. Playtesters (T9) are recorded only under US-QA-04's consent rules: screen, voice and face are separate opt-ins, and a player who declines still plays and counts.

---

## 3. Test procedures T1 to T10

Each procedure gives purpose and requirement IDs, preconditions, steps on the DualShock 4 and on keyboard and mouse, numeric pass and fail criteria, what to capture, and accessibility variants. "Default hold" means 0.8 s (DESIGN.md §4).

### T1: Paired carry

**Purpose.** Prove that Amos and Nell carry the table 25 m across the uneven yard together, with hands on the handles and the partner keeping up. The pipeline's top P01 risk is a partner that feels laggy or fights the player (§12), so T1 is tuned before anything else.

**Requirements:** INT-02, INT-03, INT-04, INT-07, INT-11, D-CH-03, D-CH-04. **Stories:** US-ANI-05 criterion 1, US-ANI-03 criteria 1 to 3, US-GPL-07 criteria 1 and 2.

**Preconditions.** Section 2 set-up; overlays `HandHandleProbe`, `FootSlideProbe` and the partner-lag probe on; Amos standing at the start mark 4 to 6 m from the table at an angle; Nell idle near the far end.

**Steps (DualShock 4).**
1. Walk Amos to the near end of the table with the left stick. Note that the prompt shows Cross and `Carry` with `Hold`.
2. Hold Cross until the ring closes. Release.
3. Confirm Nell takes the other end without a prompt from the player.
4. Push the left stick forward to walk the 25 m route to the doorway approach line. On the way: one stop and restart; one turn of about 90°; one stretch over the uneven section of the yard. Use the right stick to look around once.
5. Stop 1 m before the doorway approach line. Do not touch the frame (that is T2).
6. Press Circle (`Set down`) and confirm the table is set down, not dropped.

**Steps (keyboard and mouse).** As above, moving with the movement keys and looking with the mouse; step 2 holds `[Primary]`; step 6 presses `[Set down]`. Record the keys the prompts showed.

**Pass criteria (all must hold).**

| Check | Pass | Fail |
|---|---|---|
| Hand-to-handle error, both carriers, every frame of the carry | ≤ 1 cm in at least 99% of frames, never above 3 cm *(the 3 cm ceiling is US-ANI-03's single-carrier figure, applied here as Proposed (QA))* | otherwise |
| Partner lag after the 0.5 s start blend | ≤ 150 ms in every frame | any frame above 150 ms |
| Foot slide during the approach to the table | ≤ 2 cm per step | any step above 2 cm |
| Load integrity | the table is never dropped, never passes through Amos, Nell or terrain, and arrives at the approach line | any drop or interpenetration visible at 1080p |
| Framing (US-GPL-07) | both table ends and Nell's head in frame in at least 95% of carry frames | below 95% |
| Camera | never jumps more than 0.5 m or 15° between frames; near plane never in collision | any jump or clip |
| Gait under load (INT-07) | stride at least 15% shorter and stance at least 10% wider than empty-handed (from US-ANI-03's probe) | otherwise |
| Automation companion | `TNWK.Carry.Yard100` passes 100 of 100 runs on criterion 1 of US-ANI-05 | any failure |

**Capture.** Probe CSV; a screen recording of one run per cell; the per-run summary of maximum and 99th-percentile hand error and maximum partner lag.

**Accessibility variants.** Repeat once per cell with hold 0.3 s, once with 2.0 s and once with toggle on (one press starts `Carry`, the next releases); and once with assist mode on, where the whole carry must complete with one held input (INT-14; US-ANI-05 criterion 7).

### T2: Doorway fit

**Purpose.** Prove that the table collides with the doorframe instead of clipping, that both carriers react, that `Turn` tilts it, and that it still will not fit with the door on.

**Requirements:** INT-05, INP-04, D-CH-04; DLG-12 barks are M2 work (US-AUD-04) and are reported, not gated. **Stories:** US-ANI-05 criterion 2, US-UI-01 criterion 1.

**Preconditions.** T1 completed to the approach line with the table carried; the door on both hinges; the contact and reaction log on.

**Steps (DualShock 4).**
1. Walk straight at the doorway until the table meets the frame. Keep pushing for 3 s.
2. Back off 1 m. Approach again at about 30° and then at about 45°, pushing for 3 s each time.
3. At the frame, hold or press Square (`Turn`) as the prompt shows, and try to walk the tilted table through. Try both tilt and rotation if the build offers both.
4. Back out with Circle or by walking backwards, and confirm the carry continues normally.
5. Feel for the rumble pattern when the load meets the frame (INP-04, Should).

**Steps (keyboard and mouse).** The same, with `[Turn]` in step 3 and the movement keys in step 4.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Penetration of the frame | never more than 0.5 cm in any frame of any approach | above 0.5 cm |
| Reaction time, both carriers | each carrier's reaction (stop, grip shift or reaction clip, as logged) starts within 0.3 s of first contact or of predicted contact | either carrier later than 0.3 s |
| `Turn` | the load visibly tilts or rotates (up to 60° tilt, US-ANI-05 scope) and the prompt shows the Square symbol or the bound key | no tilt, or the wrong symbol |
| Fit rule | with the door on, the table does not pass through in any attempt, tilted or not | it passes through |
| No stuck state | after every attempt the player can back out and keep carrying within 2 s *(Proposed (QA))* | stuck, jitter or a forced set-down |
| Rumble (report only at M1) | a distinct pattern on contact; none with rumble off | reported |
| Automation | `TNWK.Carry.Doorway100` passes 100 of 100 | any failure |

**Capture.** Contact and reaction log (timestamps of contact, predicted contact and each carrier's reaction); a recording of the 45° attempt; the HID output log for rumble.

**Accessibility variants.** `Turn` with hold or toggle as configured; assist mode on, where `Turn` completes with one held input; high-contrast outline mode on (US-UI-01 criterion 7: 3 px #F3EFE6 outline on each interactable offering a verb within 10 m).

### T3: Door removal

**Purpose.** Prove the constraint-object system: two held `Lift the pins` interactions free the door, Nell steadies it, and it leans against the wall. The same classes lift the C5_04 bar with no bespoke script.

**Requirements:** INT-06, INT-09, INT-12, D-CH-08, INP-02, INP-04. **Stories:** US-ANI-05 criterion 3, US-UI-01 criteria 1 and 3.

**Preconditions.** T2 completed; the table set down clear of the doorway; Amos at the hinge side.

**Steps (DualShock 4).**
1. Approach the upper hinge. Check the prompt: Cross, `Lift the pins`, `Hold`, verb at 32 px and `Hold` at 20 px (± 1 px on a 1080p capture), 48 px and 32 px from the screen edges.
2. Hold Cross until the ring closes. Note the pin coming free (and its rumble pattern).
3. Repeat at the lower hinge.
4. Without further input, watch Nell take the door's steadying slot and the door come to rest leaning against the wall.
5. If the build requires the player to help move the door, follow the prompt and record what it asked for (the source does not say; see section 6).

**Steps (keyboard and mouse).** The same with `[Primary]`; the prompt shows a key cap with the bound key's label.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Interactions | exactly two held `Lift the pins` interactions free the door; no repeated presses at any point | any third interaction, or any repeated-press requirement |
| Hold time | each hold completes and its arc closes at the set hold time within one frame (33.3 ms) | outside one frame |
| Pins | two pins exist as separate physical objects after removal (debug shows two free bodies) | pins vanish, merge or stay attached |
| Door | Nell steadies the door; it ends leaning against the wall and moves less than 1 cm over the following 5 s *(Proposed (QA))*, with no interpenetration of the wall or floor visible at 1080p | it falls, floats, jitters or clips |
| Close-up | the camera-close version of pin lifting holds up at full screen (INT-09), signed by art direction | rejected |
| Reuse | `TM_C5_04_Bar` lifts the bar with the same classes and no bespoke script (US-ANI-05 criterion 3) | bespoke script found |
| Automation | `TNWK.Carry.Pins` passes | any failure |

**Capture.** Recording of both holds with the prompt visible; hold start and completion timestamps from the input log; constraint-object state log.

**Accessibility variants.** Hold 0.3 s, 0.8 s and 2.0 s; toggle on (label reads `Toggle`, one press starts, a second press releases); release half way and re-hold, which must pause and resume progress, never reset below the last stable state (US-ANI-05 scope); assist mode, one held input.

### T4: Through and level

**Purpose.** Prove the table goes through once the door is off, that the short leg visibly rocks when the table is set down, and that the folded card stops the rock.

**Requirements:** INT-05 (`passes_with_door_off`), INT-09, INT-10, D-CH-04. **Stories:** US-ANI-05 criterion 4.

**Preconditions.** T3 completed; door leaning against the wall; table outside; card in its start position.

**Steps (DualShock 4).**
1. Pick up the table with Cross (`Carry`); Nell takes the other end.
2. Carry it through the doorway, using Square (`Turn`) only if the build needs it.
3. Set it down inside the reading room with Circle.
4. Watch the table for 5 s without touching it, then walk Amos into its edge gently once.
5. Pick up the card and fold and place it under the short leg, following the prompts (the verb for this step is not named in the sources; record the verb and button shown).
6. Watch for 5 s, then walk into the edge gently once more.

**Steps (keyboard and mouse).** The same with `[Primary]`, `[Turn]`, `[Set down]` and the card prompt's key.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Through | with the door off, the table passes the doorway; penetration of the frame never above 0.5 cm | blocked, or clipping above 0.5 cm |
| Rock visible | after set-down and after the gentle push, the corner above the short leg moves vertically by at least 3 mm, at least twice, within 3 s, visible from the default camera at 1080p *(Proposed (QA); the source says only "visibly rocks")* | no visible rock |
| Rock stopped | after the card is placed, the same corner moves less than 0.5 mm over 5 s and after the gentle push *(Proposed (QA))*, and the short-leg state reads `shimmed` | any rock |
| Consistency | the rock appears and the card stops it in every one of 50 automated runs (`TNWK.Carry.ShortLeg50`) | any run differs |
| Set-down | impact speed under 0.3 m/s (INT-10) | 0.3 m/s or above |
| Close-up | the camera-close card fold and placement holds up at full screen (INT-09) | rejected by art direction |

**Capture.** Probe trace of the corner's height before and after the card; a recording of steps 3 to 6; the object-state log.

**Accessibility variants.** Hold 0.3 s, 2.0 s, toggle; assist mode (card placement with one held input); high-contrast outline (the card is outlined while it offers a verb, and nothing else that offers no verb).

### T5: Interrupted conversation

**Purpose.** Prove that the bickering conversation runs during the carry, and that interrupting it three ways (the doorway problem, setting the table down, walking 15 m away) never repeats or skips a beat, with each resume opening on a bridge line.

**Requirements:** DLG-01, DLG-02, DLG-03, DLG-04, DLG-14, D-CH-05; DLG-07 (gestures that never take a hand off a handle) is checked where the build has it and is otherwise M2 (US-AUD-04). **Stories:** US-AUD-03 criteria 1 to 4, US-UI-02 criteria 1 and 4.

**Preconditions.** Fresh profile (subtitles and captions on by default); `tnwk.dlg.debug` on for the functional runs and off for one clean recording per cell; the director log on; T1 in progress with the table carried and the yard clear.

**Conversation start.** `conv_p01_doorway_bicker` starts when the table is carried within 15 m of the reading-room doorway (`starts_when`, §6 example). Note the first line's ID and the time.

**Steps (DualShock 4).** Run each interruption once in a combined run, then each alone in a separate run, so a failure can be traced to one source.
1. **Doorway problem (attention source).** Carry the table into the frame (T2) while a line is playing, mid-word if possible. Watch the line stop. Back off and wait without input until the conversation resumes.
2. **Set-down (attention source).** While a later line is playing, press Circle (`Set down`). Wait for the stop. Pick the table up again with Cross and wait for the resume.
3. **Range.** Set the table down **between lines** (so the set-down itself interrupts nothing), then walk Amos straight away from Nell until he is 15 m from her. Wait 5 s. Walk back and stand beside her until the conversation resumes.
4. Let the conversation run to its end.

**Steps (keyboard and mouse).** The same with `[Set down]`, `[Primary]` and the movement keys.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Stop point | each interrupted line stops at its next phrase mark, or at a word boundary within 0.3 s where no mark is that close; never mid-word | a mid-word cut, or a stop later than allowed |
| No replay | no completed beat plays again after any resume (director log) | any replay |
| No skip | every beat plays once by the end of the conversation | any unplayed beat |
| Bridge line | each resume opens with a bridge line in the resuming speaker's own voice, starting within 1.5 s of the interruption ending; no bridge repeats within the conversation | late, missing, wrong speaker or repeated |
| Range | the range interruption fires before Amos reaches 15 m from Nell and the resume fires only after he returns inside the conversation's range plus its 2 m hysteresis | fires at the wrong distance, or flickers |
| Subtitles | the card shows exactly the words spoken up to the stop; the bridge appears as a new card; no card for an unplayed beat ever appears; every card shows the speaker's name in the speaker's colour at 28 px, the line at 28 px, centred, at most 1120 px wide, bottom edge 96 px above the screen bottom (US-UI-02 criteria 1 and 4) | any mismatch |
| Hands | no gesture takes a hand off a handle (DLG-07), where the build has gestures | a hand leaves a handle |
| Automation | US-AUD-03's 100-run T5 automation, the 200-interruption phrase-mark test and the five per-source tests pass | any failure |

**Capture.** Director log (line IDs, start and stop times, phrase marks, interruption source, bridge IDs); subtitle event log; a recording with subtitles visible; a debug-overlay recording of the combined run.

**Accessibility variants.** Subtitles on (default) and off: with subtitles off, no subtitle card shows and the conversation's timing is unchanged; captions on and off (story-critical sound captions per DLG-14, where P01 has any); text size at 100%, 125% and 150% if the build exposes it, with no card over two lines (three at 150%).

### T6: Physical reaction

**Purpose.** Prove that a hard bump into Nell or into the doorframe causes a stumble and recovery step, not a fall, on the in-house active-ragdoll layer (D-CH-02).

**Requirements:** PHY-01, PHY-02, PHY-11, RIG-05, D-CH-02, D-CH-13. **Stories:** US-ANI-04 criteria 1, 2, 6 and 7.

**Preconditions.** Balance log on; a Test-build impulse tool that applies a set impulse to a named character (*to confirm*, character-animation); the fall threshold from `DA_BalanceTuning` recorded in the run header.

**Steps (DualShock 4).**
1. **Frame bump while carrying.** Carry the table at full carry speed into the doorframe so the load strikes it squarely. Repeat at a glancing angle.
2. **Partner bump while carrying.** Turn sharply so the load swings Nell's end into the wall, then stop dead from full speed so the table pushes back into Amos.
3. **Body bump, empty-handed.** Set the table down. Run Amos into Nell at full running speed, head on and from the side.
4. **Threshold check.** With the impulse tool, apply impulses at 50%, 90% and 110% of the fall threshold to Nell, standing on flat ground.

**Steps (keyboard and mouse).** The same, running with the run key held or toggled as the build provides.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Manual bumps (steps 1 to 3) | every bump ends in a visible stumble and a recovery step; no fall; recovery back to walking or carrying gait within 1.5 s *(Proposed (QA))* | any fall, or no visible reaction to a hard bump |
| Load held | during steps 1 and 2 the table stays held; nothing drops unless the player chooses `Drop` (INT-10) | the load drops |
| Pops | no joint jumps more than 5 cm between frames beyond the animation's own motion | any pop above 5 cm |
| Threshold | 50% and 90% stumble and recover; 110% falls and rises through an authored get-up | otherwise |
| Fallback | no fallback-to-animation event during steps 1 to 3; any that occurs is logged, is on pure animation within 0.2 s, and is reported to character-animation | an unlogged or popping fallback |
| Automation | `TNWK.Phys.BumpRecover200`: at least 95% of 200 sub-threshold bumps end in stumble and recovery and none in a fall; `TNWK.Phys.StrengthPop`, `TNWK.Phys.FallThreshold` and `TNWK.Phys.Fallback` pass | below 95%, or any fall |
| Review | QA reviews recorded stumbles at full screen and signs off that they read as a person catching themselves (US-ANI-04 test plan) | rejected |

**Capture.** Balance log; a recording of each step; the impulse values used.

**Accessibility variants.** None specific to the reaction. Rumble on stumble (INP-04) is checked on and off: with rumble scale 0, no motor output is sent.

### T7: Seamless handoff

**Purpose.** Prove that, after the shim, the camera blends into the supper scene with no cut, fade or hitch, and that control returns at the scene's end.

**Requirements:** CIN-02, CIN-05, CIN-07, PHY-01, D-CH-07. **Stories:** US-CIN-02 criteria 1 to 4 and 6, US-GPL-07 criterion 6, US-AUD-03 criterion 8.

**Preconditions.** T4 reached the point of placing the card; handoff log and joint-pop recorder on for functional runs; PresentMon and the CSV profiler running for the timing runs (section 1.4, 1.5), with the warm-up done.

**Steps (DualShock 4).**
1. Complete the card placement (T4 step 5).
2. Take hands off the controller. Watch the camera blend from the gameplay view into the supper scene.
3. Press Options once during the scene and confirm the scene pauses, including mid-blend if timed so (CIN-07); resume.
4. At the scene's end, push the left stick and the right stick as soon as control is offered.
5. Repeat the handoff from at least five different positions around the table (left, right, near the door, far side, crouched close) to vary the start view.

**Steps (keyboard and mouse).** The same, pausing with `[Pause]` and moving with keys and mouse at step 4.

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| No cut | camera position and rotation change continuously: no jump above 0.5 m or 15° between consecutive frames during the blend; blend length between 0.5 and 1.5 s; no camera path point inside collision | a jump, a blend outside 0.5 to 1.5 s, or a clip |
| No fade or load | no load screen; no fade track; no frame's mean luminance falls below 50% of the mean over the second before hand-in, unless the scene's own lighting does so in its authored content *(Proposed (QA))* | a fade, black frame or load screen |
| No hitch | from 1 s before hand-in to 3 s after it, and the same around hand-out: engine work time never above 33.3 ms; zero missed refreshes and no present interval above 34.3 ms in PresentMon | any |
| No pose pop | no joint moves more than 5 cm further between two frames than its previous frame-to-frame motion predicts | any pop |
| Control | gameplay control is released within one frame at hand-in; at the scene's end, control returns and the first stick input moves Amos or the camera on the next frame; hand-back starts from the scene's final view with no jump above 0.05 m or 1° | late release, no return, or a jump |
| Prestream | if prestream is incomplete at the trigger, the handoff waits in play at most 3 s and never starts with a fade or a missing asset | otherwise |
| Supper conversation | subtitles show speaker names; the director costs at most 0.2 ms game thread with four conversations live (when the supper holds four) | otherwise |
| Automation | 20 automated handoffs from spread positions (US-CIN-02 criterion 2) and `TNWK.Cinematics.HandoffPop` pass | any failure |

**Capture.** PresentMon and CSV for the window; handoff log with hand-in, blend time, hand-out and control-release timestamps; per-frame camera transform; joint-pop recorder output; a recording of one handoff per cell.

**Accessibility variants.** Subtitles on (default) through the scene; camera shake off and head bob off (US-GPL-07 comfort settings), where the blend must be unchanged apart from shake; field of view at 70°, 80° and 100°, where the blend must still meet every criterion above.

### T8: Accessibility and controller

**Purpose.** Prove that holds adjust from 0.3 to 2.0 s and work as toggles, that subtitles show speaker names, and that T1 to T7 all pass on a DualShock 4 and on keyboard and mouse.

**Requirements:** INT-12, INT-13, INT-14, D-CH-08, D-CH-10, D-CH-18, INP-01, INP-03, INP-04, INP-05, INP-06, INP-07, INP-08, INP-09, DLG-14. **Stories:** US-UI-01 criteria 1 to 4 and 7, US-UI-02 criteria 1, 4 and 7, US-ENG-05 criteria 1, 3 to 7, US-ANI-05 criterion 7, US-GPL-07 criteria 1, 3 and 7.

**Preconditions.** Non-Steam packaged build; fresh profile; input-device log on (including HID output reports for the light bar and rumble). Hold time, toggle and assist mode are set through the settings screen where the build has one; the settings screen is US-UI-05 (M2), so at M1 QA needs a Test-build way to set them (see section 6).

**Part A: input matrix.** Run T1 to T7 in full, three times per cell, in each of `DS4USB` (both controller models across the runs), `DS4BT` and `KBM` (no controller connected). Every pass criterion of T1 to T7 must hold in every cell.

**Part B: holds and toggles.** On the DualShock 4 and then on keyboard and mouse:
1. Fresh profile: confirm the default hold is 0.8 s (arc closes at 0.8 s within one frame).
2. Set hold to 0.3 s. Lift one pin (T3). Measure from press to completion in the input log.
3. Set hold to 2.0 s. Lift the other pin. Measure.
4. Set one intermediate value (1.2 s). Pick up the table. Measure.
5. Turn toggle on for the primary verb. Confirm the prompt label reads `Toggle`. Press once to start `Carry`; press once more to release. Run T3 with toggle on.
6. Check that no P01 interaction needs more than one press within one second, with hold or toggle.
7. Release a held `Lift the pins` half way and re-hold: progress pauses and resumes from where it stopped.

**Part C: assist mode.** With assist on, complete carry, `Turn`, both pins, the door, and the card on each device with one held input each (US-ANI-05 criterion 7).

**Part D: symbols and devices.**
1. During a whole DS4 run of T1 to T7, no key or mouse symbol appears in any frame (frame dump or recording reviewed).
2. With a prompt showing on the DS4, press any key: every visible symbol switches to key and mouse symbols on the next presented frame. Move the mouse 49 px in total: nothing switches. Move it 50 px: it switches. Press any DS4 button: it switches back on the next frame.
3. Rebind the primary verb to another key, save and restart: the prompt shows the new key's printed label; reset to default restores the default exactly; a conflicting binding is reported with both actions named.
4. Unplug the USB DS4 mid-carry, then plug it back in; switch a Bluetooth DS4 off and on: input resumes within 2 s without a restart.
5. Light bar: across the whole session the colour does not change with game state (INP-05); the HID output log shows no light-bar change other than at session start.
6. Rumble: load meets frame, pin comes free and stumble each have a distinct pattern; rumble scale 0 sends no motor output.
7. Touchpad (`TOUCH` cell): with no controller connected, open, scroll and close the journal, the map and a document with the laptop touchpad alone (INP-09), if the M1 build has them; otherwise record *not in build* and carry the check to M2.

**Part E: subtitles.** On a fresh profile, subtitles and captions are on before any setting is touched, and every story line in P01 and the supper shows its speaker's name (US-UI-02 criterion 1).

**Pass criteria.**

| Check | Pass | Fail |
|---|---|---|
| Matrix | T1 to T7 pass in `DS4USB`, `DS4BT` and `KBM` | any cell fails any test |
| Hold accuracy | at 0.3, 0.8, 1.2 and 2.0 s, completion and arc closing within one frame (33.3 ms) of the setting | outside one frame |
| Toggle | one press starts, the next releases, label reads `Toggle` | otherwise |
| No mashing | no interaction needs more than one press within 1 s | any |
| No failure by timing | releasing early never fails or resets an interaction below its last stable state (INT-13) | any failure or reset |
| Assist | every M1 interaction completes with one held input on both devices | any needs more |
| Symbols | no wrong symbol set in any frame; switch on the next frame; 49 px no switch, 50 px switch | any |
| Remap | binding holds after restart; conflicts named; reset exact | otherwise |
| Hot-plug | input resumes within 2 s | longer, or a restart needed |
| Light bar | never changes with game state | any change |
| Rumble | distinct patterns; scale 0 is silent | otherwise (rumble is Should: report, do not gate, except scale 0 which is gated) |
| Subtitles | on by default, speaker names on every story line | otherwise |
| Steam cells | *Not applicable at M1* until the owner decides distribution; then run the same matrix in the Steam build with Steam Input (US-ENG-05 criterion 2) | — |

**Capture.** Input-device log; HID output log; a frame dump or recording of one full DS4 run for the symbol check; settings used per run in the header.

### T9: Players

**Purpose.** Prove that at least 18 of 20 first-time players finish P01 without instruction in under 6 minutes and can say something specific about how Amos and Nell get on.

**Requirements:** INP-02, D-CH-10; STORY_BIBLE.md P01 and "First playable slice". **Stories:** US-QA-04 criteria 1 to 5.

**Preconditions.**
- The P01 prototype in a packaged **Playtest** configuration (US-QA-04: `UTNWKPlaytestSubsystem` logs session start at first control, the start of the supper handoff as "finished", prompts shown per verb, and pauses, to a local file with no network), on the reference laptop, Laptop preset, plugged in, warmed for 20 minutes by the replay loop before the first session; back-to-back sessions keep it warm, and a gap of more than 10 minutes means a new 20-minute warm-up.
- Non-Steam build, so no account data is touched.
- Fresh profile per player: default hold 0.8 s, toggles off, assist off, subtitles on.
- The owner's answer on who may play and in which jurisdiction (US-QA-04 open question) is recorded before recruiting.
- Consent form signed (section 3.9.1). The dry run with two team members has been done.

**Participants.** 20 adults who have not seen the build, the dialogue draft or the bible, identified only by codes such as `PT-014`. Device: the player's choice between the DualShock 4 and keyboard and mouse, recorded per participant. *Proposed (QA):* recruit so that at least 5 play on keyboard and mouse, matching the slice test's rule, but the T9 verdict counts all 20 together.

#### 3.9.1 Consent and data

Before play, each participant signs a form, carrying the "unofficial fan concept" line, that states what is recorded, why, who sees it, how long it is kept, and that they may stop or withdraw without giving a reason. Screen, voice and face recording are **separate opt-ins**; a participant who declines all three still plays and counts. The results store holds only the participant code, the screener answers the test needs, timings, event logs, scores and anonymised answers. Contact details stay with the recruiter and are deleted within 30 days; recordings are deleted after 90 days, or within 7 days of withdrawal. The audit script runs after every session and fails on any field outside the allow-list. No hardware IDs, user names or addresses are logged. The debrief never asks players to rate Amos morally or to score a relationship.

#### 3.9.2 Session steps

1. Seat the participant at about 60 cm from the laptop with the device they chose. Read the opener exactly: "This is an early prototype of a game. Please play it as you would at home. I can't help or answer questions while you play; I'll ask you a few questions afterwards." Nothing else.
2. Start the session from the front end or the start map; the subsystem starts the clock at first control.
3. The moderator watches silently and logs any intervention of any kind (a hint, a gesture, answering a question, pointing at the screen, a technical reset). **Any intervention means that player does not count as finishing without instruction**, whatever happens after.
4. If the participant asks for help, answer only: "Do whatever you think makes sense." Log it as a question, not an intervention, unless more is said.
5. The session counts as finished at the start of the supper handoff (T7's hand-in). Let the supper play out.
6. If the participant has not finished at 12 minutes, thank them and end the play portion; they have not finished in under 6 minutes, and their debrief still runs. *Proposed (QA).*
7. Debrief, one question at a time, without prompting names or traits: (a) "Tell me about the two people you played with." (b) "How would you describe the way they get on?" (c) "Was there anything you didn't know how to do?" (d) "Was there anything you'd change?" Record answers as anonymised text.

#### 3.9.3 Scoring

- **Finish:** finished, without any logged intervention, with session time under 6 min 00 s from first control to the start of the supper handoff.
- **Specific:** the answer to (a) or (b) names or describes something the player saw or heard in P01 about how Amos and Nell are with each other (for example, a moment, an exchange, or a way they behaved), rather than a generic description that would fit any pair. Two raters score each answer independently against a rubric whose model answers **the writers approve** before the first session; a third rater resolves disagreements. QA does not write model answers, so the rubric adds no story fact.
- **Pass:** at least 18 of 20 players both finish and give a specific answer. 17 or fewer fails T9.
- **INP-02 report:** per P01 verb (`Carry`, `Turn`, `Set down`, `Lift the pins`, the card verb), how many players used it without a prompt after first use. Reported, not part of the T9 gate.

**Capture.** Playtest log per participant; intervention log; scores from each rater; screen recording only for participants who opted in.

**Accessibility variants.** If a participant asks to change a setting before play (text size, hold time, toggle, device), allow it, record it and still count them; the setting change is not an intervention.

### T10: Performance

**Purpose.** Prove 30 fps on the reference laptop throughout P01, including the T7 handoff, plugged in after 20 minutes' warm-up, and check it on battery power.

**Requirements:** D-CH-17, PHY-11, RIG-06, CLO-05, CIN-05, CIN-08; WORLD_STREAMING_ARCHITECTURE.md Performance targets. **Stories:** US-QA-01 criteria 1 to 3, 6 and 7; US-CIN-02 criterion 2; US-GPL-07 criterion 8; the per-system budgets in section 1.6.

**Preconditions.** Section 1 in full. A recorded-input path for P01, *Proposed (QA)* name `GP_P01_Interaction`, that plays T1 to T7 from first control through the supper and hand-back, injected through the input layer, with a fixed seed for AI and physics; a `MEASURE_START` bookmark after warm-up; a `HANDOFF_IN` and `HANDOFF_OUT` bookmark from the handoff log. All overlays off.

**Steps: plugged in (the gate).**
1. Machine state per section 1.2; reboot; wait 5 minutes.
2. Launch the build on the Laptop preset; confirm preset, 1280×720 internal, 1920×1080 output, XeSS (or TSR, recorded).
3. Loop `GP_P01_Interaction` for **20 minutes**. The harness records the GPU clock over the last 2 minutes; continue the warm-up until it varies by less than 5%.
4. Start PresentMon (section 1.4) with `--timed` covering at least three full passes of the path or 10 minutes, whichever is longer; the harness starts the CSV profiler at `MEASURE_START`.
5. Let the replay run the measured passes unattended.
6. Immediately after, without stopping the game, play one full pass by hand on the DualShock 4 and one on keyboard and mouse, measured the same way (human play reaches positions the replay does not).
7. Stop captures; save files; compute section 1.6's metrics over the whole window and separately over each T7 window (1 s before hand-in to 3 s after hand-out).

**Steps: battery (reported for M1, gated per US-QA-01 criterion 6).**
1. Charge to 100%. Unplug at the start of the session.
2. Launch. Confirm the game offers the Lowest preset (Laptop rules). Accept it.
3. Loop `GP_P01_Interaction` for 30 minutes on battery, with PresentMon and the CSV profiler on for the whole 30 minutes (no warm-up is discarded on battery; the run measures the sustained case from unplugging).
4. Record battery percentage at start and end, the power source and thermal state from the CSV.
5. Repeat once on the Laptop preset on battery for 30 minutes, **reported, not gated**.

**Pass criteria (plugged in).**

| Check | Pass | Fail |
|---|---|---|
| Frame rate and pacing, whole window | section 1.6: average 29.9 to 30.1 fps; p99 present interval ≤ 34.3 ms; worst ≤ 66.7 ms; missed refreshes ≤ 0.5% and never two in a row; no early frame; SD ≤ 1.0 ms (warn to 2.0 ms) | any fail row |
| T7 windows | engine work time never above 33.3 ms; zero missed refreshes | any |
| GPU rows, threads, draw calls, triangles | inside section 1.6's budget table; warn above 85% | any above budget |
| Memory | peak process memory under 10 GB; each category within its plan | 10 GB or more |
| Character systems | each per-system budget in section 1.6 met, with physical animation slots never above 6 on Laptop | any above budget |
| Warm-up | 20 minutes completed; GPU clock varied under 5% over the last 2 minutes; thermal state recorded | not met (the run is not evidence) |
| Machine | registered reference unit; driver 32.0.101.7077; packaged Test build | otherwise (the run is not evidence) |

**Pass criteria (battery, Lowest).** The 30 fps cap holds for the full 30 minutes with p99 present interval ≤ 34.3 ms and no frame above 66.7 ms. The Laptop-on-battery figures are reported with the result.

**Capture.** All section 1.7 files for each run; an Insights `DIAG` run afterwards if anything warns or fails.

**Accessibility variants.** One extra measured pass with subtitles on (default), high-contrast outline on and hold toggles on, to show the accessibility features do not cost the frame rate (UI-01's outline budget is 0.15 ms GPU).

---

## 4. M1 exit sign-off checklist

M1 closes only when every row passes in a packaged build on the reference laptop, plugged in after 15 minutes (20 minutes for every P01 row), with section 1.1's conditions (README, Milestones and Definition of Done). Each row links a run ID and the QA signature date.

### 4.1 The world architecture's seven first-deliverable criteria (Mercy's yard in two states)

The two states: **P01** (Spring; clock 16:30 to 20:30 scripted; Clear; layers Unfinished, OldWindows, `S_Leaf`; targets sky #B9CFDC, key #E8B872, ground #6B4A2F) and **C4_04** (late summer into early autumn; 18:00 to 19:30; Rain, full overcast; layers PressRoom, NewWindows, Aftermath, `S_Leaf`; targets #7B8288, #9A8D7E, #3A3633). Switch with `tnwk.Story.Beat P01` and `tnwk.Story.Beat C4_04`.

| # | Criterion | Procedure | Pass | Stories | Run ID | Signed |
|---|---|---|---|---|---|---|
| FD1 | Switching in either direction completes behind a fade in 1.5 s or less | 10 switches each way from the yard; time from the cover being fully shown to the swap-complete event | every switch ≤ 1.5 s | US-WLD-02, US-UI-04, US-WLD-03 | | |
| FD2 | The never-in-view overlay records no violations during a scripted walk while switching | US-QA-02's transition walk on the reference laptop: switches behind cover and an outcome set in free roam | zero changes inside the frustum within 60 m; each cover swap ≤ 1.5 s | US-WLD-03, US-QA-02 criterion 4 | | |
| FD3 | Look cams on Laptop within OKLab 0.10 per band of their targets, no override active; High within 0.05 of Laptop | US-REN-05 capture of both look cams, 1080p SDR after tone mapping, bands sky (top 20%), key (around 58%), ground (bottom 40%) | every band ≤ 0.10 on Laptop; High ≤ 0.05 of Laptop per band | US-REN-05, US-QA-02 criterion 6 | | |
| FD4 | P01's supper lamps all use the kerosene preset; no light outside the Fire System in the ember range; at most four lamps cast shadows on Laptop | Light census at the P01 supper look cam and during T7 | all three hold | US-REN-02 | | |
| FD5 | Rain builds wetness on the yard and it dries afterwards; puddles and eave drips appear and fade | C4_04 rain from dry, then clear weather; time-lapse the clock | wetness rises, puddles and drips appear, then fade on drying (about two game hours in sun) | US-WLD-06 | | |
| FD6 | Plugged in after 15 minutes: 30 fps locked with p99 within 33.3 ms, inside the Laptop GPU and CPU budgets, process under 10 GB | Section 1 protocol on a scripted yard walk in each state, with switches | section 1.6 pass in both states | US-QA-01, US-ENG-03 | | |
| FD7 | Saving in one state and loading recomputes the same layers, variants, weather and wetness | Save in each state (with wetness above zero in C4_04), quit to the front end, load | identical layers, variants, weather and wetness; the save holds no layer or variant state | US-NAR-03, US-QA-02 criterion 5 | | |

Also required for M1 by US-QA-02's test plan: sweep criteria 1 (layers equal the independent evaluator's set for P01, C4_04 and every beat between, no exclusivity group with two active layers) and 2 (engine `Resolve` equals Node `World.resolve` for every object in every case).

### 4.2 P01 prototype tests T1 to T10

| Test | Pass in | Automation companions (same build) | Stories signed with it | Run IDs | Signed |
|---|---|---|---|---|---|
| T1 Paired carry | `DS4USB`, `DS4BT`, `KBM` | `TNWK.Carry.Yard100`, `TNWK.Anim.CarryHands1000`, `TNWK.Anim.ApproachSlide` | US-ANI-05 c1; US-ANI-03 c1–c3; US-GPL-07 c1–c2 | | |
| T2 Doorway fit | all three cells | `TNWK.Carry.Doorway100` | US-ANI-05 c2; US-UI-01 c1 | | |
| T3 Door removal | all three cells | `TNWK.Carry.Pins` | US-ANI-05 c3; US-UI-01 c1, c3 | | |
| T4 Through and level | all three cells | `TNWK.Carry.ShortLeg50`, `TNWK.Carry.Interrupt` | US-ANI-05 c4–c5 | | |
| T5 Interrupted conversation | all three cells | US-AUD-03's 100-run T5 test, 200-interruption test, per-source tests | US-AUD-03 c1–c4; US-UI-02 c1, c4 | | |
| T6 Physical reaction | all three cells | `TNWK.Phys.BumpRecover200`, `TNWK.Phys.StrengthPop`, `TNWK.Phys.FallThreshold`, `TNWK.Phys.Fallback` | US-ANI-04 c1–c3, c7 | | |
| T7 Seamless handoff | all three cells | `TNWK.Cinematics.HandoffPop`; 20 spread handoffs | US-CIN-02 c1–c4, c6; US-GPL-07 c6 | | |
| T8 Accessibility and controller | `DS4USB` (both models), `DS4BT`, `KBM`, `TOUCH`; Steam cells when decided | `TNWK.Carry.NoFailBot`, `TNWK.UI.Prompt.HoldPolicy`, `TNWK.UI.Prompt.SymbolSwitch` | US-UI-01 c1–c4, c7; US-UI-02 c1, c4, c7; US-ENG-05 c1, c3–c7; US-ANI-05 c6–c7; US-GPL-07 c3, c7 | | |
| T9 Players | 18 of 20 | Playtest log audit | US-QA-04 c1–c5 | | |
| T10 Performance | plugged in (gate); battery Lowest (US-QA-01 c6) | Nightly `GP_P01_Interaction` | US-QA-01 c1–c3, c6–c7; US-CIN-02 c2; US-GPL-07 c8; budget criteria of US-ANI-03, -04, -05, US-AUD-03, US-UI-01, US-ENG-05 | | |

### 4.3 Definition of Done checks for each M1 story

For every M1 story signed: code reviewed by a second engineer; automated tests merged and passing in CI; every acceptance criterion signed by QA with packaged-build evidence from the reference laptop; budgets measured plugged in after 15 minutes (20 for character-pipeline stories) with numbers recorded on the story; no `TEMP_` asset reachable from a Shipping configuration (the P01 prototype's `TEMP_` motion and voice are allowed in the prototype only, D-CH-16); the owning source document updated and its rendered page rebuilt by its script.

### 4.4 Sign-off statement

> M1 exit: all seven first-deliverable criteria and P01 tests T1 to T10 pass on build `<BuildID>`, content `<version>`, on reference unit `<fingerprint>`, driver 32.0.101.7077, plugged in after 15 minutes (20 for P01). Evidence: run IDs listed in section 4. Open items carried to M2: `<list>`. Signed `qa-performance`, `<date>`.

---

## 5. Results templates

### 5.1 Run header (`<RunID>_header.json`)

```json
{
  "runId": "",
  "evidence": true,
  "test": "T10",
  "build": { "id": "", "configuration": "Test", "contentVersion": "", "engine": "UE 5.8.4 CL 58902052" },
  "machine": {
    "unit": "", "model": "Dell Latitude 5540", "cpu": "Core i7-1370P", "gpu": "Intel Iris Xe",
    "memory": "2 x 16 GB 5200 MT/s", "bios": "", "windowsBuild": "", "gpuDriver": "32.0.101.7077",
    "powerMode": "", "dellThermalProfile": "", "panelBrightnessPercent": 50, "displayScalePercent": null,
    "roomTemperatureC": null, "freeDiskGB": null
  },
  "settings": {
    "preset": "Laptop", "output": "1920x1080", "internal": "1280x720", "upscaler": "XeSS",
    "presentMode": "", "holdSeconds": 0.8, "toggle": false, "assist": false, "subtitles": true,
    "highContrast": false
  },
  "input": { "cell": "DS4USB", "controllerModel": "", "steamBuild": false, "layoutNotes": "" },
  "power": { "source": "AC", "batteryStartPercent": null, "batteryEndPercent": null },
  "warmup": { "minutes": 20, "start": "", "end": "", "gpuClockVariationLast2MinPercent": null, "thermalState": "" },
  "tools": { "presentMon": "2.6.1", "presentMonHelpFile": "presentmon_help_2.6.1.txt", "csvProfiler": true, "insights": false },
  "tester": "QA-xx",
  "notes": ""
}
```

### 5.2 Performance result (`<RunID>_result.json` summary, one row per metric)

| Metric | Value | Threshold | Verdict (pass, warn, fail) |
|---|---|---|---|
| Average fps | | 29.9–30.1 | |
| p99 present interval (ms) | | ≤ 34.3 | |
| Worst frame (ms) | | ≤ 66.7 | |
| Missed refreshes (% and longest run) | | ≤ 0.5%, never 2 in a row | |
| Early frames | | 0 | |
| Pacing band (% within 33.3 ± 1 ms) | | ≥ 99.5% | |
| Present interval SD (ms) | | ≤ 1.0 (warn ≤ 2.0) | |
| GPU rows (nine plus `Unassigned`) | | section 1.6 | |
| Game, render, RHI thread p50 and p99 (ms) | | 20, 20, 12 | |
| Draw calls, triangles (p99) | | 2,500; 2.5 M | |
| Peak process memory (GB) and categories | | < 10 GB; plan | |
| Per-system budgets | | section 1.6 | |
| T7 windows: max work time, missed refreshes | | ≤ 33.3 ms; 0 | |

### 5.3 Functional result (one per test, per cell)

| Field | Entry |
|---|---|
| Test and cell | for example T3, `DS4BT` |
| Run IDs (3) | |
| Build and content | |
| Settings | hold, toggle, assist, subtitles, high contrast |
| Each pass criterion | measured value, verdict |
| Automation companion run | nightly run ID, verdict |
| Defects filed | ID, owning story |
| Verdict | pass or fail |
| QA signature and date | |

### 5.4 T9 summary

| Field | Entry |
|---|---|
| Round and build | |
| Participants | 20 codes; device per code |
| Finished without instruction under 6:00 | count of 20 |
| Specific answer (after rater resolution) | count of 20 |
| Both | count of 20 (pass at 18) |
| Rater agreement before resolution | percentage |
| Interventions logged | count, by type |
| INP-02 per verb | used without prompt after first use, count per verb |
| Audit script | pass or fail per session |
| Withdrawals and deletions | count; deletion dates |

### 5.5 STATUS.md evidence string

Given to each owning department for its own row (section 1.7):

```text
<RunID>; build <BuildID>, content <ver>; Latitude 5540 #<unit>, drv 32.0.101.7077, <AC|BAT>, <warm-up> min; <test>: <headline numbers>; QA sign-off <date>
```

---

## 6. Gaps in the source documents

These must be resolved before the matching test can be signed. Each names who should fix it. QA does not edit their documents.

| # | Test | Gap | Who should fix it |
|---|---|---|---|
| G1 | All | Which map is the M1 P01 evidence map: US-ANI-05's grey-box `TM_P01_Carry` or the Mercy yard World Partition map at beat P01. The first deliverable and the P01 prototype are separate deliverables in the sources | `producer` with `character-animation` and `world-streaming` |
| G2 | T8 | Hold time (0.3 to 2.0 s), toggles and assist mode must be set at M1, but the settings screen is US-UI-05 (M2). No story names a Test-build console variable or debug panel for them | `ui-ux` (US-UI-01) with `engine-platform` (US-ENG-05) |
| G3 | T8, all KBM runs | The default keyboard and mouse layout is not written down (INP-08 asks for one; DESIGN.md gives example keys only) | `engine-platform` (US-ENG-05) with `ui-ux` |
| G4 | T4, T8, T9 | The verb and button for folding and placing the card are not named; the verb list has `Fold` but no placing verb, and INP-02 does not assign it | `character-animation` (US-ANI-05) with `ui-ux` |
| G5 | T4 | "Visibly rocks" and "stops the rock" have no numbers; QA proposes 3 mm corner travel and under 0.5 mm after the card | `character-animation` (US-ANI-05) to confirm against the short-leg geometry |
| G6 | T6 | "A hard bump" has no force; the threshold lives in `DA_BalanceTuning`, which is not yet published, and no recovery time is stated (QA proposes 1.5 s). No story names an impulse tool for manual runs | `character-animation` (US-ANI-04) |
| G7 | T1 | Partner lag (≤ 150 ms) has no stated measurement method, and the 3 cm hand-error ceiling is stated only for the single-carrier test | `character-animation` (US-ANI-05) |
| G8 | T3 | The source does not say whether the player helps carry the door or only Nell moves it, or how long Nell may take to steady it | `character-animation` (US-ANI-05); scene intent from the writers |
| G9 | T5 | The bicker's range is not given (DLG-06's 12 m is for riding). "Walking 15 m away" needs a set-down first, which is itself an interruption source; the procedure separates them, but the conversation data should state its range | `audio-dialogue` (US-AUD-03) |
| G10 | T2, T5 | Barks on blocked loads (DLG-12) and talking-while-working gestures (DLG-07) are US-AUD-04, an M2 story; at M1 they are reported, not gated. INT-05 lists "a bark" as one possible reaction | `producer` to confirm the M1 scope |
| G11 | T7 | "No fade" has no luminance test; QA proposes no frame below 50% of the pre-hand-in mean | `cinematics` (US-CIN-02) |
| G12 | T10 | The battery half needs the Lowest preset at M1, but the first deliverable lists Lowest as optional, and the floor machine is an M4 item | `producer` with `engine-platform` (US-ENG-02) |
| G13 | T10, FD6 | Warm-up differs by source: README milestones say 15 minutes; T10, US-QA-01 and the Definition of Done say 20 for character-pipeline tests. This document uses 20 for every P01 run and 15 for FD6 | `producer` to state it in the M1 exit row |
| G14 | T10 | Pacing thresholds differ: US-ENG-03 asks at least 99% of intervals within 1 ms; US-QA-01 allows at most 0.5% misses. "p99 within 33.3 ms" needs a timer tolerance. QA owns the thresholds and has set them in section 1.6; `perf_thresholds.json` must match | `qa-performance` (this document; confirm with `technical-director`) |
| G15 | T10 | US-ENG-03 equates XeSS Quality with 1280×720 internal, but Intel's current guide gives Quality a 1.7× ratio (about 1129×635 at 1080p); the 720p target must be kept and the mode label resolved | `engine-platform` with `technical-director` (`M0_PREREQUISITES.md` review risk) |
| G16 | T10 | PresentMon capture failed non-elevated with trace access denied. Evidence runs need elevation or membership of *Performance Log Users* on the owner's machine | The owner, with `tools-pipeline` for the unattended nightly job |
| G17 | T10 | The P01 golden path (`GP_P01_Interaction`, proposed here) is not in US-QA-01's named paths; US-QA-01 lists per-mission P01 runs only as extension headroom | `qa-performance` (US-QA-01) |
| G18 | FD3 | High within OKLab 0.05 of Laptop cannot be signed until a High reference PC is chosen | The owner (`M0_PREREQUISITES.md`, High reference PC) |
| G19 | T8 | Steam-build cells depend on the distribution decision (`HANDOFF.md` §6 item 4) | The owner |
| G20 | T9 | Who may play and under which data-protection law; the T9 rubric's model answers | The owner; the writers |
| G21 | T9 | T9 sets no device split; QA proposes at least 5 of 20 on keyboard and mouse, reported only | `producer` to accept or drop |
| G22 | T10 | The exact PresentMon 2.6.1 option names and CSV column names must be confirmed from `--help` and a sample capture on the laptop before the first evidence run | `qa-performance`, on the laptop |
