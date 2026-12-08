# Windows: the GL backend builds again (GL_MAX_TEXTURE_IMAGE_UNITS)

Base: main at 466bbd7bf0. Branch `fix/gl-max-texture-image-units-windows`, PR #352.

## Problem

`engine/gfx/gl/GfxGL.cpp:213` (the GLES terrain sampler preflight from 4cc624d446, #333) calls `glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, ...)`. On Windows `GLApi.h` includes `<GL/gl.h>` (GL 1.1) and defines the newer constants itself; this one was missing. MSVC: `error C2065: 'GL_MAX_TEXTURE_IMAGE_UNITS': undeclared identifier`; MinGW: `'GL_MAX_TEXTURE_IMAGE_UNITS' was not declared in this scope`. The Windows client and editor do not build on main 466bbd7bf0.

## Change

- `engine/gfx/gl/GLApi.h`: `#define GL_MAX_TEXTURE_IMAGE_UNITS 0x8872` in the Windows block, inside `#ifndef` (owner's guard from 7baf945bbc, #353).
- `tests/render/windows_gl_enum_contract.cpp` and `.github/workflows/windows-gl-enum-contract.yml` (from 7baf945bbc): compile-time contract on MSVC and MinGW.

## Verification

- 159c81bc52: MSVC compiles and runs the contract, recorded in `docs/evidence/gl-enum-contract-msvc-20261207.json`.
- MinGW: by the `windows-gl-enum-contract` workflow on the PR.
- Earlier builds: see the PR body.
