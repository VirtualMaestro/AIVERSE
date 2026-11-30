#pragma once
#include "../gfx/Gfx.h"
#include <string>
namespace aiverse::render::hybrid {
// Inputs must be disjoint lighting lobes in linear HDR.
// specularWeight is the existing material BRDF weight, environment is the
// already weighted environment contribution, direct is the selected light only.
inline constexpr char compositeBody[]=R"S(
 if(any(GE(p,u.xy)))return;
 vec4 base=LOAD(0,p);
 vec3 delta=vec3(0.0);
 if((u.z&1u)!=0u){
  vec4 r=LOW(2,p);
  vec3 weight=clamp(LOAD(5,p).rgb,vec3(0.0),vec3(1.0));
  delta+=r.rgb*weight-LOAD(6,p).rgb*clamp(r.a,0.0,1.0);
 }
 if((u.z&2u)!=0u){
  vec4 mat=LOAD(1,p);
  vec4 gi=LOW(3,p);
  // Cosine-weighted hemisphere sample estimates irradiance / pi.
  delta+=gi.rgb*clamp(mat.rgb,vec3(0.0),vec3(1.0))*(1.0-clamp(mat.a,0.0,1.0));
 }
 if((u.z&4u)!=0u){
  float visibility=clamp(LOW(4,p).r,0.0,1.0);
  delta-=LOAD(7,p).rgb*(1.0-visibility);
 }
 STORE(vec4(max(base.rgb+delta,vec3(0.0)),base.a));
)S";
inline std::string compositeGLSL(){
 return std::string(R"S(#version 450
layout(local_size_x=8,local_size_y=8) in;
layout(binding=0,rgba16f) writeonly uniform image2D dst;
layout(binding=4) uniform sampler2D t0;
layout(binding=5) uniform sampler2D t1;
layout(binding=6) uniform sampler2D t2;
layout(binding=7) uniform sampler2D t3;
layout(binding=8) uniform sampler2D t4;
layout(binding=9) uniform sampler2D t5;
layout(binding=10) uniform sampler2D t6;
layout(binding=11) uniform sampler2D t7;
layout(std140,binding=16) uniform Params{uvec4 u;};
#define GE(a,b) greaterThanEqual(a,b)
#define LOAD(k,p) texelFetch(t##k,ivec2(p),0)
#define LOW(k,p) texelFetch(t##k,min(ivec2((vec2(p)+0.5)*vec2(textureSize(t##k,0))/vec2(u.xy)),textureSize(t##k,0)-1),0)
#define STORE(v) imageStore(dst,ivec2(p),v)
void main(){uvec2 p=gl_GlobalInvocationID.xy;
)S")+compositeBody+"}";
}
inline std::string compositeMetal(){
 return std::string(R"S(#include <metal_stdlib>
using namespace metal;
#define vec3 float3
#define vec4 float4
#define GE(a,b) ((a)>=(b))
#define LOAD(k,p) t##k.read(p)
#define LOW(k,p) t##k.read(min(uint2((float2(p)+0.5f)*float2(t##k.get_width(),t##k.get_height())/float2(u.xy)),uint2(t##k.get_width()-1,t##k.get_height()-1)))
#define STORE(v) dst.write(v,p)
kernel void compositeMain(texture2d<float,access::write> dst [[texture(0)]],
 texture2d<float,access::read> t0 [[texture(4)]],
 texture2d<float,access::read> t1 [[texture(5)]],
 texture2d<float,access::read> t2 [[texture(6)]],
 texture2d<float,access::read> t3 [[texture(7)]],
 texture2d<float,access::read> t4 [[texture(8)]],
 texture2d<float,access::read> t5 [[texture(9)]],
 texture2d<float,access::read> t6 [[texture(10)]],
 texture2d<float,access::read> t7 [[texture(11)]],
 constant uint4& u [[buffer(8)]],uint2 p [[thread_position_in_grid]]){
)S")+compositeBody+"}";
}
inline gfx::ComputeHandle createCompositePipeline(gfx::Device& dev){
 if(!dev.supportsCompute()||!dev.gpuHealthy())return {};
 if(dev.info().backend!=gfx::Backend::Metal&&dev.info().backend!=gfx::Backend::Vulkan)return {};
 auto m=compositeMetal(),g=compositeGLSL();gfx::ComputeDesc d{};
 d.msl=m.c_str();d.glsl=g.c_str();d.label="Hybrid PBR composite";
 d.vulkanLayout=gfx::VulkanComputeLayout::TextureResources;
 return dev.createCompute(d);
}
// All eight bindings must be valid, including neutral placeholders for disabled
// modes. Host guarantees matching full-resolution lobe extents and disjointness.
inline bool dispatchComposite(gfx::Device& dev,gfx::ComputeHandle pipeline,
 const gfx::TextureHandle (&inputs)[8],gfx::TextureHandle output,
 uint32_t w,uint32_t h,uint32_t modes){
 if(!pipeline.valid()||!output.valid()||!w||!h||modes>7||
 !dev.supportsCompute()||!dev.gpuHealthy())return false;
 for(auto t:inputs)if(!t.valid()||t.id==output.id)return false;
 if(!dev.beginCompute(pipeline))return false;
 struct End{gfx::Device& d;~End(){d.endCompute();}} end{dev};
 if(!dev.bindComputeStorageTexture(0,output))return false;
 int base=dev.info().backend==gfx::Backend::Metal?4:0;
 for(int i=0;i<8;++i)dev.setComputeTexture(base+i,inputs[i]);
 uint32_t u[4]={w,h,modes,0};dev.setComputeUniforms(u,sizeof u);
 return dev.dispatchChecked(w,h);
}
}
