# gamecore-view-modules — initial handoff (#330)

Base a3d955776f. Code commit b3f358e6387a8e3e5075e14c9fa59bf279a350cb on `feature/issue-330-more-modules`.

## Scope (issue #330 follow-up: roads, vehicles, TopDown, Rts2DView)

- `roads`: new module `AIVERSE_GAME_WITH_ROADS`. Gates `engine/roads/RoadView.cpp` (spline road presentation) in
  `aiverse_roads_view`. `RoadKit.cpp` stays because `GameShoreView` builds water shores with the road kit. The road
  data library `aiverse_roads` stays because traffic and driving parse `roadNetwork` themselves; those objects are
  already left out by the linker when `traffic` and `driving` are off. Stub: `engine/game/disabled/RoadView.cpp`.
  Data: map `roadNetwork` (rules `roadNetwork` is the unrelated grid road of building games). The map generators do
  not emit a road network.
- `2d-view`: new module `AIVERSE_GAME_WITH_2D_VIEW`. Gates `GameSprites.cpp` and `GameTileView.cpp` (`Rts2DView`) in
  `aiverse_game_view`; `GameSpriteShadow.cpp` stays. Stub: `engine/game/disabled/Rts2DView.cpp`. Data: rules `types`
  with a `sprite` block (top level or in `view`), map `tiles`, and generated maps (the city generator writes tiles).
- vehicles: no new module. Stage 9 of #351 split `engine/vehicles` into objects; outside `VehiclePersistence.cpp`
  (save pools in `Save.cpp`) every caller is in an already gated system (driving, traffic, actor systems, city
  client). The static linker already leaves the rest out when those are off. Measure, do not gate.
- TopDown: already gated as `direct-control` (#351, renamed in #407). No change.

## Changes

- `aiverse_game_module()` accepts an optional `TARGET <library>`; existing calls are unchanged.
- `tools/aiversebuild`: `kSimModules` rows, `keepUnknown()` and the older-explicit-list rule include both modules.
  Scene clients turn them off through the existing loop.
- Stubs never throw: both are presentation only, so a client built without them still plays the same simulation
  and prints `[roads] ...` / `[2d-view] ...` with the module name to add.
- Tests: `tests/build/progression_module_evidence.cpp` covers `roadsMapModuleUsed`, `view2DModuleUsed`,
  `view2DMapModuleUsed`.
- CI: `gamecore-progression-module.yml` adds roads-off and 2d-view-off link, size and smoke steps;
  `tools/gamecore_wasm_size.py` knows both stages.
- Docs: `docs/overview.md` packaging section.

## Verification

Not built or run yet. Required: the evidence test, a packaged client configure/build with each module OFF and ON,
the web size measurement per module, and the normal test build (both modules ON).

## Next step

Build and run the checks above, record sizes in the PR.
