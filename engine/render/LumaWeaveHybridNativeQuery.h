#pragma once
#include "LumaWeaveHybridLightingDispatch.h"
namespace aiverse::render::hybrid {
struct alignas(16) HybridNativeHit {float distanceBary[4];uint32_t status[4];};
static_assert(sizeof(HybridNativeHit)==32);
// status: 0 unknown, 1 candidate hit, 2 candidate miss; instance, primitive.
inline constexpr char hybridNativeGLSL[]=R"S(#version 460
#extension GL_EXT_ray_query : require
layout(local_size_x=64) in;
struct Ray{vec4 originMax,directionEpsilon;};
struct Hit{vec4 distanceBary;uvec4 status;};
layout(std430,binding=12) readonly buffer A{Ray rays[];};
layout(std430,binding=13) writeonly buffer B{Hit hits[];};
layout(std140,binding=16) uniform Params{uvec4 counts;};
layout(binding=17) uniform accelerationStructureEXT scene;
void main(){
 uint i=gl_GlobalInvocationID.x;if(i>=counts.x)return;
 Ray r=rays[i];Hit h;h.distanceBary=vec4(0);h.status=uvec4(0);
 float l=length(r.directionEpsilon.xyz);
 if(l>0.999&&l<1.001&&r.directionEpsilon.w>=0&&r.originMax.w>r.directionEpsilon.w&&r.originMax.w<=1e6&&all(lessThanEqual(abs(r.originMax.xyz),vec3(1e6)))){
 rayQueryEXT q;rayQueryInitializeEXT(q,scene,gl_RayFlagsOpaqueEXT,counts.y,r.originMax.xyz,r.directionEpsilon.w,r.directionEpsilon.xyz,r.originMax.w);
 while(rayQueryProceedEXT(q)){}
 if(rayQueryGetIntersectionTypeEXT(q,true)==gl_RayQueryCommittedIntersectionTriangleEXT){
 h.distanceBary=vec4(rayQueryGetIntersectionTEXT(q,true),rayQueryGetIntersectionBarycentricsEXT(q,true),0);
 h.status=uvec4(1,uint(rayQueryGetIntersectionInstanceCustomIndexEXT(q,true)),uint(rayQueryGetIntersectionPrimitiveIndexEXT(q,true)),0);
 }else h.status.x=2;
 }hits[i]=h;
}
)S";
inline constexpr char hybridNativeMetal[]=R"S(#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace raytracing;
struct Ray{float4 originMax,directionEpsilon;};
struct Hit{float4 distanceBary;uint4 status;};
kernel void nativeQuery(const device Ray* rays [[buffer(0)]],device Hit* hits [[buffer(1)]],constant uint4& counts [[buffer(8)]],instance_acceleration_structure scene [[buffer(11)]],uint i [[thread_position_in_grid]]){
 if(i>=counts.x)return;
 Ray r=rays[i];Hit h;h.distanceBary=float4(0);h.status=uint4(0);
 float l=length(r.directionEpsilon.xyz);
 if(l>0.999&&l<1.001&&r.directionEpsilon.w>=0&&r.originMax.w>r.directionEpsilon.w&&r.originMax.w<=1e6&&all(abs(r.originMax.xyz)<=float3(1e6))){
 ray rr(r.originMax.xyz,r.directionEpsilon.xyz,r.directionEpsilon.w,r.originMax.w);
 intersection_params params;params.assume_geometry_type(geometry_type::triangle);
 intersection_query<triangle_data,instancing> q;q.reset(rr,scene,counts.y,params);
 while(q.next()){if(q.get_candidate_intersection_type()==intersection_type::triangle)q.commit_triangle_intersection();}
 if(q.get_committed_intersection_type()==intersection_type::triangle){
 h.distanceBary=float4(q.get_committed_distance(),q.get_committed_triangle_barycentric_coord(),0);
 h.status=uint4(1,q.get_committed_user_instance_id(),q.get_committed_primitive_id(),0);
 }else h.status.x=2;
 }hits[i]=h;
}
)S";
// Candidate geometry only. Force opaque semantics: never certify alpha-tested
// or transmissive hits. Miss requires independent TLAS coverage certification.
// Pipeline creation and resource layout binding follow in native adapter.
}
