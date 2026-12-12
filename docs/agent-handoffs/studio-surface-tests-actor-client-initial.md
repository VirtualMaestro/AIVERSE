# Studio tests configure on Windows again

Base: main at 847280caf6. Branch `fix/studio-surface-tests-actor-client`.

## Problem

Commit e9e778bb16 (#414, aiverse_actor build target) renamed `apps/fps/client.cpp` to `apps/actor/client.cpp` and updated the main `aiverse_studio` target (`apps/studio-native/CMakeLists.txt`). The Windows-only test target `aiverse_studio_game_surface_tests` in `apps/studio-native/win/StudioWindows.cmake` still listed `../fps/client.cpp`. CMake configure on Windows with `AIVERSE_BUILD_TESTS=ON` and `AIVERSE_BUILD_STUDIO_HTML5=ON` failed with "Cannot find source file: ../fps/client.cpp".

## Change

`apps/studio-native/win/StudioWindows.cmake`: the test target lists `../actor/client.cpp`. #414 made no other build change that the test target needs: the only other Studio change was the `HostedActorClient.h` include path in `StudioGameSurface.h`, and the test target already has the same compile definition (`AIVERSE_SOURCE_DIR`) and libraries the main target links for `client.cpp`.

## Verification (Windows 11, Visual Studio 17 2022)

- Configure: `cmake -S . -B build/win-tests -G "Visual Studio 17 2022" -DAIVERSE_BUILD_TESTS=ON -DAIVERSE_BUILD_STUDIO_HTML5=ON -DAIVERSE_STUDIO_WEB_DIST=<studio-web dist>`: succeeds ("Generating done", "Build files have been written"). Without `AIVERSE_BUILD_STUDIO_HTML5=ON` the Studio targets are not generated at all.
- Build: `cmake --build build/win-tests --config Release --target aiverse_studio_game_surface_tests -j 8` from a clean build tree was still compiling dependencies after about 2.5 hours, with 0 compile or link errors so far. It had not reached the test target's own sources when this handoff was written. Build not finished.
- Test: `studio_game_surface` was not run.

## Not run

Build and run of `aiverse_studio_game_surface_tests`; Linux and macOS (the file is Windows-only and is not read there); Mac quick gate.

## Risks and notes

- `examples/experimental/genre-integration/source/modules/genres/CMakeLists.txt` still references `apps/fps/client.cpp`; it is outside this fix.

## Next step

Finish the Windows build and run `ctest -C Release -R studio_game_surface`, then review and PR.
