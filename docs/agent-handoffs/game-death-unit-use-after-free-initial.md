# Unit death handling no longer reads freed memory

Base: main at 466bbd7bf0. Branch `fix/death-unit-dangling`, commits:
- ed69dd14ca (`engine/game/Combat.cpp`): fix in `GameCore::sysDeath`.

## Problem

The death loop in `GameCore::sysDeath` kept `Unit& u = w.get<Unit>(e)` across the death handlers (`mechOnDeath`, the native death hook, soul traps, death gain). These handlers can add units. Adding a unit grows the Unit pool (`std::vector<Unit>` reallocation) and frees the memory `u` points to. The loop then read `u.type` (`Combat.cpp:834`, `typeCountAll`), `u.lastAttacker` (kill credit) and `u.lastHitBy` / `u.type` (the `kEvDied` event) from freed memory. Effects: wrong unit counts, kill credit or death event (a determinism risk), or a crash.

Found by AddressSanitizer in the full linux-clang suite: heap-use-after-free at `Combat.cpp:834` in test `mech_tactics` (`aiverse_tests`).

## Change

Copy the unit type before the handlers run. Read the last attacker and the last hit from the world at the point of use. Behaviour is the same when nothing reallocates.

## Tests

No new test. `mech_tactics` under AddressSanitizer is the regression check. Without a sanitizer the freed read usually returns stale data, so a plain test cannot assert it reliably.

- Red, ASan full suite on main: https://github.com/VirtualMaestro/AIVERSE/actions/runs/48007720432 — failure: `aiverse_tests` aborts with heap-use-after-free in `GameCore::sysDeath`, `Combat.cpp:834`.
- Green, ASan `aiverse_tests` with the fix (ed69dd14ca): https://github.com/VirtualMaestro/AIVERSE/actions/runs/48011386384 — success.
- Green, full Linux x64 gcc CTest and bot matches with the fix: https://github.com/VirtualMaestro/AIVERSE/actions/runs/48011390781 — success.

## Not run

Windows MSVC, macOS.

## Next step

Review, then PR to upstream.
