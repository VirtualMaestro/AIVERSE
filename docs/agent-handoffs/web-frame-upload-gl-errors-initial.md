# Skip glGetError on per-frame GL uploads on WebGL

PR pending. WebGL `getError` is a synchronous round trip to the browser's GPU process. Three callers reach it every frame: the minimap and the particle slots through the void `updateTexture` (4 calls per upload), and the UI geometry through `createBuffer` (2 calls per buffer). In a Chrome CPU profile it was 77% of the engine's frame callback.

Implementation paths: engine/gfx/gl/GfxGL.cpp.

- `kCheckFrameUploadErrors` is false under `__EMSCRIPTEN__` and true elsewhere.
- The body of `updateTextureRegion` moved to `uploadRegion(h, u, checked)`. The bool `updateTextureRegion` calls it checked, as before. The void `updateTexture` calls it with the constant; its callers never used a result, and argument validation still runs.
- `createBuffer` skips the drain and the check with the same constant. The `if(!b.id)` test stays, and Emscripten returns id 0 when the browser creates no buffer.
- Context loss on web arrives through the `webglcontextlost` event in `PlatformWeb.cpp`.

Verification at 86678c5ae (built before a comment-only amend): Web Release build on Windows 11 (emsdk 6.0.13), skirmish map 0, `--spectate`, `AIVERSE_TERRAIN=medium`, 45 s.
- OnePlus Nord 2 (Chrome, Mali-G77), 3 runs each, interleaved: main 11.0 fps (10.0-12.4), frame callback 88 ms; this branch 22.5 fps (22.2-22.9), 42 ms.
- iPad A16 (Safari): 18.0 fps (2 runs) against 17.5 on main. `getError` costs nothing measurable in Safari.
- In a local test build with a call counter, steady-state `glGetError` calls went from about 220 per second to under 1.

Not run: Firefox, desktop browsers with this branch, Linux, Android, macOS, Windows native builds. A GL error on these two paths is no longer attributed to the call on web; the next checked section drains it and logs it once as a stale error.
