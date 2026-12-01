#pragma once
#include "LumaWeaveHybridAoRegionalArena.h"
#include "LumaWeaveHybridAoGeometryRing.h"
#include <limits>

namespace aiverse::render::hybrid {
struct HybridAoRegionalStats {
 uint32_t cachedChunks{},reusedChunks{},builtChunks{},evictedChunks{};
 uint32_t activeTriangles{},activeNodes{},topNodes{};
 bool topReused{};
 uint64_t logicalWork{},allocatedBytes{},occupiedTriangles{},occupiedNodes{};
};

// Device-thread persistent BLAS arena. A chunk version occupies disjoint
// triangle/node ranges; its last reader pins both ranges until completion.
// TLAS allocations share the node arena and obey the same fence rule.
// No compaction, CPU readback, storage copy or per-view geometry flattening.
class HybridAoRegionalOwner {
 static constexpr size_t kChunks=2048,kTopSlots=64;
 static constexpr size_t kNone=std::numeric_limits<size_t>::max();
 struct ChunkSlot {
  HybridAoArenaRange triangles{},nodes{};
  uint64_t world{},id{},revision{},fence{};
  float origin[3]{};
  bool ready{};
  bool used()const{return triangles.valid();}
 };
 struct TopSlot {
  HybridAoArenaRange nodes{};
  uint64_t fence{};
  bool used()const{return nodes.valid();}
 };
 struct Signature {
  uint64_t id{},revision{},spatialKey{};
  uint32_t root{};
  bool operator==(const Signature&)const=default;
 };
 struct Entry {
  const HybridAoGpuChunk* chunk{};
  HybridAoGpuTreeLayout tree{};
  size_t slot{kNone};
 };
 std::array<ChunkSlot,kChunks> chunks_{};
 std::array<TopSlot,kTopSlots> tops_{};
 HybridAoArenaRanges<> triangleRanges_,nodeRanges_;
 HybridLightingBuffer triangles_{},nodes_{};
 gfx::Device* device_{};
 gfx::ComputeHandle gather_{},levels_{},top_{};
 uint64_t bytes_{},lastFence_{},serial_{},lastWorld_{},lastRevision_{};
 uint32_t lastRoot_{};
 size_t lastTop_{kNone};
 float lastOrigin_[3]{},lastNumerics_[4]{};
 std::vector<Signature> lastSignature_;
 bool ready_{},quarantined_{};
 HybridAoPublicationStatus status_{HybridAoPublicationStatus::Idle};
 HybridAoRegionalStats stats_{};

