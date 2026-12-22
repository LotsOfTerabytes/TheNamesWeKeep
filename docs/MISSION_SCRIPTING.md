# How to write a mission for the early playable

The early playable tells the whole story in simple staging: one C++ file per chapter in `Source/TNWKGame/Private/Opening/`, on the director `ATNWKOpeningDirector`. It is TEMP staging on simple stand-ins (US-GPL-09 to US-GPL-15 stay open), but it is what the owner plays, so it should feel finished.

`TNWKOpeningChapterOne.cpp` is the example to copy. Read all of it before writing anything.

## Where things come from

| What | Where | Rule |
|---|---|---|
| What happens | `docs/STORY_BIBLE.md`, the mission's paragraph | Facts never change with choices |
| Stages, choices, approaches, failure | `world-state/data/missions.json` | Play every stage, by its id, in order. Don't edit the records |
| Lines | `docs/DIALOGUE_DRAFT.md`, the mission's scene | IDs are `<mission>_<speaker>_<nnnn>` in tens, by order in the scene. List them with `node tools/import-screenplay.js`, then read `Saved/Dialogue/lines.json` |
| Look, light, hour | `docs/VISUAL_REQUIREMENTS.html` (search the mission id), `docs/MISSION_BUILD_SHEETS.md` | |
| Where places are | `TNWKOpeningPlaces.h`, `TNWKOpeningValley.h` (the open valley: real places at real coordinates) | |

## The shape of a mission

- Register it in the chapter's `Chapter…Missions()` table: title, when and where, who offers it, the player's answer (`Ready`), what the day's objective says (`DayLine`, one plain sentence that says who to talk to), each choice flag with the stage that commits it, and a content `Notice` if it shows a fire or a death.
- `Build<id>(FName Stage)` runs when a stage is reached: it stages the scene and adds steps with `Add(...)`. When the steps are done the next stage follows.
- The first stage begins under a cover (the title card), so place everything directly. A later stage either carries on from the one before, or begins with `Add(Cover(Card, [this]() { ... }))`.
- Any stage can also be entered from a save or a restart, under a cover: `if (CoverApi->IsCovered()) { ... }` puts everyone and everything where that stage expects them. Do this for every stage after the first.
- Begin staging with `StageMercy(true, true)`: it hides everyone, resets the yard and dresses every chapter's things.

## Steps

`Say({ids})` · `Do(work)` · `Wait(s)` · `Until(objective, done)` · `GoTo(objective, place, radius)` · `Use(objective, place, verb, hold, range)` · `UseOn(objective, actor, offset, verb, range, arrow)` · `UseOneOf(objective, targets, onUsed)` · `Choose({two or three answers}, onChosen)` · `Slide(thing, transform, seconds)` · `Cover(card, work)` · `MountUp` / `GetDown` · `RideTo(objective, place, radius, lines)` · `TakeUp(thing, held)` / `PutDown(thing, on, at, yaw)` · `LiftPerson(who)` / `SetPersonDown(who, at, yaw)` · `WaitFor(who, at, speed)` · `TurnTo(place)` / `TurnToPerson(who)` · `ShowPerson(who, at, yaw)` · `Caption(text, seconds)` · `Commit(flag, value)` · `Missions->ChooseApproach(id)` · `Missions->RaiseFailure(condition)` (a condition the record names).

- Steps added inside `Choose` or `UseOneOf` go on the end of the list, so add everything that follows there too.
- An empty objective keeps the last one. Objectives are plain orders: "Carry their things to the porch".
- Things by name: `MakeThing(id, at, yaw, shape, size, colour, mesh, solid)`, `Thing(id)`, `ShowThing(id, bool)`, `PlaceThing(id, at, yaw)`. `MakeRoom(id, at, inner size, mesh, lamp)`, `MakeGround(id, centre, road length, seed)`, `MakeWagon(id, at, yaw)` / `OtherWagon(id)`. Make them once in `BuildSets…()`, hidden if the story hasn't reached them; show and hide them in `Dress…()` from the story state (`IsDone("C2_05")`, `FlagOf("c2_05.manner")`).
- A mesh name is used if that art exists and the plain shape shows if not, so ask for the mesh you want by the names in the art list below.
- New people: `AddPerson(id, name, coat colour, hat, skirt, height, art)` in `BuildSets…()`.
- `SetTime(h, m)` is fair weather; `SetSky(h, m, ETNWKAtmosphereWeather::Overcast, wet, snow)` for the rest.
- `bGunAllowed = true` lets Amos draw in this stage. `bHoldSaves = true` while something can't be saved halfway. Both reset with the steps.
- Who is played comes from the record: in Nell's missions the player is Nell already. Don't `ShowPerson` the lead.

## What makes it good

- Every scene has something for the hands to do. Never more than five or six lines without the player acting, except where the scene is the point (C2_05, C6_05).
- Two or three different kinds of play in a mission: ride, carry, look for, choose, mend, talk, hide, fight.
- Put the speaker where the camera sees them, in front of the player and not in a line behind him. People look at whoever speaks.
- Keep walks under fifteen metres unless something is said on the way, and rides under forty seconds.
- Say what is happening. A player who has never read the story must always know where they are, who this is, what they are doing and why. Use the card, the objective and a caption.
- Restraint first: leaving, talking and surrender always work. Nobody protected can be hurt. Archie is never near a fight. No score, meter or judgement, ever.
- New lines are welcome where a scene is thin: short, in the voice guide's voices, put into the draft in the right scene with a `> **Note:**` saying they are new for the writers to approve, and never a new story fact.

## Rules

- Don't edit headers, other chapters' files or the records. If you need something from the shared code, say so in your report and work round it.
- Constants and helpers in an anonymous namespace need names nobody else uses (start them with the chapter: `C2WashLine`). No file-scope `using namespace`. Packages merge source files.
- `AutoOption` is 0 or 1 in automated runs, which take that answer everywhere and must be able to finish: everything needed must be reachable by walking to a target and pressing or holding one button. The automated player finds its way within about twenty metres.
- Only fire is lit in fire's colours. Nothing flashes.
- Everything is original. Nothing is copied from any game.

## Checking

- `Build.bat TheNamesWeKeepEditor Win64 Development -Project=<uproject> -WaitMutex -SingleFile=<full path of your file>` compiles one file without touching anyone else's work.
- The playthrough test: `TNWK.Game.Opening.WagesReturned` (first answers) and `.WagesKeptAfterRestart` (second), with `-OpeningFrom=C2_01` to start after a mission, `-OpeningUntil=C2_03` to stop after one, `-OpeningSpeed=4`. With `-RenderOffscreen` it saves pictures to `Saved/Screenshots/WindowsEditor/Opening/`.
