# World state: The Names We Keep

The foundation that remembers everything: story facts, player outcomes, the story calendar, which version of each world object shows, the conduct record, and the save file. The design and its reasoning are in [docs/WORLD_STATE.html](../docs/WORLD_STATE.html). This folder is the working version.

- `schema/` holds JSON Schemas. `mission.schema.json` is the bible's mission data contract, `save.schema.json` is the save format, and `content.schema.json` covers everything else.
- `data/` holds the content. There's a record for all 36 required missions and the 16 companion-arc missions, plus facts, tracks, calendar, conduct rules, reactions, freeze points, arcs and world objects.
- `src/` is the reference implementation, in plain Node with no packages. It's the rules of record: the engine port must give the same answers.
- `test/` has the rules as tests. Three full playthroughs (generous, middling, careless) run the entire campaign and must land on the bible's three endings.
- `fixtures/saves/` holds golden saves. Every future build must load them.
- `tools/` has the content validator, the art variant manifest, the golden-save writer and the doc builder.

## Commands

Needs Node 20 or later. Run these from this folder.

```powershell
node --test "test/*.test.js"
```

```powershell
node tools/validate.js
```

```powershell
node tools/manifest.js
```

```powershell
node tools/build-doc.js
```

```powershell
node tools/bench.js
```

The engine is Unreal Engine 5.8.x and the game is Windows PC only, with a laptop on integrated graphics as the minimum machine (D-CH-01 and D-CH-17 in `AGENTS.md`). On that laptop, `tools/bench.js` shows a full campaign replays in under 0.1 ms and a save loads in about 1.3 ms.

## Development story snapshots

Run `node tools/export-beats.js` to regenerate `exports/beat-snapshots.json` and `node tools/export-beats.js --check` to verify it against the current content and replay rules. The editor checks the source hashes at startup and logs the affected files and regeneration command if the export is stale.

Each required mission gets a Running snapshot after arrival and an After snapshot after completion and any normal free-roam return. After uses the latest completed required mission even while a companion mission runs. The three canonical playthroughs each supply 72 snapshots. The seven outcome selections and the named `qa.c4_04.low_fund` replay have separate selector IDs. Those fixture IDs do not alter the playthroughs or shipped content.

The export is JSON with one snapshot record per line so Unreal can index the file and parse only the selected view. The game no longer reads this file: US-NAR-02's core replays the same profiles itself. The export is the oracle for the automation test `TNWK.Story.State.SnapshotParity`. In Development or Test, `tnwk.Story.Picker` opens the picker, `tnwk.Story.Beat C4_04 Running qa.c4_04.low_fund` replays a profile or the QA fixture to a beat, and `tnwk.Story.Dump` logs the result.

## Rules for anyone changing content

1. Run `node tools/validate.js` before committing. It checks the schemas and the campaign rules: fact ownership, calendar windows, jumps, variant defaults, reaction fallbacks and every condition reference.
2. Bump `contentVersion` in `data/world.json` for every content change that ships.
3. Never reuse or renumber an id. To rename, add the old id to `aliases` in `data/world.json`, so old saves keep loading.
4. A story fact's value lives only in `data/facts.json`, and exactly one required mission establishes it. Nothing else can set it.
5. Every world object's last variant is its default, with no condition.
6. Golden saves are permanent. When the save layout changes, raise `CURRENT_VERSION` in `src/save.js`, add a one-step migration, and add a golden save for the old version.
