# Windows build: compile a game in parallel with Visual Studio

Base: main at 4f4790e0c5. Code in this commit (`tools/aiversebuild/main.cpp`, `tests/tests_services_build.inc`).

## Problem

On a Windows host `buildWindows` ran `cmake --build <dir> --target aiverse_client --config <cfg>` with no `-j` and no per-file parallelism, so MSBuild compiled one file at a time (one cl.exe). Every other target passes `-j`. The exported `build.bat` had the same gap. A cold Release game build took about 28 minutes on a 24-core machine.

## Change

- Configure: `"-DCMAKE_VS_GLOBALS=UseMultiToolTask=true;EnforceProcessCountAcrossBuilds=true"`. MultiToolTask runs the files of one project in parallel; EnforceProcessCountAcrossBuilds makes `CL_MPCount` one cap across all projects of the build.
- Build: `-j <jobs> -- /p:CL_MPCount=<n>`. `-j` alone does not cap MultiToolTask, and its default (one cl.exe per logical processor) needs about twice the memory of the measured cap of 16.
- `n` comes from the new `msvcCompileJobs`, shaped like `androidCompileJobs`: `--jobs` given: used as is; otherwise physical memory / 1.5 GB, at least 1, at most the job count. A Release build measured about 0.7 GB committed per extra cl.exe.
- `MSBUILDDISABLENODEREUSE=1` is set for the build: with `-j`, MSBuild otherwise leaves its worker nodes running after the build. `-- /nodeReuse:false` did not stop that; the variable did (no nodes left).
- `build.bat` (exported when no Windows compiler is found): `setlocal`, the same configure flag, `set MSBUILDDISABLENODEREUSE=1`, `-j %NUMBER_OF_PROCESSORS%` and `CL_MPCount` = half the logical processors (at least 1). The script runs on an unknown machine, so the cap is based on processor count, not memory.

MinGW cross-compilation, macOS, Linux, web, Android and iOS are unchanged.

## Measurements (experiment build of aiversebuild, same flags)

order-upgrade demo, cold Release, Windows 11, i9-14900HX (32 logical processors), 32 GB:

| variant | wall | peak cl.exe | peak committed memory |
|---|---|---|---|
| serial (before) | 28.1 min | 1 | 12.6 GB |
| `-j 32` only | 18.4 min | 11 | 14.4 GB |
| MultiToolTask, CL_MPCount=16, no `-j` | 8.7 min | 16 | 20.8 GB |
| `-j 32` + MultiToolTask + CL_MPCount=16 | 7.0 min | 16 | 20.7 GB |

These numbers support the choice of flags; they are not test results for this commit. Without `--jobs` this commit picks a cap of 21 on that machine (32 GB / 1.5), which was not measured.

## Tests

New source test `aiversebuild_windows_build_is_parallel` checks that `buildWindows` and the generated `build.bat` carry the VS globals, `CL_MPCount`, `MSBUILDDISABLENODEREUSE` and `-j`.

## Not run

This commit was not compiled and no test was run. Not checked: a Windows game build at this commit, the cap of 21, a machine with 16 GB or less, `build.bat` on a real machine.

## Next step

Windows MSVC build of aiversebuild, a cold Release game build with the default cap (time, peak cl.exe, peak memory, no MSBuild nodes left), the new test, then the Mac quick gate on the merged tree.
