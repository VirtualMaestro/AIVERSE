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

## GPU global validity and native query concordance

Follow-up from `c4792256`. The stage pack now refuses zero/nonfinite triangle
area in addition to malformed gather input. A hierarchical portable compute
reduction folds every validity word using exact conjunction, up to 128 words
per invocation, with distinct ping-pong scratch and a single global word.
Every output is overwritten; no atomics, CPU readback or partial-list
acceptance. The owner allocates, charges and retains the reduction buffers
with the staged BLAS/TLAS generation. Work accounts for all reduction reads
and writes; memory includes both scratch capacities and the final word.
The 4M triangle cap needs at most four dispatch levels. Reuse retains the
same GPU-authored global validity; it does not infer a CPU success flag.

New `LumaWeaveHybridAoNativeOpaqueValidation.h` provides dedicated hardware
ray-query shaders for Metal/Vulkan, with no bindless material dependency.
The query reads the global word before traversal and emits only unknown
for globally invalid geometry. Current view, fence, acceleration metadata,
dense instance ID range and primitive upper bound are checked. Candidate
hits/misses are not certified AO evidence on their own. The regional
software publication carries optional source namespace and source geometry
revision, independent of the arena serial. The validation helper requires
both publications to match that source, revision, current view and fence,
uses the same ray buffer, traces the full conservative software reference,
and compares native candidates against it. Known hits must pass strict
segment and barycentric guards and distance discrepancy tolerance. Known
misses need independent reference misses. Unknown reference never becomes
known; comparable disagreement emits conflict; invalid/uncertain candidates
emit unknown. Accepted evidence copies the reference exactly, including its
nearest distance. The independently usable software evidence stays in a
separate buffer. All buffers are non-aliasing, logical extents checked, and
work includes reference traversal, native query and comparison. Caller owns
scratch through the submission even on partial encoding/refusal.

This is deliberately a validation route, not a native-only performance
optimization. No hardware API guarantee of conservative numerical misses
near edges, grazing triangles, or segment boundaries has been established.
The native query can be compared without changing the existing HDR path;
production backend selection remains software-only. Next: integrate a
bounded optional validation owner and expose agreement/conflict/unknown
counts, then real Metal/Vulkan acceptance; native-only automatic selection
requires a separately validated conservative numerical contract. No engine
build, shader compile, device test or main merge in this stage.

## Primary renderer native concordance diagnostic

Follow-up from `98fb318f`. Optional authoring fields in renderLighting.hybridAo:
`nativeValidation=false`, `nativeValidationGeometryMiB=128`,
`nativeValidationScratchMiB=32`, `nativeValidationBuildMegaWork=64`,
`nativeValidationMegaWork=8`. All limits are independently validated. Only
primary Auto mode on hardware Metal/Vulkan, complete rigid opaque domain,
no temporal/region/custom sources, can request the candidate. LENS secondary
owners explicitly disable this diagnostic. Existing software settings and
HDR ownership remain unchanged.

The shared SceneAoController requests native preflight only when opted in.
LumaWeavePostProcess first publishes the ordinary regional software scene,
then optionally builds/borrows the native owner from the same sealed snapshot.
It checks full-batch scratch/work admission before native construction. The
software owner exposes a synchronous optional observer AFTER successful HDR
consumption, borrowing its actual ray and conservative evidence buffers
through the current fence. No second software traversal or alternative HDR
consumer. Native query and comparison use these buffers, independent scratch,
matching source/revision/view/fence and the existing global validity gate.
The diagnostic never feeds accepted evidence to PRISMA. If diagnostics fail
or budgets are exhausted, the ordinary software path is not retried or
recomposited; a GPU device loss can of course invalidate the whole frame.

Three fence-pinned diagnostic scratch slots, shared allocation ledger and
conservative deferred retirement. All admitted rays are compared, or the
batch is skipped; hard cap 4M rays. Additional scratch is 64 bytes/ray plus
hierarchical uint4 counter reduction and a final 32-byte packet. Additional
logical work charges query, compare and every reduction read/write. Only the
final 32 bytes are asynchronously read back. Weak mailbox callback runs on
the RHI owner thread; completed fence and exact count totals are verified
before publishing. Counts are agreed hits, agreed misses, conflicts and
unknown (including invalid receivers/uncertain software or native evidence).
Global validity and total ray count are included; invalid global geometry
must produce exclusively unknown. Current submission is distinguished from
latest completed sample with source/view/fence/revision. No synchronous GPU
wait. A completed sample is diagnostic evidence, not a native-only numerical
certificate. Scratch/AS resources are included in post-process diagnostics
and shutdown/idle gates; bounded cached resources may persist until trimming
or shutdown if the post owner stops receiving views.

Studio authoring and native status, GameClient typed diagnostics, existing
skill and this handoff updated. Changed paths include the native diagnostic
owner, software observer, post-process/SceneAoController, policy/schema,
LENS gate, client diagnostics and Studio controls. Production backend remains
SoftwareCompute; native-only speedup requires a separate numerical contract
and real acceptance. No compile, shader execution, physical GPU tests or
main merge in this feature stage.
