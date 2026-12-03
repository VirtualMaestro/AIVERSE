# Terrain falls back to a lower tier when a deferred GLES link fails

PR 300. On web with the default quality no terrain is drawn. The tier 2 terrain program needs more than the 16 fragment samplers a WebGL2 browser allows and does not link: `[gfx] shader 'terrain staged pipeline': link: FRAGMENT shader texture image units count exceeds MAX_TEXTURE_IMAGE_UNITS(16)`. GLES and WebGL build shaders on first bind (`setDeferredShaderBuild`), so `createShader` and `createPipeline` succeed and the tier fallback in `GameTerrainRender.cpp` never sees the failure.

Implementation paths: engine/view/game/GameTerrainRender.cpp, engine/render/Lights.h.

- `prepareFrameVisible`: for a slot that already holds a pipeline, on GLES3 ask `warmPipelineColorStatus` for the colour format of the main pass. On `Failed` mark `shaderFailed_[slot]` and go on to the next lower tier.
- `pipeline()` and the prepared lookup in the draw skip marked slots.
- Nothing is destroyed: the failed pipeline stays in its slot until shutdown. `Pending` counts as usable. A `Ready` or `Failed` program costs no GL call.
- `Lights::linearScene()` is a new const getter, so the check asks for the variant the terrain is drawn with and builds no extra program.
- Other backends never have a valid pipeline in a marked slot, so they behave as before.

Verification at 38463ca43: Web Release build on Windows 11 (emsdk 6.0.13), skirmish map 0, `--spectate`, headed Firefox on ANGLE D3D11 (GeForce), 240 s per run.
- Default quality: the tier 2 link error is logged once, then `[terrain] tier 2 pipeline failed to link; trying a lower tier`, and the terrain is drawn with tier 1 (2 runs). Same build without the change: no terrain.
- `AIVERSE_TERRAIN=medium` and `low`: no error, terrain drawn. `high`: same as default.
- First map frame 175.6 s with the change against 211.7-213.9 s with `AIVERSE_TERRAIN=medium`; the tier 1 build (35.3 s on a cold shader cache) then lands in the next frame, so the terrain appears at about the same time.
- Windows native (MSVC, Release, GL 3.3): `aiverse_client` builds and `AiverseGame.exe --map 0 --spectate` runs the match.

- OnePlus Nord 2, Chrome (Mali-G77), 45 s, 3 runs each, interleaved: this branch with the default quality 12.2 fps (10.9-12.4), first map frame 7.4-9.4 s; main with `AIVERSE_TERRAIN=medium` 10.8 fps (10.5-11.2), 9.5-10.1 s. Main with the default quality: 4.2 fps, no terrain.
- Fork CI (VirtualMaestro/AIVERSE run 47153292532): the web job (Emscripten build with -Werror, platform/web/smoke.mjs in headless Chromium) and Linux x64 gcc with all non-GPU CTest entries passed.

Not run: desktop Chrome, iPhone, iPad, Android native, macOS. Not checked: whether a run went through the `Pending` state of KHR_parallel_shader_compile. Not measured: tier 1 with detail textures; no map of the skirmish template turns detail on. If every tier of a group fails, the result is the same as before: no terrain, no throw.

Known cost: the first frame after loading has no terrain, and the tier 1 program is built after the loading screen. An up-front cap by the sampler limit would avoid that; the terrain renderer has no sampler count per tier to compare with `Device::maxFragmentTextureSlots()` today.
