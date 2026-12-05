# The terrain shader builds in WebGL again

PR #325. Base: main at 655865212. Code commits 848c2482c (rename and check) and fcc7145aa (comments only).

## Problem

Since 57ca28e17 (sediment stochastic tiling) the web client stops while loading a map. The web smoke test (`platform/web/smoke.mjs`) fails with a bare number as the page error. A web build with `-fexceptions -sEXCEPTION_STACK_TRACES=1` shows the exception:

```
runtime_error: TerrainRenderer: no usable staged pipeline
```

It comes from `engine/view/game/GameTerrainRender.cpp`, after every tier of the terrain shader failed to build. A temporary print of `lastError()` at the failed `createShader` gave:

```
fragment shader: ERROR: 0:950: 'patch' : Illegal use of reserved word
```

## Cause

`AIVERSE_STOCHASTIC_TILE_GLSL` in `engine/render/StochasticTileSampling.h` declares `ivec2 avStochasticPatchOrigin(ivec2 patch)`. GLSL ES 3.00 reserves `patch`, so ANGLE (WebGL 2) rejects the whole terrain fragment shader. Desktop GLSL 3.30 accepts the name. `stochastic_tile_glsl` (glslang, ES 300) does fail on main with `'patch' : Reserved word`, but glslang is built only with Vulkan (Windows, Linux, Android), so the Mac runs did not have that test.

## Fix

- `engine/render/StochasticTileSampling.h`: the parameter is `anchor` in the GLSL and the MSL function. Same arithmetic. A comment says why.
- `tests/render/stochastic_tile_test.cpp`: the shared-token check now looks for `7*anchor.x-4*anchor.y`, and a new check fails if the GLSL kernel contains `patch`. It is a CPU check, so it also runs where glslang is not built.

## Tests

Web, local: Emscripten 6.0.13, Release, the root CMake web build as in CI (`AIVERSE_BUILD_TOOLS/TESTS/EDITOR/HEADLESS=OFF`), once with `-fexceptions` and once with the shipping flags, `platform/web/smoke.mjs` in Playwright Chromium (SwiftShader):

| Web smoke | main 8e86c1034 | this branch (on 655865212) |
|---|---|---|
| With `-fexceptions` | fails 1 of 1, `TerrainRenderer: no usable staged pipeline` | passes 3 of 3, match frame rendered |
| Shipping flags | (see below) | passes 3 of 3 |

The CI web build of main 57ca28e17 (plain, without exceptions) fails in a fork CI run with `pageerror: <number>`, and the CI web build of #322 merged into 57ca28e17 fails in 6 of 6 local runs.

Linux x64 gcc, fork CI on the branch head ([run](https://github.com/VirtualMaestro/AIVERSE/actions/runs/47564709554)): `stochastic_tile` and `stochastic_tile_glsl` pass.

Real GPU (RTX 4080 Laptop, ANGLE on Direct3D 11), shipping flags, probe level, one start each: installed Chrome 158 first map frame 3.9 s, installed Firefox 161 32.3 s; both build 'terrain staged pipeline' with no link error.

On main `stochastic_tile_glsl` fails with `'patch' : Reserved word` ([run](https://github.com/VirtualMaestro/AIVERSE/actions/runs/47563270570)).

The new check fails on main without the rename ([run](https://github.com/VirtualMaestro/AIVERSE/actions/runs/47561854549)): `FAILED: GLSL kernel does not use the reserved word patch`.

The fork CI web job of this branch stops before the smoke test: `-Werror` at `engine/game/Native.cpp:68` (`missing field 'code' initializer`), a file this branch does not touch.

## Not run

- macOS / Metal: the MSL rename was not compiled.
- Android (GLES3) and WebGL on a phone.
- Windows MSVC: main stops there at `GameTerrainShaders.h` (C2026, string too big), which the terrain shader tests include.

## Next step

Mac quick gate on the merged tree (MSL compile, `stochastic_tile_metal_compile`).
