# Character, animation and interaction pipeline: requirements

**Project:** The Names We Keep (working title; unofficial fan concept)
**Version:** 1.0, 9 December 2026
**Status:** Draft for team review. Decisions marked *Proposed* need sign-off before production; everything else is a requirement.
**Sources:** `docs/STORY_BIBLE.md` (story, mission IDs, guardrails), `docs/VISUAL_REQUIREMENTS.html` (visual direction), `DESIGN.md` (interface tokens, prompts, accessibility), `docs/WORLD_STREAMING_ARCHITECTURE.md` (engine version, streaming). Platform, minimum machine and input were decided after that document: see section 1.
**Scope:** how characters and horses move, handle objects, react physically, talk, and move between play and story scenes. World-state persistence and world streaming are separate foundation documents; this one only names where it depends on them.

---

## 1. Summary

The story's most important moments are things people do with their hands, not gunfights: carrying a table through a doorway (P01), lifting hinge pins (P01, E04), lifting a bar (C5_04), carrying people out of a fire (C5_04), laying a gun on a table (C5_05), folding a cloth (C6_05). The pipeline is therefore built around five systems that share one skeleton standard, one capture pipeline and one set of performance budgets:

| System | What it does | Missions that cannot ship without it |
|---|---|---|
| Interaction framework | Objects describe how they are held; hands land exactly on them; two people can carry one thing | P01, C5_04, E04, C1_04, E02 |
| Physically reactive bodies | Animation blended with simulation, so bodies stumble, brace, recover and carry weight | C1_01, C4_03, C5_04 |
| Conversation system | Lines that pause, resume and run several at once while people ride or work | P01, P02, C2_03, C3_01 |
| Seamless in-engine cinematics | Moves between play and story scenes with no load screen, fade or cut | C5_05, C6_05, E04 |
| Horse system | Horses as owned characters with locomotion, bond, tack, and wagon teams | P02, C3_01, C3_03, C5_02 |

The first deliverable is the **P01 interaction prototype** (section 9): one table, one door, two characters carrying it together, with dialogue that can be interrupted.

**Platform and minimum machine** (decided by the project owner on 9 December 2026; D-CH-17): Windows PC only, no consoles. The **reference laptop** is the owner's own machine, a Dell Latitude 5540: Intel Core i7-1370P (6 performance and 8 efficiency cores, 20 threads, a 28 W laptop chip), Intel Iris Xe integrated graphics sharing 32 GB of system memory, a 1920×1080 60 Hz screen and an NVMe SSD. Every budget in this document must hold on it, plugged in and after 20 minutes' warm-up so thermal throttling is counted, at a working target of 30 fps with 1080p output (rendered lower and upscaled). The world architecture owns the final frame-rate and resolution figures. Weaker laptops must still run on a lower preset.

**Input** (same decision; D-CH-18): the game is designed around a PS4 DualShock 4 controller connected to the laptop. See the controller requirements (`INP-*`) at the end of section 4. Keyboard and mouse are fully supported as well.

---

## 2. Decisions

IDs use the prefix `D-CH-`. These are also recorded in `AGENTS.md`.

