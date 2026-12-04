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

See the pull request text for the tables. Recorded there with the number of runs.

## Next

- The terrain tier selection (`requireLinkedProgram`) is the longest wait left at a level start.
- The loading warmup covers model pipelines only; the other passes start their builds at the first map frame.
