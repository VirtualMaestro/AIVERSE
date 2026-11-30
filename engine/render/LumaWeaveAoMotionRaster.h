#pragma once
#include "../gfx/Gfx.h"
#include <cstdint>
namespace aiverse::render::hybrid {
// The host certifies stable scene transport/revisions through the temporal
// settings. Rigid raster admission additionally limits CPU rows and the
// optional fourth RGBA16F attachment. Row zero is always invalid.
struct HybridAoRigidMotionSettings {
 bool enabled{};
 uint32_t maxRows{4096};
 uint64_t targetBudget{},memoryBudget{},workBudget{};
 bool valid()const{return enabled&&maxRows&&maxRows<=1048575u&&targetBudget>=8&&memoryBudget>=144&&workBudget;}
};
struct HybridAoMotionRasterRequest {
 uint64_t world{},camera{},epoch{},sceneRevision{},sequence{};
 uint32_t maxRows{};
 uint64_t targetBudget{};
 bool valid()const{return world&&camera&&epoch&&sceneRevision&&sequence&&maxRows&&maxRows<=1048575u&&targetBudget>=8;}
};
// Row ID is encoded as two exact half-float base-1024 digits. The actual
// entity/surface identity and previous pose never pass through float IDs.
struct alignas(16) HybridAoRigidMotionRow {
 float previousFromCurrent[16]{};
 uint32_t identity[4]{};
 uint32_t flags[4]{}; // previous correspondence, reserved
};
static_assert(sizeof(HybridAoRigidMotionRow)==96);
}