| ID | Decision | Status | Why |
|---|---|---|---|
| D-CH-01 | **Engine: Unreal Engine 5.8.x, locked to patch releases**, matching `docs/WORLD_STREAMING_ARCHITECTURE.md`. Requirements below are written engine-neutral; section 11 maps them to UE5 features. | Decided: confirmed by the project owner, 9 December 2026 | UE5 ships the closest set of building blocks for this pipeline: motion matching, Smart Objects, Contextual Animation, Motion Warping, Control Rig full-body IK, physics control, Sequencer, and a facial capture and rig pipeline. |
| D-CH-02 | **Physical animation: an in-house active-ragdoll layer on engine physics**, built to the behaviour bar Euphoria set (balance, bracing, stumble and recovery). Euphoria itself is not used. | Decided: in-house layer accepted by the project owner, 9 December 2026 | The owner first asked for NaturalMotion's Euphoria, but NaturalMotion stopped licensing it to third parties in 2017 and it now sits inside Take-Two (Rockstar's parent) through Zynga. The `PHY-*` requirements define the bar. |
| D-CH-03 | **Locomotion by motion matching** for humans and horses. State machines only for authored interactions and cinematics. | Decided | Natural starts, stops, turns and weight shifts at the quality bar, with far fewer hand-built transitions. |
| D-CH-04 | **Interactions are data, not per-mission script.** Every interactable carries its own grips, approach points, verbs, weight and carrier slots. | Decided | P01, C5_04 and E04 reuse the same carry, door and set-down behaviours; designers add new objects without code. |
| D-CH-05 | **Conversations are data** scheduled by one conversation director, which handles priority, interruption, resumption and concurrency. | Decided | The C2_03 supper and riding conversations need several conversations alive at once, each able to pause and pick up. |
| D-CH-06 | **Audio middleware: Wwise.** | *Proposed* | Mature handling of large voice-over sets, streaming and localisation. FMOD is the fallback. |
| D-CH-07 | **All story scenes run in engine in real time**, using the gameplay characters, costumes and current world state. No pre-rendered video for story scenes. | Decided | Consequences must show in scenes (a lent wagon is absent); seamless moments require it. |
| D-CH-08 | **No button-mashing and no quick-time failure in interactions.** Holds with adjustable length, each offered as a toggle. | Decided (from `DESIGN.md`) | Accessibility, and the rescue in C5_04 is mandatory. |
| D-CH-09 | **Horses are characters, not vehicles.** Each named horse has a persistent identity: coat, markings, tack, bond, health. | Decided | Nell's horse in C3_01 must read as hers; the bible's attachment depends on ownership. |
| D-CH-10 | **No on-screen bond or trust meter for horses or people.** Bond shows through behaviour. | Decided (extends the bible's no-meter rule) | Consistency with the story's rule that the four tracks never appear as meters. |
| D-CH-11 | **Performance capture for story scenes**: body, face and voice recorded together. Separate motion-capture sessions for locomotion and interaction libraries. | Decided | Dialogue scenes depend on performance; interaction libraries depend on coverage. |
| D-CH-12 | **Facial rig standard: one rig standard for all speaking characters.** With UE5, use the MetaHuman facial rig via custom-sculpted heads (original likenesses), solved with MetaHuman Animator. | *Proposed* (engine now decided) | Shared rig means shared capture solve and shared procedural lip sync. MetaHuman assets are licensed for use in Unreal Engine only. |
| D-CH-13 | **Deaths are authored, never left to ragdoll.** Bea's death (C4_03) and any death in a story scene are hand-animated or captured, short, with no slow motion. | Decided (from the bible's restraint rules) | The story forbids spectacle at death. |
| D-CH-14 | **Essential characters survive through authored escapes**, not visible invulnerability. A physics or combat state that would kill one triggers an incapacitated-and-escape behaviour or a checkpoint restart. | Decided (from the bible) | Bible: "Essential people survive through authored escape routes rather than unexplained invulnerability." |
| D-CH-15 | **Archie is excluded from combat spaces by the spawn and AI system**, not only by mission design. | Decided (from the bible) | The bible requires he "stays outside combat missions"; enforcing it in systems prevents free-roam accidents. |
| D-CH-16 | **Temporary assets are allowed in prototypes only when marked `TEMP_`**: licensed library motion capture, placeholder text-to-speech voice, grey-box props. None ship. | Decided | Lets P01 start before casting and capture. |
| D-CH-17 | **Platform: Windows PC only. The reference laptop (section 1) is the minimum machine.** Every character, animation, cloth, face and dialogue budget is set there, with scalability presets above it. | Decided: project owner, 9 December 2026. Replaces the console targets and the Series S floor | Integrated graphics and a 28 W laptop CPU sit far below a console, so budgets start from the real floor. |
| D-CH-18 | **Input is designed around the PS4 DualShock 4** on the laptop: every interaction is authored and tuned on it first, prompts show PlayStation button symbols, and its rumble carries physical feedback. **Keyboard and mouse are fully supported** as a second way to play. | Decided: project owner, 9 December 2026, including full keyboard and mouse support | The owner's chosen way to play; holds, carries and riding are tuned to its sticks, triggers and rumble. |

---

## 3. Shared foundations

### 3.1 Skeletons and rigs

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| RIG-01 | One human base skeleton with fixed joint names, used by every human character. Body proportions (Archie at 6, Tom heavy-set, Nathan tall) are handled by retargeting, not separate skeletons. | Must | Any interaction or locomotion clip plays on all 13 principals with no per-character edits beyond retarget profiles. |
| RIG-02 | One horse skeleton for every horse, including draught horses for Rosa's wagons. | Must | One locomotion set drives a saddle horse and a draught horse with retarget only. |
| RIG-03 | Every hand has finger joints driven by named grip poses (edge, bar, round handle, cloth pinch, envelope, small pin, body support, fingertip pinch, spoon, pencil, cup wrap, pistol lay, composing stick; the last six for small hand work, US-ANI-08). | Must | Each grip pose holds its matching test prop without visible interpenetration at 1080p. |
| RIG-04 | One facial rig standard for all speaking characters (D-CH-12), able to receive captured performances and procedural lip sync. | Must | The same captured line drives any principal's face after retarget. |
| RIG-05 | A physics body set (capsules and joint limits) on every human and horse, matched to the skeleton, for physical animation (section 5). | Must | Ragdoll of every principal at rest has no joint beyond anatomical limits. |
| RIG-06 | **Detail scales with distance and preset**: full facial rig only for speakers in story scenes and within 5 m; simpler faces and lower animation update rates for distant and background characters. Faces on the D-CH-12 standard must fit the reference laptop at these settings. | Must | The C2_03 supper, with every resident present and four conversations running, holds 30 fps on the reference laptop. |

