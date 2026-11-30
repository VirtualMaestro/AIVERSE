#pragma once
#include "LumaWeaveHybridDepthPass.h"
#include "LumaWeaveHybridAtlasPack.h"
#include "LumaWeaveHybridFusedDispatch.h"
#include "LumaWeaveHybridResolve.h"
namespace aiverse::render::hybrid {
struct HybridPipelines {
 gfx::ComputeHandle depth{},pack{},trace{},resolve{};
 bool valid() const {return depth.valid()&&pack.valid()&&trace.valid()&&resolve.valid();}
};
class HybridViewRuntime {
 DepthResources depth_;
 CompactAtlas layout_{};
 ViewResourceKey key_{};
 gfx::TextureHandle atlas_{},hits_{},resolved_{};
 uint32_t w_{},h_{};
 uint64_t bytes_{};
 bool published_{};
public:
 HybridViewRuntime()=default;
 HybridViewRuntime(const HybridViewRuntime&)=delete;
 HybridViewRuntime& operator=(const HybridViewRuntime&)=delete;
 uint64_t bytes() const {return bytes_;}
 gfx::TextureHandle result() const {return published_?resolved_:gfx::TextureHandle{};}
 // Host owns device lifetime and must retire before changing view dimensions.
 bool ensure(gfx::Device& dev,const ViewResourceKey& key,uint32_t w,uint32_t h,
             uint32_t textureLimit,uint64_t budget){
  if(atlas_.valid())return key_==key&&w_==w&&h_==h&&bytes_<=budget;
  if(!w||!h||w>key.width||h>key.height||w>textureLimit||h>textureLimit)return false;
  auto layout=planCompactAtlas(key.width,key.height,textureLimit,budget);
  if(!layout)return false;
  uint64_t outputBytes=uint64_t(w)*h*24;
  if(outputBytes>budget-layout->bytes)return false;
  if(!depth_.allocate(dev,key,budget-layout->bytes-outputBytes))return false;
  auto make=[&](uint32_t x,uint32_t y,gfx::PixelFormat f,const char* label){
   gfx::TextureDesc d{};d.width=x;d.height=y;d.format=f;d.storage=true;
   d.filter=gfx::Filter::Nearest;d.label=label;return dev.createTexture(d);
  };
  atlas_=make(layout->width,layout->height,gfx::PixelFormat::RG32F,"Hybrid atlas");
  hits_=make(w,h,gfx::PixelFormat::RGBA32F,"Hybrid hits");
  resolved_=make(w,h,gfx::PixelFormat::RGBA16F,"Hybrid resolved");
  if(!atlas_.valid()||!hits_.valid()||!resolved_.valid()){
   releaseAfterCompletion(dev);return false;
  }
  key_=key;layout_=*layout;w_=w;h_=h;bytes_=depth_.bytes()+layout_.bytes+outputBytes;
  return true;
 }
 bool run(gfx::Device& dev,const HybridPipelines& p,gfx::TextureHandle depth,
          gfx::TextureHandle surface,gfx::TextureHandle scene,FusedUniforms u,uint32_t budget){
  published_=false;
  if(!p.valid()||!atlas_.valid()||!hits_.valid()||!resolved_.valid())return false;
  u.flags[3]=key_.reversedZ?1u:0u;
  if(!buildDepthPyramid(dev,p.depth,depth,key_,depth_))return false;
  if(!packDepthAtlas(dev,p.pack,depth_,atlas_,layout_))return false;
  if(!dispatchFused(dev,p.trace,atlas_,depth,surface,hits_,layout_,u,w_,h_,budget))return false;
  if(!dispatchResolve(dev,p.resolve,hits_,scene,resolved_,w_,h_,u.flags[0]))return false;
  published_=true;return true;
 }
 // Fence must cover final consumer submission, not just trace dispatch.
 bool retire(LumaWeaveTextureRetirement& q,uint64_t fence){
  if(!q.prepare(depth_.count()+3))return false;
  if(!depth_.retire(q,fence))return false;
  q.retire(atlas_,fence);q.retire(hits_,fence);q.retire(resolved_,fence);
  reset();return true;
 }
 // Only for unsubmitted allocations or host-proven GPU completion.
 void releaseAfterCompletion(gfx::Device& dev){
  depth_.releaseAfterCompletion(dev);
  for(auto* t:{&atlas_,&hits_,&resolved_})if(t->valid()){dev.destroyTexture(*t);*t={};}
  reset();
 }
private:
 void reset(){published_=false;bytes_=0;w_=h_=0;key_={};layout_={};}
};
}
