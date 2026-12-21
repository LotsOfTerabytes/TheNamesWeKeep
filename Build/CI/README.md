# Provider neutral CI implementation

US-TLS-02 implementation in progress. This is local tooling, not a configured hosted CI service, branch policy, nightly deployment, or QA acceptance.

## Local checks

Run from any directory with Node 20 or later:

```powershell
node tools/ci/run.js --mode local --engine-root "C:\Users\jesse.russell\Epic Games\UE_5.8" --run-id local-20261211-a
```

The runner checks module boundaries, engine identity and the patch register, world-state content, Node tests, lint policies, P01 slots, and generated-document drift. Each command has a named log. JSON and JUnit reports are written to `Saved/CI/<run-id>/`. Missing or failing checks return nonzero. A blocked dependency returns 2. Run IDs cannot replace an existing report of the same mode.

Renderers execute in a new sandbox below that run directory. The six renderers produce seven outputs. Comparison canonicalizes CRLF to LF because Git may normalize working-tree line endings; every other character remains significant. The source checkout and rendered pages are never rewritten by this check.

## Gate and Package

`--mode gate` also builds the editor, executes the existing `TNWKBlueprintGlue` commandlet, runs `TNWKLint`, and requires exported successful editor and client automation reports. Zero tests, a missing report, a failure, or unrun tests fails. Both UnrealBuildTool and AutomationTool run through UE 5.8.4's bundled `.NET 10.0/win-x64/dotnet.exe`; no globally installed .NET version is assumed.

Pass `--change-base <full ancestor commit>` to use changed-asset lint. The provider supplies that base and the runner records the resulting package manifest. The native commandlet expands the selection through transitive referencers, including referencers of removed packages. Without a base, or for source, policy, plugin, and configuration changes, Gate scans all assets. When US-NAR-01's exporter is present, local checks and Gate both run it in `--check` mode to reject stale snapshots.

`--mode package` requires a passing Gate report under the same run ID and unchanged source fingerprint. It requires US-ENG-03's real recorded stable-cache manifest at `Saved/PSO/StableCacheManifest.json`. A missing, empty, corrupt, unrecorded, or differently pinned cache blocks or fails before cooking. The verified cache uses Unreal's exact runtime path `Content/PipelineCaches/Windows/TheNamesWeKeep_PCD3D_SM5.stable.upipelinecache`. The engine branch explicitly stages this Windows directory as UFS because stock Win64 staging searches a different directory name. Package verifies the exact path in the archived Win64 UFS manifest before issuing its own manifest. Packaging uses UAT `BuildCookRun`, Development Win64, the explicit test-map list, and retains PDB files.

The expected stable-cache manifest fields are `schemaVersion: 1`, `engineVersion`, `engineChangelist`, `platform: PCD3D_SM5`, `recordedBuildId`, `cache` (project-relative), `sha256`, `routes`, `materialMisses`, and `sourceRecordings`. Each recording identifies `routeId`, `buildId`, a positive `pipelineCount`, and an existing project-relative recording `log`. This is a proposed producer/consumer integration format for engine-platform review; it does not implement US-ENG-03's recording or merge runtime.

`Build/TNWK.BuildGraph.xml` exposes `LocalChecks`, `Gate`, `Package`, `WorldStreamingChecks`, and `Nightly`. Use the engine's `RunUAT.bat BuildGraph` entry point with `-Script=<absolute project>/Build/TNWK.BuildGraph.xml`, `-Target=LocalChecks`, and `-set:ProjectRoot=...`, `-set:EngineRoot=...`, `-set:RunId=<unique build ID>`. `Package` depends on `Gate`. `Nightly` depends on `Package`, or on `WorldStreamingChecks` when the explicit valley feature is enabled. Agent names are logical roles only. No provider credentials, merge configuration, service, scheduled task, account, or remote are installed.

## PSO recording seed

BuildGraph `-Target=PsoSeedPackage` runs `PsoSeedGate` and then the recording-only Development cook. Invoke them directly with `--mode gate --for-pso-seed` and `--mode pso-seed-package` under the same fresh run ID. Use an integration checkout that contains the ENG-owned recording source and shader settings. The seed Gate requires explicit effective shared shader code, stable shader keys and Windows `PCD3D_SM5`. Remove existing bundled caches from seed cook inputs before the Gate.

