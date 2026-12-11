# DESIGN.md: The Names We Keep, interface design system

Companion to `docs/VISUAL_REQUIREMENTS.html` (art, world and mission requirements) and `docs/STORY_BIBLE.md` (story source).
This file is the single source of truth for in-game interface values: HUD, menus, journals, documents, printed matter, and button and key symbols.

**Platform:** Windows PC only. The reference player sits about 60 cm from the owner's 15.6-inch 1920×1080 laptop (Iris Xe integrated graphics) with a PS4 DualShock 4 in hand. Keyboard and mouse are fully supported, and the laptop's touchpad works in menus, the journal, the map and documents (`AGENTS.md` D-CH-17 and D-CH-18; input roles in `docs/CHARACTER_PIPELINE_REQUIREMENTS.md`, INP-02, INP-03, INP-08 and INP-09).
All pixel values are at that **1920×1080 reference**. Layout scales by `min(width / 1920, height / 1080)`; text scales by the same factor but never below 85% of its reference size, and the player's text-size setting applies on top.

Version 2, 10 December 2026: reworked from console and television targets to the Windows laptop, the DualShock 4, and full keyboard, mouse and touchpad support. Text sizes are about 20% smaller than version 1 because a laptop pixel at 60 cm looks about 1.3 to 1.4 times larger than a television pixel at 3 m; TV overscan margins and console and handheld breakpoints are gone.

> Unofficial fan concept. All interface art, type choices, icons and logos here are original and must not copy any existing game's HUD, menus or wordmark. Controller symbols are drawn in-house from their geometric shapes, never from Sony artwork.

---

## 1. Visual Theme & Atmosphere

The interface behaves like the things Mercy makes. In play, the screen is almost empty: a single objective line that fades, plain-verb prompts, subtitles on a dark scrim. Everything else is a physical object: Amos's squared-paper notebook, Nell's ruled ledger, Bea's fund book, a chalk slate by the reading-room door, and printed sheets from Nell's press. The player should feel they are handling paper and wood, not operating software.

Typography carries the period. Prompts and titles use League Gothic, a revival of Alternate Gothic, which was cut in 1903, the year the story starts. Everything printed inside the world, from Meridian's eviction notice to Nell's final issue, is set in Old Standard TT, a revival of late-1800s book and news faces. On-screen reading text (subtitles, menus, journal transcripts) uses Newsreader, chosen because it stays clear at small sizes on a laptop screen.

The game is played on a laptop at arm's length, with a controller or the keyboard and mouse, so the screen is close and sharp but small. That favours fine detail on paper over big graphic shapes, and it makes every pixel of HUD more intrusive than it would be on a television: the play screen stays emptier still. The interface is drawn at native resolution even when the world is upscaled, because integrated graphics will often render the 3D scene below 1080p.

Colour is moral information only in the world, never in the interface. Card red marks selection and focus, and belongs to Nell and the press. Ember orange is reserved for fire warnings. Meridian blue-black and gilt appear only on company documents. Nothing in the interface, the controller's rumble or its light bar tells the player whether a choice was good.

**Key Characteristics:**
- Near-empty play screen: no minimap, no health bar, no reputation or honour meter, no slow-motion targeting mode.
- Prompts are the verb of the action beside the symbol of the input last used: Cross "Lift the pins" on the DualShock 4, a key cap on the keyboard.
- Button and key symbols are monochrome outlines drawn in-house; colour never identifies an input.
- Menus and journals are paper objects photographed flat, with real texture and ruled lines.
- The four story tracks (restitution, readiness, evidence, trust) are never displayed as numbers, bars, rumble or light.
- The journal changes with the protagonist: Amos draws and measures; Nell writes, sources and verifies.
- Every document is legible in full, zoomable, and has a plain-text transcript.
- Holds instead of button-mashing; no timers in confession scenes.

---

## 2. Color Palette & Roles

