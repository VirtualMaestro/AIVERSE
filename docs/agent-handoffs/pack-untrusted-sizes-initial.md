# Check .rpak zstd sizes before allocating

Fuzzing `Pack::open` found two allocations sized by the pack itself before anything was validated:

- The zstd TOC: `tocRaw` (capped at 2 GiB) was allocated before decompression. A 393-byte pack allocated 1.5 GiB.
- A zstd entry: `Pack::read` allocated `rawSize` (capped at 1 TiB) before decoding. The resulting `std::bad_alloc` escaped the bool-returning `read`.

Both sizes are now checked in `Pack::open` against what the stored zstd bytes can decode to: a zstd block decodes to at most `ZSTD_BLOCKSIZE_MAX` (128 KiB) and takes at least 3 bytes. This is the format's own limit, so real packs keep opening; large packs are not capped further. Bad packs fail with `corrupt TOC size` or `corrupt entry size`.

Implementation paths: engine/pack/Pack.cpp, tests/tests.cpp.

Source revision: 0cdce93861 (based on upstream main 2a0214a9fc).

Test evidence, Windows 11, MSVC 19.44 Debug, Ninja:

- `aiverse_tests pack_rejects_sizes_its_data_cannot_hold`: passes. Forged TOC size and entry size fail open with the size error; 16 MiB of zeros, near zstd's best ratio, still opens and reads.
- With the Pack.cpp change reverted, the same test fails both checks (open fails later with a decompression error after allocating 1.5 GiB, and the 1 TiB entry pack opens).
- `aiverse_tests pack` (all tests with "pack" in the name): 289 checks, 0 failed. `aiverse_volume_test`: passes.

Not run: macOS, Android, web. On 32-bit targets (wasm32) the check runs on uint64_t values, so it is unchanged there.

Residual: the bound is the format limit, about 43690:1. A pack can still make a reader allocate that multiple of the bytes it really holds, for example 2 GiB for a 48 KiB zstd TOC. Only streaming decompression would close that.
