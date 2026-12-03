# Lit GL programs link in seconds in Chrome instead of 30 s

PR: not opened yet. Base: main at e9002c897. In desktop Chrome on Windows (ANGLE D3D11) every GL program that includes the light grid code takes about 33 s in `glGetProgramiv(GL_LINK_STATUS)` on a cold shader cache. The cause is the `continue` in the outer loop of the 6x6 B-spline PCF in `gridVisibility`.

Implementation paths: engine/render/LightShaders.h.

- GLSL `gridVisibility` (`AIVERSE_GLSL_LIGHTS_AT`): `if (wy[j] <= 0.0) continue;` is removed from the outer loop; the inner condition is now `!(wy[j] <= 0.0) && wx[i] > 0.0`.
- `!(wy[j] <= 0.0)` is the exact negation of the old skip condition, also for NaN, so the same taps are skipped as before and the shader result is unchanged by construction.
- The MSL copy of the same loop (`AIVERSE_MSL_LIGHTS`) is unchanged.

Verification: measured on main at de66735f3 with PR 295, 296, 297, 300 and 303 merged locally (`LightShaders.h` is the same there). Web Release build (Emscripten, WebGL2), skirmish example, `?map=0&spectate`, desktop Chrome on Windows 11 (ANGLE D3D11, NVIDIA GTX 980), new browser profile (empty shader cache).
- Before: the first map frame builds 24 GL programs. Five of them (lit, model x2, groundfx, terrain) include the light grid code and each took 31.8-34.5 s to link; the other 19 together 0.25 s. Total 166.1 s; first map frame after 134.8 s, the next frame another 33.3 s.
- The groundfx vertex+fragment pair alone in a blank WebGL2 page: compile 12 ms, link 33.4 s. With only the outer `continue` of this loop moved into the inner condition: link 2.6 s. Turning only the inner `continue` (narrow tap) into `else` left it at 32.1 s; a helper function for the bilinear tap left it at 32.4 s.
- After, engine build with this change, same cold run: program builds 31.8 s in total (lit 6.5, model 7.4 and 6.8, groundfx 2.8, terrain 8.1), first map frame after 25.9 s.
- Fork CI: not run yet.

Not run: a scene that has a static light grid (skirmish has none, so this code does not execute there; no picture comparison was made), phones, Firefox, Safari, native GL/Vulkan/Metal builds, Linux, macOS.
