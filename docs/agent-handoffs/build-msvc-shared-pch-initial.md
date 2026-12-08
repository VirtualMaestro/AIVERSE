# MSVC build: shared precompiled standard headers

Base: main at 466bbd7bf0. Branch `perf/msvc-pch`, commits:
- 336d9e739c (`CMakeLists.txt`): option `AIVERSE_PCH` and the shared PCH.

## Problem

A clean MSVC build spends most of its compile time parsing standard headers, about half of it in
single-file test executables, where a per-target PCH cannot help.

## Change

`AIVERSE_PCH` (default ON) acts only with MSVC and the Visual Studio or Ninja generator. Target
`aiverse_pch` precompiles 48 standard headers once. Every in-repository C++ target whose meaning-relevant
flags match (compile options other than warnings, C++ standard, extensions, PIC, MSVC runtime, directory
defines) reuses it with `REUSE_FROM`. Third-party, C and Objective-C sources and sources with their own
compile options skip it. Configure prints `Precompiled standard headers: reused by N targets`.

Why MSVC only: Clang rejects a reused PCH when targets differ in language options such as `-pthread`
from `Threads::Threads` (seen on Android); GCC/Clang CI builds use ccache, which does not cache PCH
compiles; Xcode builds a PCH per target. `-DAIVERSE_PCH=OFF` turns it off.

## Measurements

Windows, MSVC 14.44 Debug, Ninja `-j12`, base = main + the GL fix needed for MSVC (see below).

| Case | Without PCH | With PCH | Change |
|---|---|---|---|
| Compile only, all 1913 objects | 600-626 s | 504-512 s | about -17% |
| Touch `Renderer3D.h`, rebuild | 243-250 s | 216-221 s | about -12% |
| Full build with linking (one pair) | 962 s | 917 s | -5% |

With `AIVERSE_PCH=OFF` the generated `compile_commands.json` was identical to the base for all 2029
entries. Build tree size +1.5%.

## Tests

PENDING

## Not run

macOS (Xcode and Ninja get no PCH; the Mac quick gate is asked of the integrator).

## Next step

Review, then PR to upstream. Upstream Windows MSVC CI builds only after the GL_MAX_TEXTURE_IMAGE_UNITS
fix (#352).
