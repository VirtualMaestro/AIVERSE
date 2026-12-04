# The static light grid code stays out of the client's GL programs on GLES and WebGL

PR pending. Every lit GL program (lit, model, groundfx, terrain) includes the static light grid code of `LightShaders.h`. The game client never sets a static light grid: `setStaticPointLights` / `setStaticLightGrid` are called only by `apps/renderbench` and by tests. The code is compiled into the client's programs and never runs (`l_gridSize.x` is 0), but on Mali-T8xx in Chrome it is most of the build time of the first map frame.

Implementation paths: apps/client/GameClient.cpp, engine/render/LightShaders.h, engine/render/Lights.cpp, engine/render/Lights.h, tests/render/light_shaders_glsl_test.cpp.

- `LightShaders.h`, GLSL only: under `AIVERSE_NO_LIGHT_GRID` the body of the 8-argument `gridLight` is `dd = 0, ds = 0, ambientVisibility = 1`. Without the define the source is unchanged. The MSL copy is unchanged.
- `GameClient.cpp`: on `Backend::GLES3` (WebGL and native GLES) the client puts the define into the GLSL prelude before the renderer creates its pipelines and calls `r3d_.lights.setStaticLightGridShaders(false)`. `AIVERSE_LIGHT_GRID=1` keeps the old programs. The prelude is now built from both defines (this one and `AIVERSE_HW_SHADOW`), because `setGlslPrelude` replaces the string.
- `Lights.h` / `Lights.cpp`: with `setStaticLightGridShaders(false)` a non-empty grid is refused (`setStaticLightGrid` returns false and logs), so a grid can't be set over programs that do not read it. An empty grid (clear) still succeeds.
- Hosts that do not go through this client branch (renderbench, tests) and the other backends (desktop GL 3.3, Vulkan, Metal) do not set the define and are unchanged.

Verification at 95cff4936 (main 31d9b2211 plus this change): Web Release build on Windows 11 (emsdk 6.0.13), skirmish `?map=0&spectate`, one build, the old programs selected at run time with `AIVERSE_LIGHT_GRID=1`, runs interleaved, a new Chrome process per run.
- Galaxy S7, Chrome 101 (Mali-T880): first map frame after navigation 103.3 / 101.9 s with the grid code, 24.1 / 23.0 s without; map assets ready after 42.1 / 41.4 s against 16.2 / 16.0 s; 14.7 / 14.1 fps against 14.5 / 14.0 fps.
- Galaxy J5 2017, Chrome 138 (Mali-T830): with the grid code the WebGL2 context is lost before the first map frame (2 of 2 items, 2 attempts each); without it the match runs: first map frame 52.0 / 44.1 s, 11.1 / 10.9 fps.
- Desktop Chrome on Windows (ANGLE D3D11, RTX 4080 Laptop GPU), a new profile per run: first map frame 152.4 s with the grid code, 9.1 / 9.2 s without; 60 fps in both.
- Picture: desktop screenshots of both variants at game time 0:48 show the same terrain, sun shadows, buildings and lighting; a screenshot without the grid code at game time 3:11 (evening) shows the dynamic point lights around the buildings.
- `light_shaders_glsl` (MSVC, Windows): passed, with the new `GLSL ES 300, AIVERSE_NO_LIGHT_GRID` variant.

Not run: native Android (the same `GLES3` branch), iOS Safari, Firefox, a scene with a static light grid on a GLES host with `AIVERSE_LIGHT_GRID=1`, Linux, macOS.

Next step: none in this change. A host that wants a static light grid on GLES sets `AIVERSE_LIGHT_GRID=1` or does not call `setStaticLightGridShaders(false)`.

## More devices (2026-12-04, same build)

- OnePlus Nord 2, Chrome (Mali-G77): first map frame 18.3 / 14.6 s with the grid code, 9.6 / 9.6 s without; 26.5 / 26.3 fps against 31.6 / 24.6 fps.
- OnePlus Nord 2, Firefox 159, one run each: 16.6 s and 36.6 fps with, 9.9 s and 40.7 fps without.
- Galaxy S7, Firefox 159: with the grid code the page is still on the loading screen after 7 minutes (one run); without it the first map frame comes after 56.4 / 50.1 s, 20.8 / 20.6 fps.
- Galaxy J5 2017, Firefox 159: still on the loading screen ("Loading Peasant 0%") without the grid code. The tab process works for about 30 s, the GPU process for about 45 s, then every Firefox process is idle; no error and no killed process in logcat. Cause not known; not fixed by this change.
- Fork CI on the branch merged with main 0e4958465: web build and `smoke.mjs` passed; Linux x64 gcc 632 of 634 tests passed, `macro_appearance_shaders` and `macro_analytic` fail as on main (upstream run 47280799139).
- `aiverse_client` builds with MSVC (Release) on Windows.
