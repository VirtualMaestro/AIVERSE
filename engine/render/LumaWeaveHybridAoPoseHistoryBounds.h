#ifndef AIVERSE_ENGINE_RENDER_LUMAWEAVE_HYBRID_AO_POSE_HISTORY_BOUNDS_H_INCLUDED
#define AIVERSE_ENGINE_RENDER_LUMAWEAVE_HYBRID_AO_POSE_HISTORY_BOUNDS_H_INCLUDED
#pragma once
#include "HybridAoReactiveHistory.h"
#include "LumaWeaveHybridAoOwner.h"
#include "LumaWeaveHybridAoComputeBackend.h"
#include <algorithm>
#include <array>
#include <string>

namespace aiverse::render::hybrid {
// Borrowed exact current TLAS. Never store this packet in a history slot:
// the node arena may be refit/recycled after the current view fence.
struct HybridAoPoseHistoryInput {
 HybridLightingBuffer nodes{};
 uint32_t nodeCount{};
 std::array<float,3> origin{};
 HybridAoReactiveGpuNodes packet{};
 bool matches(const HybridAoReactiveHistory& proof,uint64_t fence)const noexcept{
  if(!nodes.handle.valid()||nodeCount>nodes.bytes/48||
     !packet.matches(proof,fence,nodeCount))return false;
  for(float v:origin)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
  return true;
 }
};
struct alignas(16) HybridAoPoseHistoryParams {
 uint32_t counts[4]{}; // actual pose count, node extent, history trailer index, reserved
 float originHalo[4]{};
 uint32_t leaves[kHybridAoReactivePoseSources]{};
};
static_assert(kHybridAoReactivePoseSources==128&&sizeof(HybridAoPoseHistoryParams)==544);
// A single invocation reduces the actual conservative TLAS leaf AABBs,
// not approximate skin/morph CPU bounds. Store one union in an extra
// 80-byte History record. Empty=0, valid=1, invalid=-1. Invalid bounds
// disable ALL temporal reuse but do not modify current AO evidence.
inline constexpr char hybridAoPoseHistoryBody[]=R"S(
 if(i!=0u)return;
 History h;
 h.ao.visibility=vec4(0.0);h.ao.bentNormal=vec4(0.0);
 h.positionAge=vec4(0.0,0.0,0.0,-1.0);h.normal=vec4(0.0);h.identity=uvec4(0u);
 history[counts.z]=h;
 if(counts.x==0u){h.positionAge.w=0.0;history[counts.z]=h;return;}
 if(counts.x>128u)return;
 vec3 lo=vec3(1e6),hi=vec3(-1e6);
 for(uint j=0u;j<counts.x;++j){
  uint address=LEAF(j);if(address>=counts.y)return;
  Node b=nodes[address];
  if(b.links.y!=0xffffffffu||b.links.z>=counts.y)return;
  for(uint k=0u;k<3u;++k)
   if(!(b.lo[k]<=b.hi[k]&&abs(b.lo[k])<=1e6&&abs(b.hi[k])<=1e6))return;
  lo=min(lo,b.lo.xyz);hi=max(hi,b.hi.xyz);
 }
 // Host halo includes AO range, certified numerical errors and a
 // one-metre conservative float boundary slack. Bounds are converted
 // from the exact published regional origin to receiver world space.
 lo=lo+originHalo.xyz-vec3(originHalo.w);
 hi=hi+originHalo.xyz+vec3(originHalo.w);
 for(uint k=0u;k<3u;++k)
  if(!(lo[k]<=hi[k]&&abs(lo[k])<=2000000.0&&abs(hi[k])<=2000000.0))return;
 h.positionAge=vec4(lo,1.0);h.normal=vec4(hi,1.0);
 history[counts.z]=h;
)S";
inline constexpr char hybridAoPoseHistoryTypes[]=R"S(
struct Node{vec4 lo,hi;uvec4 links;};
struct Ao{vec4 visibility,bentNormal;};
struct History{Ao ao;vec4 positionAge,normal;uvec4 identity;};
)S";
inline std::string hybridAoPoseHistoryGLSL(){
 return std::string(R"S(#version 450
layout(local_size_x=64) in;
)S")+hybridAoPoseHistoryTypes+R"S(
layout(std430,binding=0) readonly buffer N{Node nodes[];};
layout(std430,binding=1) writeonly buffer H{History history[];};
layout(std140,binding=8) uniform Params{uvec4 counts;vec4 originHalo;uvec4 leaves[32];};
#define LEAF(j) leaves[(j)/4u][(j)%4u]
void main(){uint i=gl_GlobalInvocationID.x;
)S"+hybridAoPoseHistoryBody+"}";
}
inline std::string hybridAoPoseHistoryMetal(){
 return std::string(R"S(#include <metal_stdlib>
using namespace metal;
#define vec3 float3
#define vec4 float4
#define uvec4 uint4
)S")+hybridAoPoseHistoryTypes+R"S(
struct Params{uint4 counts;float4 originHalo;uint4 leaves[32];};
#define LEAF(j) u.leaves[(j)/4u][(j)%4u]
kernel void cs_main(const device Node* nodes [[buffer(0)]],device History* history [[buffer(1)]],
 constant Params& u [[buffer(8)]],uint i [[thread_position_in_grid]]){
 uint4 counts=u.counts;float4 originHalo=u.originHalo;
)S"+hybridAoPoseHistoryBody+"}";
}
inline gfx::ComputeHandle createHybridAoPoseHistoryBounds(gfx::Device& d){
 if(!hybridAoComputeBackend(d,2))return {};
 const auto g=hybridAoPoseHistoryGLSL(),m=hybridAoPoseHistoryMetal();
 gfx::ComputeDesc desc{};desc.glsl=g.c_str();desc.msl=m.c_str();desc.label="Hybrid AO exact posed history bounds";
 desc.vulkanLayout=gfx::VulkanComputeLayout::StorageUniforms;desc.storageUniformSlots=9;
 desc.localSizeX=64;desc.localSizeY=1;
 return createHybridAoPortableCompute(d,desc,3u);
}
inline bool encodeHybridAoPoseHistoryBounds(gfx::Device& d,gfx::ComputeHandle pipeline,
 const HybridAoPoseHistoryInput& in,const HybridAoReactiveHistory& proof,
 HybridLightingBuffer target,uint32_t pixels){
 const auto fence=d.gpuSubmissionFence();
 if(!pipeline.valid()||!d.gpuHealthy()||!fence||fence<=d.gpuCompletedFence()||
    !in.matches(proof,fence)||!pixels||pixels>UINT32_MAX/80||
    !target.handle.valid()||target.handle.id==in.nodes.handle.id||
    (uint64_t(pixels)+1)>target.bytes/80)return false;
 gfx::BufferInfo nodes{},dst{};
 if(!d.bufferInfo(in.nodes.handle,nodes)||!d.bufferInfo(target.handle,dst)||
    in.nodeCount>nodes.logicalBytes/48||(uint64_t(pixels)+1)>dst.logicalBytes/80)return false;
 HybridAoPoseHistoryParams u{};
 u.counts[0]=in.packet.count;u.counts[1]=in.nodeCount;u.counts[2]=pixels;
 std::copy(in.origin.begin(),in.origin.end(),u.originHalo);u.originHalo[3]=proof.halo;
 std::copy_n(in.packet.leaves.begin(),in.packet.count,u.leaves);
 if(!d.beginCompute(pipeline))return false;
 struct End{gfx::Device& d;~End(){d.endCompute();}} end{d};
 d.setComputeBuffer(0,in.nodes.handle);d.setComputeBuffer(1,target.handle);
 d.setComputeUniforms(&u,sizeof u);
 return d.dispatchChecked(1);
}
}
#endif