The seed keeps its package, complete UAT and cook logs, stable shader keys and accompanying metadata under `Saved/CI/<run-id>/PsoSeed/`. Its cooked directory ends in `Windows`, which lets the pinned IoStore stage find the project store. The native verifier parses the Global and project stable-key libraries and checks the CookMetadata registry hash. `pso-seed-manifest.json` identifies the recording inputs and preserves hashes. Use the matching package and keys for each route recording. The source fingerprint excludes Unreal's generated Windows `CookerOpenOrder.log` and `EditorOpenOrder.log`. An authored `GameOpenOrder.log` remains a source input.

Normal `Package` still requires the genuine stable cache and a fresh matching Gate after it is staged. `WorldStreamingChecks` and `Nightly` consume normal package evidence. Neither target consumes the seed manifest.

For a valley-only diagnostic, run the straight and curved routes from the same recording seed. The capture tool checks the seed executable and shader-key hashes, creates a fresh profile for each process, and verifies route completion independently of the native cache save. The conversion tool rechecks the retained evidence and invokes the pinned Unreal commandlet for both conversion steps.

```powershell
node tools/ci/pso-valley-capture.js --seed <seed-manifest> --output <new-capture-directory>
node tools/ci/pso-valley-cache.js --seed <seed-manifest> --capture <valley-recording-manifest> --engine-root <pinned-engine> --project <compiled-integration-uproject> --output <new-cache-directory>
```

The tools retain logs, native recordings, counts, and output hashes. Keep the resulting cache outside normal package inputs. Full M0 coverage and qualified hardware measurements require the remaining authored fixtures and the QA runner.

## Native lint

`TNWKLint` is editor-only. `UTNWKLintRule` is its extension point. `-run=TNWKLint -all` enumerates assets and reports rule states. `-changed -ChangedPackagesFile=<file>` consumes one `/Game/...` package ID per line and includes transitive referencers. `-Shipping -ShippingRoots=<JSON file>` requires a nonempty `packages` array of real asset packages and checks their dependency closure for `TEMP_` content, including indirect dependencies. Findings name asset, rule, owner, reference chain, and fix.

`BlueprintGlue` is delegated to the existing engine-platform commandlet and `FactOwnership` to the Node validator. Other catalogue rules remain inactive until their owning stories supply implementations. Both validators enforce exact package IDs, rule-owner approval metadata, and a maximum fourteen-day expiry. The native commandlet records waived findings and their approval details separately. `TempAssets` and `FactOwnership` cannot be waived.

Native approval expiry is 00:00 UTC on `expiresOn`. Expired approvals fail even if no current finding would use them; malformed policies expose no partial approvals. Suppressed native findings retain their reference chain and approval details, and report `passed-with-exceptions`. An approval for a delegated backend does not suppress that backend automatically: the owning adapter must consume the contract. Approval metadata records departmental review; it is not an authentication service.

## Valley feature and structural checks

Enable `--with-valley` for Package, or BuildGraph `-set:WithValley=true`. The runner requires the actual map and settings/layer assets under `Content/World/Prototype/` and rejects unfetched LFS pointers. It adds `/Game/World/Prototype/WP_MercyValley` to the Development cook list and records the feature/map in the package manifest. The default cook remains the bootstrap map. This feature never adds TEMP content to a Shipping build and never bypasses Package's recorded PSO-cache requirement.

Run `--mode world-streaming --with-valley` under the same run ID, or use the conditional `WorldStreamingChecks` BuildGraph target. It requires the matching Development package manifest, source fingerprint and game executable. It qualifies the current laptop identity, pinned driver and mains power through the existing machine policy; no hosted provider or credentials are selected. It runs an editor-game 100-transition Data Layer baseline, validates sorted persistent actor IDs, and passes that exact report to the packaged comparison. It independently compares all one hundred transitions and records report hashes, source identity, engine pin and invocation provenance.

It launches ten Straight routes at 3,000 metres and ten Curve routes at 2,500 metres. Each requests `-TNWKStreamingRange=Lowest`, 256 metres, and the native route runner's 20 m/s speed. Every route uses `-TNWKValleyRouteReport` and `-TNWKValleyRouteExit`. Complete reports must include the 150-metre detail-probe radius, fixed 32-metre stations and endpoint, and zero missing floor or detail arrivals. Failed, absent or malformed JSON fails regardless of process exit code. Every invocation has an isolated `-UserDir` below the run directory, keeping real user settings and replay state separate.

