# core.ratio with a zero denominator raises a Lua error instead of crashing the process

Base: main at 466bbd7bf0. Branch `fix/core-ratio-zero-v2`, commits:
- 334a7a1fa3 (`tests/tests_world.cpp`): test `script_core_ratio_zero_denominator`.
- a74ba00e63 (`engine/game/ScriptStd.cpp`): fix.

## Problem

`rRatio` (`engine/game/ScriptStd.cpp:756`) calls `Fixed::fromRatio(intArg(L,1), intArg(L,2))`. `intArg` returns 0 for a non-integer, and `fromRatio` (`engine/core/Fixed.h:52`) divides by the denominator unchecked. `core.ratio` is a global for game Lua. Integer division by zero is a hardware exception, not a Lua error: `pcall` cannot catch it and the process dies. Trigger: `core.ratio(1, 0)` or `core.ratio(1, 2.5)` in a game script.

Found by clang-analyzer `core.DivideZero`.

## Change

`rRatio` raises `luaL_argerror(L, 2, "non-zero integer expected")` when the denominator is 0. The check is at the script boundary, not in `Fixed::fromRatio`: that is constexpr core math, and its other callers pass constants.

## Tests

New test `script_core_ratio_zero_denominator` (`tests/tests_world.cpp`): `pcall(core.ratio, 1, 0)` and `pcall(core.ratio, 1, 2.5)` must fail, `core.ratio(1, 2)` must equal 0.5, and the script must log no error.
- Red, test commit only: https://github.com/VirtualMaestro/AIVERSE/actions/runs/47947531774 (pending; not yet seen).
- Green, with the fix: https://github.com/VirtualMaestro/AIVERSE/actions/runs/47947548847 (pending; not yet seen).

## Not run

No result yet on any platform; both CI runs above are pending.

## Next step

Read the red and green runs, then review, then PR to upstream.
