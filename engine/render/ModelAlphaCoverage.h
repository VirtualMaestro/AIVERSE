#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace aiverse::render {
// Immutable CPU alpha retained from the actual successful texture upload.
// Shared with Image leases; independent of decoded RGBA / native mip storage.
// A single byte represents a constant base image, otherwise one byte/texel.
inline constexpr uint64_t kModelAlphaCoverageBudget=64ull*1024*1024;
inline constexpr uint32_t kModelAlphaMaxPixels=16u*1024u*1024u;
inline std::atomic<uint64_t> modelAlphaCoverageBytes{};
struct ModelAlphaCoverage {
 uint32_t width{},height{};
 bool nearest{},repeat{},hasMips{};
 uint8_t mipLo{},mipHi{255};
 std::vector<uint8_t> alpha;
 uint64_t charged{};
 ModelAlphaCoverage()=default;
 ModelAlphaCoverage(const ModelAlphaCoverage&)=delete;
 ModelAlphaCoverage& operator=(const ModelAlphaCoverage&)=delete;
 ~ModelAlphaCoverage(){modelAlphaCoverageBytes.fetch_sub(charged,std::memory_order_relaxed);}
 bool valid()const{
  return width&&height&&width<=4096&&height<=4096&&
   uint64_t(width)*height<=kModelAlphaMaxPixels&&
   (alpha.size()==1||alpha.size()==uint64_t(width)*height)&&mipLo<=mipHi;
 }
};
// Include explicit authored mip values, if any, in the envelope. Ordinary
// RHI-generated UNORM mips are convex filters of base alpha; the caller
// chooses whether to certify this representation for its backend.
inline void extendModelAlphaEnvelope(std::span<const uint8_t> rgba,uint8_t& lo,uint8_t& hi){
 for(size_t i=3;i<rgba.size();i+=4){lo=std::min(lo,rgba[i]);hi=std::max(hi,rgba[i]);}
}
inline std::shared_ptr<const ModelAlphaCoverage> retainModelAlphaCoverage(
 uint32_t width,uint32_t height,std::span<const uint8_t> rgba,bool nearest,bool repeat,
 bool hasMips,uint8_t extraLo=255,uint8_t extraHi=0) noexcept{
 const uint64_t pixels=uint64_t(width)*height;
 if(!width||!height||width>4096||height>4096||pixels>kModelAlphaMaxPixels||
    rgba.size()!=pixels*4)return {};
 uint8_t lo=255,hi=0;extendModelAlphaEnvelope(rgba,lo,hi);
 const size_t count=lo==hi?1:size_t(pixels);
 const uint64_t charge=count+sizeof(ModelAlphaCoverage);
 uint64_t used=modelAlphaCoverageBytes.load(std::memory_order_relaxed);
 do{if(used>kModelAlphaCoverageBudget||charge>kModelAlphaCoverageBudget-used)return {};}
 while(!modelAlphaCoverageBytes.compare_exchange_weak(used,used+charge,std::memory_order_relaxed));
 std::shared_ptr<ModelAlphaCoverage> p;
 try{
  p=std::make_shared<ModelAlphaCoverage>();p->charged=charge;
  p->width=width;p->height=height;p->nearest=nearest;p->repeat=repeat;p->hasMips=hasMips;
  p->mipLo=std::min(lo,extraLo);p->mipHi=std::max(hi,extraHi);
  p->alpha.resize(count);
  if(count==1)p->alpha[0]=lo;else for(size_t i=0;i<count;++i)p->alpha[i]=rgba[4*i+3];
  return p;
 }catch(...){
  if(!p)modelAlphaCoverageBytes.fetch_sub(charge,std::memory_order_relaxed);
  return {};
 }
}
}
