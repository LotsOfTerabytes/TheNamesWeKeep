# Coding standard

The Names We Keep is an unofficial fan concept. Use Unreal's C++ naming, reflection, ownership, and formatting conventions in project code. The project builds for Win64 with DirectX 12 on the UE 5.8.4 build pinned in `docs/HANDOFF.md`.

## Modules and dependencies

Each department owns its module. Put interfaces from the backlog contracts table in `Public/` and implementation in `Private/`. Modules may depend on `TNWKCore` and `TNWKPlatform` where needed. `TNWKCore` does not depend on `TNWKPlatform`. Use the published contracts for other dependencies. Runtime modules must never include editor or test module headers.

Declare module dependencies as literal strings in `Add` or `AddRange` calls in `Build.cs`. The local check inspects all configurations represented in those files. It rejects cycles, explicit circular dependency declarations, and imports of another module's private headers. Run `node tools/check-module-boundaries.js` before an editor build. US-TLS-02 integrates the check into CI.

## Runtime and content

- Put game logic and story writes in C++. Use Blueprint for level wiring, UI wiring, and data-only subclasses. Keep Blueprint functions at or below 40 nodes and move loops into C++. Run the editor's `TNWKBlueprintGlue` commandlet for the bootstrap rule. The tools-and-pipeline department owns the future lint framework.
- Put tunables in data assets. Use the game-instance subsystem lifetime for shared platform state. Disable actor ticking by default and give any system that ticks a named budget under the shared project stats.
- Always distinguish fixed story facts from outcomes. Use the Node reference when changing rules, then preserve golden-save and playthrough parity in the engine.
- Use original assets and preserve accessibility constraints from `AGENTS.md`. Keep test and prototype assets out of Shipping. Preserve stable requirement and mission IDs.

Run the applicable checks on the pinned toolchain. Record packaged performance evidence on the reference laptop according to the story's test plan.
