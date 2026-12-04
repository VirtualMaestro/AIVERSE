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
