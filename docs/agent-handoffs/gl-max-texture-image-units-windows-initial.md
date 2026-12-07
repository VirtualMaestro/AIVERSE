# Windows: the GL backend builds again (GL_MAX_TEXTURE_IMAGE_UNITS)

PR pending.

## Problem

`engine/gfx/gl/GfxGL.cpp:213` (the GLES terrain sampler preflight from 4cc624d446, #333) calls `glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, ...)`. On Windows `GLApi.h` includes `<GL/gl.h>` (GL 1.1) and defines the newer constants itself; this one was missing. MSVC: `error C2065: 'GL_MAX_TEXTURE_IMAGE_UNITS': undeclared identifier`; MinGW: `'GL_MAX_TEXTURE_IMAGE_UNITS' was not declared in this scope`. The Windows client and editor do not build on main 466bbd7bf0.

## Change

`engine/gfx/gl/GLApi.h`: `#define GL_MAX_TEXTURE_IMAGE_UNITS 0x8872` in the Windows block.

## Verification

See the PR body.
