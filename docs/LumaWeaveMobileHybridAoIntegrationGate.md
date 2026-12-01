# LumaWeave — scene host integration gate

Base: 39591e925da4405228ffe5a9c8a0e926eca40b84.
Branch: feature/lumaweave-mobile-hybrid-tracing. No main merge.

## Changes

- The typed Studio web bridge now accepts a partial nested Hybrid AO patch, including explicit null reset. The Lighting panel sends only the edited field; it no longer resends a stale full policy that could overwrite an independently revoked coverage certificate.
- The web lighting regression exercises the same patch builder used by the panel, including false, zero and explicit reset. The native authoring regression exercises independent nested edits after coverage revocation and verifies both undo operations.
- The existing native Metal Studio lighting fixture now requires actual consumed software AO for a controlled finite legacy terrain, refuses uncertified coverage before and after that view, preserves standard direct lighting, and verifies that disabling AO clears status. This is a consumption/lifecycle test, not a quantitative AO image-quality or cross-device parity test.
- The integration runner builds web assets and native targets, executes required registered CTest cases and rejects missing, skipped or duplicate required tests. macOS additionally builds the native Studio application, runs the authoring and Metal Studio fixtures and the existing GameClient controls frame. Linux builds the client and runs EGL/GLES compute and PBR fixtures; it does not build the GTK Studio host. The existing controls test is a regression, not a dedicated GameClient AO acceptance test. Output and dependency resolution evidence are retained on the requested build volume.

## Run on a clean checkout

```bash
bash tools/lumaweave-scene-host-verify.sh /Volumes/KINGSTON/AIVERSE-builds/lumaweave-scene-host
```

Use a current Node.js version with native type stripping (Node 22.13+), CMake 3.22+, Python 3, Git, tar and native toolchain/dependencies. Linux also requires EGL/GLES development libraries and an ES 3.1+ capable driver. macOS needs a usable Metal/Cocoa session. Override build concurrency with AIVERSE_JOBS. The runner does not clean or overwrite the source checkout. Because this branch does not track a web package lock, the runner records the resolved lockfile in its evidence directory rather than claiming reproducible web dependency resolution.

## Runner correction — Studio shared schema

The reported Mac run at 0a972b6f7a827e6022a908c1dd6f1a84928e112a installed 70 npm packages, then failed during TypeScript checking: ProjectPanel.tsx could not resolve ../../../../editor/core/type-blocks.json (TS2307), with secondary TS18046 errors. Native configuration/build and CTest were not reached. The schema exists in the exact commit; the runner incorrectly flattened the Studio web directory into evidence/web.

The runner now archives the recorded Git HEAD's apps/studio-web and apps/editor/core into evidence/web-src with their original repository-relative layout. It checks the shared schema at the actual import-relative path before installing dependencies. CMake receives the new evidence/web-src/apps/studio-web/dist path. No application types, shared schema, TypeScript strictness or test requirements changed. Build artifacts and resolved lockfile remain on the external volume. The original failed evidence directory is preserved. Rerun on the same feature branch to verify the fix; no successful TypeScript or native/GPU execution is claimed yet.

## Verification and remaining gates

Changes reviewed against the base GitHub source and CMake test registrations. The native and web suites, actual compiler/shader validation and real GPU execution have not been performed in the connector-only editing session. Do not mark the integration gate green without the runner evidence. A passing Studio test confirms consumption, not native/portable parity, pixel accuracy, or GameClient AO coverage. No new skill or catalog schema was introduced.

Next: execute macOS/Linux integration runs, resolve actual compiler or GPU failures, add a dedicated GameClient AO admission/consumption fixture and measured image/ownership checks. Only then extend authoritative coverage to streamed regions/planets/caverns and secondary cameras, stable scene revision/temporal motion and hardware RT parity. No automatic hardware substitution or expansion of certification.