### Primary
| Role | Hex | Usage |
|------|-----|-------|
| Primary (UI ink) | #F3EFE6 | All interface text on scrim; button and key symbols, prompt rings |
| Primary Dark (scrim) | #0E0C0A | Text backgrounds in play at 72–74% opacity; menu ground |
| Primary Light (paper) | #F3F1EC | Documents, journal pages, chapter cards |

### Accent
| Role | Hex | Usage |
|------|-----|-------|
| Accent (card red) | #B3192B | Selection underline, focus ring on paper, the single rule on chapter cards |
| Accent Dark | #8E1222 | Pressed state on paper |
| Accent on dark | #F2695E | Selection and focus on scrim |

### Interactive States
| Role | Hex | Usage |
|------|-----|-------|
| Link Default (on paper) | #2D5573 | Cross-references in journals ("see C2_04 roster") |
| Link Hover | #B3192B | Highlighted reference |
| Link Visited | #5B544B | Already-read document reference |
| Focus Ring (dark) | #F3EFE6 | 3 px ring plus 3 px #F2695E outer ring on scrim |
| Focus Ring (paper) | #B3192B | 3 px ring on paper surfaces |
| Error | #E0675C | Settings validation, failed save; never used for story failure |
| Success | #8FBF8A | Settings saved; nothing in the story |
| Warning (ember) | #F0702A | Fire and photosensitivity warnings only |

### Neutral Scale
| Role | Hex | Usage |
|------|-----|-------|
| Neutral 950 | #1A1714 | Ink on paper; button and key symbols on paper; the cursor |
| Neutral 800 | #3A352F | Secondary ink on paper |
| Neutral 600 | #5B544B | Captions on paper, ledger dates |
| Neutral 400 | #8F877C | Disabled items on paper |
| Neutral 200 | #DCD6CB | Rules and dividers on paper |
| Neutral 100 | #ECE8E0 | Alternate rows in ledgers |
| Neutral 50 | #F8F6F1 | Highlighted paper |

### Surface & Borders
| Role | Hex | Usage |
|------|-----|-------|
| Surface Primary | #F3F1EC | Newsprint: documents and printed matter |
| Surface Secondary | #F6F4EC | Nell's ledger paper |
| Surface Tertiary | #F3F1EA | Amos's squared notebook paper |
| Surface Slate | #2F3632 | Mercy's slate |
| Surface Meridian | #1F2A38 | Company letterhead band, coach livery panels |
| Border Default | #DCD6CB | Rules on paper |
| Border Subtle | #CDD9E2 | Amos's notebook grid lines |
| Ledger Rule | #9DB8D2 | Nell's ledger horizontal rules |
| Ledger Margin | #C8463D | Nell's ledger double margin rule |

### World-only colours (never used for interface states)
| Role | Hex | Usage |
|------|-----|-------|
| Ember | #F0702A | Fire light: P02 memory and C5_04 only |
| Meridian gilt | #B8923A | Seals, coach numbers, letterhead |
| Chalk | #E9E7DF | Writing on Mercy's slate |
| Speaker: Amos | #D9C7A3 | Speaker name in subtitles; Amos's light-bar colour |
| Speaker: Nell | #F2938A | Speaker name in subtitles; Nell's light-bar colour |
| Speaker: Rosa | #E8C98A | Speaker name in subtitles |
| Speaker: Bea | #C9C08F | Speaker name in subtitles |
| Speaker: Harker | #B9C6D6 | Speaker name in subtitles |

Speaker colours are always paired with the name; colour is never the only identifier.

### Shadow Colors
| Role | Value | Usage |
|------|-------|-------|
| Shadow Light | rgba(14,12,10,0.12) | Paper resting on a surface |
| Shadow Medium | rgba(14,12,10,0.24) | Document held up to read |
| Shadow Heavy | rgba(14,12,10,0.45) | Menu scrim behind paper |

