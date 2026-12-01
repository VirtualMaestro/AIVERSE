# LumaWeave — native GameClient scene AO acceptance

Base: 4c50238687226d2e7e54bce097684674ab384a31. Feature branch only. The previous user-reported Mac gate passed 15/15 in 27.42 s (see LumaWeaveMobileHybridAoIntegrationGate.md).

## API and implementation

GameClient::hybridAoDiagnostics() returns a value snapshot of the last primary frame after resolvePrisma. Serial, map index and submission fence identify the frame; policy validity/request/admission, captured primitive/unique source counts, publication/rejection, receiver extent/divisor, encoded/consumed/fenced/software and direct-light ownership are taken from the actual current controller/renderer/post-process. Refused/off views never reuse previous AO stats. Loading a new map, returning to menu or shutdown clears the snapshot. No GPU handles, simulation writes, genre-specific shared renderer logic or runtime override/certification API. "fenced" means encoded in the tracked submission; the caller must independently verify completion. GameClient itself logs the same status as before.

## Fixture and QA

tests/render/fixtures/hybrid-ao-client is a deliberately bounded finite presentation scene with ordinary static model floor and two closed occluders, two stationary game entities, no fog-of-war, no HLOD/STRATA, no streamed terrain, and explicit HDR. Map terrain rendering is disabled rather than declaring arbitrary custom opaque coverage. The project default requests certified software AO for only this controlled fixture; five map loads in one GameClient exercise inheritance, explicit uncertified override, null reset, invalid optional settings (fail off), and explicit re-enable. No runtime test shortcut around normal project/map loading.

The physical macOS fixture client_hybrid_ao_frame uses the same GameClient and render-target pool as client_controls_frame. It requires multiple actual consumed primary frames for each admitted map, current map/serial identity, nonempty source coverage, software backend, correct resolved status, original direct-light ownership, fenced encoding, completed GPU capture, nonblank RGBA8 output and safe map transitions. Refused/off/invalid phases must never admit/encode/consume. It saves five PNG captures under the native build's hybrid-ao-client-captures directory. These are inspection evidence, not a quantitative AO image delta or parity test; no assertion of visual correctness merely from nonblank capture. The runner includes the new test and PASS marker (16 required CTests on macOS, 13 on Linux). Existing Studio test is unchanged.

## Changed files

apps/client/GameClient.h and .cpp; tests/render/client_hybrid_ao_frame.cpp and its fixture project; root CMakeLists.txt; tools/lumaweave-scene-host-verify.sh; scene-host and this handoff. No new skill or catalog schema introduced.

## Verification and limits

GitHub source changes only. The new fixture and diagnostics have not been compiled/run on a physical Mac in this session. Previous 15/15 acceptance applies to the reported prior run, not this new commit. The new fixture is the first actual GameClient AO acceptance; fix real failures before calling it green. Linux EGL/GLES, physical mobile/Vulkan and quantitative AO/direct-lobe parity remain open. No certificate extension to TerraWeave streaming, planets, Caverns, secondary views, hidden simulation entities, temporal history or hardware RT substitution. Follow with measured image/lobe and ownership checks, then authoritative producer extensions.

Run on the existing isolated Mac worktree/build:
```bash
bash tools/lumaweave-scene-host-verify.sh /Volumes/KINGSTON/AIVERSE-builds/lumaweave-isolated
```
