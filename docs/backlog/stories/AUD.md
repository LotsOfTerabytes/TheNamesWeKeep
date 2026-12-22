# Audio and dialogue stories

Owned by the `audio-dialogue` agent. The department integrates the audio middleware (Wwise under D-CH-06, FMOD as the fallback) within its memory and CPU share on the reference laptop; builds the soundscape that tells the season, the weather and the hour, the signature sounds the story repeats across years, and music that never judges a choice; owns the line database, screenplay import and localisation; and runs the one conversation director (D-CH-05) that schedules every line, interrupts at phrase marks, resumes with each character's own bridge lines, and handles concurrent, riding and working conversations and barks.

## US-AUD-01: Audio engine, voice streaming and soundscape

- **Department:** Audio and dialogue (`audio-dialogue`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-CH-06, D-CH-13, D-CH-17, D-WS-04, DLG-14, INT-09; CHARACTER_PIPELINE_REQUIREMENTS.md §6; WORLD_STREAMING_ARCHITECTURE.md §4; WORLD_STREAMING_ARCHITECTURE.md §5; WORLD_STREAMING_ARCHITECTURE.md, Performance targets; STORY_BIBLE.md, How attachment is earned
- **Missions:** all

**Story.** As a player on the reference laptop, I want Mercy and the valley to sound like the season, the weather and the hour, and the press roller, the spoon on the cup, the bar dropping and the badly closing door to always sound like themselves, so that I hear time pass and recognise the sounds the story repeats, without audio costing the frame.

**Context.** The bible earns attachment through "repeated sound and action"; after Bea dies Tom calls the meeting himself, so the spoon in C4_04 must sound like the spoon at the P01 supper. D-CH-06 (Wwise, FMOD fallback) is still Proposed, so week one measures both. The memory plan gives audio 0.5 GB but sets no CPU share; this story proposes one. M1's exit, Mercy's yard switching between P01 (spring, clear) and C4_04 (rain, overcast), is the soundscape test.

**Scope.**
- A week-one spike: Wwise and FMOD each in a packaged UE 5.8.x build playing one 40-sound set, with a decision record (cost, latency, plugin status, licence).
- `ITNWKAudioBackend` in `TNWKAudio` (post, stop with fade, parameters, marker callbacks, prefetch, language); nothing else includes middleware headers.
- Voice streaming: Opus from the SSD with a 250 ms prefetch for every queued line; resident, per-zone, per-mission and per-language banks.
- `UTNWKSoundscapeSubsystem` and `DA_Soundscape_<Location>`: layers by location volume, season, weather (rain by roof material, wind, thunder after lightning) and hour.
- Rooms and portals for Mercy's interiors, portal openness from door variants such as `mercy.reading_room.door`.
- `DA_SignatureSound` for the four signature sounds: one source each, six or more takes, fired only from interactable events (INT-09).
- `UTNWKMusicDirector`: states from mission stage, activity, location and clock, never from a choice or outcome.
- Story-critical caption events (DLG-14) for `ui-ux`, each with a localisation key.

**Acceptance criteria.**
1. Given the spike, when both middlewares run the 40-sound set in a packaged build on the reference laptop, then a decision record with measured audio-thread time, memory and stream latency reaches `technical-director` and the owner by the end of week one, and D-CH-06 changes status only on the owner's word.
2. Given the M1 yard build plugged in after 15 minutes, with supper ambience, nine queued voices and heavy rain, when profiled, then audio memory is at or under 0.425 GB, the game-thread share of this story averages at or under 0.38 ms (p99 0.8 ms), and each 1,024-sample buffer processes in at or under 7 ms with zero underruns.
3. Given a queued line with 250 ms prefetched, when the director requests it, then playback starts within 50 ms (150 ms unprefetched), and a 60-minute dialogue soak has zero stream starvations.
4. Given the yard switching from P01 to C4_04 behind a US-UI-04 cover, when the cover lifts, then the ambience crossfade has finished, birdsong is absent and the logged layer list matches the C4_04 target; in free roam, hour beds crossfade over at least 4 game minutes with no step above 3 dB.
5. Given each signature sound triggered 50 times, when logged, then no take plays twice in a row, every trigger came from an interactable event, and lint fails any mission script, level or Blueprint posting a signature or voice event directly.
6. Given a death marker in a C4_03 test scene, when it fires, then music short-term loudness rises by no more than 1 LU over 10 s; after a resolved choice the music state holds for 10 s; and lint fails any music trigger bound to a choice or outcome.
7. Given a tagged story-critical sound (the spoon on the cup, the bar dropping, the press roller, the badly closing door), when it becomes audible, then a caption event with text key, direction and 1.5 s minimum display reaches `ui-ux` within 33 ms.

**Technical approach.**
- Opus voice, Vorbis streams and ADPCM for short frequent effects, since decode cost matters on a 28 W chip; the audio thread prefers efficiency cores.
- The soundscape only reads `IStoryState` (`StoryDate`, `Resolve`), the Atmosphere inputs (season profile, weather, location volume) and the clock.
- Ambience changes join the Cover API swap and report ready to `EndCoverWhenReady`, so nothing changes audibly in view (D-WS-04).
- Laptop voice limits: 48 physical, 160 virtual; dialogue never steals from dialogue.
- Music states `Explore`, `Ride`, `Work`, `Supper`, `Tension`, `Danger`, `Memory1891`, `Hold`, `Silence`; the score is original; authored deaths (D-CH-13) send the marker.

**Budgets and headroom.**
- Budget: audio's 0.5 GB line, landing at or under 0.425 GB (banks 150 MB, streams 64 MB, voice buffers 48 MB, middleware pools 80 MB, line data and lip-sync curves 40 MB, 43 MB spare). Audio and dialogue get 1.0 ms of the 20 ms game thread (WORLD_STREAMING_ARCHITECTURE.md, CPU allocation, proposed by technical-director), split 0.45 ms to this story (including 0.1 ms for the music director, US-AUD-05), 0.25 ms to US-AUD-03 and 0.30 ms to US-AUD-04; this story lands at or under 0.38 ms; the audio thread at most 35% of each 21.3 ms buffer.
- Capacity headroom: 72 mission banks and 14 location sets (twice today's 36 and 7); 12 concurrent streams against today's worst case of 6.
- Extension headroom: new weather, seasons (the 1910 profile), places, signature sounds and music states are data; another middleware or a UE6 port replaces the backend only.
- Schedule headroom: the high estimate of 10 covers a Wwise plugin lagging the 5.8.x patch policy, forcing FMOD, and a second pass on rain against roof materials.

**Test plan.**
- Automation `TNWK.Audio.Backend` runs the 40-sound set in CI per change.
- QA profiles the yard build with US-QA-01's harness and records the numbers on the story.
- Map `FT_Soundscape_Yard` cycles hours, weather and the P01 to C4_04 switch against target layer lists.
- A music-bus loudness probe runs criterion 6; seeded lint failures prove the rules.

**Out of scope.**
- Lines, scheduling and barks (US-AUD-02 to US-AUD-04); drawing captions (US-UI-02); weather and seasons (US-WLD-05, US-WLD-06); composing and recording.

**Risks and open questions.**
- Risk: the Wwise plugin lags 5.8.x. Mitigation: backend interface and FMOD fallback, decided in week one.
- Risk: the soundscape reads `IStoryState`, the Atmosphere inputs and interactable events, but the map lists only US-ENG-01; it starts on a test provider. US-NAR-01 (M0) is requested as a start dependency; US-REN-01 and US-ANI-02 are integration dependencies, proposed to the producer, so criteria 4 and 5 are signed after both land while the start does not wait (adding them as start dependencies would push the M1 critical path from about 36 to about 48 likely weeks). Audio-dialogue is now a consumer of the Atmosphere inputs in the contracts table.
- New detail for the writers: the badly closing door is proposed as the reading-room door once rehung after P01.
- Question for the owner: confirm Wwise (D-CH-06) and its licence terms.

## US-AUD-02: Line database, screenplay import and localisation

- **Department:** Audio and dialogue (`audio-dialogue`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-AUD-01, US-TLS-01
- **Traces to:** DLG-10, DLG-11, DLG-13, D-CH-05, D-CH-16, D-WS-02; CHARACTER_PIPELINE_REQUIREMENTS.md §6; DIALOGUE_DRAFT.md, How to read this draft; DESIGN.md, Subtitles
- **Missions:** all

**Story.** As a writer and as an audio engineer, I want every line held in one database imported from screenplay text, with stable IDs, phrase marks, recording status and localisation, so that the script can pass 100,000 lines and change daily without breaking recorded audio, IDs or the story's facts.

**Context.** DLG-13 asks for screenplay import, stable IDs, recording status, missing-audio reports and localisation for 100,000+ lines. Today's script, `docs/DIALOGUE_DRAFT.md` draft 1, has 36 scenes, 437 spoken lines from 25 speakers, 11 choices, 22 variants and lines marked "(fixed line)". Under DLG-10, lines depend on outcomes and facts: after C2_05 Nell is Duarte (`nell.surname`), and "wages returned" maps to `c1_01.wage_packets`. Conditions never alter a fact (D-WS-02). D-CH-16 lets P01 run on `TEMP_` text-to-speech voice.

**Scope.**
- Source format: the draft's Markdown conventions (`**SPEAKER:** text`, stage directions, `> **Choice: ...**`, `> **Variant, ...:**`, `(fixed line)`) plus annotations for beats, bridge lines, conditions, gesture hints, addressee and delivery, documented in `ScriptFormat.md`.
- `UTNWKScreenplayImporter` on US-TLS-01's framework in `TNWKDataImport`: parses, assigns IDs, writes each back as a trailing `^p01_nell_0010` tag, diffs and reports.
- IDs `<context>_<speaker>_<sequence>`: never reused, retired when deleted.
- `UTNWKLineDatabase`: compiled chunks `DA_Lines_<chunk>` per mission, companion arc, zone and bark set; each record holds ID hash, speaker, text key, audio per language, duration, phrase marks and word boundaries per language, delivery, gesture hint, addressee, condition and flags.
- A condition language over `IStoryState` (`Fact`, `Outcome`, `Band`, `CurrentBeat`, `StoryDate`), compiled at import, evaluated with const access.
- Name references: lines tagged as naming Nell select the writer's Duarte variant after C2_05.
- Recording status per line and language (`Draft`, `Locked`, `Temp`, `Recorded`, `Edited`, `Implemented`, `Approved`, `Stale`) and nightly missing-audio reports by mission, character and language.
- An alignment tool writing word boundaries and phrase marks into audio as cue markers, with hand override.
- Localisation: subtitles through Unreal's gather to PO files keyed by line ID; voice as per-language banks; a pseudo-language.
- The `TEMP_` voice generator: offline text-to-speech producing `TEMP_VO_<lineId>`, one preset per speaker.
- Lint rules for US-TLS-02: ID, speaker and subtitle on every line; at most three options; no choice timer in C2_05, C6_01 or C6_05; one speaker per bridge line; fixed lines match the bible.

**Acceptance criteria.**
1. Given the draft, when imported, then the database holds one line per spoken line (437 in draft 1, the count `tools/import-screenplay.js` reports), 36 scenes, 11 choices and 22 variants, fixed lines are flagged and locked, and an unchanged re-import alters zero IDs.
2. Given an imported script, when a writer edits, reorders, inserts and deletes lines, then survivors keep their IDs, new lines get never-used IDs, deleted IDs are retired, and edited lines with recorded audio turn `Stale`.
3. Given a 100,000-line synthetic script in five languages, when imported on the reference laptop, then import and validation finish in under 10 minutes, one changed mission reimports in under 15 s, and a 1,000,000-line runtime index answers a lookup in at most 2 µs.
4. Given a deleted recording and a `TEMP_` line, when the nightly report runs, then both are listed as missing by mission, character and language.
5. Given every condition evaluated against every golden save in `world-state/fixtures`, when finished, then every journal checksum is unchanged, the `Build.cs` checker shows `TNWKAudio` has no mission runtime API dependency, and on a post-C2_05 save every tagged line resolves to its Duarte variant.
6. Given the pseudo-language (35% longer, accented), when exported to PO and reimported, then every line round-trips, and each subtitle longer than two lines of 42 characters is split at phrase marks or listed by lint.
7. Given an unrecorded line and no network, when the generator runs, then `TEMP_VO_<lineId>` is produced with word and phrase marks, the 25 speakers sound distinct, and lint fails any `TEMP_` asset reachable from a shipping configuration.
8. Given 200 lines hand-marked by an audio editor, when the alignment tool runs, then 95% of its marks fall within 40 ms of the hand marks.

**Technical approach.**
- Re-import matches by tag, then by text similarity within the scene, then assigns a new ID; nothing is renumbered.
- Lookup is a 64-bit hash into a sorted array per chunk; chunks load off the game thread with their mission or zone.
- Conditions take `const IStoryState&` and `TNWKAudio` does not link the mission runtime API, so no condition can write (D-WS-02).
- Phrase marks default to punctuation plus pauses of 120 ms or more; writers force one with `{pm}`. Subtitles over 84 characters split at marks.
- Text-to-speech uses Windows' offline synthesis, so unreleased script never leaves the machine; its word-boundary events give word marks.

**Budgets and headroom.**
- Budget: runtime line data inside US-AUD-01's 40 MB share, landing at or under 34 MB with the current mission, two neighbours, the zone and all bark sets loaded; chunk load at most 20 ms off the game thread; lookup plus condition at most 5 µs.
- Capacity headroom: tested for 1,000,000 lines (ten times DLG-13's 100,000), 200 speakers, 20 languages, 65,535 lines per chunk.
- Extension headroom: annotations, condition functions, languages and recording states are additive; a Fountain front end or a writers' web view can feed the same importer; compiled data survives a UE6 port.
- Schedule headroom: the high estimate of 9 covers alignment accuracy on period speech and a second localisation round trip.

**Test plan.**
- Automation `TNWK.Dialogue.Import` checks criterion 1's counts and replays a scripted edit sequence for criterion 2.
- A seeded 100,000-line set imports nightly on the reference laptop.
- `TNWK.Dialogue.Conditions` compares journal checksums over the golden saves; the `Build.cs` checker runs in CI.
- QA reviews the pseudo-language, the `TEMP_` voices and the alignment sample.

**Out of scope.**
- Playback (US-AUD-03, US-AUD-04); drawing subtitles (US-UI-02); the import framework and CI (US-TLS-01, US-TLS-02); writing and recording.

**Risks and open questions.**
- Risk: conditions read `IStoryState` but no US-NAR story is a dependency; US-NAR-01 (M0) is requested in the map, and the critical path does not change.
- Question for the writers: keep the draft's Markdown or move to Fountain?
- Question for the owner: which subtitle and voice languages ship?

## US-AUD-03: Conversation director: priority, interruption and resumption

- **Department:** Audio and dialogue (`audio-dialogue`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-AUD-01, US-AUD-02
- **Traces to:** D-CH-05, DLG-01, DLG-02, DLG-03, DLG-04, DLG-08, DLG-11, INT-05, INT-10, P01 test T5; CHARACTER_PIPELINE_REQUIREMENTS.md §6; CHARACTER_PIPELINE_REQUIREMENTS.md §9; CHARACTER_PIPELINE_REQUIREMENTS.md §12
- **Missions:** all

**Story.** As a player, I want a conversation to stop at a natural point when something interrupts it and pick up with the character's own "where was I", so that Amos and Nell can bicker through the P01 carry and the talk sounds like people, not a tape.

**Context.** D-CH-05: one director schedules every line. DLG-02 stops an interrupted line at the next phrase mark or within 0.3 s; DLG-03 resumes from the last completed beat with a character-specific bridge line within 1.5 s; DLG-04 lists five interruption sources; DLG-08 asks for gaze with authored overrides such as Bertha's held look in C2_01; DLG-11 allows at most three choices, untimed in C2_05, C6_01 and C6_05. P01 test T5 interrupts the doorway bicker three ways. US-CIN-01 and US-UI-02 build on this API.

**Scope.**
- `UTNWKConversationDirector` behind `ITNWKConversationDirector`, the contract: `StartConversation`, `Interrupt(handle, source)`, `Resume`, `Stop`, `GetProgress`, `SelectChoice`; events `OnLineStarted`, `OnLineEnded`, `OnSubtitle`, `OnChoiceOffered`, `OnChoiceResolved`, `OnInterrupted`, `OnResumed`, `OnEnded`.
- `DA_Conversation` assets from US-AUD-02: participants, priority, interruption policy, resume rule, start conditions, range, beats and per-character bridge pools by conversation type.
- Priority classes `Scene`, `Story`, `Mission`, `Companion`, `Ambient`, `Bark`; one live line per speaker; a higher class claiming a participant interrupts the lower.
- Five sources: threat (ai-behaviour calls the API), higher-priority conversation, an interaction flagged `NeedsAttention` (INT-05 contact, INT-10 set-down), range (2 m hysteresis) and scene trigger (cinematics).
- Progress records (last completed beat, lines played, bridges used) and bridge selection by speaker, type and source.
- `FTNWKGazeRequest` per participant (speaker to addressee, listeners to speaker after 200 to 400 ms); authored overrides always win.
- Choices: `OnChoiceOffered` carries at most three option line IDs; `OnChoiceResolved` goes to the mission script, which calls `choose`. The director never writes story state.
- `tnwk.dlg.debug` overlay of conversations, beats, phrase marks and gaze lines.
- `conv_p01_doorway_bicker` from the P01 draft: three beats, `TEMP_` voice, at least three bridge lines each for Amos and Nell.

**Acceptance criteria.**
1. Given P01 test T5 in a packaged build on the reference laptop, driven by US-ANI-02 interactable events until US-ANI-05's carry lands, with final sign-off on the P01 prototype, when the bicker is interrupted by the doorway contact, by setting the table down and by walking 15 m away, then across 100 automated runs no completed beat replays, no unplayed beat is skipped, and every resume opens with that speaker's own bridge line.
2. Given 200 automated interruptions at random positions on recorded and `TEMP_` lines, when stops are compared with word boundaries, then each stop is at the next phrase mark, or at a word boundary within 0.3 s when no mark is that close, and none is mid-word.
3. Given an interruption that ends, when the director resumes, then the bridge line starts within 1.5 s, no bridge repeats within one conversation, and lint confirms each bridge line has exactly one speaker.
4. Given one functional test per source (threat, higher-priority conversation, attention-needing interaction, range, scene trigger), when each fires during the P01 conversation, then it interrupts and resumes as in criteria 2 and 3.
5. Given every level, Blueprint and mission script, when content lint runs, then any voice event posted outside the director fails, and the director's log holds every P01 line.
6. Given a C2_01 test scene with Bertha's authored held look, when other lines play, then the authored look wins in every frame of 20 runs and system gaze targets show in the debug view.
7. Given a three-option choice tagged C2_05, when offered, then `OnChoiceOffered` has no timer and no colour, icon or score field and waits indefinitely, and import rejects a fourth option or a timer in C2_05, C6_01 or C6_05.
8. Given the P01 supper with four live conversations, when profiled plugged in after 20 minutes, then director game-thread time is at or under 0.2 ms per frame.

**Technical approach.**
- Scheduling runs at 10 Hz on the game thread; line timing comes from backend marker and end callbacks marshalled from the audio thread.
- Stop rule from play position t: the first phrase mark in the next 0.3 s, else the first word boundary in that window, else the end of the current word; every stop fades over 30 ms.
- A beat completes when its last line ends; an interrupted beat replays from its first line after the bridge, so nothing completed repeats and nothing is skipped.
- Bridge pools and the next beat prefetch at start; resume waits 0.6 s after the source clears (threat clear for 3 s, interaction done, back in range, scene released).
- In scenes, the Sequencer track calls the director at `Scene` priority and scene time drives the line clock.

**Budgets and headroom.**
- Budget: at most 0.25 ms of the proposed 1.0 ms audio game-thread share, landing at 0.2 ms with four conversations and 16 participants; under 2 MB of state; resume designed for 0.9 s against the 1.5 s limit.
- Capacity headroom: 32 live or paused conversations, 8 audible (twice DLG-05's four), bridge pools of 32 lines per character per type.
- Extension headroom: a new source is an enum value and a data row; priority classes, conversation types and gaze rules are data; the API names a listener, not "the player", so co-op and a UE6 port need no redesign.
- Schedule headroom: the high estimate of 10 covers phrase-mark accuracy on `TEMP_` voice and integration with the paired carry.

**Test plan.**
- Automation `TNWK.Dialogue.Director` runs the 200-interruption test, the five source tests and the bridge rules headless in CI.
- The P01 map runs the 100-run sweep nightly on the reference laptop; QA watches ten runs to sign criterion 1.
- Lint fixtures seed a direct voice post, a shared bridge, a four-option choice and a timed C2_05 choice.
- QA profiles the supper with US-QA-01's harness.

**Out of scope.**
- Concurrency, riding and working talk, lip sync and barks (US-AUD-04); drawing subtitles and choices (US-UI-02); animation that applies gaze (character-animation); scenes (US-CIN-01).

**Risks and open questions.**
- Risk: bridge lines sound mechanical. Mitigation: pools per character, conversation type and source, budgeted by the writers.
- Risk: T5 needs the carry and interaction events (US-ANI-02, US-ANI-05) and gaze needs a look-at layer (US-ANI-03); US-ANI-02 is requested as a start dependency (it finishes before US-AUD-02, so the path does not change), and US-ANI-03 and US-ANI-05 are integration dependencies, proposed to the producer, that gate final sign-off of criterion 1, not the start.

## US-AUD-04: Concurrent, riding and working conversations, and barks

- **Department:** Audio and dialogue (`audio-dialogue`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-AUD-03, US-HOR-02
- **Traces to:** DLG-05, DLG-06, DLG-07, DLG-09, DLG-12, D-CH-12, RIG-04, RIG-06, HRS-08, INT-02; CHARACTER_PIPELINE_REQUIREMENTS.md §6; CHARACTER_PIPELINE_REQUIREMENTS.md §13
- **Missions:** P01, P02, C1_04, C2_03, C3_01, C4_05, C5_02, E02, E04

**Story.** As a player, I want several conversations alive at the supper table, talk that carries on while we ride and work, faces that move with every line and barks that never repeat, so that Mercy feels like a full house of people talking while they eat, ride and print.

**Context.** DLG-05 asks for up to four concurrent conversations, C2_03's supper being the hardest, with focus moving within 0.5 s. DLG-06 keeps riding talk alive within 12 m and resumes it after P02's 30 s separation; US-HOR-02 holds Rosa in formation (HRS-08). DLG-07 layers gestures over work without a hand leaving a handle. DLG-09 gives systemic lines audio-driven lip sync on the shared rig (RIG-04). DLG-12 bars a bark repeat within 10 minutes. Open question 5 in CHARACTER_PIPELINE_REQUIREMENTS.md §13 asks whether the laptop can mix four conversations at 30 fps; this story answers it.

**Scope.**
- `UTNWKConversationFocus`: a focus score per conversation from camera facing, distance and approach speed, with hysteresis; unfocused conversations duck 9 dB with a low-pass and continue in place.
- Subtitle events flagged `Focus` or `Background`, so `ui-ux` can show or hide background talk.
- Riding talk on US-HOR-02's formation and gait data: 12 m range, 2 m hysteresis; pause at a phrase mark beyond range or at a gallop; resume with a bridge line; gait-aware voice processing.
- Working talk: gesture hints filtered by the speaker's hand occupancy from interactable state; pauses at phrase marks during `NeedsAttention` steps such as lifting the pins.
- Lip sync: an offline generator turning each systemic line's audio and alignment into facial curves per language, stored with the line; a runtime fallback for `TEMP_`; jaw-only beyond 5 m where US-ANI-07 drops the face.
- `UTNWKBarkScheduler` and `DA_BarkSet`, keyed to interaction events (the table will not fit, a door comes off, someone is bumped), with cooldowns in play time; stale barks are dropped after 1 s, never queued.
- Ambient conversations for Mercy daily life at `Ambient` priority (US-AI-01 calls the API).
- A C2_03 supper test map with four `TEMP_` conversations and a mixing report.

**Acceptance criteria.**
1. Given the C2_03 test map with four live conversations, when the player turns between two groups, then focus moves within 0.5 s, the unfocused group ducks and continues, and neither conversation skips or repeats a beat.
2. Given that map plugged in after 20 minutes with ambience and music, when profiled for 15 minutes, then the frame holds 30 fps, audio stays within US-AUD-01's budgets, this story's focus, riding checks, barks and lip-sync together use at most 0.255 ms of game thread, and no stream starves; the report answers open question 5.
3. Given P02's ride, when Amos drops back beyond 12 m for 30 s and returns, then the conversation paused at a phrase mark and resumes with a bridge line within 1.5 s of closing to 10 m, at walk, trot and canter.
4. Given the P01 carry's 1,000-run test with the bicker running, when gesture hints fire, then no hint takes a hand off a handle and INT-02's 1 cm limit holds in 99% of frames.
5. Given 50 systemic lines on the shared rig, when reviewed on the reference laptop at about 60 cm, then at least 47 pass, and mouth-open onsets fall within 66 ms of audio onsets.
6. Given a scripted 30-minute session triggering each bark event at least 20 times, when the log is read, then no bark line repeats within 10 minutes of play.
7. Given an ambient conversation with Tom, when a story conversation claims him, then the ambient one stops at a phrase mark and later resumes with Tom's bridge line.

**Technical approach.**
- Focus runs at 10 Hz; ducking and filtering are bus parameters per conversation, so refocusing restarts no voices and unfocused lines keep their clock.
- Gait-aware processing is an effect chain on the rider's voice bus with breath inserts by gait phase, cheaper than recording every line per gait.
- Hand occupancy comes from character-animation's carrier slots; the director sends filtered hints, never poses.
- Lip-sync curves are generated at import, so the laptop pays only playback; the generator follows D-CH-12 and is replaced if that decision changes.
- If four voiced conversations do not fit, the fallback is three voiced plus a murmur bed, which goes to the owner first.

**Budgets and headroom.**
- Budget: at most 0.30 ms of the proposed 1.0 ms audio game-thread share for focus, riding checks, barks and lip-sync playback, landing at or under 0.255 ms at the supper by updating lip-sync curves at 15 Hz beyond 8 m; lip-sync curves of about 12 KB per line inside US-AUD-01's 40 MB line-data share; four voiced conversations plus barks within 48 physical voices.
- Capacity headroom: focus over 8 conversations (twice DLG-05's four); bark sets for 200 speakers and 400 events; cooldown history for 10,000 bark lines.
- Extension headroom: new work types, gaits, bark events and conversation types are data; a fifth conversation needs only voice budget; a UE6 port keeps the curve data.
- Schedule headroom: the high estimate of 10 covers the mixing fallback and a second lip-sync generator if D-CH-12 changes.

**Test plan.**
- QA runs the C2_03 map on the reference laptop with US-QA-01's harness for criteria 1 and 2.
- The P02 ride and P01 carry tests run nightly from M2; the carry test shares US-ANI-05's harness.
- Three reviewers score 50 lines at 60 cm; onsets are measured from curves and audio.
- The bark session and ambient interruption test run headless in CI.

**Out of scope.**
- Formation and gait (US-HOR-02); the rig and face scaling (US-ANI-07); Mercy routines (US-AI-01); captured scene faces (US-CIN-01); subtitle display (US-UI-02).

**Risks and open questions.**
- Risk: lip sync needs US-ANI-07 and working talk needs US-ANI-05, neither a map dependency; both are requested in the map (US-ANI-07 runs in parallel with US-HOR-01 and US-HOR-02, so the path does not change).
- Questions for the owner: should riding talk pause at a gallop, as proposed? If the laptop cannot mix four voiced conversations, is three plus a murmur bed acceptable?

## US-AUD-05: Score and music director

- **Department:** Audio and dialogue (`audio-dialogue`)
- **Epic:** EP-07 People: behaviour and conversation
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-AUD-01, US-NAR-02, US-HOR-01, US-UI-04, US-CIN-02
- **Traces to:** D-CH-06, D-CH-13, D-CH-16, D-WS-04, DLG-01, DLG-14, CIN-02, HRS-04; CHARACTER_PIPELINE_REQUIREMENTS.md §6; CHARACTER_PIPELINE_REQUIREMENTS.md §7; STORY_BIBLE.md, Writing and production guardrails; DIALOGUE_DRAFT.md, C4_03 and C6_05
- **Missions:** all; named P01, P02, C2_01, C2_03, C2_05, C4_03, C4_04, C6_05, E04

**Story.** As a player, I want an original score that follows place, hour, season and what people are doing, and steps back when someone speaks or dies, so that music carries the years in Mercy without ever telling me a choice was right.

**Context.** No story owned the original score the bible requires. This story completes the `UTNWKMusicDirector` stub from US-AUD-01. The dialogue draft asks for silence by name: the C2_01 corral, the hold on Nell in C2_05, "no score swell" in C4_03, the long silence before Tom taps the spoon in C4_04, and the folded cloth in C6_05. The only diegetic music is the C2_03 supper's songs.

**Scope.**
- `UTNWKMusicDirector` complete. Its only inputs: `CurrentBeat` (mission and phase), the `StoryDate` season, location volume, clock hour, weather, and activity (on foot, riding, working, at the table, under threat).
- `DA_MissionMusic_<MissionId>`: state, cues and authored `Silence` windows per phase; `DA_FreeRoamMusic`: cues per location and season, with rests.
- `DA_MusicCue`: Wwise segment, entry and exit bars, layers, stingers and provenance (composer, date, original-work statement).
- Dialogue yield: conversation director events (`OnLineStarted`, `OnLineEnded`, priority class) duck music and hold phrase changes and stingers for a gap.
- Cover and handoff sync through `AddPendingWork` and `UTNWKHandoffController` blend timing.
- A riding layer: vertical layers by gait, with hysteresis.
- `UTNWKDiegeticPerformer`: `Sung` lines from the singer, scheduled by the conversation director (DLG-01).
- `ITNWKAudioBackend` additions: `SetMusicState`, `SetMusicLayer`, `PostStinger`, bar and beat callbacks, for Wwise and FMOD.
- In-house `TEMP_MUS_` placeholder cues (D-CH-16) and a temp-music lint.
- Test map `TM_Music_Director`: ride loop, yard, supper table, death markers.

**Acceptance criteria.**
1. Given every golden save in `world-state/fixtures` with beat, date, location, hour, weather and activity pinned, when the director resolves, then state, cue and layers match across saves, and lint fails any music asset or code reading `Band`, `Outcome`, `Fact`, conduct, horse bond or `OnChoiceResolved`.
2. Given the P02 ride conversation and the C2_03 supper in a packaged laptop build, when `Story` and `Companion` lines play, then music stays at least 10 LU below dialogue, no phrase or stinger starts mid-line, held stingers drop after 1.5 s, and music recovers over at least 2 s.
3. Given Bea's death marker in C4_03, C4_04 from cover reveal to the meeting's end, and C6_05 from the fold to the transition's end, 20 runs each, when logged, then C4_03 reaches `Silence` within 2 s with no stinger or loudness rise, C4_04 and C6_05 play no score, and lint fails any stinger within 30 s of a D-CH-13 death marker.
4. Given the yard switching from P01 to C4_04 behind a US-UI-04 cover, when it runs, then music fades with the 300 ms fade, the swap reports `CompleteWork` before the reveal, nothing scores a chapter card's press-roller event, and the new state enters on a bar within 1 s of the reveal.
5. Given P01's shim-into-supper handoff and the three rehearsals in `TEMP_Map_Handoffs`, 20 runs each, when logged, then music never restarts, no gap exceeds 100 ms outside authored silence, changes land on a beat inside the camera blend, and E04's live conversation stays 10 LU above the credits cue.
6. Given a 60-minute free-roam ride on `TM_Music_Director` through every gait, when logged, then riding layers follow gait within 2 s, change at most once per 4 s, never step more than 3 dB, and music fills at most 40% of the time with rests of 90 to 240 s.
7. Given a `TEMP_` sung line at the C2_03 supper, when it plays, then the director schedules it from the singer, subtitle and caption events reach `ui-ux` (DLG-14), and the score is silent while the song is audible within 20 m.
8. Given the C2_03 map and the P02 ride in a packaged build, plugged in after 15 minutes, when profiled, then the director averages at most 0.085 ms of game thread, music uses at most 0.85 ms per audio buffer with zero underruns, and a shipping cook fails on any reachable `TEMP_MUS_` asset or a `DA_MusicCue` without provenance.

**Technical approach.**
- Wwise interactive music (switch containers, states, layer RTPCs, stingers on bar or beat); FMOD timeline parameters behind the same calls if D-CH-06 changes.
- The director reads `const IStoryState&` and `OnBeatChanged` only; mission scripts never post music.
- Ducking by priority class: `Story` -9 dB, `Companion` -6 dB, `Ambient` -3 dB, `Bark` none; `Scene` lines play against the scene's own cue.
- Authored deaths (D-CH-13) carry a `MusicSilence` window in their scene data.

**Budgets and headroom.**
- Budget: 0.1 ms of US-AUD-01's 0.45 ms game-thread share, landing at 0.085 ms; 1.0 ms of each 1,024-sample buffer, landing at 0.85 ms; music banks 24 MB of the 150 MB bank line and four streams (two playing, two prefetched) in 8 MB of streams, each landing at 85%; 6 of 48 physical voices.
- Capacity headroom: 104 mission music plans (twice 52 mission records), 600 cues, 64 stingers, 32 states, four layers per cue.
- Extension headroom: states, seasons (the 1910 palette), places, activities and performers are data; FMOD or a UE6 port replaces only the backend.
- Schedule headroom: the high estimate of 9 covers bar-callback parity in FMOD and a second composer pass on handoffs.

**Test plan.**
- Automation `TNWK.Audio.Music` runs criterion 1 and seeded lint fixtures in CI.
- A music-bus loudness probe signs criteria 2, 3 and 6; QA listens to ten runs of each.
- Cover and handoff tests reuse US-UI-04 and US-CIN-02 automation; criterion 8 uses US-QA-01's harness.

**Out of scope.**
- Composing and recording (production); soundscape (US-AUD-01); subtitles (US-UI-02); scenes (US-CIN-01).

**Risks and open questions.**
- Resolved 10 December 2026: gait (US-HOR-01), covers (US-UI-04) and handoffs (US-CIN-02) are in the map's dependencies.
- New detail for the writers to approve: who sings at the C2_03 supper, and whether anyone plays an instrument.
- Proposed for the owner: no score under chapter cards, C4_04's meeting or C6_05's transition.
- Question for the owner: may public-domain period songs be used after legal review? Default no: all music original, nothing from Rockstar's scores, no licensed or copied music even as temp.