### Contrast (WCAG 2.x, computed)
| Text | Background | Ratio | Result |
|------|------------|-------|--------|
| #F3EFE6 UI ink | #0E0C0A scrim | 17.0:1 | AA and AAA |
| #B8B0A3 UI muted | #0E0C0A scrim | 9.1:1 | AA and AAA |
| #1A1714 ink | #F3F1EC paper | 15.8:1 | AA and AAA |
| #B3192B card red | #F3F1EC paper | 6.0:1 | AA |
| #F2695E red on dark | #0E0C0A scrim | 6.5:1 | AA |
| #F0702A ember | #0E0C0A scrim | 6.6:1 | AA |
| #E9E7DF chalk | #2F3632 slate | 10.0:1 | AA and AAA |
| #B8923A gilt | #1F2A38 Meridian | 5.0:1 | AA (close to the 4.5 floor: do not darken gilt or lighten the band) |
| #2D5573 link | #F3F1EC paper | 7.0:1 | AA and AAA |

Scrim ratios assume 72% opacity over a mid-grey frame or darker. Where the frame behind subtitles is bright (snow in C5_02, the July cell in C6_05), raise the scrim to 85%. Laptop panels are often dim and glossy: check every pair on the reference laptop at 50% brightness as well as full.

---

## 3. Typography Rules

**Display font:** League Gothic (Google Fonts, OFL). Revival of Alternate Gothic, 1903.
**Text font:** Newsreader (Google Fonts, OFL), optical sizes 6–72.
**Print font:** Old Standard TT (Google Fonts, OFL), for everything printed inside the world.
**Hands:** two commissioned handwriting fonts: *Amos*, a blocky, careful capital-and-lowercase print with uneven baseline; *Nell*, a fast joined print. Fallback until delivered: Newsreader Italic.

| Role | Font | Size | Weight | Line Height | Letter Spacing | Notes |
|------|------|------|--------|-------------|----------------|-------|
| Display Hero | League Gothic | 96px | 400 | 1.0 | 0.01em | Chapter cards and title screen only |
| Display Large | League Gothic | 60px | 400 | 1.02 | 0.01em | Menu screen titles |
| Section Heading | League Gothic | 40px | 400 | 1.05 | 0.01em | Objective line, journal section heads |
| Sub-heading | League Gothic | 30px | 400 | 1.1 | 0.01em | Speaker names, menu items |
| Body Large | Newsreader | 28px | 400 | 1.35 | 0 | Subtitles (default size) |
| Body | Newsreader | 24px | 400 | 1.45 | 0 | Menus, journal transcripts, settings |
| Button | League Gothic | 32px | 400 | 1 | 0.02em | Prompt verbs and menu actions |
| Small | Newsreader | 20px | 400 | 1.4 | 0 | Secondary lines; the minimum size for any interface text |
| Caption | Newsreader | 20px | 400 | 1.35 | 0.01em | Hold/toggle labels, document metadata (never smaller) |
| Print Body | Old Standard TT | 24px | 400 | 1.4 | 0 | In-world documents in the document viewer (zoom to 200%) |
| Print Headline | Old Standard TT | 48px | 700 | 1.1 | 0 | Notices and the newspaper masthead inside documents |
| Hand | Amos / Nell hands | 26px | 400 | 1.5 | 0 | Journals, letters, the C6_04 letter writer |

Rules:
- The minimum, 20px at 1080p, is judged on the reference laptop at 60 cm. On smaller screens text shrinks to 85% of its reference size at most (17px for the minimum); layouts reflow instead of shrinking further.
- Labels and menu items in sentence case. No tracked all-caps.
- Subtitles: at most 2 lines, 42 characters per line, speaker name first.
- Document text is real text, not baked into textures, so it can scale, translate and be read aloud.
- Render all interface text from distance-field fonts at native resolution, never through the world's upscaler.

---

## 4. Component Stylings

