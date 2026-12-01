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

## Dedicated native acceleration owner and capped initial RHI builds

Follow-up from `dea30011`. `HybridAoNativeOpaqueOwner` builds exactly one
BLAS per unique staged chunk with float4-position stride and generated local
indices, and one TLAS containing every plan instance. Opaque two-sided flags
are preserved. The owner returns an encoded candidate carrying the current
world/view/fence and the full triangle-validity buffer; it is deliberately
NOT a certified native miss or HDR-ready scene. No reflection RT borrowing.

The owner reserves the remaining requested-byte envelope in the shared GPU
allocation ledger before allocation. New opt-in `initialBuildByteLimit`
fields for fresh BLAS/TLAS descriptions enforce requested AS/scratch/instance
bytes in the Metal/Vulkan backends, with exact-capacity one-shot TLAS builds;
zero preserves existing callers. Metal checks BLAS sizes before allocation
and TLAS descriptor ring before allocating it, then AS/scratch before those
allocations. Vulkan checks BLAS AS plus conservatively rounded shared scratch
and TLAS AS/scratch plus its rounded instance buffer. `initialBuildBytes`
reports the conservative charged build envelope. Driver overhead, allocator
block padding, and Vulkan's already retained device-wide shared scratch
are not a measured physical VRAM cap. Failed/partial generations retain the
reservation until proven completion and deferred destruction. The owner
charges staging work plus triangle/instance logical AS work, not milliseconds.

Three immutable generations are bounded by fences. Reuse requires the exact
static scene revision, source namespace, ordered chunk identities, buffer
ranges and ordered instance transforms/flags, not a hash or a camera match.
Reuse pins the generation through the new submission; no update, refit,
compaction or overwrite. Failed and obsolete completed slots retire with
charges held through the backend destruction fence; no CPU waits. Full idle
is required for forced shutdown/quarantine release. No GPU readback.

The owner is a standalone explicit API in this stage. No production host
allocates it or selects its candidate. Next: GPU global validity reduction
and a conservative native opaque ray query/evidence kernel; then integrate
under separate budgets with the existing software fallback. No build/test
run, physical GPU acceptance, or main merge. Changed files: RHI descriptions,
Metal/Vulkan initial-build budget paths, native plan/owner, this handoff and
lighting skill.
