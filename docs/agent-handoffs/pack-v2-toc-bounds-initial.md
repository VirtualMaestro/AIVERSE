# v2 chunk table offset check cannot wrap

Fuzzing `Pack::open` found that the v2 chunk table offset from the header was checked with `ct + 4 > n`. For an offset of 2^64-4 or more the sum wrapped, so the check passed and `rd32(t + ct)` read the chunk count from 1-4 bytes before the TOC buffer. The parser then went on from offset 0-3, where later reads are bounds-checked. The offset is covered by the TOC hash, but anyone can compute that hash, so a crafted pack reaches it.

The check is now `ct > n || n - ct < 4`; such packs fail with `corrupt chunk table`.

Implementation paths: engine/pack/Pack.cpp, tests/tests.cpp.

Source revision: b78c865248 (based on upstream main 2a0214a9fc).

Test evidence, Windows 11, MSVC 19.44 Debug, Ninja:

- `aiverse_tests pack_v2_chunk_table_offset_cannot_wrap`: passes. The TOC holds no entries, 3 zero bytes and 255 valid chunk records, so the wrapped read accepts the pack whatever the stray byte is.
- With the Pack.cpp change reverted, the same test fails: the pack opens.
- `aiverse_tests pack` (all tests with "pack" in the name): 281 checks, 0 failed. `aiverse_volume_test`: passes.

Not run: macOS, Android, web.
