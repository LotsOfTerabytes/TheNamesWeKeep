# Proof of concept: what a grey-box map needs

The Names We Keep is an unofficial fan concept. This note covers the proof-of-concept wiring in `Source/TNWKGame/*/Wiring/` and the stand-in player in `Source/TNWKGame/*/Player/`. It first compiled and ran on 21 December 2026: `TNWK.Game.ProofMap` plays the generated map, walks the player, and checks that Mercy changes with the story at P01, C1_04 complete and C5_04, then returns to P01.

## Game mode

In the map's World Settings, set **GameMode Override** to `TNWKProofGameMode`. It spawns the stand-in Amos with the TNWK controller and camera. At BeginPlay it connects these six things:

1. The story date and running mission go from `UTNWKStorySubsystem` to the Atmosphere Director (REN-01's `ITNWKStoryDateSource`).
2. The player's protagonist-swap check reads the Cover API's `IsCovered`.
3. The World State Director reads the beat, flags and facts from `IStoryState`, and the story's beat, outcome and date events trigger a refresh.
4. Layer changes go behind the Cover API: `BeginFade`, then `AddPendingWork`, then the change applies on the first covered frame, then `CompleteWork`, then the reveal. A load applies at once. Free-roam outcome changes wait for the next covered change. The real policy is US-WLD-03.

5. The conversation director gets US-AUD-02's line database (`Saved/Dialogue/lines.json`, every mission chunk requested at start), a read-only story view (facts, and mission completion through `GetMission`), and a line condition source over `IStoryState::CompileCondition` and `EvaluateCondition`. Its `Player` cast role is mapped to `IStoryState::Protagonist()` at start and at every beat change.
6. The scene director gets a conversation port (start, pause, skip, stop). Line events go back to it as `NotifyLine*`. The player camera is taken when a scene starts and handed back from the scene's last frame when it ends.

Interactables and horses need no wiring: the player character is their `ITNWKInteractor` and `ITNWKHorseRider`.

Without the override, nothing is wired and each system runs on its own defaults.

## Generating the grey-box map

After a successful editor build, run this from the project folder with the editor closed:

```
UnrealEditor-Cmd TheNamesWeKeep.uproject -run=TNWKProofMap
```

It reads `world-state/fixtures/layers-golden.json` (run `node tools/layer-golden.js` first if it is missing) and writes only under `/Game/Maps/Proof` and `/Game/Rendering/Atmosphere`:

- `/Game/Maps/Proof/L_ProofMercy`: a World Partition map containing:
  - 100 m of flat ground with collision;
  - a player start facing north;
  - the GameMode Override set to `TNWKProofGameMode`;
  - the reading-room shell with the 86 cm doorway, and three houses;
  - a `TNWKHorse`;
  - a table carrying a `TNWK Interactable` component. The component has no Definition: set one as in "Placing an interactable".

  The map has no lighting of its own.
- `/Game/Maps/Proof/DataLayers/L_Mercy_*`: one runtime Data Layer for each of the 11 `L_Mercy_*` catalogue rows. Each holds grey boxes for its state, so each state looks different. A row of text labels north of the start names the active layers.
- `/Game/Maps/Proof/DA_SpanLayerCatalogue`: all 17 catalogue rows. The `L_Mercy_*` rows point at those Data Layers; the rest are "not built".
- `/Game/Rendering/Atmosphere/MPC_World`: the nine scalars and the `WindDir` vector. An existing asset with all ten parameters is reused, not rewritten.

Rerunning it deletes and rebuilds the map. The assets are replaced in place, keeping their references and MPC parameter IDs. The Director looks for its catalogue at `/Game/WorldState/DA_SpanLayerCatalogue` by default, so `DefaultGame.ini` points it at the proof one until US-WLD-02 has a real catalogue:

```
[/Script/TNWKWorld.WorldStateDirector]
CatalogueAsset=/Game/Maps/Proof/DA_SpanLayerCatalogue.DA_SpanLayerCatalogue
```

## The map must have

- **No sun, sky, fog or lighting of its own.** Leave out any Directional Light, Sky Light, Sky Atmosphere, Exponential Height Fog, Volumetric Cloud and unbound Post Process Volume. The Atmosphere Director spawns the only rig. If the map has foreign lighting, the director refuses to spawn and logs `REN.SoleAuthority`.
- **World Partition with Data Layers** named after the span layers. For the first deliverable those are `L_Mercy_Unfinished`, `L_Mercy_OldWindows`, `L_Mercy_PressRoom`, `L_Mercy_NewWindows` and `L_Mercy_Aftermath`. Each actor belongs to exactly one layer. Every `L_<Area>_<State>` row in `/Game/WorldState/DA_SpanLayerCatalogue` must point at its Data Layer asset; a row with no asset is logged as "not built" and skipped. `S_Leaf` has no asset mapping until US-WLD-05.
- **Floor and walls with collision** that blocks the `Camera` channel, so the camera can pull in. The reading-room doorway is 34 in (86 cm).
- **Optional:**
  - A `TNWKCameraVolume` (Mode Interior, blend 0.4 s) around the reading room.
  - A `TNWKHorse` to ride (see below). A `TNWKMountStub` is the fallback when no horse is within 3 m.
- **Assets loaded if present:**
  - `/Game/WorldState/DA_SpanLayerCatalogue`
  - `/Game/Rendering/Atmosphere/MPC_World` and the `SP_*` season profiles
  - The world-state JSON under `world-state/data` for the story subsystem

## Controls

Bindings are temporary, built in code by `UTNWKDefaultPlayerInputSource` until US-ENG-05 lands.

| Action | Gamepad | Keyboard and mouse |
|---|---|---|
| Move | Left stick (walk, jog or run by how far it is pushed) | W A S D (Left Shift runs, Left Ctrl toggles walk) |
| Look | Right stick | Mouse |
| Aim | L2 | Right mouse button |
| Camera button (recentre, or swap shoulder while aiming) | R3 | Middle mouse button or V |
| Verbs | Cross, Circle, Square, Triangle | E, Q, R, F |
| Mount or dismount | Triangle | F |
| Ride: pace | Left stick forward (how far it is pushed is the pace; Left Shift or a full push for more) | W held (60% pace; with Left Shift, full) |
| Ride: steer, back up | Left stick sideways; pulled back from a standstill | A and D; S from a standstill |

## Placing an interactable

1. Make a `TNWKInteractableDefinition` data asset. Give it:
   - verbs from `DA_VerbTable`, each with a button role (Primary, Back, Adjust, Mount or door) and a hold class;
   - at least one approach point;
   - optionally a close view per verb (camera location and rotation in the component's space, FOV, blend-in).

   Set the verb table in Project Settings (TNWK Interaction).
2. On any actor, add a **TNWK Interactable** component at the object's reference frame, and set its Definition.
3. Play. Within 2.5 m, facing it, from the side of its best approach point, it takes focus with a 0.2 s hysteresis.
   - `OnFocusChanged` fires, and `OnFocusVerbsChanged` carries the verbs for prompts.
   - Pressing the role's button calls `PressVerb`, and releasing it calls `ReleaseVerb`.
   - Hold time and toggle come from the player's setting (default 0.8 s), never from repeated presses.
   - A verb with a close view moves the camera there until the verb completes, is cancelled, paused or interrupted.
4. A mount stub keeps its Triangle or F mount. A verb with the Mount or door role on the focused interactable takes that button first.

## Playing a test scene

1. Make a Level Sequence with a Camera Cut track (the scene's cameras) and the cast's animation.
2. Make a `TNWKSceneAsset`, for example `SC_P01_Test`:
   - SceneId, Sequence and End Behaviour (`ReleaseToPlay` hands back on its own).
   - Cast slots by role. The player registers as `amos` (or `nell`). Other actors need the tag `Cast.<role>`.
   - Optional conversation cues.
3. Conversations are found by ID:
   - first, a registered asset (`UTNWKProofWiringSubsystem::RegisterSceneConversation`);
   - then `/Game/Dialogue/Conversations/DA_Conversation_<Id>`.

   The conversation director resolves cast roles to participants (`Amos` is `amos`). A role of `Player` follows the protagonist.
4. In play, run `tnwk.Proof.PlayScene /Game/Path/SC_P01_Test.SC_P01_Test`. It arms the scene, waits up to 10 s for its prestream, then plays.
   - Player control releases at once.
   - At the end, the gameplay camera starts on the scene's last frame and eases back to its own framing over 0.8 s.
   - `tnwk.Proof.ReleaseScene` releases a scene that holds at its end.
   - A skip moves a choice's conversation to the scene's resume line (`SeekToLine`). If the seek is refused because a choice lies on the way, the conversation carries on and the choice is still offered.

## Placing a horse

1. Place a `TNWKHorse` (US-HOR-01), or have the horse registry spawn one. Its mesh needs a `SaddleSocket`; without one the rider sits at the mesh origin.
2. Within 3 m, press Triangle or F. The player mounts from the nearer clear side.
   - There is no mount animation yet. The mount completes after 0.6 s, or cancels if the horse moved away.
   - Dismount the same way, to whichever side is clear. The horse must be nearly still.
3. While riding:
   - Pace, steer and back-up are held intents, never tap counts (HRS-08).
   - The camera uses its Mounted profile, driven from the rider. The pivot is the horse's capsule at saddle height. The saddle's movement reaches the camera only when the head-bob comfort option is on.
4. With no horse within 3 m, Triangle mounts a focused `TNWKMountStub` instead.

## Beat picker and debug commands

- `tnwk.Story.Picker` opens the beat-picker window. You can also use `tnwk.Story.Beat P01` or `tnwk.Story.Beat C4_04 After`. A beat change fires `OnBeatChanged`, and the yard switches behind a fade.
- `tnwk.World.Beat C4_04` pins the world's beat without moving the story. `tnwk.World.Beat story` releases it.
- These commands print state to the log:
  - `tnwk.World.Layers` (active layers)
  - `tnwk.Story.Dump` (story state)
  - `tnwk.atmo.stack` (where each atmosphere value comes from)
  - `TNWK.Cover.Dump` (cover state)
- `tnwk.atmo.time 16:30` sets the clock for the P01 look. `tnwk.atmo.weather Rain` sets the weather for C4_04.

## Known gaps

- **Conditioned dialogue:** every variant line in `Saved/Dialogue/lines.json` carries a `conditionJson` taken from `tools/dialogue-conditions.json` (rerun `node tools/import-screenplay.js` after changing either the draft or that file). A condition that fails to compile is treated as not met.
- **Mount animation:** there is none yet (character-animation). Mount and dismount complete on a timeout, and rider posture is stored but not applied.
- **Scene camera handoff:** the scene director has no camera port. The camera is taken and handed back on `OnSceneStarted` and `OnSceneEnded`. The 0.5 to 1.5 s handoff blend into a scene is US-CIN-02's, so a scene starts on its own first camera.

- **New game:** before P01 starts, the world resolves as P01 running, so the yard is dressed for the first mission. world-streaming should confirm this.
- **Atmosphere at map start:** the World State Director's own begin-play resolve runs before the wiring exists. The wiring resolves again straight away, as at a load, with no load screen held yet (TODO in US-WLD-02).
- **Missing pieces from other departments:**
  - Locomotion is Character Movement until US-ANI-03.
  - The body is a TEMP cylinder until a playable definition supplies a mesh.
  - Camera fades need rendering-lighting's dither material reading custom primitive data slot 7.
