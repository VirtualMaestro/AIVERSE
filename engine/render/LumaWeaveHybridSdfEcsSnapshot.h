#pragma once
#include "LumaWeaveHybridSdfGeometryRegistry.h"
#include <memory>
namespace aiverse::render::hybrid {
struct SdfEcsGeometrySnapshot {
 uint64_t world{},tick{};
 std::vector<SdfGeometryEntry> entries;
};
class SdfEcsSnapshotAdapter {
 uint64_t world_,tick_{};
 size_t capacity_;
 std::shared_ptr<const SdfEcsGeometrySnapshot> current_;
public:
 SdfEcsSnapshotAdapter(uint64_t world,size_t capacity):world_(world),capacity_(capacity){}
 // Full immutable snapshot from completed authoritative ECS tick.
 bool ingest(std::shared_ptr<const SdfEcsGeometrySnapshot> next,SdfGeometryChanges& changes){
  if(!next||next->world!=world_||!next->tick||next->tick<=tick_||next->entries.size()>capacity_)return false;
  for(size_t i=0;i<next->entries.size();++i){
   const auto& e=next->entries[i];
   if(e.bounds.world!=world_||!e.bounds.valid()||!e.generation||!e.meshRevision)return false;
   for(size_t j=0;j<i;++j)if(next->entries[j].entity==e.entity)return false;
  }
  auto find=[](const auto& entries,uint64_t id)->const SdfGeometryEntry*{
   for(const auto& e:entries)if(e.entity==id)return &e;return nullptr;
  };
  if(current_)for(const auto& e:current_->entries){
   auto n=find(next->entries,e.entity);
   if(n&&(n->generation<e.generation||(n->generation==e.generation&&n->meshRevision<e.meshRevision)))return false;
  }
  if(current_)for(const auto& e:current_->entries){
   auto n=find(next->entries,e.entity);
   if(!n||n->generation!=e.generation)
    if(!changes.record({e.entity,e.generation,SdfGeometryChangeKind::Despawn,e.bounds,std::nullopt}))return false;
  }
  for(const auto& e:next->entries){
   auto old=current_?find(current_->entries,e.entity):nullptr;
   if(!old||old->generation!=e.generation){
    if(!changes.record({e.entity,e.generation,SdfGeometryChangeKind::Spawn,std::nullopt,e.bounds}))return false;
   }else{
    const auto& a=old->bounds;const auto& b=e.bounds;
    if(old->meshRevision!=e.meshRevision||old->dynamic!=e.dynamic||a.region!=b.region||
     a.lo.x!=b.lo.x||a.lo.y!=b.lo.y||a.lo.z!=b.lo.z||a.hi.x!=b.hi.x||a.hi.y!=b.hi.y||a.hi.z!=b.hi.z)
     if(!changes.record({e.entity,e.generation,SdfGeometryChangeKind::Mesh,a,b}))return false;
   }
  }
  tick_=next->tick;current_=std::move(next);return true;
 }
 const SdfEcsGeometrySnapshot* current()const{return current_.get();}
};
}
