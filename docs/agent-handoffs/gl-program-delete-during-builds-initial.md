# GL does not delete a program while other programs are still building

PR pending.

## Problem
With deferred shader builds and KHR_parallel_shader_compile, `GfxGL.cpp` links programs in the background: `startBuild` puts a shader in state `Linking`, `buildPending` polls `GL_COMPLETION_STATUS_KHR`, `finishBuild` makes it `Ready`.

During a level load the client destroys two splash shaders (state `Ready`) while other shaders are still `Linking`. Right after that desktop Chrome logs 12 GL errors on every start: one `GL_INVALID_OPERATION: glGetProgramiv: Expected a program name, but found a shader name` and eleven `GL_INVALID_VALUE: glGetProgramiv: Program object expected`. The engine makes no such call with a bad name. The errors arrive in the context error queue later, so `drainPendingGlErrors()` before a guarded section does not always catch them.

The next guarded `glGetError()` check then fails an operation that succeeded. On a level with a reflection probe `createTexture` returns an invalid handle ("GL: uncompressed texture upload failed") and `TerrainRenderer` throws "private trace height upload failed". The page aborts in about half of the starts.

Only desktop Chrome showed the errors. The abort was not seen on phones or in Firefox.

## Experiments
Program delete in `destroyShader`; criterion: number of those console messages per start (desktop Chrome, WebGL2 client).

| Variant | Messages per start |
|---|---|
| Delete at once (before this change) | 12, every start |
| Never delete | 0 |
| Hold the name until its own `GL_COMPLETION_STATUS_KHR` answers done, then delete | 12 |
| Delete 5 frames later | 12 |
| Delete 60 frames later (after loading) | 0 |
| Hold the name while any shader of the device is `Linking`, delete at the first `beginFrame` with none | 0 in 5 of 5 starts |

## Fix
- `GLDevice::deleteProgram` is the only place that deletes a program: `destroyShader`, the `fail` lambda in `startBuild` and the failure branch in `finishBuild` call it. When `programDeleteMustWait` is true it stores the name in `pendingProgramDeletes_` instead of calling `glDeleteProgram`.
- `programDeleteMustWait` (`engine/gfx/PendingProgramBind.h`): deferred build, parallel compile, context not lost and at least one shader `Linking`. Devices without background builds delete at once, as before.
- `beginFrame`: when names are held and `programDeleteMustWait` is false (no shader `Linking`, or the context is lost), the held names are deleted. Linking shaders are counted only while names are held.
- `~GLDevice` deletes the held names with the other GL objects.

## Tests
TO FILL: `gl_pending_program_delete` (new CPU test, every input of `programDeleteMustWait`).
TO FILL: builds (Windows MSVC, Web Emscripten, other targets).
TO FILL: desktop Chrome, number of glGetProgramiv messages per start and aborts with the reflection probe level.
TO FILL: phones and Firefox, no change in behaviour.

Code commit TO FILL.
