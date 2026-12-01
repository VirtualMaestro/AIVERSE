#pragma once
#include "Model.h"
#include "LumaWeaveHybridAoAlphaAbi.h"
#include <map>
#include <optional>

namespace aiverse::render::hybrid {
enum class HybridAoResourceAlphaMode:uint8_t { AllMipsEnvelope,BaseLevel };
struct HybridAoResourceAlphaPolicy {
 bool enabled{};
 // BaseLevel is an explicitly certified ray-coverage representation, NOT
 // a claim of equality with raster's derivative-selected mip.
 HybridAoResourceAlphaMode mode{HybridAoResourceAlphaMode::AllMipsEnvelope};
 uint32_t maxTexels{2u*1024u*1024u},maxPages{4096};
 uint64_t epoch{1}; // change to reset an exhausted registry at a safe boundary
 float uvError{1e-6f},alphaError{1e-5f};
 bool operator==(const HybridAoResourceAlphaPolicy&)const=default;
 bool valid()const{
  return !enabled||(epoch&&maxTexels&&maxTexels<=kHybridAoAlphaMaxTexels&&maxPages&&maxPages<=4096&&
   (mode==HybridAoResourceAlphaMode::AllMipsEnvelope||mode==HybridAoResourceAlphaMode::BaseLevel)&&
   uvError>=0&&uvError<=.25f&&alphaError>=0&&alphaError<=1);
 }
};
// Owner-thread append-only registry. Weak source keys do not pin unloaded
// model texture leases. Offsets are never recycled within one epoch.
// Failed captures discard their draft; unchanged views reuse the exact atlas.
class HybridAoAutoAlphaAtlas {
 using Key=std::weak_ptr<const ModelAlphaCoverage>;
 using Pages=std::map<Key,HybridAoAlphaPage,std::owner_less<Key>>;
 Pages pages_,pending_;
 std::shared_ptr<const HybridAoAlphaAtlas> current_;
 std::shared_ptr<HybridAoAlphaAtlas> draft_;
 HybridAoResourceAlphaPolicy policy_{};
 uint64_t domain_{},serial_{};
 bool active_{};
 HybridAoAlphaPage white()const{
  return {0,1,1,kHybridAoAlphaNearest,policy_.uvError,policy_.alphaError,true};
 }
public:
 void cancel()noexcept{draft_.reset();pending_.clear();active_=false;}
 void reset()noexcept{cancel();current_.reset();pages_.clear();domain_=0;}
 bool begin(uint64_t domain,const HybridAoResourceAlphaPolicy& policy){
  cancel();
  if(!domain||!policy.enabled||!policy.valid())return false;
  if(domain!=domain_||!(policy==policy_)){reset();domain_=domain;policy_=policy;}
  if(!current_){
   if(serial_==UINT64_MAX)return false;
   auto a=std::make_shared<HybridAoAlphaAtlas>();a->revision=++serial_;
   a->certified=true;a->appendOnly=true;a->texels={65535u};current_=std::move(a);
  }
  active_=true;return true;
 }
 uint32_t texelCount()const{
  return draft_?uint32_t(draft_->texels.size()):current_?uint32_t(current_->texels.size()):0;
 }
 uint32_t pageCount()const{return uint32_t(pages_.size()+pending_.size());}
 std::optional<HybridAoAlphaPage> resolve(gfx::Device& d,const Model& model,const Material& material){
  if(!active_)return std::nullopt;
  if(material.baseTex==-1)return white();
  const auto* img=resolveMaterialImage(model,material,&Material::baseTex);
  if(!img||runtimeGraphImage(*img)||img->gpuCompressed||img->importedLinearRadiance||
     !img->tex.valid()||!img->rayAlphaCoverage)return std::nullopt;
  const bool vt=img->virtualFallbackMaxDimension>0;
  if(vt&&(!img->virtualFallbackPreserveAlpha||!img->virtualAlphaMask.valid()))return std::nullopt;
  const auto texture=vt?img->virtualAlphaMask:img->tex;
  const auto& src=img->rayAlphaCoverage;
  gfx::TextureInfo info{};
  if(texture!=img->rayAlphaTexture||!src->valid()||src->width!=uint32_t(img->width)||
     src->height!=uint32_t(img->height)||src->nearest!=img->nearest||src->repeat!=img->repeat||
     !d.textureInfo(texture,info)||info.width!=img->width||info.height!=img->height||
     info.format!=(vt?gfx::PixelFormat::R8:gfx::PixelFormat::RGBA8))return std::nullopt;
  return resolveCoverage(src);
 }
 // Also useful to non-model resource adapters with a certified immutable
 // coverage lease. Caller of this lower-level method owns texture validation.
 std::optional<HybridAoAlphaPage> resolveCoverage(const std::shared_ptr<const ModelAlphaCoverage>& src){
  if(!active_||!src||!src->valid())return std::nullopt;
  Key key(src);
  if(auto it=pages_.find(key);it!=pages_.end())return it->second;
  if(auto it=pending_.find(key);it!=pending_.end())return it->second;
  if(pageCount()>=policy_.maxPages)return std::nullopt;
  const bool envelope=src->hasMips&&policy_.mode==HybridAoResourceAlphaMode::AllMipsEnvelope;
  const bool constant=envelope||src->alpha.size()==1;
  const uint32_t count=constant?1:uint32_t(src->alpha.size());
  if(texelCount()>policy_.maxTexels||count>policy_.maxTexels-texelCount()||serial_==UINT64_MAX)return std::nullopt;
  if(!draft_)draft_=std::make_shared<HybridAoAlphaAtlas>(*current_);
  HybridAoAlphaPage page{uint32_t(draft_->texels.size()),constant?1u:src->width,constant?1u:src->height,
   (src->nearest||constant?kHybridAoAlphaNearest:0u)|(src->repeat?kHybridAoAlphaRepeatU|kHybridAoAlphaRepeatV:0u),
   policy_.uvError,policy_.alphaError,true};
  // Reserve both allocations before mutating the draft; map insertion can
  // throw but cannot leave a published atlas with untracked texel offsets.
  draft_->texels.reserve(draft_->texels.size()+count);
  auto [it,inserted]=pending_.emplace(key,page);
  if(!inserted)return it->second;
  if(envelope)draft_->texels.push_back(uint32_t(src->mipLo)|(uint32_t(src->mipHi)<<8));
  else for(uint8_t a:src->alpha)draft_->texels.push_back(uint32_t(a)*257u);
  return page;
 }
 std::shared_ptr<const HybridAoAlphaAtlas> seal(){
  if(!active_)return {};
  if(draft_){
   draft_->revision=++serial_;
   pages_.merge(pending_);current_=std::move(draft_);
  }
  active_=false;return current_;
 }
};
}
