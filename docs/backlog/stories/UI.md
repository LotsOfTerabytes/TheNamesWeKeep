# Interface and accessibility stories

Owned by the `ui-ux` agent. The department builds everything the player reads, presses or turns a page on: plain-verb prompts with in-house PlayStation and key symbols, subtitles, captions and dialogue choices, the paper interfaces (Amos's notebook, Nell's ledger, the fund book, Mercy's slate, the document viewer and the survey map), the Cover API with its chapter cards and notices, and the front end with settings, accessibility and remapping. Every value comes from `DESIGN.md`, and every accessibility rule is a tested feature on the reference laptop at 60 cm.

## US-UI-01: Prompts and input-device symbols

- **Department:** Interface and accessibility (`ui-ux`)
- **Epic:** EP-10 Interface and accessibility
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 8 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-05, US-ANI-02
- **Traces to:** INT-12, INT-14, INP-02, INP-03, INP-07, INP-08, D-CH-04, D-CH-08, D-CH-18; P01 test T8; DESIGN.md §4 (Context prompt, Controller symbols, Keyboard, mouse and touchpad symbols); DESIGN.md §5; DESIGN.md §7; DESIGN.md §8; VISUAL_REQUIREMENTS.html, Interface and Accessibility; WORLD_STREAMING_ARCHITECTURE.md, Performance targets
- **Missions:** all

**Story.** As a player on the reference laptop with a DualShock 4 or with keyboard and mouse, I want every prompt to show the plain verb of what Amos or Nell is about to do beside the symbol of the input I last touched, with holds I can lengthen, shorten or turn into toggles, so that I can lift the pins in P01 or the bar in C5_04 without a manual, without mashing a button and without the screen ever grading what I do.

**Context.** The context prompt is the only interface most players see in play, and the near-empty screen is the design (DESIGN.md §1). DESIGN.md §4 fixes every value: a 48 px symbol disc in #0E0C0A at 60%, a 3 px ring at 35% rising to 100% when the action is available, the verb in League Gothic 32 px, a "Hold" or "Toggle" label in Newsreader 20 px #B8B0A3, and hold progress as a 5 px arc around a disc or a 5 px bar under a key cap over 0.8 s by default, adjustable from 0.3 to 2.0 s. INP-03 requires PlayStation symbols on the DualShock 4 and key and mouse symbols the moment those are used; DESIGN.md adds the 50 px mouse-travel rule so a nudged mouse never makes prompts flicker. Verbs and hold timings are data on each object (D-CH-04), delivered by US-ANI-02 through the interactable-data contract. The C5_04 mock-up in VISUAL_REQUIREMENTS.html ("Lift the bar") is the reference image. P01 test T8 is the M1 gate. Nothing exists in the repository yet.

**Scope.**
- `UTNWKPromptSubsystem` in `TNWKUI`: reads the focused interactable's verbs from US-ANI-02's data, shows at most three prompts stacked upward from the bottom-right anchor 8 px apart, ordered by INP-02 role (primary, set down, adjust, doors), and hides a prompt with a 160 ms fade when its verb is unavailable; prompts are never greyed.
- `UTNWKInputGlyphSubsystem`: the one place that decides the active symbol set. It takes raw device events from `UTNWKPlatformSubsystem` (US-ENG-05), switches at once on a button or key press and after 50 px of accumulated mouse travel, and broadcasts `OnSymbolSetChanged` to every widget that draws a symbol: prompts, tab rows, document buttons and menus.
- `DA_GlyphLibrary`: in-house outline symbols for Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Options, Touchpad, D-pad, key cap, wide key, mouse buttons, wheel and mouse move, drawn from their geometric shapes with a 3 px stroke at 1080p, in #F3EFE6 in play and #1A1714 on paper. No Sony artwork or face-button colours.
- `UTNWKHoldPolicy`: effective hold time equals the authored hold time multiplied by the player's setting divided by 0.8 s, clamped to 0.3 to 2.0 s; the same number is pushed to US-ENG-05's hold trigger and to the ring, so input and display never disagree. Hold or toggle per action comes from settings (US-UI-05 exposes them; this story ships the defaults).
- `UTNWKHudLayout`: the HUD margin (48 px by 32 px, widenable to 96 px by 64 px), layout scale `min(width / 1920, height / 1080)`, text scale floored at 0.85, the ultrawide 16:9 safe area, the objective line top left (League Gothic 40 px with a 22 px support line, fading after 6 s), one notification top right for 4 s, and prompts bottom right.
- HUD modes `Normal` and `Hidden(AllowedVerb)`: the C5_05 walk shows one walk prompt, the C6_05 visit one fold prompt, the execution transition nothing.
- The high-contrast outline mode: interactables with an available verb within 10 m write a custom-depth stencil value, and one post-process material draws a 3 px #F3EFE6 outline.
- A prompt lint rule for the US-TLS-02 framework.

**Acceptance criteria.**
1. Given P01 in a packaged build on the reference laptop with only a DualShock 4 connected, when Amos reaches the reading-room door hinges, then the prompt shows the Cross symbol and "Lift the pins" with the verb at 32 px and "Hold" at 20 px (plus or minus 1 px on a 1080p capture), its outer edges 48 px and 32 px from the screen edges, and no key or mouse symbol appears in any frame of a P01 test T1 to T7 run.
2. Given a prompt on screen with the DualShock 4 in use, when the player presses any key or mouse button, then every visible symbol switches to key and mouse symbols on the next presented frame; when the mouse travels 49 px in total nothing switches, and at 50 px it does; any controller button switches back on the next frame (INP-03).
3. Given hold time set to 0.3 s, 0.8 s and 2.0 s, when the player holds the primary verb on "Lift the pins", then the action completes and the arc closes at the set time within one frame (33.3 ms); with toggle on, the label reads "Toggle", one press starts and a second press releases, and no P01 interaction needs more than one press per second (D-CH-08).
4. Given the primary verb rebound to R on keyboard and the Windows keyboard layout set to French AZERTY, when a prompt appears, then the key cap shows the bound key's printed label for that layout, read from the live binding and never hard-coded.
5. Given content lint over all interactable data, when a verb is over 24 characters, in title case or capitals, contains "Press" or "Interact", or contains a word from the moral deny list (honour, honor, good, evil, redeem, forgive, atone, deserve, sin, righteous), then the change fails with the asset, field and rule; "Mercy" as a place name passes.
6. Given the HUD in `Hidden` mode, when the C5_05 walk and the execution transition run in their test maps, then the widget tree holds exactly one visible prompt and zero visible elements respectively, and every prompt still uses the player's hold or toggle setting.
7. Given high-contrast mode on in P01's yard, when the player stands among the table, the door and the shim card, then each interactable within 10 m that offers a verb has a 3 px #F3EFE6 outline and nothing else does; with the mode off, no outline is drawn (DESIGN.md §7).
8. Given P01's yard with three prompts visible and high-contrast mode on, plugged in after 15 minutes, then prompts and objective line cost at most 0.15 ms GPU and the outline at most 0.15 ms GPU, HUD game-thread time is at most 0.5 ms, and at 1366 by 768 the verb measures at least 27 px and the "Hold" label at least 17 px.

**Technical approach.**
- C++ widgets (`UTNWKContextPromptWidget`) with thin UMG layout; Slate composites at back-buffer resolution after XeSS or TSR, so the interface draws at native 1080p while the world renders at 720p.
- League Gothic and Newsreader load as distance-field font faces; symbols come from one signed-distance atlas of 128 px cells, so strokes stay 3 px at every breakpoint.
- The prompt reads `Verb`, `Role` and `HoldSeconds` from the interactable-data contract; it never invents text. Assist mode (INT-14) only changes the prompt to one held input; snapping belongs to US-ANI-03.
- Active state scales the symbol to 0.94 for 80 ms; availability raises the ring opacity over 160 ms, ease-out.
- The outline post-process runs at internal resolution before upscaling, reads stencil only, and skips the pass entirely when the mode is off.

**Budgets and headroom.**
- Budget: 0.30 ms of the 0.5 ms interface GPU line for prompts, objective line and outline, leaving 0.10 ms for US-UI-02 so all in-play interface lands at 0.40 ms (80%); HUD and subtitles together allocated 1.0 ms of game thread (interface's share in WORLD_STREAMING_ARCHITECTURE.md, CPU allocation), landing at or under 0.8 ms, with the HUD at most 0.5 ms of it; at most 24 MB for fonts, the symbol atlas and prompt widgets, inside the 150 MB interface share of the 0.6 GB gameplay, script and interface line (Shared-line splits); paper screens have a separate 100 MB share.
- Capacity headroom: the symbol atlas has 64 cells for 24 symbols today; the prompt system handles 512 distinct verbs (about 60 in the catalogue) and layouts verbs up to 40 characters for German, with verb strings localised through the 10× text pipeline.
- Extension headroom: DualSense and Xbox symbol sets (an open question in AGENTS.md) add a glyph set and a device value, with no widget change; new verbs are data; world-anchored prompts can be added as a second anchor policy; new HUD modes are enum entries.
- Schedule headroom: the high estimate of 8 covers distance-field text failing the legibility review at 17 px on Iris Xe, which would force bitmap atlases per breakpoint, and keyboard-layout label edge cases.

**Test plan.**
- Automation `TNWK.UI.Prompt.HoldPolicy` (clamp table), `TNWK.UI.Prompt.SymbolSwitch` (synthetic input at 49 and 50 px), `TNWK.UI.Prompt.Layout` (widget geometry at all six DESIGN.md §8 breakpoints) and the lint rule against a seeded bad verb.
- Functional map `FT_UI_Prompts` with one interactable per INP-02 role and a hidden-mode trigger.
- QA runs P01 test T8 on the DualShock 4, then on keyboard and mouse, measures text on 1080p and 768p captures, and records GPU time with US-QA-01's harness.
- US-QA-04 playtests count prompt misreads among the P01 test T9 players.

**Out of scope.**
- Interactable data, approach and snapping (US-ANI-02, US-ANI-03); device detection, hold triggers and the remapping backend (US-ENG-05); rumble and light-bar output (US-ENG-05).
- Settings screens (US-UI-05); subtitles and choices (US-UI-02).

**Risks and open questions.**
- Risk: two owners for hold timing. Mitigation: `UTNWKHoldPolicy` is the only source, pushed to the trigger.
- Risk: the outline pass exceeds 0.15 ms in dense Mercy scenes. Mitigation: stencil only within 10 m and at most 16 outlined objects.
- Open question for the owner: DESIGN.md does not say how many prompts may show at once; this story proposes three, stacked 8 px apart, for a DESIGN.md §4 addition. Should high-contrast outlines also mark people who share a carry, such as Nell in P01? The proposal is objects only.

## US-UI-02: Subtitles, captions and dialogue choices

- **Department:** Interface and accessibility (`ui-ux`)
- **Epic:** EP-10 Interface and accessibility
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-AUD-03
- **Traces to:** DLG-11, DLG-14, DLG-02, DLG-03, DLG-05, DLG-13, INP-04, INP-08, D-CH-05; P01 test T5; P01 test T8; DESIGN.md §2 (World-only colours, Contrast); DESIGN.md §3; DESIGN.md §4 (Dialogue choice, Diegetic components); DESIGN.md §7; DESIGN.md §8; VISUAL_REQUIREMENTS.html, Accessibility and Interface; STORY_BIBLE.md, How attachment is earned
- **Missions:** all; named P01, C2_03, C2_05, C5_02, C5_04, C6_01, C6_05

**Story.** As a player who cannot always hear the laptop speakers, or who reads faster than people talk, I want every story line subtitled by default with the speaker's name and colour, captions for the sounds the story turns on, and choices that read as how Amos speaks with no clock and no hint of which is right, so that I follow Nell's questions in C2_05 and the voices behind the door in C5_04 exactly as a hearing player does.

**Context.** DLG-14 requires subtitles on by default for all story lines, speaker names, and captions for story-critical sound: voices behind the door, the bar dropping, the press roller and the spoon on the cup. DLG-11 limits choices to three, worded as how Amos speaks, with no timers in C2_05, C6_01 or C6_05; DESIGN.md §4 and §7 forbid icons, colours or rumble that grade a choice. Subtitles sit bottom centre, at most 1120 px wide, 64 px above the HUD margin, on a 74% scrim raised to 85% over snow in C5_02 and the July cell in C6_05. The bible says Nell reads difficult mail aloud without making a performance of Amos's limited schooling (STORY_BIBLE.md, How attachment is earned), so read-aloud uses her recorded voice when she is present in his chapters. All line, caption and choice events come from the conversation director (US-AUD-03); this story never writes story state.

**Scope.**
- `UTNWKSubtitleSubsystem`: listens to the director's line, interrupt and caption events and lays out cards: speaker name first in League Gothic 28 px in the speaker colour (Amos #D9C7A3, Nell #F2938A, Rosa #E8C98A, Bea #C9C08F, Harker #B9C6D6; other speakers #F3EFE6), the line in Newsreader 28 px #F3EFE6, at most 2 lines of 42 characters (3 lines at 150% text), split at the line's phrase marks (DLG-02).
- Subtitle sizes 24, 28, 34 and 42 px and scrim opacity 74%, 85% or 100%, with defaults set here and the controls in US-UI-05.
- `UTNWKScrimGovernor`: a 16 by 4 downsample of the scene behind the subtitle rectangle, read back one frame late, raises the scrim to 85% when mean relative luminance exceeds 0.5 and lowers it after 2 s below.
- Captions: bracketed Newsreader Italic 28 px text (proposed DESIGN.md addition), text from the line database by caption ID, on by default and toggled separately from subtitles.
- Concurrent conversations (DLG-05, C2_03): only the focused conversation is subtitled by default; an option adds one more block for the nearest out-of-focus conversation.
- `UTNWKChoicePanel`: up to three options in Newsreader 26 px on a 74% scrim panel above the subtitle block, 3 px #F2695E underline on the selected option, 5 px for 100 ms on confirm, unavailable options omitted; selection returns `OptionId` to the director, which calls the mission runtime's `choose`.
- `UTNWKReadAloudService`: in Amos's missions, if the director reports Nell free and within conversation range, the verb "Ask Nell to read it" starts the document's recorded reading as a normal subtitled conversation; otherwise "Read aloud" uses the Windows speech synthesiser on the transcript, subtitled with the speaker "Narrator".
- Import lint rules for choice sets and captions, run on the line database (US-AUD-02).

**Acceptance criteria.**
1. Given a fresh install, when P01's carry conversation starts in a packaged build, then subtitles and captions are on, the first card shows the speaker name in that speaker's colour at 28 px followed by the line at 28 px, centred, at most 1120 px wide, its bottom edge 96 px above the screen bottom, on a 74% #0E0C0A scrim with 4 px corners.
2. Given the full imported script and DLG-13's 100,000-line synthetic script, when the layout runs offline at 100%, 125% and 150%, then no card exceeds 2 lines (3 at 150%) or 42 characters per line at 100%, every split falls on a phrase mark, and every speaker colour measures at least 4.5:1 against the scrim at 74% over mid-grey.
3. Given the C5_02 snow look cam and the C6_05 cell look cam, when subtitles show, then the scrim reaches 85% within 250 ms and text contrast is at least 4.5:1 in every captured frame.
4. Given P01 test T5's three interruptions, when a line stops at a phrase mark, then the card shows exactly the words spoken up to that mark, the bridge line (DLG-03) appears as a new card, and no card for an unplayed beat ever appears.
5. Given captions on, when the four DLG-14 sound events fire in `FT_UI_Captions`, then each caption appears within 100 ms of the sound's start and stays at least 2 s; with captions off and subtitles on, no caption shows and every line still does.
6. Given choice-set import, when a set has more than three options, an icon, colour or rumble field, or any timeout, then lint fails it with the set ID (choice timers are refused everywhere until DESIGN.md defines a timer, and always in C2_05, C6_01 and C6_05); at runtime in C2_05 with no input for 10 minutes, the choice stays open, and US-ENG-05's rumble log records nothing on selection or confirmation.
7. Given the choice panel, when driven by D-pad, left stick, arrow keys, mouse hover and a touchpad tap, then each moves the selection identically, every option target is at least 40 px tall with 8 px gaps at 1080p, and confirming works with Cross, the confirm key or a click (INP-08).
8. Given a test letter opened as Amos with Nell in range and free, when the player chooses "Ask Nell to read it", then Nell's recorded reading plays with subtitles; with Nell absent, "Read aloud" uses the narrator voice; either stops within 0.3 s of closing the document.

**Technical approach.**
- The director owns timing; the subsystem only renders events (`OnLineStarted`, `OnLineInterrupted`, `OnCaption`, `OnChoiceOffered`, `OnChoiceClosed`), so a line can never be subtitled that was not played.
- Subtitle text is pre-wrapped at import by US-AUD-02 tools using this story's layout library, so runtime wrapping is a lookup.
- Scrim readback uses an async GPU readback of a 64-pixel target; no blur and no full-screen pass (DESIGN.md §7).
- Speaker colour is always paired with the name; colour is never the only identifier.
- Windows speech synthesis is called through a thin platform wrapper in `TNWKUI`, so a recorded or localised voice can replace it.

**Budgets and headroom.**
- Budget: at most 0.10 ms interface GPU for subtitles, captions, choices and the scrim readback, completing US-UI-01's share at 0.40 ms (80% of 0.5 ms); game thread at most 0.3 ms; at most 12 MB of memory beyond the fonts shared with US-UI-01.
- Capacity headroom: built and tested against 100,000 lines (DLG-13), well past 10× today's draft script; caption IDs sized for 5,000; up to four concurrent conversations as DLG-05 requires.
- Extension headroom: new languages, right-to-left scripts, a timed-choice component in other missions if the writers ask, new speaker colours, and recorded read-aloud for Nell's own chapters are data or style additions.
- Schedule headroom: the high estimate of 9 covers phrase-mark splitting edge cases across localised text and the Windows speech wrapper on machines with no installed voice.

**Test plan.**
- Automation `TNWK.UI.Subtitle.Layout` over the synthetic script, `TNWK.UI.Subtitle.Contrast` for every speaker colour, and the choice-set lint against seeded bad sets.
- Functional maps `FT_UI_Captions`, `FT_UI_Choices` and `FT_UI_ReadAloud`.
- QA runs P01 test T5 and T8 with subtitle captures, and the C5_02 and C6_05 look cams with contrast sampling.
- US-QA-03 certifies DLG-11 and DLG-14 against the accessibility checklist.

**Out of scope.**
- Which line plays, interruption and resumption (US-AUD-03); the line database and import (US-AUD-02); choice consequences (US-NAR-04).
- The document viewer's buttons (US-UI-03); settings screens (US-UI-05).

**Risks and open questions.**
- Risk: luminance readback lags on fast cuts. Mitigation: scene cuts from US-CIN-02 force 85% for their first 250 ms.
- Open question for the owner: should subtitles stay visible during the hidden-interface moments in C5_05 and C6_05? The proposal is yes, because subtitles are on by default as an accessibility rule.
- Open question for the writers: in Nell's six missions, are choices worded as how Nell speaks? DLG-11 names only Amos.

## US-UI-03: Paper interfaces: journals, fund book, slate, documents and map

- **Department:** Interface and accessibility (`ui-ux`)
- **Epic:** EP-10 Interface and accessibility
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 6 / 8 / 11 engineer-weeks (low / likely / high)
- **Depends on:** US-NAR-02, US-UI-01
- **Traces to:** INP-02, INP-08, INP-09, D-CH-10, D-WS-02, D-WS-04; DESIGN.md §2 (Surface and Borders); DESIGN.md §3; DESIGN.md §4 (Cards, Navigation, Pointer and touchpad, Diegetic components); DESIGN.md §6; DESIGN.md §8; VISUAL_REQUIREMENTS.html, Interface and Consequences; WORLD_STREAMING_ARCHITECTURE.md §2; MAP_DESIGN.html
- **Missions:** all; named P01, C1_01, C2_04, C3_01, C3_03, C5_02, C6_02, E01, E02, E03, E04

**Story.** As a player, I want Mercy's records to be paper I can handle, Amos's squared notebook, Nell's ruled ledger, the fund book in its keeper's hand, the slate by the reading-room door, every printed document and a survey sheet of the valley, so that I read consequences the way the people of Mercy do, as dated entries and changed drawings, and never as a score.

**Context.** The four story tracks are never shown as numbers, bars or colours (D-CH-10, DESIGN.md §1); readiness appears only as chalk counts on the slate. The journal changes with the protagonist: Amos draws and measures, Nell writes, sources and verifies, and her ledger takes over in C3_01, C6_02 and the epilogue. The fund book is Bea's, then Tom's, then Nell's. Every document is live Old Standard TT text, zoomable to 200%, with a transcript and read-aloud. The map is a survey sheet where Mercy redraws as buildings change and Lark Siding is inked in after C3_03. `world-state/data/objects.json` already defines `mercy.slate` (bindings `readiness.seats`, `readiness.food_days`, `readiness.routes`) and `mercy.layer` (eight Mercy states); `world-state/src/project.js` records fund entries with `kind`, `amount` and `legitimate`.

**Scope.**
- `UTNWKPaperScreen` base: pauses play, renders the world once and holds that frame behind a 45% scrim (85% for the pause stack) with world rendering suspended, uses baked Level 1 to 3 shadows and the 24 px ink cursor, and opens with L1 and R1 tabs (Journal, Fund book, Documents, Map) under a 4 px #B3192B marker; a vertical list at 900p and below.
- Journal skins `DA_JournalSkin_Amos` (#F3F1EA with a 15 px #CDD9E2 grid, Amos hand 26 px, sketches) and `DA_JournalSkin_Nell` (#F6F4EC, #9DB8D2 rules every 26 px, a double #C8463D margin at 44 and 48 px, text from 100 px, verification marks in #2D5573, crossings-out kept), chosen by the current mission's `playable` field; a two-page spread at 1080p and up, one page with page turns below.
- `UTNWKJournalEntry` data assets per mission and stage, gated by the world-state condition grammar (fact, flag, mission status, protagonist, date); the `band` condition is refused.
- Fund book: fund entries in date order as amounts in and out with a localised description per `kind`, in the keeper's hand by story date; a per-page "Carried forward" sum; the `legitimate` field is never rendered.
- `UTNWKSlateRenderer`: draws the `UI_Slate_Counts` variant into a 512 by 256 render target on the slate mesh in chalk #E9E7DF on #2F3632, updated only when world-streaming reports the variant applied; a "Read the slate" inspect view shows the counts at 40 px.
- `UTNWKDocumentViewer` and `UTNWKDocumentAsset` (masthead, headline, paragraphs, signature, paper style: newsprint, letter or Meridian letterhead with the #1F2A38 band and #B8923A gilt): Old Standard TT 24 px on an 880 px page, zoom 100% to 200% in 25% steps, fit-to-height at 900p and below, transcript in Newsreader 24 px, read-aloud through US-UI-02.
- `UTNWKSurveyMap`: a vector sheet of the 4 km by 3 km valley from MAP_DESIGN.html geometry, contours #8A5A2B, water #6E9BB8, pencil routes #1A1714; the Mercy plan draws the `mercy.layer` variant; Lark Siding and the Haddon home (`lark_siding.haddon_home`) appear once C3_03 is complete; redrawn only when the map opens.
- Touchpad support (INP-09) and the DualShock 4 touchpad swipe for page turns; a single light rumble tick per page turn through US-ENG-05.

**Acceptance criteria.**
1. Given golden saves at C2_05, C3_01, C3_02, C6_02 and E01, when the journal opens, then it shows Amos's notebook, Nell's ledger, Amos's notebook, Nell's ledger and Nell's ledger respectively, with grid, rule and margin colours matching DESIGN.md within 2 levels per channel on a 1080p capture.
2. Given content lint over journal entries, documents and fund descriptions, when an asset uses a `band` condition, a track ledger entry, the fund `legitimate` flag or any number derived from restitution, evidence or trust, then the change fails with the asset and rule; after C1_01 with wage packets returned or kept, the fund book differs only in dated amounts in Bea's hand.
3. Given a golden save after C3_03 with readiness counts, when Amos next enters Mercy, then the slate's numbers equal the Node reference build's for the same save, the render target never updates while the slate is in the view frustum within 60 m (never-in-view log empty, D-WS-04), and the inspect view text measures at least 40 px.
4. Given any story document, such as the C2_04 duty roster, when it opens at 1080p, then body text measures 24 px at 100% on an 880 px page, re-lays out sharply at each zoom step to 200% (glyph-edge test, no bitmap scaling), toggles a transcript identical to the displayed words with Square, the bound key or a click, and reads aloud with Triangle.
5. Given golden saves at P01, C2_01, C4_04, C5_02 and each 1910 state, when the map opens, then the Mercy plan matches the `mercy.layer` variant from the C++ core, and Lark Siding is absent before C3_03 completes and inked after.
6. Given only the laptop's precision touchpad, when a tester opens, reads and closes the journal, the map and a document, then tap clicks, two-finger scroll scrolls, pinch zooms the map and documents, and a two-finger swipe turns pages; with only a DualShock 4, the touchpad button opens the journal and a swipe turns pages (INP-09).
7. Given the journal, map and viewer open in a packaged build on the reference laptop, plugged in after 15 minutes, then the game holds 30 fps with paper screens at most 4 ms GPU and 3 ms game thread, each opens within 250 ms, and paper textures and vector data stay at or under 85 MB.
8. Given 1366 by 768 at 100% and 125% text, when every paper screen is captured, then no text measures under 17 px, pointer targets measure at least 34 px with 8 px gaps, the tabs form a vertical list and the journal shows one page.

**Technical approach.**
- Queries go through `IStoryState` (`CurrentBeat`, `StoryDate`, `Fact`, `Outcome`, `Resolve`); journal conditions run on US-NAR-02's evaluator, so entries match the Node reference on golden saves (D-WS-02).
- Freezing the world frame frees about 25 ms of GPU while paper is open, which pays for live text and vector maps on Iris Xe.
- Map ink is pre-tessellated per zoom band at cook time; the Mercy inset swaps one of eight drawings.
- Hands are commissioned fonts with Newsreader Italic as the fallback (DESIGN.md §3); crossings-out are authored spans, not images.

**Budgets and headroom.**
- Budget: in play, the slate costs no per-frame time (one render-target draw of at most 2 ms when hidden); paper screens use at most 4 ms GPU of the 5 ms menu allocation (80%) and at most 85 MB of the 100 MB paper share in the 0.6 GB gameplay, script and interface line, resident only while a paper screen is open (WORLD_STREAMING_ARCHITECTURE.md, Shared-line splits, proposed by technical-director).
- Capacity headroom: journal entries, documents and fund descriptions sized for 10× today's estimated 600 text assets; fund books handle 10,000 entries per save; the map handles twice today's places and eight more Mercy drawings.
- Extension headroom: new paper styles, a third journal hand, companion-mission documents, new slate counts and new map annotations are data; localisation reflows live text.
- Schedule headroom: the high estimate of 11 covers Windows precision-touchpad pinch and horizontal swipe arriving inconsistently; if the likely figure grows past 8, the survey map is the seam to split, which the producer decides.

**Test plan.**
- Automation `TNWK.UI.Paper.JournalSkin` and `TNWK.UI.Paper.MapState` over the world-state golden saves, comparing the C++ core with the Node reference.
- Lint rules against seeded bad assets; the never-in-view overlay during a scripted Mercy entry after C3_03.
- QA captures every paper screen at the six breakpoints and three text sizes, and runs the touchpad-only and DualShock-only scripts.
- US-QA-01 records paper-screen GPU, game thread and memory.

**Out of scope.**
- Which slate variant shows and when (US-WLD-04); fund and ledger writes (US-NAR-04); allocating envelopes (US-GPL-03); the C6_04 letter writer (US-GPL-06, using this story's paper components).
- Subtitles during read-aloud (US-UI-02).

**Risks and open questions.**
- Risk: `IStoryState` exposes no fund-entry query, and `FundEntries()` is not yet in `world-state/src/world.js`. Mitigation: narrative-systems adds it to the Node reference build first (D-WS-03), then to `IStoryState` with a note to every consumer; until then the fund book reads a test provider.
- New detail: Tom keeps the fund book from C4_04 and Nell from E01; writers confirm the handover points.
- Open question for the owner: should the map mark where the player stands? The proposal is a small pencil cross, no icons.

## US-UI-04: Cover screens: chapter cards, fades and the continuous-sequence warning

- **Department:** Interface and accessibility (`ui-ux`)
- **Epic:** EP-10 Interface and accessibility
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 3 / 4 / 6 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-WS-04, D-CH-07, INP-08; DESIGN.md §2; DESIGN.md §4 (Diegetic components: Chapter card, Continuous sequence warning, Restart); DESIGN.md §9; WORLD_STREAMING_ARCHITECTURE.md §2 (Change policy); WORLD_STREAMING_ARCHITECTURE.md §6; WORLD_STREAMING_ARCHITECTURE.md, Performance targets (Load times); WORLD_STREAMING_ARCHITECTURE.md, First deliverable; STORY_BIBLE.md, Game structure and mission rules; VISUAL_REQUIREMENTS.html, Accessibility
- **Missions:** all; named P01, P02, C4_04, C5_02, C5_04, C5_05, C6_04

**Story.** As a world-streaming engineer, I want one Cover API that puts up a fade, a chapter card or a "time passes" card and holds it until every pending swap reports done, so that Mercy never changes in view; and as a player, I want a plain notice before C5_04 that says what closes and lets me go back, so that no companion story ends without my knowing.

**Context.** D-WS-04 says places show story changes on arrival, never in view. The world architecture's change policy applies beat changes, chapter cards, mission fades, sleep and the C6_04 "months pass" cards under cover, with a 1.5 s maximum swap on the reference laptop and 8 s for a chapter card with a season change. C5_01 to C5_02 is the one season change inside a chapter, so C5_02 starts behind a dated card. The bible requires an explicit warning before the continuous final archive sequence (C5_04 and C5_05) and asks that expiring companion stories resolve first; `world-state/data/arcs.json` lists seven arcs with `expiresBefore` C5_04. VISUAL_REQUIREMENTS.html asks for a content and photosensitivity notice before P02 and C5_04. US-WLD-03 depends on this story.

**Scope.**
- `UTNWKCoverSubsystem` implementing the Cover API: `BeginCover(Reason, Card)` returns a token; `IsCovered()` is true only from the first presented frame that is fully opaque; `EndCoverWhenReady(Token)` starts the reveal once the card's minimum time has passed and all pending work is done. Consumers report work with `AddPendingWork(Token, Name)` and `CompleteWork(Handle)`, an addition for `technical-director` review.
- Reasons: `ChapterCard`, `MissionFade`, `Sleep`, `TimePasses`, `DatedCard`, `CheckpointRestart`, `Load`, `Notice`.
- Fades to #0E0C0A, 300 ms out and 300 ms in (proposed DESIGN.md addition); while fully covered, world rendering is suspended by default, with a per-token flag for swaps that need a rendered frame.
- `UTNWKChapterCard`: full-screen #F3F1EC, chapter number line in Old Standard TT 24 px #5B544B, title in League Gothic 96 px #1A1714, a 4 px #B3192B rule 24 px below, dateline in Old Standard TT Italic 24 px #3A352F formatted from `StoryDate`; 600 ms fade-in with the press-roller sound event from audio-dialogue. Chapter titles come from the bible's chapter names in a data asset.
- Dated and "time passes" cards (before C5_02; C6_04) and the sleep card share the card widget with a smaller layout.
- `UTNWKNoticeScreen`: the continuous-sequence warning (what closes, which companion stories expire, "Continue" and "Not yet" as paper buttons) and the content and photosensitivity notice; open arcs come through `ITNWKExpiringArcs`, implemented by narrative-systems in US-NAR-04 and stubbed in M1 from `arcs.json`.
- Restart cover with the mission's plain restart line, such as "Back to the yard", in Newsreader 24 px on the scrim.

**Acceptance criteria.**
1. Given world-streaming registers a seeded 1.2 s swap during a mission-end fade, when the fade runs, then `IsCovered` stays false until the first fully opaque presented frame, the reveal starts only after every `CompleteWork`, and the screen stays covered at least 1.2 s.
2. Given the M1 Mercy yard switching between P01 and C4_04 in a packaged build on the reference laptop, plugged in after 15 minutes, when it switches in each direction 20 times, then each cover lasts at most 1.5 s from its first fully opaque presented frame to its first reveal frame, reveal latency included (WORLD_STREAMING_ARCHITECTURE.md, Load times), and the never-in-view log is empty.
3. Given a chapter card with a season change and the dated card before C5_02, when the Season Controller reports late, then the card holds for up to 8 s; past any limit the card stays up, logs `CoverOverrun` with the pending work names, and the world is never revealed early.
4. Given the Chapter Five card on a 1080p capture, when it shows, then the title measures 96 px, the number line and dateline 24 px, the rule 4 px in #B3192B 24 px below the title, the dateline matches `StoryDate`, and at 1366 by 768 the dateline measures at least 20 px.
5. Given a golden save before C5_04 with Rosa's tariff book and the Price house open and Tom's bad recipe complete, when C5_04 is requested, then the notice lists exactly the open arcs by title and says free roaming as Amos ends; "Not yet" (Circle or Esc) returns control within 1 s with the story journal byte-identical; "Continue" (Cross or the confirm key) returns the answer once to the caller.
6. Given P02 and C5_04 are about to start, when the cover rises, then the content and photosensitivity notice shows before the mission unless the player turned it off in settings, and it is navigable with the DualShock 4, keyboard, mouse and touchpad.
7. Given content lint over mission restart lines, when a line contains "failed", "game over", "you died" or "wasted", then the change fails; at runtime the restart cover shows the mission's line in Newsreader 24 px.
8. Given any cover in a packaged build on the reference laptop, when it is up, then it costs at most 0.3 ms GPU, the idle subsystem costs at most 0.05 ms game thread, and the 30 fps lock holds.

**Technical approach.**
- A `UGameInstanceSubsystem` with a reference-counted token set, so a mission fade and a chapter card can overlap without an early reveal.
- The "fully opaque" check reads the widget's composed alpha on the render thread's presented frame, not the requested alpha.
- Pending work is a named list visible in a debug overlay and recorded per cover in the US-QA-01 telemetry.
- The notice screen returns a result and never calls the mission runtime; gameplay-missions or narrative-systems decide what starts.

**Budgets and headroom.**
- Budget: at most 0.3 ms GPU while covering, inside the 0.5 ms interface line with world rendering suspended; at most 4 MB for card textures and fonts beyond the shared fonts; swap time is world-streaming's, and this story adds at most one frame (33.3 ms) of reveal latency.
- Capacity headroom: tokens and pending work sized for 64 concurrent handles (one swap today uses about 6); card text and notice text are localised through the 10× text pipeline.
- Extension headroom: new cover reasons, a fast-travel cover (an open world-architecture question), notices before other missions such as E02's expiring headstones arc, and loading tips are data or enum additions.
- Schedule headroom: the high estimate of 6 covers presented-frame opacity detection differing between DirectX 12 flip modes and integration with US-WLD-03.

**Test plan.**
- Automation `TNWK.UI.Cover.Hold` with seeded swaps of 0.2, 1.2 and 9 s, and `TNWK.UI.Cover.Overlap` for two tokens.
- Functional map `FT_UI_Notices` with stubbed and live arc providers on golden saves.
- QA runs the world architecture's first-deliverable criteria 1 and 2 with the cover log attached, and captures the chapter card at 1080p and 768p.

**Out of scope.**
- Applying swaps and the never-in-view log (US-WLD-02, US-WLD-03); arc expiry rules (US-NAR-04); the C5_04 mission (US-GPL-04).
- The notice toggles in settings (US-UI-05).

**Risks and open questions.**
- Risk: the map lists this story's dependencies as US-ENG-01 only, but dated cards need `IStoryState` (US-NAR-01, M0) and the live warning needs US-NAR-04 (M2). Mitigation: M1 ships against a stubbed provider; US-NAR-01 is requested in the map (it is M0, so the order holds), and the live warning is signed off when US-NAR-04 lands.
- Open question for the writers: the dateline's place name and the warning's wording.

## US-UI-05: Front end, settings, accessibility and remapping

- **Department:** Interface and accessibility (`ui-ux`)
- **Epic:** EP-10 Interface and accessibility
- **Milestone:** M2
- **Priority:** Must
- **Estimate:** 5 / 7 / 10 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-02, US-ENG-05
- **Traces to:** INP-01, INP-04, INP-05, INP-07, INP-08, INP-09, INT-12, INT-14, DLG-14, D-CH-08, D-CH-17, D-CH-18; P01 test T8; DESIGN.md §2 (Contrast); DESIGN.md §3; DESIGN.md §4 (Paper button, Inputs, Navigation, Pointer and touchpad, Controller feedback); DESIGN.md §5; DESIGN.md §7; DESIGN.md §8; VISUAL_REQUIREMENTS.html, Accessibility and Interface; WORLD_STREAMING_ARCHITECTURE.md, Performance targets
- **Missions:** all

**Story.** As a player on the reference laptop, I want a title screen that shows the reading-room table set for whoever is still there, and settings, accessibility and remapping screens I can reach and use with a DualShock 4, the keyboard, the mouse or the touchpad alone, so that I can make the game readable and playable for my eyes and hands before P01 begins and change it at any moment after.

**Context.** VISUAL_REQUIREMENTS.html asks for the title screen as the reading-room table with places for whoever is present at the latest save, and Amos's cup holding pencils in the epilogue. AGENTS.md makes accessibility required: no button-mashing, adjustable holds available as toggles, subtitles on by default and no text below 20 px at 1080p or 17 px anywhere. INP-07 requires every input to be remappable with adjustable dead zones and sensitivity. US-ENG-02 provides the Lowest, Laptop and High presets with the first-launch benchmark, and US-ENG-05 the remapping backend; this story is the screen over both. `world-state/data/objects.json` already holds `mercy.press.amos_cup`, `mercy.supper.seat_nell`, `mercy.supper.seat_june` and `mercy.reading_room.bea_peg`.

**Scope.**
- Title screen: a contained map, `TitleReadingRoom`, at evening lamp light; the latest save's journal is replayed through the C++ core and the objects above are resolved to set the table; menu items Continue, Load, New game, Settings and Quit as paper buttons in League Gothic 30 px; the "The Names We Keep" wordmark drawn in-house and the unofficial fan concept line.
- Load screen from the save summary (story date, chapter, protagonist, label, play time).
- Pause menu: the paper stack over an 85% scrim with tabs for Journal, Map, Documents, Settings and Save, L1 and R1 symbols at each end, and a vertical list at 900p and below.
- Settings sections: Display and performance (preset picker with the benchmark's recommendation and the line "Presets change detail, never the look"), Controls, Accessibility, Audio and Interface.
- `UTNWKAccessibilitySettings` with `OnAccessibilityChanged`: text size 100%, 125% or 150%; subtitle size 24, 28, 34 or 42 px; subtitle background 74%, 85% or 100%; captions; hold time 0.3 to 2.0 s in 0.1 s steps; hold or toggle globally and per action; rumble 0 to 100%; light bar 0 to 100% or off; camera shake, motion blur and head bob toggles; high-contrast outlines; numeric damage readout; assist mode (INT-14); riding auto-follow road; content notices; HUD margin widening; ultrawide spread.
- Remapping screen over US-ENG-05: per-device action lists, press-to-bind, conflict swap or cancel, protected Confirm, Back and Pause, dead zones, stick and mouse sensitivity, invert Y, reset per device.
- First-run flow after shader preparation: preset recommendation, then a quick setup for text size, subtitles, and hold or toggle.
- `UTNWKTextStyleLibrary`: every text style from DESIGN.md tokens, the only way a widget sets type.

**Acceptance criteria.**
1. Given latest saves at C2_03 and after E04, when the title screen loads, then every title-table object with an entry in `objects.json` (Amos's cup among them) shows the variant the C++ core resolves for each save, Amos's cup holds pencils only after E04, and the menu is interactive within 15 s of launch after shader preparation, at 30 fps on the reference laptop.
2. Given every screen at the six DESIGN.md §8 breakpoints and three text sizes, when the automated sweep walks every widget, then no text measures below 20 px at 1080p or 17 px anywhere, every pointer target is at least 40 px at 1080p and 34 px anywhere with 8 px gaps, and every text and background pair measures at least 4.5:1.
3. Given the preset picker, when the player chooses Lowest, Laptop or High, then US-ENG-02 applies it, the benchmark's recommendation is marked, and no setting exposes sun, sky or grade controls.
4. Given the remapping screen on the DualShock 4 and on keyboard and mouse, when the tester rebinds every action, then each binds, conflicts offer swap or cancel, Confirm, Back and Pause cannot be left unbound, the P01 prompt shows the new binding, and bindings survive a restart.
5. Given each accessibility option, when it changes, then it takes effect without restart and persists; hold time drives P01 test T8; rumble at 0% produces no output in US-ENG-05's rumble log; camera shake, motion blur and head bob broadcast to their consumers, checked in `FT_UI_Settings`.
6. Given only the laptop's touchpad, then a tester goes from title to New game, changes text size, opens the pause menu and returns to play; given only a DualShock 4 or only keyboard and mouse, every front-end screen is fully usable (INP-01, INP-08, INP-09).
7. Given focus on any control, then the focus ring shows 3 px #F3EFE6 with an outer 3 px #F2695E on scrim, or 3 px #B3192B on paper, and mouse hover looks identical to keyboard and controller selection.
8. Given menus open over a frozen world frame in a packaged build, plugged in after 15 minutes, then 30 fps holds with at most 4 ms GPU, settings open within 200 ms, and a material audit finds no blur or full-screen post-process in any interface widget.

**Technical approach.**
- Settings persist through US-ENG-02's settings store; accessibility values are a `UObject` broadcast, so cinematics, rendering, character-animation and horses-wagons read them without depending on `TNWKUI` internals.
- The text sweep instantiates every widget class from the asset registry, lays it out at each breakpoint, and measures glyph run heights from Slate geometry.
- Remapping uses Enhanced Input user settings; key labels follow the active Windows keyboard layout.
- The title map is a small contained level with authored LODs and baked lighting; if it misses the boot budget, a pre-rendered still of the same scene is the fallback.

**Budgets and headroom.**
- Budget: menus at most 4 ms GPU of a proposed 5 ms menu allocation (80%) with world rendering frozen; the title map at most 300 MB resident and 15 s to interactive, inside the 35 s cold-boot target; settings code at most 8 MB.
- Capacity headroom: the settings schema handles 4× today's options; the remapping screen handles 200 actions across four devices; strings localise through the 10× text pipeline.
- Extension headroom: DualSense and Xbox symbol sets, more presets, new accessibility options and new menu tabs are data and enum additions.
- Schedule headroom: the high estimate of 10 covers the title map's boot cost and the breadth of the text sweep.

**Test plan.**
- Automation `TNWK.UI.Text.Floor`, `TNWK.UI.Contrast`, `TNWK.UI.Remap.Persist` and `TNWK.UI.Settings.Broadcast`.
- Functional map `FT_UI_Settings` with stub consumers for each broadcast.
- QA runs device-only scripts for the DualShock 4 over USB and Bluetooth, keyboard and mouse, and the touchpad; US-QA-03 certifies accessibility from this story's sweep.

**Out of scope.**
- The benchmark, presets and settings store (US-ENG-02); shader preparation (US-ENG-03); the remapping backend and rumble output (US-ENG-05).
- Consumers' behaviour for each option; accessibility certification (US-QA-03).

**Risks and open questions.**
- Risk: replaying the latest save needs US-NAR-02, which the map does not list. Mitigation: requested in the map; it is M1, so the order holds.
- Request from gameplay-missions (US-GPL-07), for this department to accept or decline: add camera FOV (70 to 100°), camera distance, invert X and auto-recentre to the Controls or Accessibility section; US-GPL-07 already exposes them in `UTNWKCameraComfortSettings`.
- Note: P01 test T8 belongs to the M1 exit, before this screen exists; it is signed in M1 through US-ENG-05's hold and toggle settings in a Development options panel inside US-UI-01 (proposed to the producer by technical-director).
- Open question for narrative-systems and the writers: no object yet sets a place for each person; who is "present" at the title table needs place-setting objects in `objects.json` and the writers' rules.
