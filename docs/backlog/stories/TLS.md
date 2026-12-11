# Tools and pipeline stories

Owned by the `tools-pipeline` agent. The department turns every rule that can be checked into a check that runs on every change: it imports `world-state/data` into Unreal data assets with the Node validator as the gate, runs per-change and nightly CI with packaged Windows DX12 builds, deploys a nightly build to the reference laptop for QA, bundles the pipeline-state cache, and owns the content lint framework, its speed and its reporting, while each department owns the rules it enforces.

## US-TLS-01: World-state import and editor validation

- **Department:** Tools and pipeline (`tools-pipeline`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M1
- **Priority:** Must
- **Estimate:** 4 / 6 / 9 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01, US-TLS-02
- **Traces to:** D-WS-01, D-WS-02, D-WS-03, D-WS-06, D-WS-07, D-CH-01; world-state/README.md, Rules for anyone changing content; WORLD_STREAMING_ARCHITECTURE.md §1; WORLD_STREAMING_ARCHITECTURE.md §2
- **Missions:** all

**Story.** As a designer or engineer, I want `world-state/data/*.json` imported into Unreal data assets by one command, gated by the same Node validator the writers run, and exportable back to identical JSON, so that the engine, the reference build and the documents read one source of story content and no mission, fact or variant is ever copied by hand.

**Context.** `world-state/` holds eleven data files, the schemas and the Node reference build that is the rules of record (D-WS-03). Today `node world-state/tools/validate.js` reports content 0.1.0: 36 required and 16 companion-arc missions, 34 facts, 23 flags and 24 world objects with 66 variants, in about 0.1 s. Its README sets the rules kept here: validate before committing, bump `contentVersion` for every content change that ships, never reuse or renumber an ID (rename through `aliases`), one owning required mission per fact (D-WS-02), and an unconditioned last variant. US-NAR-02 (C++ rules and golden parity) and US-AUD-02 (lines keyed to missions) need this data in the engine. Without it the P01 record and the card-under-the-leg variant would be hand-copied and drift by M2.

**Scope.**
- `UTNWKWorldStateImporter` in the `TNWKDataImport` editor module (US-ENG-01) and the commandlet `-run=TNWKImportWorldState`, one code path for the editor menu and CI.
- Plain-data asset classes in `TNWKStory`, reviewed by narrative-systems: `UTNWKContentManifest`, `UTNWKMissionAsset` (one per mission, such as `DA_Mission_P01`), `UTNWKWorldObjectAsset` (one per object, variants in order), and tables for facts, calendar, conduct, reactions, arcs, tracks, harms and freeze points.
- The manifest: `contentVersion`, a SHA-256 per file, the mission and flag alias tables and a retired-ID ledger.
- `UTNWKWorldStateExporter`, which patches changed values into the existing file by JSON pointer, keeping key order, two-space indent and the trailing newline.
- A pinned Node LTS runtime (20 or later, no packages) in `Tools/Node/`.
- A variant asset resolver: a `map_layer` variant's `asset` resolves to a row of `DA_SpanLayerCatalogue` (US-WLD-02) and its Data Layer; every other variant's `asset` resolves to a soft object path. Unresolved names go to `Saved/Import/ArtMissing.txt`.
- `world-state/tools/make-synthetic.js`, Node built-ins only, writing a 10× content set for the capacity test.

**Acceptance criteria.**
1. Given the current content version (the `contentVersion` in `world-state/data/world.json`, 0.1.2 on 10 December 2026), when an engineer runs the import on the reference laptop, then it creates one asset per mission and world object and one table per remaining file, the manifest's counts match the validator's summary line, and it takes at most 8.5 s.
2. Given a fresh import, when the exporter writes all eleven files back, then each is byte-identical to its source; given one changed mission window date, the diff touches only that line.
3. Given a data change that fails `validate.js`, such as a second mission establishing `amos.executed`, when the import runs in the editor or CI, then no asset changes and each validator line appears with the file, owning department (narrative-systems) and fix.
4. Given content hashes that differ from the main branch's manifest, when CI imports, then it fails with "bump `contentVersion` in `world-state/data/world.json`" if the version is unchanged or lower than main's.
5. Given an ID present on main, when a change removes it without an alias, or adds an alias whose key is live, whose target is unknown or which chains, then the import fails naming the ID; `ResolveMissionId` returns the target for every alias.
6. Given a Shipping cook, when a variant's `asset` other than `none` does not resolve, then the cook fails naming the object, variant and asset; Development cooks only list it.
7. Given the synthetic 10× set (520 missions, 240 objects with 660 variants), when it is imported and exported, then each takes at most 60 s and the round trip is byte-identical.
8. Given an imported asset edited in the details panel, when the user saves it, then the save is refused with a pointer to "Export to world-state", which validates, writes JSON and re-imports.

**Technical approach.**
- **Five stages, one code path.** The editor menu, the startup check and the commandlet all call `UTNWKWorldStateImporter::Run(FImportOptions)`:
1. *Gate.* Run `Tools/Node/node.exe world-state/tools/validate.js`; on a non-zero exit, stop and report each output line with its file, owning department (narrative-systems) and fix. Nothing in the project changes.
2. *Hash.* SHA-256 each data file and compare with `DA_ContentManifest`. If every hash matches, stop: an unchanged import takes under 1 s. If any changed, apply the version rule of criterion 4 against the main branch's manifest.
3. *Parse.* Read each file with `FJsonSerializer`, keeping the JSON pointer of every field for error messages and the exporter.
4. *Build.* Create every asset in a transient package, in ID order: flatten conditions, apply aliases, resolve variant assets, keep unknown fields.
5. *Commit.* Inside one `FScopedTransaction`, replace the assets under `/Game/WorldState/`. An asset whose ID is gone is deleted only when the retired-ID ledger allows it (criterion 5).

- **Where each file lands.** `world.json` becomes `DA_ContentManifest` (`contentVersion`, hashes, mission and flag alias tables, retired-ID ledger). `missions.json` becomes one `DA_Mission_<ID>` per mission, such as `DA_Mission_P01`, with stages, approaches and freeze points. `objects.json` becomes one `DA_Object_<id>` per object, with dots as underscores (`DA_Object_mercy_layer`) and variants in order. `facts`, `calendar`, `outcomes`, `conduct`, `reactions`, `arcs`, `tracks` and `harms` each become one table (`DT_Facts`, `DT_Calendar`, `DT_Outcomes` …). `DT_Outcomes` carries every flag's value domain, which US-WLD-02 enumerates for its exclusivity check and US-QA-02 for the beat × outcome sweep.
- **Conditions.** `all`, `any`, `not`, `fact`, `knows`, `flag`, `mission`, `band`, `value`, `protagonist` and `date` become a flat `FTNWKConditionNode` array with child indices, so US-NAR-02 needs no UObject per node. The span-layer catalogue uses the same type.
- **Variant assets.** For `map_layer` objects, the resolver looks the asset name up in `DA_SpanLayerCatalogue`; a name with no catalogue row fails the import in every build, because the World State Director could never show it. For other kinds the path is `/Game/World/Variants/<zone>/<asset>`; `none` means hidden. In a Shipping cook an unresolved path fails; in Development it only goes to `ArtMissing.txt` (criterion 6).
- **Unknown fields and aliases.** Unknown fields are kept verbatim in an `ExtraJson` string, so a newer schema field survives an older importer. ID lookups follow `aliases` one step, matching `applyAliases` in `world-state/src/save.js`. For each alias the importer also writes a `[CoreRedirects]` entry to `Config/DefaultWorldStateRedirects.ini`, so a mission script that points at `DA_Mission_<old ID>` still loads.
- **Generated, not committed.** `/Game/WorldState/` is built from the JSON and is listed in `.gitignore`; Git and LFS carry only the JSON, the redirects file and the importer. This keeps binary churn out of LFS and makes merge conflicts impossible on generated assets. Package GUIDs come from a hash of the ID, so a re-import gives identical assets. CI runs the commandlet before every cook. `UTNWKWorldStateEditorSubsystem` runs the hash stage on editor start and when `world-state/data` changes on disk, and offers an import in a notification. It never imports during Play In Editor.
- **Read-only in the editor.** World-state asset classes refuse to save unless the importer's scoped flag is set, and point the user to "Export to world-state" (criterion 8).
- **Exporter.** A tokenizing JSON writer replaces only the changed values at their JSON pointers in the original text, so key order, two-space indent and the trailing newline are kept by construction. Export then runs the gate and a re-import, so the JSON and the assets cannot disagree.
- **Commandlet exit codes** for US-TLS-02: 0 ok, 1 validator, 2 content version, 3 aliases or retired IDs, 4 unresolved asset in a Shipping cook.
- **Runtime.** Content is a `WorldStateContent` primary asset type, always cooked and loaded at boot as one bundle.

**Budgets and headroom.**
- Budget: 4 MB resident allocated inside the 0.6 GB gameplay, script and interface line, designed under 3.4 MB at 2× content; boot load 100 ms of the 35 s cold boot, target 85 ms; editor import 10 s, target 8.5 s; 90 s of the 15-minute CI gate.
- Capacity headroom: built for 2× today's content (104 missions, 68 facts, 48 objects with 132 variants), tested at 10× for text fields.
- Extension headroom: a new data file is one schema definition, one asset class and one registration line; a new condition kind adds a node type; titles can move to string tables for localisation; save changes (D-WS-06) do not touch import; a UE6 port is editor C++ and plain data.
- Schedule headroom: the high estimate of 9 covers key-order-preserving export and reconciling asset names with world-streaming.

**Test plan.**
- Automation tests `TNWK.Import.RoundTrip`, `TNWK.Import.ValidatorGate`, `TNWK.Import.Aliases` and `TNWK.Import.Capacity` run per change.
- Seeded bad data (a second fact owner, a removed ID, a lowered version, an alias chain) proves criteria 3 to 5.
- QA times criteria 1 and 7 on the reference laptop and records the numbers.

**Out of scope.**
- Rules, `IStoryState` and golden parity (US-NAR-02); saves (US-NAR-03); the mission runtime (US-NAR-04); the line database (US-AUD-02); the CI system (US-TLS-02).
- Changing world-state content or rules (narrative-systems and the writers).

**Risks and open questions.**
- Resolved 10 December 2026: `objects.json` now names the architecture catalogue's layers (`L_Mercy_Unfinished` … `L_Mercy_1910_Lost`), so no mapping table is needed; the import fails if a `map_layer` variant names a layer the catalogue lacks.
- Risk: until US-WLD-02 creates `DA_SpanLayerCatalogue`, `map_layer` variants cannot resolve. Mitigation: until the catalogue asset exists, an unknown layer name is a warning in `ArtMissing.txt`; it becomes a failure when US-WLD-02 lands, which is also M1.
- Risk: `validate.js` does not check alias targets or retired IDs. Mitigation: the importer does; proposal to narrative-systems to add both.
- Open question for the owner: is the `contentVersion` bump enforced per merge to main (proposed) or per release build?

## US-TLS-02: CI, packaged builds, nightly laptop runs and content lint

- **Department:** Tools and pipeline (`tools-pipeline`)
- **Epic:** EP-01 Foundations and platform
- **Milestone:** M0
- **Priority:** Must
- **Estimate:** 6 / 8 / 12 engineer-weeks (low / likely / high)
- **Depends on:** US-ENG-01
- **Traces to:** D-CH-01, D-CH-16, D-CH-17, D-WS-02, D-WS-03, D-WS-04, INT-01, DLG-13, P01 tests T1 to T10; WORLD_STREAMING_ARCHITECTURE.md, Content limits; WORLD_STREAMING_ARCHITECTURE.md, Laptop rules; WORLD_STREAMING_ARCHITECTURE.md, Risks; WORLD_STREAMING_ARCHITECTURE.md §4; CHARACTER_PIPELINE_REQUIREMENTS.md §9
- **Missions:** all

**Story.** As an engineer, QA lead or producer, I want every change built, tested and linted the way the game ships, and a packaged build on the reference laptop nightly, so that a broken rule, a `TEMP_` asset or a laptop regression is caught the day it lands.

**Context.** M0 cannot close without this: US-ENG-04's engine gate and US-QA-01's performance runs need packaged builds on the real laptop, because Data Layers differ between editor and runtime (UE-294749) and short tests on a throttling laptop lie. Rules to machine-check: D-CH-16, the content limits, the override registry, one span layer per actor, exclusivity groups, interactable data (INT-01), line IDs (DLG-13) and fact ownership (D-WS-02). Today there are the validator, 58 Node tests (0.3 s), a golden save and six document renderers, but no engine project or CI.

**Scope.**
- One BuildGraph script, `Build/TNWK.BuildGraph.xml`: `Gate` and `Package` per change, `Nightly` once a night; two Windows 11 build agents plus the reference laptop as nightly test agent.
- Test stages: `node world-state/tools/validate.js`, `node --test "world-state/test/*.test.js"`, C++ automation tests under `TNWK.*` (with US-NAR-02's parity suite once it lands) and Gauntlet functional tests.
- The P01 harness: a Gauntlet node with slots T1 to T10, each with its owning story, evidence (frame-time CSV, video, log) and an enabled flag that story sets.
- The pipeline-state cache step: merge the previous night's recorded caches from golden-path and P01 runs into the stable cache and bundle it.
- A build store keeping 30 nightlies and every milestone build, and a symbol store with PDBs for every packaged build.
- The lint framework in `TNWKLint`: `UTNWKLintRule` (rule ID, owning department, fix text), the commandlet `-run=TNWKLint` with `-changed` and `-all`, a JUnit report and `Build/Lint/Exceptions.json`.
- The first rules and their owners: `TempAssets` (tools-pipeline), `MeshLods` for LOD0 to LOD3 and HLOD, `OneSpanLayer`, `ExclusiveGroups` and `SpanLayerLimits` (world-streaming), `TextureSize` and `BlueprintGlue` (engine-platform), `EmberLights` and `OverrideRegistry` (rendering-lighting), `InteractableData` (character-animation), `DialogueLines` (audio-dialogue) and `FactOwnership` (narrative-systems).
- A drift check: the six document renderers run on a clean checkout and any difference fails.

**Acceptance criteria.**
1. Given 20 consecutive changes, when `Gate` runs (incremental compile, changed-asset lint, Node tests, C++ unit and parity tests, the drift check), then 90% finish within 15 minutes, a failure blocks the merge, and no bypass flag exists.
2. Given a change that passes `Gate`, when `Package` runs, then a Development Win64 DX12 build of the test maps with the bundled pipeline-state cache is produced within 45 minutes and must pass before merge.
3. Given a crash dump from a nightly Shipping or Development build, when it is opened, then the symbol store resolves it to source lines.
4. Given the nightly deploy, when the target is not an i7-1370P with Iris Xe on the pinned Intel driver and mains power, then the job fails as "wrong machine" with no numbers; otherwise the build is installed by 02:00 for US-QA-01.
5. Given a Shipping cook, when any cooked asset is named `TEMP_` or references one through any chain, then the build fails listing the asset, the chain, the owner and the fix.
6. Given one seeded violation per active rule, when lint runs, then each failure names the asset, rule, owning department and fix; the clean test project reports none; an expired exception fails.
7. Given each P01 slot enabled by its story, when the nightly runs, then T1 to T8 and T10 report pass or fail with evidence on the reference laptop, and T9 is recorded from US-QA-04's playtests.
8. Given a nightly build whose bundled cache is missing or empty, when it packages, then it fails; otherwise it lists materials the cache misses.

**Technical approach.**
- BuildGraph keeps the pipeline independent of the CI server and of Perforce or Git (open in US-ENG-01).
- `-changed` lints changed assets and their referencers; `-all` runs nightly across eight worker processes.
- A rule needing another story's data (the ember range from US-REN-02, interactable data from US-ANI-02) reports "inactive, waiting for" that story and gates once its data asset exists.
- A false positive is a lint bug: the rule's owner approves an exception of at most 14 days and the fix lands with a regression asset.

**Budgets and headroom.**
- Budget: no game frame time or memory (CI hooks are compiled out of Shipping). `Gate` allocated 15 minutes, designed for 12.75 (compile 6, lint 3, Node 0.5, C++ tests 2.5, drift 0.25); `Package` 45 minutes, target 38; nightly build and deploy 4 hours, target 3 hours 24 minutes.
- Capacity headroom: lint sized for 400,000 assets in a 45-minute nightly run, 40 span layers (17 today), ten golden paths (three today) and 1,000,000 lines, ten times DLG-13's 100,000.
- Extension headroom: a new rule is a subclass and one registration line; a Lowest floor laptop or a High test machine is another agent; UE6 keeps BuildGraph; a no-meter rule from ui-ux needs no framework change.
- Schedule headroom: the high estimate of 12 covers buying build agents, hardening the laptop agent and the first full cook.

**Test plan.**
- A seeded test project (one violation per rule, a `TEMP_` asset two references deep) and its clean twin run on every framework change.
- A stage over its time allocation three days running is a bug.
- QA proves criterion 4 by pointing the job at a workstation, and criterion 3 with a deliberate crash.

**Out of scope.**
- What the nightly measures (US-QA-01); the beat × outcome sweep (US-QA-02); look-cam captures (US-REN-05).
- Precaching and the first-launch screen (US-ENG-03); the world-state import (US-TLS-01).
- The assertions inside each P01 slot, supplied by US-ANI-05, US-ANI-04, US-AUD-03, US-CIN-02, US-UI-01 and US-ENG-05.

**Risks and open questions.**
- Open question for the owner: can the reference laptop be a dedicated nightly machine, or should a second Latitude 5540 be bought? Daytime use collides with the warm-up.
- Open question for the owner: which CI server (Horde, TeamCity or Jenkins), and what build-agent budget?
- Risk: the gate outgrows 15 minutes. Mitigation: changed-asset lint and test sharding.
- Risk: the story sits at the 8-week split line. Proposal to the producer: move the rule catalogue to an M1 story.
