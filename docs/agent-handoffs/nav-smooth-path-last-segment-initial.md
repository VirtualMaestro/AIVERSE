# NAV smoothPath checks the last segment

Base: main at 3204489122. Branch `fix/nav-smooth-path-last-segment` (`engine/nav/PathCorridor.h`, `engine/nav/GpuNavCorridor.h`, `tests/libraries/nav_corridor.cpp`). Depends on #398 for the gcc/clang build.

## Problem

`nav_corridor` fails on Linux x64 clang and Linux arm64 gcc (`nav_corridor.cpp:174`, `hh.reached`) and passes on Linux x64 gcc and MSVC.

1. Test: `nav_corridor.cpp:147` called `at(r.range(4, 156), 0, r.range(4, 156))`. The order of the two draws is unspecified: gcc x64 and MSVC evaluate right to left, clang and arm64 gcc left to right, so they test different scenes. MSVC with the draws forced left to right fails the same check.
2. Engine: `smoothPath` raycasts every new segment except the last one (last cut to goal). In the failing scene the last cut (20.0625, 32.875) lies exactly on the segment mid (17.75, 37.5) to goal (21.75, 29.5); `raycast(mid, goal)` reaches, `raycast(cut, goal)` stops at t = 0.259, the point (20.5, 32.0), which is a rectangle corner. The smoothed path is returned with a segment that leaves the mesh.

Deeper cause, traced step by step: both calls enter rect 104 `[20.0..20.5]x[31.5..32.0]` at the corner (20.5, 32.0) and leave it through its right side at the end of the portal `[31.5..32.0]` to rect 103. For `mid -> goal` the exit point is exact and the walk goes on. For `cut -> goal` `te` rounds to 16990/65536, the exit point is (20.499985, 32.000046), `along` is 3 raw units past the portal end, and `lo <= along <= hi` stops the walk. So in `Mesh::raycast` the rounded exit point `from + d * te` (error up to about `|d| / 65536`) meets a portal test without tolerance when a ray passes exactly through a rectangle corner. Not changed here: `raycast` and its GPU twin `rayWalk` are shared by everything.

## Change

- `PathCorridor.h` `smoothPath`: the last segment is raycast like the others; when it is blocked the iteration is dropped and the previous path returned (same rule as a blocked input segment).
- `GpuNavCorridor.h` `kSmoothBody`: the same check, same order.
- `nav_corridor.cpp:147`: the two draws go into named locals, one order on every compiler.

## Tests

- Fork CI: https://github.com/VirtualMaestro/AIVERSE/actions/runs/48731395754 (nav_corridor, nav_links, nav_search passed on Linux x64 gcc, Linux x64 clang, Linux arm64 gcc; merged with fix/nav-bidirectional-vialink-init)
- MSVC 19.44 by hand, Debug and Release: `nav_corridor` passes (708 reached, 1670 blocked).
- GLSL: the Ray, Smooth and Steer kernels from `gpu_corridor_detail::sources()` compile with the vendored glslang to SPIR-V (Vulkan 1.1) and as GLES 3.1 after `makeGlesComputeSource`. A copy with a broken `rayWalk` call fails, so the check sees the new line.

- GPU: `nav_gpu_vulkan` (lavapipe) and `nav_gpu_gles` (Mesa) run on Linux x64 gcc in fork CI on the software drivers, https://github.com/VirtualMaestro/AIVERSE/actions/runs/48740951092: corridor parity PASS with the same numbers as main (425 reached, 200 smoothed paths, 2994 points).

## Not run

`nav_gpu_metal` (Metal source not compiled), macOS, MinGW.

## Next step

Author review: keep the check in `smoothPath`, or fix the corner case in `raycast` instead.
