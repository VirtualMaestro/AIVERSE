# Web limits the render resolution on phones and tablets like Android

PR 303. Built on top of PR 295 (touch state at web start). On web the canvas is sized at the full device resolution (`PlatformWeb.cpp` `updateSize`): 2360x1526 on an iPad, 1080x2155 on a OnePlus Nord 2. Native Android renders the same game at 960x540 (`applyRenderScale`).

Implementation paths: engine/platform/web/PlatformWeb.cpp.

- `g_mobile` is set in `run()` together with the touch state of PR 295 (touch points and a coarse primary pointer). A touch laptop is not mobile, also after its first touch.
- `updateSize`: on a mobile device the device pixel ratio is scaled so that the short side is at most 720 px, 540 px when `gfx::isWeakMobileGpu` matches. `AIVERSE_RENDER_SCALE=<0.25..1>` overrides on any device, as on Android.
- After the device is created the GPU name is known: a weak GPU sets `g_weakGpu` and sizes the canvas again, before `init`.
- `S.scale` stays "framebuffer px per point", so UI sizes in points are unchanged.

Verification at 0ccb05c64: Web Release build on Windows 11 (emsdk 6.0.13), skirmish map 0, `--spectate`, `AIVERSE_TERRAIN=medium`, 45 s, interleaved with the PR 295 build.
- iPad A16, Safari, 3 runs each: 55.0 fps (54.9-55.2), frame callback 4.5 ms; PR 295 alone 21.5 fps (21.2-21.6), 8.6 ms.
- OnePlus Nord 2, Chrome, 6 runs each: 13.6 fps (11.1-22.5) against 11.3 (10.5-17.5). The spread is larger than the difference; that phone is limited by the glGetError round trips (PR 297).
- Galaxy S7, Chrome: the WebGL2 context is still lost on the first map frame (2 of 2). Without PR 296 the GPU name is masked, so the weak list does not match. In a local test build with PR 295, PR 296 and this rule the S7 ran the match at 10 fps.
- Fork CI (VirtualMaestro/AIVERSE run 47160543277): the web job (Emscripten build with -Werror, platform/web/smoke.mjs in headless Chromium) and Linux x64 gcc with all non-GPU CTest entries passed.

Not run: iPhone 8 with this branch (in the local test build 720 px left it at 11.9 fps; 375 px gave 28.1), Firefox on a phone, desktop browsers by hand (no code path changes there without the override), Android native, macOS.
