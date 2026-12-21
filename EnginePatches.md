# Engine version and patch register

The Names We Keep uses the stock Unreal Engine 5.8.4 Launcher build, changelist 58902052. Verify `Engine/Build/Build.version` when choosing the engine path. The registered project engine association is `5.8`.

The machine-readable register is [Build/EnginePatches.json](Build/EnginePatches.json). It starts empty. Run `node tools/check-engine-patches.js "<engine root>"` before building. A Launcher installation is checked against the engine pin. A source checkout is checked against the pinned upstream Git tag and the register. CI must run the check before building an engine from source.

For every approved engine source change, record the repository-relative file, owner, reason, removal condition and SHA-256 of the file bytes used for the build. Use a null hash for a registered deletion. A rename is a deletion and an addition. The source-checkout verifier rejects changed, added, or removed files outside the register. The Launcher identity check reads `Build.version`. Use Epic Launcher's Verify operation when installed binary integrity needs checking. Keep project work in project modules where public engine facilities suffice.

Try a new 5.8 patch for a week on a dedicated branch with nightly golden paths passing before adopting it. A new engine minor version or UE6 requires the owner's decision. Benchmark a new engine or driver baseline before comparing its results with prior laptop runs.
