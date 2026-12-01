#pragma once
#include "LumaWeaveHybridAoOwner.h"
#include "LumaWeaveHybridSdfBvh.h"
#include <algorithm>
#include <cmath>
namespace aiverse::render::hybrid {
// Borrow an immutable existing SdfGpuBvhPacket (SdfBvhUpload or equivalent).
// Host certifies the exact current AO occluder set, two-sided opaque material
// semantics, tree topology/conservative bounds, coordinates and arithmetic
// error. No alpha-cutout/transmissive or omitted occluders may be certified.
// Scene token is the current view token; revision identifies this snapshot
// across frames. All borrowed buffers must survive the submission fence.
struct HybridAoSoftwareScene {
 HybridLightingBuffer nodes{},triangles{};
 uint32_t nodeCount{},triangleCount{},maxVisits{256};
 uint64_t sceneToken{},revision{};
 float origin[3]{};
 float boundsPadding{},distanceError{},barycentricGuard{1e-5f},parallelGuard{1e-6f};
 bool snapshotCertified{},opaqueTwoSided{},completeCoverage{},numericsCertified{};
 uint64_t submissionFence{}; // nonzero for a managed SDF BVH borrow
 uint32_t historySource{1}; // 1 external/shared upload, 2 CPU publication ring, 3 GPU build ring, 4 regional BLAS/TLAS
 uint32_t rootIndex{}; // absolute root in the node arena; zero for flat BVH
 bool matchesView(uint64_t token,uint64_t fence)const{
  return valid()&&sceneToken==token&&(!submissionFence||submissionFence==fence);
 }
 bool valid()const{
  if((historySource<1||historySource>4)||!snapshotCertified||!opaqueTwoSided||!completeCoverage||!numericsCertified||
   !sceneToken||!revision||!nodes.handle.valid()||!triangles.handle.valid()||nodes.handle.id==triangles.handle.id||
   !nodeCount||!triangleCount||rootIndex>=nodeCount||nodeCount>nodes.bytes/sizeof(SdfGpuNode)||triangleCount>triangles.bytes/sizeof(SdfGpuTriangle)||
   !maxVisits||maxVisits>65536)return false;
  for(float v:origin)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
  return boundsPadding>=0&&boundsPadding<=1e6f&&distanceError>=0&&distanceError<=1e6f&&
   barycentricGuard>=0&&barycentricGuard<=0.01f&&parallelGuard>0&&parallelGuard<=0.01f;
 }
};
struct alignas(16) HybridAoSoftwareTraceParams {
 uint32_t counts[4]; // rays, triangles, nodes, max visits
 float originPadding[4]; // BVH local origin xyz; conservative AABB padding
 float settings[4]; // absolute distance error, max interval width, barycentric guard, parallel guard
 uint32_t traversal[4]; // absolute root node, reserved
};
static_assert(sizeof(HybridAoSoftwareTraceParams)==64);
// Existing SDF BVH node/triangle ABI; AO uses a bounded segment traversal,
// not nearest-point distance generation. Keep unknown on exhausted/invalid
// traversal, on uncertain edges/grazing intersections and at segment ends.
inline constexpr char hybridAoSoftwareTraceBody[]=R"S(
 if(i>=counts.x)return;
 Evidence e;e.distance=vec4(0.0);e.validity=uvec4(0u);outputs[i]=e;
 Ray r=rays[i];float l=length(r.directionEpsilon.xyz),start=r.directionEpsilon.w,end=r.originMax.w;
 if(!(l>0.999&&l<1.001&&start>=0.0&&end>start&&end<=1e6))return;
 vec3 o=r.originMax.xyz-originPadding.xyz,d=r.directionEpsilon.xyz;
 if(!(abs(o.x)<=1e6&&abs(o.y)<=1e6&&abs(o.z)<=1e6))return;
 uint stack[64];uint top=1u,visits=0u;stack[0]=traversal.x;
 bool found=false,uncertain=false;float best=end;
 while(top>0u){
  if(visits++>=counts.w)return;
  uint id=stack[--top];if(id>=counts.z)return;
  Node node=nodes[id];float lo=start,hi=end;bool overlap=true;
  for(uint k=0u;k<3u;++k){
   if(!(node.lo[k]<=node.hi[k]&&abs(node.lo[k])<=1000001.0&&abs(node.hi[k])<=1000001.0))return;
   float a=node.lo[k]-originPadding.w,b=node.hi[k]+originPadding.w;
   if(d[k]==0.0){if(o[k]<a||o[k]>b)overlap=false;}
   else{
    float x=(a-o[k])/d[k],y=(b-o[k])/d[k];
    if(!(abs(x)<3.402823e38&&abs(y)<3.402823e38))return;
    lo=max(lo,min(x,y));hi=min(hi,max(x,y));
   }
  }
  if(!overlap||lo>hi)continue;
  uint first=node.links.x,n=node.links.y;
  if(n==0u){if(top>62u||node.links.z>=counts.z||node.links.w>=counts.z||node.links.z==node.links.w)return;
   stack[top++]=node.links.z;stack[top++]=node.links.w;continue;}
  if(n>8u||first>=counts.y||n>counts.y-first)return;
  for(uint j=first;j<first+n;++j){
   Triangle tri=triangles[j];vec3 a=tri.b.xyz-tri.a.xyz,b=tri.c.xyz-tri.a.xyz,h=cross(d,b);
   vec3 gn=cross(a,b);float area=length(gn),det=dot(a,h);
   if(!(area>0.0&&area<3.402823e38&&abs(det)<3.402823e38))return;
   vec3 s=o-tri.a.xyz;
   // Parallel/near-parallel is unknown only if the segment might approach
   // the triangle plane within the certified numerical margin.
   if(abs(det)<=settings.w*area){
    float p0=dot(s+d*start,gn)/area,p1=dot(s+d*end,gn)/area;
    if(!(abs(p0)<3.402823e38&&abs(p1)<3.402823e38))return;
    if((p0<=settings.x&&p1>=-settings.x)||(p1<=settings.x&&p0>=-settings.x))uncertain=true;
    continue;
   }
   vec3 q=cross(s,a);float u=dot(s,h)/det,v=dot(d,q)/det,t=dot(b,q)/det;
   if(!(abs(u)<3.402823e38&&abs(v)<3.402823e38&&abs(t)<3.402823e38))return;
   float w=1.0-u-v,g=settings.z,err=settings.x;
   if(u< -g||v< -g||w< -g||t<start-err||t>end+err)continue;
   if(u<=g||v<=g||w<=g||t<start+err||t>end-err){uncertain=true;continue;}
   if(!found||t<best){best=t;found=true;}
  }
 }
 if(uncertain)return;
 if(found){
  float lo=max(start,best-settings.x),hi=min(end,best+settings.x);
  if(hi-lo<=settings.y){e.distance.x=lo+(hi-lo)*0.5;e.validity=uvec4(1u,1u,1u,0u);}
 }else e.validity.x=1u;
 outputs[i]=e;
)S";
inline std::string hybridAoSoftwareTraceGLSL(){
 return std::string(R"S(#version 450
layout(local_size_x=64) in;
struct Triangle{vec4 a,b,c;};struct Node{vec4 lo,hi;uvec4 links;};
struct Ray{vec4 originMax,directionEpsilon;};struct Evidence{vec4 distance;uvec4 validity;};
layout(std430,binding=0) readonly buffer A{Triangle triangles[];};
layout(std430,binding=1) readonly buffer B{Node nodes[];};
layout(std430,binding=2) readonly buffer C{Ray rays[];};
layout(std430,binding=3) writeonly buffer D{Evidence outputs[];};
layout(std140,binding=8) uniform Params{uvec4 counts;vec4 originPadding,settings;uvec4 traversal;};
void main(){uint i=gl_GlobalInvocationID.x;
)S")+hybridAoSoftwareTraceBody+"}";
}
inline std::string hybridAoSoftwareTraceMetal(){
 return std::string(R"S(#include <metal_stdlib>
using namespace metal;
#define vec3 float3
#define vec4 float4
#define uvec4 uint4
struct Triangle{float4 a,b,c;};struct Node{float4 lo,hi;uint4 links;};
struct Ray{float4 originMax,directionEpsilon;};struct Evidence{float4 distance;uint4 validity;};
struct Params{uint4 counts;float4 originPadding,settings;uint4 traversal;};
kernel void aoSoftwareTrace(const device Triangle* triangles [[buffer(0)]],const device Node* nodes [[buffer(1)]],
 const device Ray* rays [[buffer(2)]],device Evidence* outputs [[buffer(3)]],constant Params& p [[buffer(8)]],uint i [[thread_position_in_grid]]){
 uint4 counts=p.counts,traversal=p.traversal;float4 originPadding=p.originPadding,settings=p.settings;
)S")+hybridAoSoftwareTraceBody+"}";
}
inline gfx::ComputeHandle createHybridAoSoftwareTrace(gfx::Device& dev){
 if(!dev.gpuHealthy()||!dev.supportsCompute()||(dev.info().backend!=gfx::Backend::Metal&&dev.info().backend!=gfx::Backend::Vulkan))return {};
 auto g=hybridAoSoftwareTraceGLSL(),m=hybridAoSoftwareTraceMetal();gfx::ComputeDesc d{};
 d.glsl=g.c_str();d.msl=m.c_str();d.label="LumaWeave software BVH AO";
 d.vulkanLayout=gfx::VulkanComputeLayout::StorageUniforms;d.storageUniformSlots=9;return dev.createCompute(d);
}
inline bool dispatchHybridAoSoftwareTrace(gfx::Device& dev,gfx::ComputeHandle p,const HybridAoSoftwareScene& s,
 HybridLightingBuffer rays,HybridLightingBuffer output,uint32_t count,float error,float tolerance,uint64_t work){
 if(!p.valid()||!dev.gpuHealthy()||!dev.supportsCompute()||!s.valid()||!count||
  (s.submissionFence&&(s.submissionFence!=dev.gpuSubmissionFence()||s.submissionFence<=dev.gpuCompletedFence()))||
  count>work/(10ull*s.maxVisits)||!(error>=s.distanceError&&error<=1e6f&&tolerance>=0&&tolerance<=1e6f))return false;
 HybridLightingBuffer b[]={s.triangles,s.nodes,rays,output};
 uint64_t required[]={uint64_t(s.triangleCount)*48,uint64_t(s.nodeCount)*48,uint64_t(count)*32,uint64_t(count)*32};
 for(unsigned i=0;i<4;++i){
  gfx::BufferInfo info{};
  if(!b[i].handle.valid()||b[i].bytes<required[i]||!dev.bufferInfo(b[i].handle,info)||info.logicalBytes<required[i])return false;
  for(unsigned j=0;j<i;++j)if(b[i].handle.id==b[j].handle.id)return false;
 }
 HybridAoSoftwareTraceParams u{{count,s.triangleCount,s.nodeCount,s.maxVisits},
  {s.origin[0],s.origin[1],s.origin[2],s.boundsPadding},{error,tolerance,s.barycentricGuard,s.parallelGuard},{s.rootIndex,0,0,0}};
 if(!dev.beginCompute(p))return false;
 struct End{gfx::Device& d;~End(){d.endCompute();}} end{dev};
 for(unsigned i=0;i<4;++i)dev.setComputeBuffer(i,b[i].handle);
 dev.setComputeUniforms(&u,sizeof u);return dev.dispatchChecked(count);
}
}