### Context prompt (primary button)
| Property | Value |
|----------|-------|
| Background | Symbol disc, 48px, #0E0C0A at 60% (controller); key cap or mouse symbol on the same disc colour (keyboard and mouse) |
| Text Color | #F3EFE6 (verb), #B8B0A3 ("Hold" / "Toggle" label) |
| Font | League Gothic, 32px, 400 (verb); Newsreader 20px (label) |
| Padding | 8px 16px 8px 8px |
| Border Radius | 9999px symbol disc; text unboxed |
| Border | 3px ring #F3EFE6 at 35% |
| Shadow | Level 1 |
| Available | Ring rises to 100% opacity |
| Hold progress | 5px #F3EFE6 arc fills clockwise around a disc, or a 5px bar fills left to right under a key cap, over the hold time (default 0.8s, adjustable 0.3–2.0s). Held keys, never rapid tapping (INP-08) |
| Focus Ring | 0 0 0 3px #F3EFE6, outer 3px #F2695E |
| Active | Symbol scale 0.94, 80ms |
| Disabled | Hidden. Prompts never appear greyed out |
| Transition | opacity 160ms ease-out |

### Controller symbols (DualShock 4)
Drawn in-house as monochrome outlines: #F3EFE6 on the scrim disc in play, #1A1714 on paper. Stroke 3px at 1080p; the shape sits in a 22px box centred in the 48px disc. Never use Sony's colours for the face buttons, and never let colour be the only cue.

| Symbol | Drawn as | Default role (INP-02) |
|--------|----------|-----------------------|
| Cross | Two crossed strokes | Hold the primary verb: Carry, Lift the pins, Lift the bar |
| Circle | A ring | Set down, back out, cancel |
| Square | A square outline | Turn or adjust a load |
| Triangle | A triangle outline, point up | Mount, dismount, work doors |
| L1, R1 | Rounded bar with the label in League Gothic 20px | Set by the P01 prototype |
| L2, R2 | Trigger shape with the label in League Gothic 20px | Set by the P01 prototype |
| L3, R3 | Stick disc with the label in League Gothic 20px | Set by the P01 prototype |
| Options | Small pill, "Options" in League Gothic 20px | Pause |
| Touchpad | Wide rounded pill, "Touchpad" in League Gothic 20px | Journal and map; swipe left or right to turn journal pages (proposal) |
| D-pad | Plus shape with the used direction filled | Set by the P01 prototype |

Prompts switch symbol sets automatically when another device is used (INP-03): on a button or key press at once, but on mouse movement only after 50px of travel, so a nudged mouse never makes prompts flicker.

### Keyboard, mouse and touchpad symbols
Same drawing rules as the controller symbols: monochrome outlines, 3px stroke at 1080p, #F3EFE6 in play and #1A1714 on paper. Which key does what is set by the keyboard layout in INP-08 and follows the player's remapping; the labels below are examples.

| Symbol | Drawn as | Example |
|--------|----------|---------|
| Key cap | Rounded rectangle, 40px tall, at least 40px wide, 6px corner radius; label in League Gothic 22px, centred | E, F, R |
| Wide key | The same key cap stretched to fit a word label | Space, Shift, Tab, Esc |
| Mouse button | Mouse outline 26 × 40px with the left or right half filled | Left button, right button |
| Mouse wheel | Mouse outline with the wheel filled; arrows for scrolling | Zoom the map, scroll a document |
| Mouse move | Mouse outline with four short arrows | Look, aim |

### Pointer and touchpad
| Property | Value |
|----------|-------|
| Cursor | 24px ink arrowhead #1A1714 with a 2px #F3EFE6 outline; shown only in menus, the journal, the map and documents, hidden in play |
| Hover | Identical to the selected state of each component, so mouse, keyboard and controller look the same |
| Touchpad (INP-09) | Tap to click, two-finger scroll for documents and the journal, pinch to zoom the map and documents, two-finger swipe to turn journal pages |
| Targets | At least 40 × 40px at 1080p with 8px between targets, for the mouse and the laptop touchpad |

### Controller feedback (rumble and light bar)
| Property | Value |
|----------|-------|
| Rumble in play | Physical events only (INP-04): a load meeting a doorframe, a pin coming free, the bar leaving its stirrups, a stumble, hooves |
| Rumble in menus | A single light tick when a journal page turns; nothing else |
| Rumble on choices | Never. Selecting or confirming a dialogue choice has no rumble, so weight is never implied |
| Light bar | One steady colour per playable character at 40% brightness: Amos #D9C7A3, Nell #F2938A (proposal). Never flashes, pulses or changes with health, danger, trust or choices (INP-05) |
| Settings | Rumble strength 0–100%; light bar brightness 0–100% or off |

