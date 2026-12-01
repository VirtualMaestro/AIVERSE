#pragma once
#include <array>
#include <cmath>

namespace aiverse::render::hybrid {
// A horizontal column of certified RECEIVERS in render-space metres.
// The producer must prove every possible occluder in the expanded column,
// including beyond the resident receiver bounds. Never a camera frustum.
// Disabled is the legacy complete-scene contract.
struct HybridAoReceiverRegion {
 bool enabled{};
 std::array<float,4> bounds{}; // minX,minZ,maxX,maxZ, strict interior
 float halo{}; // producer proof only; shaders clip receivers, not geometry
 bool valid()const noexcept {
  if(!enabled)return bounds==std::array<float,4>{}&&halo==0;
  for(float v:bounds)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
  return bounds[0]<bounds[2]&&bounds[1]<bounds[3]&&halo>0&&halo<=1024;
 }
 bool operator==(const HybridAoReceiverRegion&)const=default;
 bool contains(float x,float z)const noexcept {
  return !enabled||(x>bounds[0]&&z>bounds[1]&&x<bounds[2]&&z<bounds[3]);
 }
};
inline double hybridAoRegionMinHalo(float radius,float bias,float epsilon,
                                  float distanceError,float boundsPadding) noexcept {
 // Extra one metre of conservative boundary slack at the admitted float
 // world range, in addition to the declared numeric error bounds. The
 // author's numerical certificate is still required.
 return double(radius)+bias+epsilon+distanceError+boundsPadding+1.0;
}
inline bool validHybridAoReceiverBounds(const float (&b)[4]) noexcept {
 for(float x:b)if(!std::isfinite(x)||std::abs(x)>1e6f)return false;
 return b[0]<b[2]&&b[1]<b[3];
}
}