### 3.2 Costume and cloth

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| CLO-01 | Simulated cloth for the long garments the visual requirements depend on: Amos's canvas coat to mid-shin, Bea's oilskin, Harker's frock coat, split riding skirts, ankle skirts. | Must | Walking, running, sitting and kneeling show no leg poke-through at 1080p. |
| CLO-02 | Separate riding cloth setups so long coats and skirts drape over the saddle and the horse's flank. | Must | Mounted canter for 60 s with no coat or skirt passing through the horse or saddle. |
| CLO-03 | Garment state variants driven by story state: Amos's coat worn, carried, won by Nell (C2_03), laid on the table (C2_05), hanging on the hook. | Must | Each state reachable in a test map from a world-state flag. |
| CLO-04 | Cloth props as interactables: the food cloth (C6_05), bedding (C2_05), laundry (C2_01). | Should | Folding the C6_05 cloth ends in the same folded shape every time. |
| CLO-05 | **Cloth simulation scales by preset**: on the reference laptop, simulate only principals' long garments within 15 m and the cloth props in use; everything else uses bone-driven cloth. | Must | Amos's coat simulates whenever it is on screen within 15 m, at 30 fps on the reference laptop. |

### 3.3 Capture

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| CAP-01 | Story scenes are performance-captured with body, face and voice together (D-CH-11). | Must | Every signature mission's dialogue scenes have matched body, face and audio takes. |
| CAP-02 | Interaction libraries are captured against **dimension-accurate stage props**: the table (38 in top, one short leg) and the doorway (34 in) with lift-off hinges, both sizes taken from the P01 sketch in the visual requirements and still to be confirmed by art; the bunkhouse and archive bar in iron stirrups, the press, wage envelopes, the food cloth. | Must | Stage props match in-game collision within 1 cm. |
| CAP-03 | Two-person captures for paired actions: table carry, body carry, helping an injured person walk, a partner holding a door's weight. | Must | Paired clips exist for every two-carrier slot in section 4. |
| CAP-04 | Performers are coached in period handling: riding astride and in a split skirt, carpentry, typesetting, laundry, driving a team. | Should | A reviewer with period-craft knowledge signs off the shoot list. |
| CAP-05 | Horse motion from real horse capture where budget allows; otherwise hand-keyed libraries built from reference footage. | Should | Gait cycles reviewed by a horse handler. |

---

## 4. Interaction framework

**Model.** An *interactable* is any object a character can use. It carries:

- **Handles**: grip points, each with a grip pose (RIG-03), a hand side, and an allowed approach angle.
- **Approach points**: where the character's feet go before the hands reach.
- **Verbs**: the prompt text shown to the player, taken from the interface spec (`Carry`, `Turn`, `Lift the pins`, `Lift the bar`, `Brace`, `Drop`, `Set down`, `Fold`, `Walk`).
- **Carrier slots**: one or two, each with its own handles.
- **Mass and size class**, which select the carry style and change the carrier's gait.
- **Constraints**: hinges, pins, bars in stirrups, a short leg; things that stop or allow motion.