### Dialogue choice (secondary button)
| Property | Value |
|----------|-------|
| Background | none, over a 74% #0E0C0A scrim panel |
| Text Color | #F3EFE6 |
| Font | Newsreader, 26px, 400 |
| Padding | 8px 16px |
| Border Radius | 0 |
| Border | none; selected item gets a 3px #F2695E underline |
| Shadow | none |
| Selected | Underline 3px #F2695E, text unchanged; D-pad, left stick, arrow keys or mouse hover move between options |
| Focus Ring | 0 0 0 3px #F3EFE6 |
| Active | Underline thickens to 5px, 100ms; confirm with Cross, the confirm key or a click |
| Disabled | Not shown. Unavailable options are omitted, not greyed |
| Transition | underline 120ms ease |
| Rules | Max 3 options. Worded as how Amos speaks. No icons, colours or rumble for moral weight. No timer in C2_05, C6_01, C6_05 |

### Paper button (dark/inverse variant, used on paper menus)
| Property | Value |
|----------|-------|
| Background | transparent on #F3F1EC |
| Text Color | #1A1714 |
| Font | League Gothic, 30px, 400 |
| Padding | 8px 12px |
| Border Radius | 0 |
| Border | none |
| Selected and hover | 3px #B3192B underline |
| Focus Ring | 0 0 0 3px #B3192B |
| Active | Text #8E1222, underline 5px |
| Disabled | #8F877C, no underline |
| Transition | color 120ms ease |

### Cards: documents and journal pages
| Property | Value |
|----------|-------|
| Background | #F3F1EC (print), #F6F4EC (Nell), #F3F1EA with 15px #CDD9E2 grid (Amos) |
| Border | none; paper edge texture |
| Border Radius | 2px |
| Padding | 52px 60px (document), 40px 48px 40px 100px (ledger, past the margin rule) |
| Shadow | Level 2 when held, Level 1 when laid on the desk |
| Selected | Level 3 shadow and a 2° lift toward camera |
| Transition | transform 220ms ease-out, shadow 220ms |

### Inputs: settings and the C6_04 letter writer
| Property | Value |
|----------|-------|
| Background | #F8F6F1 |
| Border | 2px solid #5B544B (bottom rule only, like a form line) |
| Border Radius | 0 |
| Padding | 8px 4px |
| Font | Newsreader 24px (settings); Amos hand 26px (letter) |
| Placeholder Color | #8F877C |
| Focus Border | #B3192B |
| Focus Ring | 0 0 0 3px rgba(179,25,43,0.25) |
| Error Border | #E0675C |
| Disabled Background | #ECE8E0 |
| Letter rule | Fragments are chosen with the controller, keys or mouse from truthful lines established in play; no free typing is required. The letter must include an admission of harm and Nell's freedom to choose |

### Navigation: pause menu and journal tabs
| Property | Value |
|----------|-------|
| Background | Scrim #0E0C0A at 85% behind a paper stack |
| Height | Tab row 60px |
| Link Color | #3A352F |
| Selected Link Color | #1A1714 |
| Active Indicator | 4px #B3192B rule above the active tab, like a page marker |
| Tab switching | L1 and R1, their keyboard equivalents (INP-08) or a click; the symbols of the input in use sit at each end of the tab row |
| Small screens | Tabs become a vertical list at 900p and below |