These are structural Development diagnostics. `worstGameFrameMs` is a wall-clock gap between pawn ticks, recorded as `worstGameTickGapMs`; it is not presented timing or p99. Passing this target supplies no thermal-soak, PresentMon, request-to-ready p99, HLOD-vantage, memory-budget or efficiency-core acceptance. Those remain with US-QA-01 and the owning WLD criteria.

### Artifact transfer between agents

On this same laptop, the graph can use `Saved/CI/<run-id>/`. Split-agent or hosted runs need owner-configured transfer of the full package, package/QA manifests, logs, baseline and native reports, plus a matching source checkout and usable editor build containing the WLD diagnostic actors. Full valley content includes external actors and generated HLOD data; a `.umap` alone is insufficient. The reference worker also needs the pinned installed engine. BuildGraph `Requires` orders nodes but does not transfer these artifacts. No shared path, remote copy, credential, editor binary or provider is guessed here: missing inputs block the check.

## Nightly and remaining work

Nightly validates the laptop model, processor, Iris Xe adapter, pinned driver, and mains power. A mismatch is `wrong machine` and cannot produce accepted performance evidence. It then blocks on the deliberately unapproved `NightlyPolicy.json`. The US-QA-01 soak and packaged Gauntlet runner, owner-approved CI/runner/storage choices, deployment and retention adapter, symbol-store crash resolution, and timed build series remain pending. Machine identity alone is not a thermal soak or performance result.

`P01Slots.json` registers T1 through T10 with their owning stories. All are initially inactive. Enabling a slot cannot fabricate evidence: runner binding, assertion code, required CSV/video/log files and the human T9 playtest record still need their owning departments and QA review. The Gauntlet execution adapter is pending.

## Validation and handoff

Fast regression tests: `node --test tools/test/ci-pipeline.test.js tools/test/world-streaming-ci.test.js tools/test/pso-seed-ci.test.js`. The tests use synthetic, explicitly identified cache bytes only inside disposable test directories. Those fixtures are not bundled caches or laptop evidence.

Checked on 11 December 2026 in this branch:

- All seven LocalChecks stages passed. Report: `Saved/CI/tls-local-bom-fixed-20261211/local.json`, with named logs and JUnit. There are 63 world-state tests and 28 tool tests, including 22 CI-specific cases.
- The pinned engine parsed `Build/TNWK.BuildGraph.xml` using `-Target=Nightly -ListOnly` and listed Gate, Package, then Nightly. This checks the graph, not execution of those stages.
- An isolated copy of the previously proven bootstrap, with only `Source/TNWKLint` and `Build/Lint` overlaid, built the editor in 106 actions and 64.85 seconds. Evidence is under `%LOCALAPPDATA%/TheNamesWeKeep/M0/tls-20261211-01/`: `tls-compile.log`, `Saved/CI/lint-all.log`, `Saved/CI/lint-all.json`, `Saved/CI/lint-automation.log`, and `Saved/CI/Automation/index.json`.
- The native all-assets commandlet enumerated two packages with zero findings and reported Shipping checks inactive. `TNWK.Lint.TempAssets.Chains` exported one successful test, zero failed and zero unrun. The CI report reader validated that real UTF-8-BOM Unreal report; exit code alone was not used as proof.
- An independent Nightly preflight identified the reference laptop and returned blocked before deployment because infrastructure and the QA runner are pending. No frame-rate or warmed-up laptop result was collected.

The inherited bootstrap changes present when this branch was created were left untouched. The backlog HTML and CSV were regenerated only through `node tools/render-backlog.js` after the local drift check exposed stale generated content. The owning US-TLS-02 status row is in progress, with no acceptance criterion signed off.

The local implementation does not satisfy the story's twenty-change timing sample, hosted merge enforcement, packaged cache/runtime proof, seeded binary asset cook, crash-symbol resolution, nightly deadline, capacity measurement, or P01 slot acceptance. The resumed WLD CI slice has contract/unit checks only; it has not launched the editor/package matrix or a cook in this branch. Those criteria remain unsigned. Coordinate with the lead before any compiler, cook, soak, or GPU capture on the shared reference laptop.