 static bool sameOrigin(const float (&a)[3],const float (&b)[3]){
  return a[0]==b[0]&&a[1]==b[1]&&a[2]==b[2];
 }
 bool healthy(gfx::Device& d,uint64_t fence){
  if(!d.gpuHealthy()||d.gpuSubmissionFence()!=fence){
   quarantined_=true;status_=HybridAoPublicationStatus::Quarantined;return false;
  }
  return true;
 }
 bool ensurePipelines(gfx::Device& d,bool needsTop){
  if(!gather_.valid())gather_=createHybridAoGpuBuild(d,true);
  if(!levels_.valid())levels_=createHybridAoGpuBuild(d,false);
  if(needsTop&&!top_.valid())top_=createHybridAoGpuTop(d);
  return gather_.valid()&&levels_.valid()&&(!needsTop||top_.valid());
 }
 void resetStorage(){
  if(device_){
   if(triangles_.handle.valid())device_->destroyBuffer(triangles_.handle);
   if(nodes_.handle.valid())device_->destroyBuffer(nodes_.handle);
  }
  triangles_=nodes_={};bytes_=lastFence_=0;ready_=false;
  for(auto& c:chunks_)c={};
  for(auto& t:tops_)t={};
  triangleRanges_.reset(0);nodeRanges_.reset(0);
  lastSignature_.clear();lastWorld_=lastRevision_=0;lastTop_=kNone;lastRoot_=0;
 }
 bool allocateStorage(gfx::Device& d,uint32_t tc,uint32_t nc,uint64_t fence){
  bytes_=(uint64_t(tc)+nc)*48;lastFence_=fence;
  triangleRanges_.reset(tc);nodeRanges_.reset(nc);
  gfx::BufferDesc b{};b.type=gfx::BufferType::Storage;b.usage=gfx::Usage::Immutable;
  b.size=size_t(uint64_t(tc)*48);b.label="Hybrid AO regional triangle arena";
  triangles_={d.createBuffer(b),b.size};
  if(!triangles_.handle.valid())return false;
  b.size=size_t(uint64_t(nc)*48);b.label="Hybrid AO regional node arena";
  nodes_={d.createBuffer(b),b.size};
  ready_=nodes_.handle.valid()&&nodes_.handle.id!=triangles_.handle.id;
  return ready_;
 }
 bool releaseChunk(size_t i,uint64_t completed){
  auto& s=chunks_[i];
  if(!s.used()||s.fence>completed)return false;
  if(!triangleRanges_.release(s.triangles)||!nodeRanges_.release(s.nodes)){
   quarantined_=true;status_=HybridAoPublicationStatus::Quarantined;return false;
  }
  s={};++stats_.evictedChunks;return true;
 }
 bool releaseTop(size_t i,uint64_t completed){
  auto& s=tops_[i];
  if(!s.used()||s.fence>completed)return false;
  if(!nodeRanges_.release(s.nodes)){
   quarantined_=true;status_=HybridAoPublicationStatus::Quarantined;return false;
  }
  s={};if(lastTop_==i)lastTop_=kNone;return true;
 }
 bool evictOne(uint64_t completed){
  size_t best=kNone;
  for(size_t i=0;i<chunks_.size();++i){
   const auto& s=chunks_[i];
   if(!s.used()||s.fence>completed)continue;
   if(best==kNone||(!s.ready&&chunks_[best].ready)||
     (s.ready==chunks_[best].ready&&s.fence<chunks_[best].fence))best=i;
  }
  return best!=kNone&&releaseChunk(best,completed);
 }
 // Reserve both ranges atomically from the point of view of the cache.
 // Failed/partial GPU writes leave the newly reserved version pinned.
 size_t reserveChunk(const Entry& e,uint64_t completed,uint64_t fence){
  for(size_t attempt=0;attempt<=chunks_.size();++attempt){
   size_t slot=kNone;
   for(size_t i=0;i<chunks_.size();++i)if(!chunks_[i].used()){slot=i;break;}
   if(slot!=kNone){
    auto tr=triangleRanges_.allocate(e.tree.triangles);
    if(tr){
     auto nr=nodeRanges_.allocate(e.tree.nodes);
     if(nr){
      auto& s=chunks_[slot];s.triangles=*tr;s.nodes=*nr;s.fence=fence;
      lastFence_=std::max(lastFence_,fence);return slot;
     }
     if(!triangleRanges_.release(*tr)){
      quarantined_=true;status_=HybridAoPublicationStatus::Quarantined;return kNone;
     }
    }
   }
   if(!evictOne(completed))break;
  }
  return kNone;
 }
 size_t reserveTop(uint32_t count,uint64_t completed,uint64_t fence){
  if(!count)return kNone;
  size_t slot=kNone;
  for(size_t i=0;i<tops_.size();++i)if(!tops_[i].used()){slot=i;break;}
  if(slot==kNone)return kNone;
  for(size_t attempt=0;attempt<=chunks_.size();++attempt){
   auto r=nodeRanges_.allocate(count);
   if(r){
    tops_[slot]={*r,fence};lastFence_=std::max(lastFence_,fence);return slot;
   }
   if(!evictOne(completed))break;
  }
  return kNone;
 }
 bool buildChunk(gfx::Device& d,const Entry& e,const HybridAoGpuGeometrySnapshot& v,
                 ChunkSlot& s,uint64_t fence){
  s.world=v.sourceId;s.id=e.chunk->id;s.revision=e.chunk->geometryRevision;
  std::copy_n(v.origin,3,s.origin);
  uint32_t offset=s.triangles.first;
  for(const auto& src:e.chunk->sources){
   if(!encodeHybridAoGpuGather(d,gather_,src,v.origin,triangles_,offset,triangleRanges_.capacity()))return false;
   offset+=src.indexCount/3;
  }
  if(offset!=s.triangles.end()||
    !encodeHybridAoGpuLevels(d,levels_,triangles_,nodes_,e.tree,s.triangles.first,s.nodes.first))return false;
  if(!healthy(d,fence))return false;
  s.ready=true;return true;
 }
 bool sameTop(const HybridAoGpuGeometrySnapshot& v,const std::vector<Signature>& sig)const{
  const auto& c=v.certificate;
  return lastWorld_==v.sourceId&&lastRevision_==c.geometryRevision&&sameOrigin(lastOrigin_,v.origin)&&
   lastNumerics_[0]==c.boundsPadding&&lastNumerics_[1]==c.distanceError&&
   lastNumerics_[2]==c.barycentricGuard&&lastNumerics_[3]==c.parallelGuard&&
   lastSignature_==sig&&lastRoot_<nodeRanges_.capacity()&&
   (sig.size()==1||(lastTop_!=kNone&&tops_[lastTop_].used()));
 }
public:
 HybridAoRegionalOwner()=default;
 HybridAoRegionalOwner(const HybridAoRegionalOwner&)=delete;
 HybridAoRegionalOwner& operator=(const HybridAoRegionalOwner&)=delete;
 uint64_t bytes()const{return bytes_;}
 HybridAoPublicationStatus status()const{return status_;}
 HybridAoRegionalStats stats()const{
  auto s=stats_;s.allocatedBytes=bytes_;
  s.occupiedTriangles=triangleRanges_.capacity()-triangleRanges_.available();
  s.occupiedNodes=nodeRanges_.capacity()-nodeRanges_.available();
  s.cachedChunks=0;for(auto& c:chunks_)if(c.ready)++s.cachedChunks;
  return s;
 }
 bool canShutdown(uint64_t completed)const{
  if(device_)completed=std::min(completed,device_->gpuCompletedFence());
  return !quarantined_&&lastFence_<=completed;
 }
 // Arena capacity is fixed while any version is live. Under mode switches
 // reclaim the entire completed arena; in-flight bytes remain charged.
 void trimCompleted(uint64_t target,uint64_t completed){
  if(bytes_>target&&canShutdown(completed))resetStorage();
 }
 std::optional<HybridAoSoftwareScene> publish(gfx::Device& d,const HybridAoGpuGeometrySnapshot& v,
                       uint64_t token,uint64_t memoryBudget,uint64_t workBudget){
  stats_={};status_=HybridAoPublicationStatus::InvalidSnapshot;
  if(quarantined_){status_=HybridAoPublicationStatus::Quarantined;return std::nullopt;}
  auto cert=v.certificate;cert.uploadVersion=1;
  const uint64_t fence=d.gpuSubmissionFence(),completed=d.gpuCompletedFence();
  const auto backend=d.info().backend;
  if((device_&&device_!=&d)||!v.sourceId||v.submissionFence!=fence||!fence||fence<=completed||
     !v.sources.empty()||v.chunks.empty()||v.chunks.size()>1024||
     v.ordering!=HybridAoGpuOrdering::SourceOrder||
     !v.arenaTriangles||!v.arenaNodes||v.arenaTriangles>4000000||v.arenaNodes>4000000||
     v.certificate.uploadVersion||!cert.valid()||cert.sceneToken!=token||
     !d.gpuHealthy()||!d.supportsCompute()||
     (backend!=gfx::Backend::Metal&&backend!=gfx::Backend::Vulkan))return std::nullopt;
  for(float x:v.origin)if(!std::isfinite(x)||std::abs(x)>1e6f)return std::nullopt;
  const uint64_t need=(uint64_t(v.arenaTriangles)+v.arenaNodes)*48;
  if(need>SIZE_MAX||need>memoryBudget){status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;}
  const bool compatible=ready_&&triangleRanges_.capacity()==v.arenaTriangles&&nodeRanges_.capacity()==v.arenaNodes;
  if(!compatible&&bytes_&&!canShutdown(completed)){
   status_=HybridAoPublicationStatus::InFlight;return std::nullopt;
  }
  try{
   std::vector<Entry> entries;entries.reserve(v.chunks.size());
   std::vector<Signature> sig;sig.reserve(v.chunks.size());
   std::vector<uint32_t> roots;roots.reserve(v.chunks.size());
   uint64_t activeTriangles=0,activeNodes=v.chunks.size()-1,sourceCount=0,work=0;
   bool allCached=compatible;
   // Validate all current region entries before pinning or encoding any work.
   for(const auto& c:v.chunks){
    if(!c.id||!c.geometryRevision||!c.triangleCount||c.triangleCount>v.arenaTriangles||
       c.sources.size()>4096)return std::nullopt;
    auto tree=hybridAoGpuTreeLayout(c.triangleCount);
    if(!tree.valid())return std::nullopt;
    activeTriangles+=tree.triangles;activeNodes+=tree.nodes;sourceCount+=c.sources.size();
    if(activeTriangles>v.arenaTriangles||activeNodes>v.arenaNodes||sourceCount>4096){
     status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;
    }
    uint64_t sourceTriangles=0;
    for(const auto& src:c.sources){
     if(!src.valid(d,fence)||
       src.vertices.handle.id==triangles_.handle.id||src.indices.handle.id==triangles_.handle.id||
       src.vertices.handle.id==nodes_.handle.id||src.indices.handle.id==nodes_.handle.id)return std::nullopt;
     sourceTriangles+=src.indexCount/3;
    }
    if(!c.sources.empty()&&sourceTriangles!=c.triangleCount)return std::nullopt;
    Entry e{&c,tree,kNone};
    if(compatible)for(size_t i=0;i<chunks_.size();++i){
     const auto& s=chunks_[i];
     if(!s.ready||s.world!=v.sourceId||s.id!=c.id)continue;
     if(s.revision>c.geometryRevision)return std::nullopt;
     if(s.revision!=c.geometryRevision)continue;
     if(s.triangles.count!=c.triangleCount||s.nodes.count!=tree.nodes)return std::nullopt;
     if(sameOrigin(s.origin,v.origin))e.slot=i;
    }
    if(e.slot==kNone){
     if(c.sources.empty())return std::nullopt; // cache miss is NOT stale fallback
     allCached=false;work+=tree.work+c.sources.size();
    }
    entries.push_back(e);
   }
   std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.chunk->id<b.chunk->id;});
   for(size_t i=1;i<entries.size();++i)if(entries[i-1].chunk->id==entries[i].chunk->id)return std::nullopt;
   std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){
    return a.chunk->spatialKey==b.chunk->spatialKey?a.chunk->id<b.chunk->id:a.chunk->spatialKey<b.chunk->spatialKey;
   });
   if(allCached)for(const auto& e:entries)
    sig.push_back({e.chunk->id,e.chunk->geometryRevision,e.chunk->spatialKey,chunks_[e.slot].nodes.first});
   const bool reuseTop=allCached&&sameTop(v,sig);
   if(!reuseTop)work+=2ull*(entries.size()-1);
   if(work>workBudget||(!reuseTop&&serial_==UINT64_MAX)){
    status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;
   }
   stats_.activeTriangles=uint32_t(activeTriangles);stats_.activeNodes=uint32_t(activeNodes);
   stats_.topNodes=uint32_t(entries.size()-1);stats_.logicalWork=work;
   device_=&d;
   if(!reuseTop&&!ensurePipelines(d,entries.size()>1)){
    status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;
   }
   if(!compatible){
    resetStorage();
    const bool allocated=allocateStorage(d,v.arenaTriangles,v.arenaNodes,fence);
    if(!healthy(d,fence))return std::nullopt;
    if(!allocated){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
   }
   // Pin EVERY matching chunk before any eviction/allocation, including
   // partial publication and failed AO composition.
   for(const auto& e:entries)if(e.slot!=kNone){
    chunks_[e.slot].fence=std::max(chunks_[e.slot].fence,fence);++stats_.reusedChunks;
   }
   lastFence_=std::max(lastFence_,fence);
   if(reuseTop){
    if(lastTop_!=kNone)tops_[lastTop_].fence=std::max(tops_[lastTop_].fence,fence);
    stats_.topReused=true;
   }else{
    for(size_t i=0;i<tops_.size();++i)if(tops_[i].used()&&tops_[i].fence<=completed)
     if(!releaseTop(i,completed))return std::nullopt;
    // Prefer retiring completed obsolete versions of the same dirty chunk.
    for(auto& e:entries)if(e.slot==kNone){
     for(size_t i=0;i<chunks_.size();++i){
      auto& s=chunks_[i];
      if(s.used()&&s.world==v.sourceId&&s.id==e.chunk->id&&s.fence<=completed)
       if(!releaseChunk(i,completed))return std::nullopt;
     }
     e.slot=reserveChunk(e,completed,fence);
     if(e.slot==kNone){
      if(!quarantined_)status_=HybridAoPublicationStatus::InFlight;return std::nullopt;
     }
     const bool built=buildChunk(d,e,v,chunks_[e.slot],fence);
     if(!healthy(d,fence))return std::nullopt;
     if(!built){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
     ++stats_.builtChunks;
    }
    sig.clear();
    for(const auto& e:entries){
     const uint32_t root=chunks_[e.slot].nodes.first;
     roots.push_back(root);sig.push_back({e.chunk->id,e.chunk->geometryRevision,e.chunk->spatialKey,root});
    }
    size_t topSlot=kNone;HybridAoArenaRange topRange{};
    if(entries.size()>1){
     topSlot=reserveTop(uint32_t(entries.size()-1),completed,fence);
     if(topSlot==kNone){
      if(!quarantined_)status_=HybridAoPublicationStatus::InFlight;return std::nullopt;
     }
     topRange=tops_[topSlot].nodes;
    }
    auto plan=hybridAoGpuTopPlan(roots,topRange,nodeRanges_.capacity());
    if(!plan){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
    if(entries.size()>1){
     const bool encoded=encodeHybridAoGpuTop(d,top_,nodes_,nodeRanges_.capacity(),*plan);
     if(!healthy(d,fence))return std::nullopt;
     if(!encoded){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
    }
    lastTop_=topSlot;lastRoot_=plan->root;lastWorld_=v.sourceId;lastRevision_=cert.geometryRevision;
    std::copy_n(v.origin,3,lastOrigin_);
    lastNumerics_[0]=cert.boundsPadding;lastNumerics_[1]=cert.distanceError;
    lastNumerics_[2]=cert.barycentricGuard;lastNumerics_[3]=cert.parallelGuard;
    lastSignature_=std::move(sig);++serial_;
   }
   if(!healthy(d,fence))return std::nullopt;
   HybridAoSoftwareScene s{};
   s.nodes=nodes_;s.triangles=triangles_;
   // Counts are arena extents, not active counts. Only allocated, pinned
   // roots are reachable from the published topology.
   s.nodeCount=nodeRanges_.capacity();s.triangleCount=triangleRanges_.capacity();s.rootIndex=lastRoot_;
   s.maxVisits=cert.maxVisits;s.sceneToken=token;s.revision=serial_;s.submissionFence=fence;s.historySource=4;
   std::copy_n(v.origin,3,s.origin);
   s.boundsPadding=cert.boundsPadding;s.distanceError=cert.distanceError;
   s.barycentricGuard=cert.barycentricGuard;s.parallelGuard=cert.parallelGuard;
   s.snapshotCertified=cert.snapshotCertified;s.opaqueTwoSided=cert.opaqueTwoSided;
   s.completeCoverage=cert.completeCoverage;s.numericsCertified=cert.numericsCertified;
   if(!s.matchesView(token,fence))return std::nullopt;
   status_=HybridAoPublicationStatus::Ready;return s;
  }catch(...){
   // Allocation/encoding exceptions after mutation may leave an uncertain
   // arena state. Never publish or reclaim it until explicit GPU-idle drain.
   if(device_){quarantined_=true;status_=HybridAoPublicationStatus::Quarantined;}
   return std::nullopt;
  }
 }
 void shutdownAfterGpuIdle(){
  resetStorage();
  if(device_)for(auto p:{gather_,levels_,top_})if(p.valid())device_->destroyCompute(p);
  gather_=levels_=top_={};device_=nullptr;quarantined_=false;
  status_=HybridAoPublicationStatus::Idle;stats_={};
 }
};
}
