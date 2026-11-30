#pragma once
#include "LumaWeaveHybridSdfAutoQuantize.h"
namespace aiverse::render::hybrid {
// Destination is an inactive snapshot. Host reserves unique page and sample slots.
struct alignas(16) SdfPublishParams {
 uint32_t page,slot,count,pageCount;
 uint32_t generationLo,generationHi,revisionLo,revisionHi;
 uint32_t wordOffset,wordCapacity,pad0,pad1;
};
static_assert(sizeof(SdfPublishParams)==48);
inline constexpr char sdfPublishBody[]=R"S(
 if(i!=0u||a.x>=a.w||a.z==0u||a.z>42875u)return;
 uint base=a.x*8u;
 // Only publish into the reservation matching this job.
 if(pages[base]!=a.y||pages[base+1u]!=b.x||pages[base+2u]!=b.y||
 pages[base+6u]!=b.z||pages[base+7u]!=b.w||pages[base+3u]!=2u)return;
 uint n=(a.z+1u)/2u;
 if(c.x>c.y||n>c.y-c.x)return;
 float scale=FLOAT(metadata[0]),error=FLOAT(metadata[1]);
 if(metadata[2]!=0u||metadata[3]!=a.z||!(scale>0.0&&scale<=3.402823e38)||
 !(error>=0.0&&error<=3.402823e38)){pages[base+3u]=0u;return;}
 for(uint j=0u;j<n;++j){
  uint w=words[c.x+j];
  if((w&65535u)>32767u||(j*2u+1u<a.z&&(w>>16u)>32767u)){
   pages[base+3u]=0u;return;
  }
 }
 float bound=error+scale*2.0;
 if(!(bound>=error&&bound<=3.402823e38)){pages[base+3u]=0u;return;}
 pages[base+4u]=BITS(scale);pages[base+5u]=BITS(bound);
 pages[base+3u]=1u;
)S";
inline std::string sdfPublishGLSL(){
 return std::string(R"S(#version 450
layout(local_size_x=64) in;
layout(std430,binding=0) readonly buffer Words{uint words[];};
layout(std430,binding=1) readonly buffer Metadata{uint metadata[];};
layout(std430,binding=2) buffer Pages{uint pages[];};
layout(std140,binding=8) uniform Params{uvec4 a,b,c;};
#define FLOAT(x) uintBitsToFloat(x)
#define BITS(x) floatBitsToUint(x)
void main(){uint i=gl_GlobalInvocationID.x;
)S")+sdfPublishBody+"}";
}
inline std::string sdfPublishMetal(){
 return std::string(R"S(#include <metal_stdlib>
using namespace metal;
struct Params{uint4 a,b,c;};
#define FLOAT(x) as_type<float>(x)
#define BITS(x) as_type<uint>(x)
kernel void publishSdf(const device uint* words [[buffer(0)]],const device uint* metadata [[buffer(1)]],
 device uint* pages [[buffer(2)]],constant Params& u [[buffer(8)]],uint i [[thread_position_in_grid]]){
 uint4 a=u.a,b=u.b,c=u.c;
)S")+sdfPublishBody+"}";
}
}
