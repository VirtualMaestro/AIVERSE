# A GL pipeline bind does not wait for a program that is still building

PR pending.

## Problem

With deferred shader builds (`Device::setDeferredShaderBuild`, the GLES / WebGL client) a GL program is built when a pipeline using it is first bound. `programFor` started the build and asked for `GL_LINK_STATUS` at once, which waits for the driver. The programs first used in one frame were built one after another inside that frame, although the browser can build them at the same time (`KHR_parallel_shader_compile`). The loading warmup already polls `GL_COMPLETION_STATUS_KHR`; a bind did not.

## Change

`engine/gfx/gl/GfxGL.cpp`:
- `buildPending(GLShader&)`: in deferred mode with `KHR_parallel_shader_compile` it starts the build if needed and returns true while `GL_COMPLETION_STATUS_KHR` is false. It never waits.
- `programFor` returns 0 while the build is pending, so `setPipeline` skips the draws of that pipeline (the path a failed program already takes). No error is set and nothing is logged per frame.
- `warmPipelineColorStatus` uses the same helper.
- `finishBuild` logs one line for a program that took 0.25 s or longer: `[gfx] shader '<label>' ready after N s, M binds skipped`.
- `AIVERSE_BLOCKING_SHADERS` (any value) keeps the waiting bind.

Not changed: a shader created with `ShaderDesc::requireLinkedProgram` (the terrain tier selection) still links at creation and waits; devices without `KHR_parallel_shader_compile` behave as before.

## Verification

Code commits a2ca3b1df and 5e27a0f0a (the second moves the log line to stdout; measured on the first). Web Release build on Windows 11 (emsdk 6.0.13), skirmish `?map=0&spectate`. One build per base; `AIVERSE_BLOCKING_SHADERS=1` (before) against the default (after), runs interleaved, a new browser process per run, desktop Chrome with a new profile folder per run. Median of 3 runs (6 on the iPhone 8).

Desktop Chrome on Windows (ANGLE D3D11), before -> after, seconds:

| base | first map frame | scene complete | longest frame |
|---|---|---|---|
| main at 60da8ed2f | 156.3 -> 54.0 | 156.3 -> 95.4 | 153.8 -> 51.5 |
| main + #305 | 35.8 -> 14.6 | 35.8 -> 30.6 | 33.6 -> 12.4 |
| main + #305 + #306 | 9.5 -> 3.0 | 9.5 -> 9.2 | 7.2 -> 1.1 |

"Scene complete" is the time of the last `[gfx] shader ... ready after` line. Frame rate is 60 fps in every cell.

Phones and tablets, main + #305 + #306, no difference between the modes (ranges of the runs overlap): iPad A16 Safari first map frame 1.7 / 1.6 s; iPhone 8 Safari 12.8 / 11.8 s (10 to 19 s in both modes, growing from run to run); Galaxy S7 Chrome 101 18.4 / 16.4 s; Galaxy J5 2017 Chrome 138 24.8 / 24.5 s. Chrome on the S7 and J5 reports no `KHR_parallel_shader_compile`, Safari and desktop Chrome do.

Picture: desktop screenshots of both modes after the programs are ready show the same terrain, sun shadows, buildings, units, water and minimap.

Fork CI: see the pull request text.

Not run: Firefox, desktop Safari, OnePlus Nord 2, native Android GLES, desktop GL, a game other than skirmish, macOS.

## Next

- The terrain tier selection (`requireLinkedProgram`) is the longest wait left at a level start.
- The loading warmup covers model pipelines only; the other passes start their builds at the first map frame.
