# Art overhaul plan

Started 22 December 2026, after the owner said the graphics are below their standard and that everything on screen should be treated as a placeholder.

**Decided by the owner, 22 December 2026:**

- **The look is painterly.** Realistic shapes and proportions with simplified, hand-painted surfaces, like an illustrated book. This refines the natural look in `docs/VISUAL_REQUIREMENTS.html`; its colour script, colour rules, silhouettes, places and props all still apply.
- **Blender 5.2 LTS** makes the art. Public-domain (CC0) scans from Poly Haven and ambientCG may be used, up to 3 GB of downloads.

## What is wrong today

Seen in pictures from build 14:

| Problem | Cause in the code |
|---|---|
| People are jointed dolls; faces are balls and boxes | `UTNWKGreyboxFigure::BuildPerson` stacks about 50 engine spheres, cylinders and cubes |
| Horses, wagon and coach are toy-like | `BuildHorse`, `ATNWKGreyboxWagon::Build`: the same shapes |
| Trees are cones and balls on sticks | `ATNWKOpeningValley::BuildGrowth` |
| The ground is bare and flat; roads have ruler-straight edges | One noise texture at one scale, colour per 5 m or so, roads laid on as separate ribbons |
| Mountains are smooth dunes | The same mesh and texture as the valley floor, with no rock shapes |
| Water is a flat grey-blue strip | One plain colour, no shore, no movement |
| Buildings are boxes; the reading room has no roof, trim or clutter | `L_ProofMercy` grey boxes and `BuildSets` |
| Everything looks like the same plastic | One material (`TEMP_M_Grain`) for wood, skin, cloth, rock and iron |
| Interiors are flat and harsh | One lamp, no bounce, no contact shadow, nothing dark to set it against |

All of it passes through about six source files, so real art can replace it piece by piece while the game stays playable.

## What "painterly" means here

Rules an asset has to meet, so that everything belongs to one picture:

1. **Big shapes first.** A clear silhouette and two or three planes of light. No noisy small detail.
2. **Brushwork in the surface.** Colour textures are painted, or made from CC0 scans by our own paint filter: detail merged into strokes, and colours pulled towards the mission palettes. A raw scan never ships.
3. **Edges catch light.** Worn wood, rock and cloth have softened, lighter edges and darker creases painted in.
4. **Light warm, shade cool.** Shadows keep colour and are never black.
5. **Distance simplifies.** Far things lose contrast and move towards the sky's colour.
6. **Mostly matt.** Only water, glass, wet ground, metal and eyes shine.
7. **The existing colour rules hold:** ember only for fire, Meridian blue-black and gilt only for the company, card red only for Nell and the press.
8. **No full-screen paint filter.** It smears faces and text, and costs time the laptop doesn't have. The paint is in the art.

## How it is made

- **Sources are scripts.** `art/blender/*.py` build each mesh and texture without opening a window, so any piece can be made again and reviewed as text. Blender lives in `Saved/Tools/` and is not committed.
- **Import by commandlet.** `-run=TNWKArt` turns the exports into `/Game/Art/...`. Finished assets are committed through Git LFS.
- **Swap behind the same calls.** Game code asks for a named piece ("pine", "wagon"). If it exists it is used; if not, the grey-box stays. Each step can be played.
- **Collision, place, scale and handles don't change**, so missions, saves and tests keep working.
- **Sources are recorded.** `art/SOURCES.md` lists each downloaded file with its page and licence. CC0 only: Megascans and other marketplace files can't go in a public repository.
- **Laptop first.** Every mesh has levels of detail; no Nanite. Limits are in `docs/WORLD_STREAMING_ARCHITECTURE.md`: 2,500 draw calls and 2.5 million triangles a frame, 33.3 ms.

## Order of work

Each step ends with before-and-after pictures from the same cameras, a frame-time run, both story routes passing, and a build the owner can play.

| Step | What | Passes when | Backlog |
|---|---|---|---|
| **A1. Valley** | Painted ground that blends grass, dirt, rock and road; pines, aspens, grass, scrub, rocks; mountains with rock faces; a creek with a shore | A picture from any road has no basic shapes in it; the valley holds 30 fps | US-WLD-05 (foliage), US-REN-05 (look cams) |
| **A2. Light and air** | Warm and cool balance, haze by distance, painted clouds, softer interiors with bounce | Each mission's pictures sit nearer its colour script; night stays as bright as `OpeningNight` asks | US-REN-02, US-REN-04, US-REN-05 |
| **A3. Mercy** | Reading room inside and out, houses, bunkhouse, cookhouse, water tower, fences, table, stove, lamps, supper things | Supper and the yard look finished and lived in | US-WLD-04 |
| **A4. People** | One continuous body and head with painted faces, hair, hands and period clothes; Amos, Nell, Rosa, Bea and Tom first, then the rest | The five tell apart in silhouette at 50 m; faces hold up in conversation; walks still plant their feet | US-ANI-01, US-ANI-07 |
| **A5. Horses, wagon, coach, animals** | A real horse with tack, Rosa's wagon, the Meridian coach, valley animals | Riding looks right at walk, trot and canter | US-HOR-01, US-HOR-03, US-AI-04 |
| **A6. Mission places** | Riggs Station, Black Creek 1891, the pass, the archive, the claim | Every stage of P01, P02 and C1_01 has no grey-box in view | US-GPL-18 |
| **A7. Effects and finish** | Fire, smoke, dust, rain on surfaces, painted title and cards, full performance pass | No `TEMP_` art is left in the opening; 30 fps in every place measured | US-GPL-04, US-QA-01 |

A1 is first because the land fills most of every outdoor picture and proves the whole pipeline. People are the hardest step and the one the owner will notice most, so A4 starts as soon as the pipeline has been proved on simpler things.

## Where it stands, 22 December 2026

| Step | State |
|---|---|
| A1 Valley | In the game. Runs no slower than the grey-box did |
| A2 Light and air | Started: softer lamp, daylight indoors, painted flames. Clouds, haze and the colour script are not done |
| A3 Mercy | In the game. The sawhorses, lumber stacks and rafters lying in the yard are still boxes |
| A4 People | All fifteen in the game, waiting for the owner's approval of faces and colouring |
| A5 Horses, wagon, coach, animals | In the game |
| A6 Mission places | In the game, except the rails at Riggs |
| A7 Effects and finish | Not started |
| The county seat (C1_03) | Made, in the game: law office, sheriff's office, two shop fronts, courthouse, boardwalk, Pike's and Dane's rooms with their desks. **A proposal: the look waits for the owner's approval** |
| The Prices' cottage and the press (C1_02, C1_04) | Made, in the game: cottage, trunk, washtub, rolled plan; the hand press whole and in five parts, type case, first printed sheet. **A proposal, as above** |
| Pike, Dane, one of Harker's escort, Nell at ten and Harker as foreman in 1891 | Made, in the game. Faces, colouring and clothes the visual requirements don't state are new details. **A proposal, as above** |

## Risks

- **People and horses are the hard part.** Scripted modelling handles land, buildings and props well. Faces and natural movement may need a base body or an artist. A4 starts with one test head and body for the owner to judge before the other people are made.
- **Frame time.** The default picture leaves about 14 ms spare across the valley, and grass and trees will spend it. Each step is measured.
- **Download and repository size.** 1K and 2K textures only. Raw downloads stay in `Saved/`, outside Git.
- **Animation is still procedural.** Better bodies will show up stiff movement; US-ANI-03's motion matching needs captured movement that doesn't exist yet.
