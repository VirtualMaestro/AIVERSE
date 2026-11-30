#pragma once
#include "LumaWeaveHybridSdfBrickPool.h"
#include <array>
#include <vector>
namespace aiverse::render::hybrid {
struct alignas(16) SdfGpuPage {
 uint32_t slot=UINT32_MAX,generationLo{},generationHi{},flags{};
 float scale{},error{};uint32_t revisionLo{},revisionHi{};
};
static_assert(sizeof(SdfGpuPage)==32);
struct SdfClipLevel {SdfBrickKey origin{};uint32_t side{},offset{};};
class SdfClipmap {
 std::vector<SdfGpuPage> pages_;
 std::array<SdfClipLevel,16> levels_{};
 uint32_t count_{};
public:
 bool configure(const SdfGrid& grid,uint64_t world,uint64_t region,
 const double (&eye)[3],uint32_t side,uint64_t budget){
  if(!grid.valid()||side<2||side>64)return false;
  uint64_t volume=uint64_t(side)*side*side,total=volume*grid.levels;
  if(total>UINT32_MAX||total>budget/sizeof(SdfGpuPage))return false;
  std::array<SdfClipLevel,16> next{};
  for(uint32_t l=0;l<grid.levels;++l){
   auto k=sdfBrickAt(grid,world,region,eye,l);if(!k)return false;
   int64_t half=side/2;
   for(auto* c:{&k->x,&k->y,&k->z}){
    if(*c<INT64_MIN+half||*c>INT64_MAX-int64_t(side))return false;
    *c-=half;
   }
   next[l]={*k,side,uint32_t(volume*l)};
  }
  std::vector<SdfGpuPage> fresh(static_cast<size_t>(total));
  pages_.swap(fresh);levels_=next;count_=grid.levels;return true;
 }
 std::optional<uint32_t> index(const SdfBrickKey& key)const{
  if(key.level>=count_)return std::nullopt;
  const auto& l=levels_[key.level];const auto& o=l.origin;
  if(key.world!=o.world||key.region!=o.region)return std::nullopt;
  if(key.x<o.x||key.y<o.y||key.z<o.z)return std::nullopt;
  uint64_t x=uint64_t(key.x)-uint64_t(o.x),y=uint64_t(key.y)-uint64_t(o.y),z=uint64_t(key.z)-uint64_t(o.z);
  if(x>=l.side||y>=l.side||z>=l.side)return std::nullopt;
  return l.offset+uint32_t((z*l.side+y)*l.side+x);
 }
 bool publish(const SdfBrickKey& key,SdfBrickHandle handle,uint64_t revision,float scale,float error){
  auto i=index(key);
  if(!i||handle.slot==UINT32_MAX||!handle.generation||!revision||!(scale>0)||!std::isfinite(scale)||error<0||!std::isfinite(error))return false;
  pages_[*i]={handle.slot,uint32_t(handle.generation),uint32_t(handle.generation>>32),1,
   scale,error,uint32_t(revision),uint32_t(revision>>32)};return true;
 }
 bool invalidate(const SdfBrickKey& key){auto i=index(key);if(!i)return false;pages_[*i]={};return true;}
 const std::vector<SdfGpuPage>& pages()const{return pages_;}
 const SdfClipLevel* level(uint32_t i)const{return i<count_?&levels_[i]:nullptr;}
 uint64_t bytes()const{return uint64_t(pages_.size())*sizeof(SdfGpuPage);}
};
}