### Diegetic components
| Component | Spec |
|-----------|------|
| Objective line | Top left inside the HUD margin. League Gothic 40px #F3EFE6, one Newsreader 22px #B8B0A3 support line. Fades after 6s; the touchpad brings it back with the journal. |
| Subtitles | Bottom centre, max width 1120px, 64px above the HUD margin, 74% scrim, 10px 20px padding, 4px radius. Speaker name in speaker colour. |
| Chapter card | Full-screen #F3F1EC; chapter number line in Old Standard TT 24px; title in League Gothic 96px; one 4px #B3192B rule; dateline in Old Standard TT Italic 24px. |
| Mercy's slate | World object; chalk #E9E7DF on #2F3632; counts only: seats, days of food, routes surveyed. Appears from C3_03. |
| Fund book | Ledger page; dated entries in the keeper's hand (Bea, then Tom, then Nell). Amounts in and out; no totals labelled "good" or "bad". |
| Map | Survey sheet on #F3F1EC, contour brown #8A5A2B, water #6E9BB8, routes in #1A1714 pencil. Mercy redraws as buildings change. Pan with the left stick, a mouse drag or the touchpad; zoom with L2 and R2, the mouse wheel or a pinch. |
| Continuous sequence warning | Full-screen paper notice before C5_04: what closes, which companion stories expire, "Continue" (Cross or the confirm key) and "Not yet" (Circle or Esc) as paper buttons. |
| Damage | Edge vignette rgba(14,12,10,0.0–0.55), muffled audio, breathing. Optional numeric readout in settings. No rumble for damage beyond the physical hit itself. |
| Restart | Newsreader 24px "Back to the yard" style plain text on scrim. No punitive wording. |

---

## 5. Layout Principles

**Base Spacing Unit:** 8px
**Spacing Scale:** 4px, 8px, 12px, 16px, 24px, 32px, 48px, 64px, 96px, 128px

**Grid (1920×1080 reference):**
| Property | Value |
|----------|-------|
| Max Container Width | 1824px (inside the HUD margin) |
| Grid Columns | 12 |
| Column Gap | 24px |
| Row Gap | 24px |
| HUD margin | 48px left/right, 32px top/bottom; the player can widen it to 96px and 64px |

A PC display has no overscan, so there is no TV title-safe area. The HUD margin keeps text off the laptop's bezel edge and away from Windows overlays in the corners.

**Screen anchors:**
| Element | Anchor |
|---------|--------|
| Objective line | Top left, inside the HUD margin |
| Notifications | Top right, max 1 at a time, 4s |
| Context prompt | Bottom right, inside the HUD margin |
| Subtitles | Bottom centre, 64px above the HUD margin |
| Document viewer | Centred page, 880px wide at 100% zoom |

**Section Spacing (menus and journals):**
| Context | Value |
|---------|-------|
| Between major sections | 48px |
| Between sub-sections | 24px |
| Between content blocks | 16px |

**Border Radius Scale:**
| Size | Value | Usage |
|------|-------|-------|
| Small | 2px | Paper corners |
| Medium | 4px | Subtitle scrim |
| Large | 8px | Settings panels (the only rounded panels) |
| Full | 9999px | Controller symbol discs |

---

## 6. Depth & Elevation

| Level | Name | CSS box-shadow equivalent | Usage |
|-------|------|---------------------------|-------|
| 0 | Flat | none | HUD text, prompts on scrim |
| 1 | Laid down | 0 2px 4px rgba(14,12,10,0.12) | Paper resting on the desk or table |
| 2 | Held | 0 12px 28px rgba(14,12,10,0.24), 0 2px 6px rgba(14,12,10,0.12) | Document held up to read |
| 3 | Lifted | 0 22px 44px rgba(14,12,10,0.30), 0 6px 12px rgba(14,12,10,0.14) | Selected page |
| 4 | Over all | 0 0 0 100vmax rgba(14,12,10,0.45) | Menu scrim behind the paper stack |

Shadows come from one key light, upper left, matching the lamp on Mercy's table. Bake paper shadows into the page sprites; on integrated graphics, no real-time blur behind any panel.

---

## 7. Do's and Don'ts

