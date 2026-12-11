#pragma once
// Metal (MSL) shader text is used only by the Metal backend on Apple platforms.
// Web builds replace each wrapped string with an empty literal, so the wasm does
// not carry Metal source it can never compile (issue #332). Native builds keep
// the text unchanged. Wrap a string literal, or a run of adjacent literals and
// string macros; AIVERSE_MSL_* text macros are wrapped at their definition.
#if defined(__EMSCRIPTEN__)
#define AIVERSE_MSL_SOURCE(...) ""
#else
#define AIVERSE_MSL_SOURCE(...) __VA_ARGS__
#endif
