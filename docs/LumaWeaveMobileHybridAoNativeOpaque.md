# LumaWeave — native opaque AO source plan and index staging

Base: a6d58f7bb9d9a13bb670b8b46a38981095f7ea6a. Feature stage, no acceptance run.

## Why the existing RT scene is not the AO certificate

RtScene independently admits registered offscreen objects, custom sources,
distance/capacity selection, deferred builds/refits, and material hit tables
for reflections. Its presence does not establish exact AO coverage. The first
automatic hardware AO route must derive from the same sealed presentation
snapshot as portable software tracing, and must not alter reflection/PRISMA
or direct-light ownership.

## Implemented

Primary SceneAoController Auto mode requests optional native source preflight
on Metal/Vulkan hardware RT, for non-temporal, non-regional, complete opaque
presentations without custom source certification. Existing software mode
is untouched. Automatic capture marks a candidate only if every admitted
item has the existing exact rigid model/immutable bind-bounds certificate
and stable material identity; no excluded sources, alpha, raw meshes,
custom streams, independent registrations or pose jobs. The optional
planner checks actual buffer spans, current token/fence, zero origin, exact
local source identity, one source per chunk, unique IDs, full references,
bounded counts, and the same affine transform admission as software.
Each admitted instance appears once, including duplicates of a shared mesh.
It produces a bounded unique BLAS source plan and explicit two-sided opaque
TLAS descriptors, without allocating or encoding acceleration structures.

The new staging helpers reuse the existing GPU opaque gather. Its float4
triangle soup contains exact accepted local XYZ and finite zeroed invalid
triangles, so raw asset indices are never handed to a native builder.
A portable MSL/GLSL compute pack writes sequential local uint32 indices
for each chunk and one validity word for EVERY triangle. Buffer extents,
nonaliasing and fence are checked before encoding. The caller must retain
all touched resources even after a partial refusal. The stage budget is
64 bytes per triangle (48 positions, 12 indices, 4 validity); logical
work is 2 units per triangle plus instance count. AS storage, scratch,
validity reduction, native tracing and deferred retirement require their
own admission. No GPU readback is introduced.

Capture and GameClient diagnostics expose nativeOpaquePlanReady,
nativeOpaqueTriangles and nativeOpaqueInstances; Studio native scene
status identifies a source plan separately from the actually consumed
backend. A planning exception or budget refusal cannot reject valid
software AO. No GPU staging invocation or hardware backend substitution
is enabled by this commit.

## Remaining

- Dedicated fence-aware owner of staging buffers, BLAS/TLAS and actual
  AS/scratch budget; no borrowing the reflection TLAS. Build only from
  sanitized staged positions and generated local indices.
- GPU global validity reduction and conservative native query evidence:
  invalid input may never become a certified miss. Validate numerical
  boundary/edge/grazing behavior against the software evidence contract.
- Integrate backend selection only after exact current-view publication,
  kernel admission, memory/work accounting and fail-closed checks.
  Do not retry after an HDR consumer has been attempted. Keep alpha,
  posed, temporal and regional domains on software until independently
  supported and accepted.
- Final QA: compile C++/MSL/GLSL, verify full instance parity, stale fence,
  duplicates, malformed indices/positions, budget refusal, no-HW devices,
  Metal/Vulkan image and evidence parity. No build/test run, physical GPU
  result or main merge in this stage.

Changed files: `LumaWeaveHybridAoNativeOpaquePlan.h`,
`LumaWeaveHybridAoGpuBuild.h`, `LumaWeaveHybridAoRendererCapture.h`,
`HybridAoSceneHost.h`, GameClient diagnostics, existing lighting skill
and handoff index.