### Do's
1. Write every prompt as the symbol of the input in use plus the verb of the action in League Gothic 32px: Cross "Lift the pins" or a key cap "Lift the pins", never "Press X to interact".
2. Put every interface element inside the 48px/32px HUD margin.
3. Use #F2695E or #B3192B only for focus and selection, so red always means "this one".
4. Render all in-world documents as live Old Standard TT text at 24px, zoomable to 200%, with a transcript toggle.
5. Switch the journal skin with the protagonist: squared paper for Amos, ruled ledger for Nell.
6. Raise subtitle scrim to 85% over snow and bright July light.
7. Hide all interface during the C5_05 walk (one walk prompt), the C6_05 visit (one fold prompt) and the execution transition.
8. Show readiness only as chalk counts on Mercy's slate.
9. Pair every speaker colour with the speaker's name.
10. Offer every hold as a toggle, with adjustable hold time, and let every button and key be remapped.
11. Draw the interface at native resolution even when the world is upscaled.
12. Check every screen on the reference laptop at 60 cm and on a 1366×768 screen.

### Don'ts
1. No honour, reputation, morality, forgiveness or trust meter, ever, in any colour, rumble or light-bar state.
2. No minimap, compass ribbon with icon clutter, or quest markers floating over people.
3. No slow-motion aiming or "special shot" mode, and no interface for one.
4. No icons, colours or rumble that grade dialogue choices.
5. No timers in C2_05, C6_01 or C6_05.
6. No ember #F0702A in the interface except fire and photosensitivity warnings.
7. No Meridian blue-black or gilt outside company documents and livery.
8. No interface text below 20px at 1080p, or below 17px at any resolution.
9. No button-mashing in carrying, door work or the C5_04 rescue.
10. No copying of any existing game's HUD layout, fonts, icons, menus or wordmark, and no Sony button artwork or face-button colours.
11. No real-time background blur or full-screen post-processing on interface panels.
12. No light-bar flashing or pulsing, ever.
13. No prompt flicker between symbol sets from a nudged mouse.

### The AI Slop Test
> If someone saw this and was told AI made it, would they believe it? If yes, redesign.

Tells to avoid in this game:
- A parchment-and-rope "Western" frame around every menu.
- Saloon "WANTED" poster fonts for anything at all.
- Sepia filters standing in for period.
- Glowing outlines on every interactable object (offer it only in the high-contrast accessibility mode).
- A radial weapon wheel styled like every other open-world game.

---

## 8. Responsive Behavior

### Breakpoints (output resolution)
Layout scale is `min(width / 1920, height / 1080)`. Text uses the same scale with a floor of 0.85.

| Name | Resolution | Typical screen | Columns | HUD margin (x, y) | Text scale |
|------|------------|----------------|---------|-------------------|------------|
| 768p | 1366×768 | Weaker 14–15.6-inch laptops | 8 | 34px, 24px | 0.85 (floor) |
| 900p | 1600×900 | 14-inch laptops | 8 | 40px, 27px | 0.85 (floor) |
| 1080p (reference) | 1920×1080 | The reference 15.6-inch laptop | 12 | 48px, 32px | 1.0 |
| 1200p (16:10) | 1920×1200 | 16:10 laptops | 12 | 48px, 32px | 1.0; extra height goes to the world |
| 1440p | 2560×1440 | External monitor | 12 | 64px, 43px | 1.33 |
| 4K | 3840×2160 | External monitor | 12 | 96px, 64px | 2.0 |

Ultrawide (21:9 and 32:9): the interface stays inside a centred 16:9 area by default; a setting spreads it to the full width.

### Pointer targets (mouse and laptop touchpad)
The game is designed around the DualShock 4 and fully playable on keyboard and mouse (D-CH-18, INP-08):
- Minimum target: 40×40px at 1080p, never below 34px at any resolution.
- Minimum spacing between targets: 8px.

### Typography Scaling (player text-size setting)
| Role | 100% | 125% | 150% |
|------|------|------|------|
| Display Hero | 96px | 96px | 96px |
| Section Heading | 40px | 48px | 56px |
| Subtitles | 28px | 34px | 42px (24px also offered) |
| Body | 24px | 30px | 36px |
| Small / Caption | 20px | 24px | 30px |

