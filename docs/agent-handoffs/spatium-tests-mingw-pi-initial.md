# SPATIUM tests structures48 and topology49 build with MinGW

Base: main at 9803bfd4c3. Branch `fix/spatium-tests-mingw-pi`, code commit 848b9cd957.

## Problem

`tests/libraries/spatium_structures48.cpp` and `tests/libraries/spatium_topology49.cpp` use `M_PI`. MinGW does not define it in strict C++20 mode (`-std=c++20`, no `_USE_MATH_DEFINES`), so the MinGW build of these tests fails with "error: 'M_PI' was not declared in this scope" (seen in the MinGW job of #442).

## Change

Both tests include `<numbers>` and use `std::numbers::pi` (the same double value), as `nav_circles` does since #397.

## Verification

- Fork verify run on 848b9cd957 (Linux gcc and MinGW cross, `-Werror`, targets `aiverse_spatium_structures48_tests` and `aiverse_spatium_topology49_tests`): https://github.com/VirtualMaestro/AIVERSE/actions/runs/48962191048
  - Linux gcc: both build; ctest `spatium_structures48` and `spatium_topology49` Passed (2/2).
  - MinGW: both build and link. The job does not run these tests under Wine.

## Not run

MSVC, macOS, Mac quick gate.

## Next step

Review, then squash into main.