Example record (format is illustrative; final schema follows the world-state foundation's data conventions):

```yaml
id: prop_table_reading_room
verbs: [Carry, Turn, Set down]
mass_kg: 45
size_class: long
carrier_slots:
  - id: end_a
    handles: [{bone: hand_l, grip: edge, at: [-0.95, 0.40, 0.74]}, {bone: hand_r, grip: edge, at: [-0.95, -0.40, 0.74]}]
  - id: end_b
    handles: [{bone: hand_l, grip: edge, at: [0.95, -0.40, 0.74]}, {bone: hand_r, grip: edge, at: [0.95, 0.40, 0.74]}]
states: [carried, set_down, rocking, shimmed]    # rocking until the card is placed (P01); card-shimmed until the wooden shim replaces it after C6_05, first seen at E04 (objects.json mercy.table.short_leg)
fit_rules: {doorway_reading_room: fails_with_door_on, passes_with_door_off}
```

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| INT-01 | Designers create and edit interactables in the editor without code changes. | Must | A designer adds a new two-handed crate in under 30 minutes. |
| INT-02 | Hands land on handles by inverse kinematics, with fingers set to the handle's grip pose. | Must | Hand-to-handle error ≤ 1 cm in 99% of frames across a 1,000-run automated carry test. |
| INT-03 | Characters reach approach points by motion warping, not sliding. | Must | Foot slide ≤ 2 cm per step during approach. |
| INT-04 | **Paired carry**: two characters carry one object, one handle set each. The player drives; the partner predicts and follows. The object is a physics body constrained to both carriers' hands. | Must | Player and AI partner cross the Mercy yard (uneven ground, 25 m) without hand drift above INT-02 limits; partner position lag ≤ 150 ms. |
| INT-05 | **Fit and collision**: carried objects collide with doorways and walls. When something will not fit, characters react (stop, a bark, a shift of grip) instead of clipping or sticking. The `Turn` verb tilts or rotates the load. | Must | The P01 table never passes through the doorframe with the door on; both carriers react within 0.3 s of contact. |
| INT-06 | **Constraint objects**: hinge pins lift out as separate physical objects; a door with both pins out becomes a carryable that a partner can steady; a bar lifts out of its stirrups as a heavy two-handed object. | Must | P01 door removal and C5_04 bar lift both use this system, not bespoke script. |
| INT-07 | **Weight changes movement**: heavier loads slow the carrier, widen the stance and shorten the stride; a carried person forces a walk. | Must | Gait differences visible between empty-handed, carrying envelopes, carrying the table, and carrying a person. |
| INT-08 | **Body carry**: carry an adult out of a building (C5_04) in a cradle, shoulder or support-walk carry chosen by context (conscious and able to walk, conscious and unable, unconscious). Head and limbs are supported; carried bodies never flop as ragdolls. | Must | Each of the three carry types completes across a doorway and down two steps without limb interpenetration. |
| INT-09 | **Small hand work**: hinge pins, folding and placing a playing card under a leg, handling and sorting wage envelopes (C1_01), cleaning and setting type (C1_04, E02), pencil on wood (C3_05), tapping a spoon on a cup (C3_02, C4_04), laying a gun on a table (C5_05), placing a cup to hold pencils (E04). | Must | Each action has a camera-close version that holds up at full screen. |
| INT-10 | **Interrupt and resume**: any interaction can be interrupted by a threat, a scene trigger or the player; carried objects are set down safely, not dropped, unless the player chooses `Drop`. The interaction resumes from its last stable state. | Must | Interrupting the P01 carry mid-yard and resuming leaves the table where it was set down, in the same state. |
| INT-11 | **Companions and residents use the same interactables**: Nell takes the other end in P01; the apprentice holds the weight in E04; Mercy residents use benches, tubs, the stove and the press in their daily routines. | Must | NPC routines in Mercy run on the same interactable data as player interactions. |
| INT-12 | Prompts follow `DESIGN.md`: plain verbs, hold ring, holds adjustable 0.3–2.0 s, toggle alternative, never a moral label. | Must | Every interaction passes the interface checklist. |
| INT-13 | **No failure state in mandatory rescues.** C5_04's lift, brace and carry cannot be failed by timing; optional preparation only changes injuries and routes, as the bible says. | Must | A player who never releases or presses early still completes C5_04. |
| INT-14 | An assist mode snaps approach and alignment for players who need it. | Should | With assist on, every catalogue interaction completes with one held input. |

### Controller and input

The game is designed around a PS4 DualShock 4 connected to the laptop (D-CH-18), and is fully playable on keyboard and mouse. Requirements use the prefix `INP-`.

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| INP-01 | Every interaction, riding control and menu is designed and tuned on a DualShock 4 first, over USB and over Bluetooth. | Must | All P01 tests pass on a DualShock 4 with no keyboard input. |
| INP-02 | **One button per role** in the default layout: Cross holds the primary verb (`Carry`, `Lift the pins`, `Lift the bar`), Circle sets down or backs out, Square turns or adjusts a load, Triangle mounts, dismounts and works doors; Options pauses; the touchpad opens the journal and map. The full layout is fixed in the P01 prototype. | Should | Playtesters find each P01 verb without a prompt after first use. |
| INP-03 | Prompts show PlayStation button symbols (Cross, Circle, Square, Triangle, L1, R1, L2, R2, touchpad, Options), drawn to the interface spec, and switch to key and mouse symbols the moment the keyboard or mouse is used. | Must | No Xbox or keyboard symbols appear while a DualShock 4 is in use, and no controller symbols while playing on keyboard and mouse. |
| INP-04 | **Rumble is physical feedback**: a load meeting a doorframe, a pin coming free, the bar leaving its stirrups, a stumble, hooves at each gait. It never signals whether a choice was right. | Should | Each listed event has a distinct pattern; rumble can be scaled or turned off. |
| INP-05 | The light bar never shows health, bond, trust or any other state (D-CH-10). It holds a steady colour, at most one per playable character. | Must | The light bar does not change with game state. |
| INP-06 | Unreal's default controller path on Windows (XInput) does not read a DualShock 4. Builds use Steam Input where the game ships on Steam, and a project input layer for the controller's HID protocol elsewhere, chosen in P01 week one. | Must | A DualShock 4 works in a non-Steam build on the reference laptop. |
| INP-07 | Every input is remappable, every hold can be a toggle (D-CH-08), and stick dead zones, stick sensitivity and mouse sensitivity are adjustable. | Must | Accessibility checklist passes on the DualShock 4 and on keyboard and mouse. |
| INP-08 | **Full keyboard and mouse support** (D-CH-18): every interaction, riding control, conversation choice, menu and whole mission is playable on keyboard and mouse, with its own default layout. Holds use held keys, never rapid tapping. | Must | All P01 tests and a full C5_04 run pass on keyboard and mouse with no controller connected. |
| INP-09 | Menus, the journal, the map and documents also work with the laptop's built-in touchpad. | Should | The journal, the map and a story document can be opened, read and closed with the touchpad alone. |

---

## 5. Physically reactive bodies

Animation sets the pose a body wants; physics decides what the body can actually do. The layer blends between the two per body region, so a shove moves the torso while the feet keep walking.

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| PHY-01 | Each human and horse is driven by animation targets with physics strength set per body region and per moment (full animation, partial physics, full simulation). | Must | Strength can be changed at runtime per region without pops (no frame-to-frame jump above 5 cm at any joint). |
| PHY-02 | **Balance and recovery**: shoves, bumps, a carried load hitting a frame, or uneven ground cause a stumble and a recovery step. A fall happens only above a force threshold. | Must | Bumping a partner during a carry produces a stumble and recovery, not a fall, in 95% of tests. |
| PHY-03 | **Restrained, non-lethal combat**: shove, grapple, disarm, tackle, restrain, intimidate. The bible's encounters support avoidance, intimidation, retreat and lethal force; the non-lethal options must look as good as shooting. | Must | C1_01 can be completed without a lethal action, and its non-lethal moves read clearly at 10 m. |
| PHY-04 | **Surrender persists**: surrendered enemies stay surrendered (hands raised, kneeling, backing off) and remain people the story can account for. | Must | A surrendered guard keeps a surrender pose until the encounter ends and is tracked by the world-state system. |
| PHY-05 | Hit reactions vary by location, direction and force; non-lethal hits never use a death ragdoll. | Must | Twenty sampled hit reactions on one character show no repeated identical motion. |
| PHY-06 | **Injury states change movement**: limp, protecting a wound, needing a shoulder. Injured people can be helped to walk (INT-08). | Must | The C4_04 cots and C5_04 survivors show injury states set by preparation and conduct. |
| PHY-07 | **Environmental bracing**: characters shield their faces from heat, push against a door, lean into wind, steady themselves on a moving wagon. | Should | C5_04 shows heat shielding within 2 m of the fire. |
| PHY-08 | **Deaths are authored** (D-CH-13). Physics may settle a body after an authored death, never perform it. No slow motion, no exaggerated impact. | Must | Bea's death in C4_03 is a single authored performance under 6 s with no time scaling. |
| PHY-09 | **Essential characters** (D-CH-14): a lethal state on an essential character becomes incapacitation followed by an authored escape, or a checkpoint restart during escorts. | Must | Firing on Nell, Rosa or a required witness during an escort restarts from the nearest checkpoint; no essential character is ever shown shrugging off lethal harm. |
| PHY-10 | **Deterministic playback in cinematics**: physics inside story scenes is baked or seeded so every playthrough looks the same. | Must | Ten playbacks of the C5_05 table moment are frame-identical in pose. |
| PHY-11 | **Budget**: a fixed number of characters run full physical animation at once; others use cheaper hit reactions. Starting budget: 6 at once on the reference laptop at 30 fps, more on stronger PCs; revise after the P01 and C5_04 prototypes. | Must | Profiling report per prototype, measured on the reference laptop. |

---

## 6. Conversation system

**Model.** A *line* has an ID, speaker, text, audio, length, delivery tag and optional gesture hint. A *beat* is a group of lines that must play together. A *conversation* is an ordered set of beats with participants, priority, interruption policy, resume rule, and the conditions under which it may start (place, distance, world state).

Example (illustrative):

```yaml
id: conv_p01_doorway_bicker
participants: [amos, nell]
priority: story
starts_when: {carrying: prop_table_reading_room, distance_to: {doorway_reading_room: "< 15m"}}
interrupt_policy: finish_phrase          # stop at the next phrase mark, not mid-word
resume: from_last_completed_beat
bridge_lines: {amos: [p01_amos_bridge_01, p01_amos_bridge_02], nell: [p01_nell_bridge_01]}
beats:
  - [p01_nell_010, p01_amos_011, p01_nell_012]
  - [p01_amos_020, p01_nell_021]
  - [p01_nell_030, p01_amos_031, p01_nell_032]
```

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| DLG-01 | One conversation director schedules all conversations, story and ambient, using the data model above. | Must | All P01, P02 and C2_03 dialogue runs through it with no hard-coded playback. |
| DLG-02 | **Interrupt at a natural point**: lines carry phrase marks; an interruption stops at the next mark or within 0.3 s, whichever comes first. | Must | No interrupted line is cut mid-word in a 200-interruption automated test. |
| DLG-03 | **Resume where it stopped**: after an interruption ends, the conversation resumes from the last completed beat with a character-specific bridge line ("Where was I", in each character's own voice and manner), within 1.5 s. | Must | Interrupting P01's conversation three times never replays a completed beat and never skips an unplayed one. |
| DLG-04 | **Interruption sources**: combat or threat, a higher-priority conversation, the player starting an interaction that needs attention, the player moving out of range, a scene trigger. | Must | Each source is covered by a test case. |
| DLG-05 | **Several conversations at once**: up to four concurrent conversations in one space (C2_03 supper), each positioned in 3D, with the one the player faces or approaches in focus. Out-of-focus conversations duck but continue. | Must | At C2_03, turning between two groups moves focus within 0.5 s, and both conversations keep their place. |
| DLG-06 | **Talking while riding**: conversations continue at walk, trot and canter when riders stay within range (starting value 12 m); they pause beyond it and resume when riders close up. Riders' voices reflect gait. | Must | P02's Rosa and Amos conversation survives a 30 s separation and resumes with a bridge line. |
| DLG-07 | **Talking while working**: upper-body gestures, head turns and eye contact layer over carrying, printing, cooking and driving without breaking the task animation. | Must | P01's conversation plays during the carry with gestures that never take a hand off a handle. |
| DLG-08 | **Gaze and attention**: speakers look at listeners; listeners react. Authored looks (Bertha's held look in C2_01) override the system. | Must | Gaze targets visible in debug view; authored overrides win in every test. |
| DLG-09 | **Faces**: performance-captured faces for story scenes; audio-driven lip sync for systemic and ambient lines on the same facial rig (RIG-04). | Must | Systemic lines pass a lip-sync review at laptop viewing distance (about 60 cm). |
| DLG-10 | **World-state aware lines**: line choice can depend on outcomes (wage choice, trust, lent wagon) and on story facts (after C2_05, Nell is Duarte). Conditions never alter a story fact. | Must | After C2_05, every line that names Nell uses Duarte where the writers have marked it. |
| DLG-11 | **Choices** follow `DESIGN.md`: at most three, worded as how Amos speaks, no timers in C2_05, C6_01 or C6_05. | Must | Interface checklist. |
| DLG-12 | **Barks** react to interaction events (the table will not fit, a door comes off, someone is bumped) with cooldowns so no bark repeats within 10 minutes of play. | Should | Repetition test over a scripted 30-minute session. |
| DLG-13 | **Scale**: tools import scripts from screenplay format, assign stable line IDs, track recording status, report missing audio, and support localisation of subtitles and voice. RDR2 reportedly ran to hundreds of thousands of lines; design for 100,000+ lines with no tool changes. | Must | Import of a 100,000-line synthetic script completes and validates. |
| DLG-14 | **Accessibility**: subtitles on by default for all story lines, speaker names, and captions for story-critical sound (voices behind the door, the bar dropping, the press roller, the spoon on the cup), per `DESIGN.md`. | Must | Accessibility checklist. |

---

## 7. Seamless in-engine cinematics

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| CIN-01 | Story scenes render in engine, in real time, with the gameplay characters, costumes and current world state (D-CH-07). | Must | A lent wagon absent in play is absent in the scene that follows. |
| CIN-02 | **Seamless moments** move between player control and authored scene with no load screen, fade or camera cut. Camera blends from the gameplay camera over 0.5–1.5 s; character pose blends by inertialisation. Required at: C5_05 (the walk to Dane and laying the gun on the table), C6_05 (folding the cloth, then the non-interactive transition), E04 (credits while the meal continues), and P01 (the shim into supper). | Must | No frame above the frame budget during any listed transition; no visible pose pop. |
| CIN-03 | **Playable scenes**: some scenes keep limited control (walk, look, one verb). The C5_05 walk is player-driven and long enough to feel; declining pauses the scene and offers no hidden escape, as the bible requires. | Must | Releasing the stick in C5_05 holds the scene; no input leads anywhere but the table. |
| CIN-04 | **Variant performances without duplicate scenes**: trust state changes C6_05's chair distance and Nell's delivery (warm or careful), built as modular takes in one scene. | Must | Both C6_05 variants play from one scene asset. |
| CIN-05 | Scene assets stream in before their trigger; no hitch at start. Depends on the streaming foundation. | Must | Zero frames above budget in the first 2 s of any story scene. |
| CIN-06 | **Camera language from the visual requirements** is enforceable in the tools: C2_05 holds on Nell through "I knew"; P02's 1891 memory locks the camera at Amos's height; C5_04 opens on P02's framing. | Must | Art-direction review of each listed shot. |
| CIN-07 | Every scene can be paused; non-interactive scenes can be skipped on later playthroughs. | Must | Pause works in every scene, including during transitions. |
| CIN-08 | Story scenes hold the frame rate on the reference laptop with full facial detail on the speakers; background detail drops before faces do. | Must | Every signature mission's scenes are profiled on the reference laptop. |

---

## 8. Horse system

| ID | Requirement | Priority | Acceptance test |
|---|---|---|---|
| HRS-01 | **Persistent horse identity** (D-CH-09): name, coat, markings, tack, bond, health and stamina stored in the world state. | Must | A horse's tack and coat survive save and load and appear unchanged in story scenes. |
| HRS-02 | **Motion-matched quadruped locomotion** (D-CH-03): walk, trot, canter, gallop, turns, stops, backing, rearing, with four-foot placement on slopes and steps. | Must | No visible hoof sliding at any gait on a 20° slope. |
| HRS-03 | **Rider and horse move together**: the rider's posture follows gait, lean and terrain; mount and dismount from both sides. | Must | Rider pelvis stays on the saddle within 2 cm across all gaits. |
| HRS-04 | **Bond through behaviour** (D-CH-10): grooming, feeding and calming raise responsiveness, whistle range and steadiness under fire. No meter on screen. | Must | A high-bond horse comes to a whistle from farther and holds steadier near gunfire than a low-bond horse. |
| HRS-05 | **Fear and safety**: horses react to gunfire, fire and predators, and can throw a rider. Essential riders are protected by D-CH-14. | Must | Horses near the C5_04 fire refuse to approach and must be led or tied. |
| HRS-06 | **Ownership reads at a glance**: each principal's horse has distinct coat and tack. Nell's horse in C3_01 differs from Amos's in coat and tack, as the visual requirements say. | Must | Playtesters name whose horse it is from a 20 m silhouette. |
| HRS-07 | **Wagons and teams**: Rosa's freight wagons with two- and four-horse teams, harness, wagon physics, and seats that set evacuation capacity in C5_02. | Must | A loaded four-horse wagon climbs and descends the valley road without the team sliding or the wagon jittering. |
| HRS-08 | **Riding together**: companions hold formation beside the player for conversations (DLG-06) and match the player's speed. | Must | Rosa stays within conversation range in P02 across gait changes. |
| HRS-09 | **Period tack only**; saddlebags carry story items (Nell's papers, Rosa's tariff book). | Should | Tack list reviewed against the period checklist. |
| HRS-10 | A full gallop through the valley with a companion alongside holds 30 fps on the reference laptop. | Must | Profiling run of the P02 ride on the reference laptop. |

**New details for writers to approve** (not in the story bible): Amos rides a dun gelding with plain, worn tack; Nell's horse is a chestnut mare with saddlebags cut for paper and a waxed-canvas document roll; Rosa drives a pair of bay draught horses and rides a sorrel. Names are open.

---

## 9. First deliverable: the P01 interaction prototype

**Goal:** prove the interaction framework, paired carry, physical reactions, interruptible conversation and one seamless transition, in the scene that opens the game.

**Contents:** the Mercy reading room and its yard in grey-box; one doorway (34 in) with a door on lift-off hinges; one table (38 in top, one short leg); one playing card; Amos (player) and Nell (AI partner) on the shared skeleton with `TEMP_` motion and voice (D-CH-16); one interruptible conversation of at least three beats with bridge lines; a short supper scene to blend into.

**Out of scope:** horses, combat, fire, final art, final voice.

| # | Test | Passes when |
|---|---|---|
| T1 | Paired carry | Amos and Nell carry the table 25 m across the yard; INT-02 and INT-04 limits hold. |
| T2 | Doorway fit | The table meets the frame; both react within 0.3 s; `Turn` tilts it; it still will not fit with the door on. |
| T3 | Door removal | Two held `Lift the pins` interactions free the door; Nell steadies it and it leans against the wall. |
| T4 | Through and level | The table goes through; set down, the short leg visibly rocks; the folded card stops the rock. |
| T5 | Interrupted conversation | The bickering conversation runs during the carry; interrupting it by the doorway problem, by setting the table down, and by walking 15 m away never repeats or skips a beat; each resume uses a bridge line. |
| T6 | Physical reaction | A hard bump into Nell or the frame causes a stumble and recovery, not a fall. |
| T7 | Seamless handoff | After the shim, the camera blends into the supper scene with no cut, fade or hitch, and control returns at its end. |
| T8 | Accessibility and controller | Holds adjust from 0.3 to 2.0 s and work as toggles; subtitles show speaker names; T1 to T7 all pass on a DualShock 4 and on keyboard and mouse. |
| T9 | Players | At least 18 of 20 first-time players finish without instruction in under 6 minutes, and can say something specific about how Amos and Nell get on. |
| T10 | Performance | 30 fps on the reference laptop throughout, including T7, plugged in after 20 minutes' warm-up; also checked on battery power. |

**After P01:** the **P02 prototype** adds the horse system, riding conversation and the match-cut into the 1891 memory; the **C5_04 prototype** adds body carry, the bar, heat bracing and fire. Together they cover all five systems and form the base of the bible's first playable slice (P01, P02, C1_01).

---

## 10. Story interaction catalogue

Every mission interaction below must be buildable from the systems above. Missions not listed reuse these.

| Mission | Interactions | Systems |
|---|---|---|
| P01 | Paired table carry, doorway fit, lift hinge pins, steady and lean the door, shim with a card, supper handoff | INT, PHY, DLG, CIN |
| P02 | Ride beside Rosa's wagon while talking, read the notice, hide the envelope in the coat lining, memory: drop the bar | HRS, DLG, INT, CIN |
| C1_01 | Restrained hold-up, sort and allocate wage envelopes by hand | PHY, INT |
| C1_04 | Carry press parts, fit parts, clean type, work the press | INT |
| C2_03 | Fishing, cooking, cards, songs, four conversations at once, Nell wears the coat | DLG, INT, CLO |
| C2_05 | Coat laid on the table, bedding carried across the yard | INT, CLO, CIN |
| C3_01 | Nell on her own horse, riding with Rosa | HRS, DLG |
| C3_02 | Spoon tapped on cup, hands raised and counted | INT, DLG |
| C3_03 | Wagon escort, attack, protect people or cargo | HRS, PHY |
| C3_05 | Measure and pencil the underside of a table | INT |
| C4_03 | Reroute a carriage, open a service gate, guide workers out, Bea's authored death | INT, PHY, CIN |
| C4_04 | Wash equipment at the trough, inventory belongings, injured on cots | INT, PHY |
| C4_05 | Night print run, protect a courier | INT, PHY, HRS |
| C5_02 | Seat people, load cargo piles, drive loaded wagons in snow | INT, HRS |
| C5_04 | Drop the weapon, lift the bar, brace the exit, carry people out, heat bracing | INT, PHY, CIN |
| C5_05 | Player-driven walk, lay the gun on Dane's table | CIN, INT |
| C6_04 | Write the letter, tag belongings | INT |
| C6_05 | Fold the empty cloth; non-interactive transition | INT, CLO, CIN |
| E02 | Set type in a composing stick, pull proofs | INT |
| E04 | Lift the pins (Nell), apprentice holds the weight, set places, place the cup for pencils, credits over the meal | INT, DLG, CIN |

---

## 11. UE5 mapping (D-CH-01)

Verify each against Unreal Engine 5.8.x in week one of the P01 prototype; plugin maturity changes between versions.

| Requirement area | UE5 building blocks |
|---|---|
| Interactables, NPC use of objects | Smart Objects; a project `Handle` component for grips and verbs |
| Paired and synced actions | Contextual Animation Scenes; physics constraints for the shared load |
| Approach and alignment | Motion Warping |
| Hand and foot placement | Control Rig with full-body IK; IK Rig and IK Retargeter for proportions |
| Locomotion (humans, horses) | Motion Matching (Pose Search) with inertialisation |
| Physical animation | Physics Control or the Physical Animation component, with a project balance controller (D-CH-02) |
| Cloth | Chaos Cloth |
| Faces | Custom-sculpted heads converted to the MetaHuman facial rig; MetaHuman Animator for capture solves (D-CH-12) |
| Conversations | Project conversation director; Wwise for voice playback and localisation (D-CH-06) |
| Cinematics | Sequencer with possessed gameplay characters and blended camera handoff |
| Controller input | Enhanced Input for actions and remapping; Steam Input or a project HID layer for the DualShock 4 (INP-06) |

---

## 12. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| The AI partner in a paired carry feels laggy or fights the player | P01, the opening scene, feels clumsy | Partner follows by prediction with a soft constraint; tune in T1 before anything else |
| Long coats and skirts on horseback clip | Undercuts the visual requirements' silhouettes | Separate riding cloth setups (CLO-02); test from week one |
| Bridge lines sound mechanical | Interruptions break immersion | Writers budget several bridge lines per character per conversation type; no generic shared bridges |
| Physical animation is unstable | Characters jitter or collapse | Per-region strength limits; fall back to pure animation above an error threshold |
| Voice-over volume outgrows the budget | Systemic lines go unrecorded | DLG-13 tracking from day one; systemic lines written to a counted budget |
| Integrated graphics and a 28 W laptop CPU limit animation, cloth, faces and voice streams | Fewer reactive bodies, simulated garments or detailed faces than designed | Measure on the reference laptop from the P01 prototype on, including thermal throttling; scale counts per preset, never the story-critical moments |
| A DualShock 4 isn't read by default on Windows | The controller the game is designed around doesn't work for some players | INP-06: Steam Input plus a project input layer, proven in P01 week one |
| The horse system is the largest single cost | Schedule risk | Limit named horses to the principals and Rosa's teams; share one locomotion set |
| The in-house physics layer falls short of the Euphoria-era bar | Bodies look stiff or unstable in C1_01, C4_03 and C5_04 | Start the layer in the P01 prototype (T6) and harden it in the C5_04 prototype; per-region strength limits with fallback to pure animation |
| Engine version drift during production | Tool and plugin rework | Lock 5.8.x patch releases only (D-CH-01), matching the streaming architecture |

---

## 13. Open questions

1. Can a named horse die in free roam? The bible covers essential people, not horses.
2. Real horse capture or hand-keyed horse animation (CAP-05)?
3. Which capture stage, and when, for the P01 interaction library?
4. Horse names, and approval of the coat and tack details in section 8.
5. Can the reference laptop mix four concurrent conversations at 30 fps, as DLG-05 assumes?
6. How much weaker than the reference laptop must the game run (for example 16 GB of memory, or older Intel UHD graphics)?
7. Other controllers: PS5 DualSense and Xbox controllers as well, or the DualShock 4 only?