### Collapsing Strategy
- **Pause menu:** paper stack with tabs at 1080p and up; vertical list at 900p and below.
- **Journal:** two-page spread at 1080p and up; single page with page-turn (L1/R1, keys, a click or a touchpad swipe) at 900p and below.
- **Document viewer:** fit-to-height at 900p and below, with zoom (L2/R2, the mouse wheel or a pinch) and transcript.
- **Subtitles:** wrap to max 2 lines at every size; at 150% allow 3.
- **Prompts:** never collapse into symbol-only; the verb is always shown.

---

## 9. Agent Prompt Guide

### Quick Color Reference
- UI ink: #F3EFE6
- Scrim: #0E0C0A (72–74%, 85% over bright frames)
- UI muted: #B8B0A3
- Paper: #F3F1EC
- Ink on paper: #1A1714
- Card red: #B3192B (on paper), #F2695E (on dark)
- Ember (fire warnings only): #F0702A
- Slate / chalk: #2F3632 / #E9E7DF
- Meridian band / gilt: #1F2A38 / #B8923A

### Example Component Prompts

**Context prompt:**
"Build a context prompt anchored bottom right inside a 48px/32px HUD margin at 1920×1080. A 48px symbol disc, fill #0E0C0A at 60%, 3px ring #F3EFE6 at 35% opacity rising to 100% when available, holding a Cross symbol drawn as two 3px #F3EFE6 strokes in a 22px box. To its right, 'Hold' in Newsreader 20px #B8B0A3 above the verb 'Lift the bar' in League Gothic 32px #F3EFE6. Hold progress is a 5px #F3EFE6 arc filling clockwise over 0.8s. No disabled state; hide when unavailable. Render at native resolution."

**Keyboard prompt:**
"Build the keyboard version of the context prompt in the same place. A 40px-tall key cap, 6px corner radius, 3px #F3EFE6 outline on #0E0C0A at 60%, with the bound key's label in League Gothic 22px centred. To its right, 'Hold' in Newsreader 20px #B8B0A3 above 'Lift the bar' in League Gothic 32px #F3EFE6. Hold progress is a 5px #F3EFE6 bar filling left to right under the key cap over 0.8s. Read the label from the player's current binding, never hard-code it."

**Subtitle line:**
"Create a subtitle block bottom centre, max width 1120px, 64px above the HUD margin. Scrim #0E0C0A at 74% (85% over snow), 4px radius, padding 10px 20px. Speaker name in League Gothic 28px in the speaker colour (Rosa #E8C98A), then the line in Newsreader 28px #F3EFE6, line-height 1.35, max 2 lines of 42 characters."

**Document viewer:**
"Show an in-world document centred at 880px wide on #F3F1EC paper with 2px corners and a baked Level 2 shadow (0 12px 28px rgba(14,12,10,0.24), 0 2px 6px rgba(14,12,10,0.12)). Body in Old Standard TT 24px #1A1714, line-height 1.4; headline Old Standard TT 48px 700. Paper buttons 'Transcript' (Square), 'Zoom' (L2/R2) and 'Read aloud' (Triangle) in League Gothic 30px #1A1714 with their symbols in #1A1714 and a 3px #B3192B underline on the selected one. Background scrim #0E0C0A at 45%, no blur."

**Nell's journal page:**
"Render a ledger page on #F6F4EC with 1px #9DB8D2 horizontal rules every 26px and a double #C8463D margin rule at 44px and 48px. Text in the Nell hand (fallback Newsreader Italic) 26px #1A1714, starting 100px from the left edge. Verification marks in #2D5573. Crossings-out stay visible in #7B7166. Tabs above with a 4px #B3192B marker on the active tab and L1/R1 symbols at each end."

**Chapter card:**
"Full-screen #F3F1EC. Chapter number line in Old Standard TT 24px #5B544B, title in League Gothic 96px #1A1714, line-height 1.0, one 4px #B3192B rule 24px below, dateline in Old Standard TT Italic 24px #3A352F. Fades in with the press-roller sound over 600ms."
