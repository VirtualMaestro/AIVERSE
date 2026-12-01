#pragma once
#include "LumaWeaveHybridAoGeometryRing.h"
#include "LumaWeaveHybridAoGpuBuild.h"

namespace aiverse::render::hybrid {
// Device-thread owner of GPU-built triangle/node buffers. Never overwrite an
// in-flight generation, including a failed build or a canceled PBR pass.
class HybridAoGpuGeometryOwner {
 struct Slot {
  HybridLightingBuffer triangles{},nodes{};
  uint64_t bytes{},fence{},serial{},source{},revision{};
  HybridAoGpuTreeLayout layout{};
  float origin[3]{};
  bool ready{},quarantined{};
 };
 std::array<Slot,3> slots_{};
 gfx::Device* device_{};
 gfx::ComputeHandle gather_{},levels_{};
 uint64_t serial_{};
 HybridAoPublicationStatus status_{HybridAoPublicationStatus::Idle};
 void release(Slot& s){
  if(device_){
   if(s.triangles.handle.valid())device_->destroyBuffer(s.triangles.handle);
   if(s.nodes.handle.valid())device_->destroyBuffer(s.nodes.handle);
  }
  s={};
 }
 bool ensure(gfx::Device& d){
  if(!gather_.valid())gather_=createHybridAoGpuBuild(d,true);
  if(!levels_.valid())levels_=createHybridAoGpuBuild(d,false);
  return gather_.valid()&&levels_.valid();
 }
 bool allocate(gfx::Device& d,Slot& s,const HybridAoGpuTreeLayout& tree){
  s.bytes=tree.bytes;s.layout=tree;
  gfx::BufferDesc b{};b.type=gfx::BufferType::Storage;b.usage=gfx::Usage::Immutable;
  b.size=size_t(uint64_t(tree.triangles)*48);b.label="Hybrid AO GPU triangles";
  s.triangles={d.createBuffer(b),b.size};
  if(!s.triangles.handle.valid())return false;
  b.size=size_t(uint64_t(tree.nodes)*48);b.label="Hybrid AO GPU BVH nodes";
  s.nodes={d.createBuffer(b),b.size};
  return s.nodes.handle.valid();
 }
public:
 HybridAoGpuGeometryOwner()=default;
 HybridAoGpuGeometryOwner(const HybridAoGpuGeometryOwner&)=delete;
 HybridAoGpuGeometryOwner& operator=(const HybridAoGpuGeometryOwner&)=delete;
 uint64_t bytes()const{uint64_t total=0;for(auto& s:slots_)total+=s.bytes;return total;}
 HybridAoPublicationStatus status()const{return status_;}
 void trimCompleted(uint64_t target,uint64_t completed){
  if(device_)completed=std::min(completed,device_->gpuCompletedFence());
  for(auto& s:slots_)if(bytes()>target&&s.bytes&&!s.quarantined&&s.fence<=completed)release(s);
 }
 std::optional<HybridAoSoftwareScene> publish(gfx::Device& d,const HybridAoGpuGeometrySnapshot& v,
   uint64_t token,uint64_t memoryBudget,uint64_t workBudget){
  status_=HybridAoPublicationStatus::InvalidSnapshot;
  auto cert=v.certificate;cert.uploadVersion=1;
  const auto backend=d.info().backend;
  const uint64_t fence=d.gpuSubmissionFence(),completed=d.gpuCompletedFence();
  if((device_&&device_!=&d)||!v.sourceId||v.submissionFence!=fence||
   !fence||fence<=completed||v.sources.empty()||v.sources.size()>4096||
   v.certificate.uploadVersion||!cert.valid()||cert.sceneToken!=token||
   !d.gpuHealthy()||!d.supportsCompute()||
   (backend!=gfx::Backend::Metal&&backend!=gfx::Backend::Vulkan))return std::nullopt;
  for(float x:v.origin)if(!std::isfinite(x)||std::abs(x)>1e6f)return std::nullopt;
  uint64_t count=0;
  for(const auto& src:v.sources){
   if(!src.valid(d,fence))return std::nullopt;
   count+=src.indexCount/3;
   // Conservative one-dimensional dispatch cap for portable Vulkan limits.
   if(count>4000000)return std::nullopt;
  }
  const auto tree=hybridAoGpuTreeLayout(uint32_t(count));
  if(!tree.valid()||tree.bytes>SIZE_MAX||tree.bytes>memoryBudget||
    tree.work+v.sources.size()>workBudget){
   status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;
  }
  device_=&d;
  Slot* chosen=nullptr;
  for(auto& s:slots_)if(s.ready&&!s.quarantined&&s.source==v.sourceId&&s.revision==cert.geometryRevision){
   if(s.layout.triangles!=tree.triangles||
    s.origin[0]!=v.origin[0]||s.origin[1]!=v.origin[1]||s.origin[2]!=v.origin[2])return std::nullopt;
   chosen=&s;break;
  }
  // The host guarantees identical immutable geometry for identical source/revision.
  // Cache reuse is allowed across views only under that explicit contract.
  for(auto& s:slots_)if(&s!=chosen&&bytes()>memoryBudget&&s.bytes&&!s.quarantined&&s.fence<=completed)release(s);
  if(!chosen){
   for(auto& s:slots_)if(!s.quarantined&&s.fence<=completed&&s.bytes&&
     s.triangles.handle.valid()&&s.nodes.handle.valid()&&s.layout.triangles==tree.triangles){chosen=&s;break;}
   if(!chosen)for(auto& s:slots_)if(!s.bytes&&!s.quarantined){chosen=&s;break;}
   if(!chosen)for(auto& s:slots_)if(!s.quarantined&&s.fence<=completed){release(s);chosen=&s;break;}
   if(!chosen){status_=HybridAoPublicationStatus::InFlight;return std::nullopt;}
   for(auto& s:slots_)if(&s!=chosen&&s.bytes&&!s.quarantined&&s.fence<=completed){
    const uint64_t other=bytes()-chosen->bytes;
    if(other>memoryBudget||tree.bytes>memoryBudget-other)release(s);
   }
   const uint64_t other=bytes()-chosen->bytes;
   if(other>memoryBudget||tree.bytes>memoryBudget-other){
    status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;
   }
   if(serial_==UINT64_MAX||!ensure(d)){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
   if(chosen->bytes&&(!chosen->triangles.handle.valid()||!chosen->nodes.handle.valid()||
       chosen->layout.triangles!=tree.triangles))release(*chosen);
   chosen->fence=fence;chosen->ready=false;
   bool ok=false;
   try{
    ok=chosen->bytes||allocate(d,*chosen,tree);
    // An input may never alias an output, even on a reused generation.
    if(ok)for(const auto& src:v.sources)if(src.vertices.handle.id==chosen->nodes.handle.id||
      src.indices.handle.id==chosen->nodes.handle.id||src.vertices.handle.id==chosen->triangles.handle.id||
      src.indices.handle.id==chosen->triangles.handle.id){ok=false;break;}
    uint32_t offset=0;
    if(ok)for(const auto& src:v.sources){
     if(!encodeHybridAoGpuGather(d,gather_,src,v.origin,chosen->triangles,offset,tree.triangles)){ok=false;break;}
     offset+=src.indexCount/3;
    }
    if(ok)ok=encodeHybridAoGpuLevels(d,levels_,chosen->triangles,chosen->nodes,tree);
   }catch(...){chosen->quarantined=true;}
   if(chosen->quarantined||!d.gpuHealthy()||d.gpuSubmissionFence()!=fence){
    chosen->quarantined=true;status_=HybridAoPublicationStatus::Quarantined;return std::nullopt;
   }
   if(!ok){status_=HybridAoPublicationStatus::UploadFailed;return std::nullopt;}
   chosen->source=v.sourceId;chosen->revision=cert.geometryRevision;chosen->serial=++serial_;
   std::copy_n(v.origin,3,chosen->origin);chosen->ready=true;
  }
  if(bytes()>memoryBudget){status_=HybridAoPublicationStatus::BudgetExceeded;return std::nullopt;}
  chosen->fence=std::max(chosen->fence,fence);
  HybridAoSoftwareScene s{};
  s.nodes=chosen->nodes;s.triangles=chosen->triangles;
  s.nodeCount=tree.nodes;s.triangleCount=tree.triangles;s.maxVisits=cert.maxVisits;
  s.sceneToken=token;s.revision=chosen->serial;s.submissionFence=fence;s.historySource=3;
  std::copy_n(v.origin,3,s.origin);
  s.boundsPadding=cert.boundsPadding;s.distanceError=cert.distanceError;
  s.barycentricGuard=cert.barycentricGuard;s.parallelGuard=cert.parallelGuard;
  s.snapshotCertified=cert.snapshotCertified;s.opaqueTwoSided=cert.opaqueTwoSided;
  s.completeCoverage=cert.completeCoverage;s.numericsCertified=cert.numericsCertified;
  if(!s.matchesView(token,fence))return std::nullopt;
  status_=HybridAoPublicationStatus::Ready;return s;
 }
 bool canShutdown(uint64_t completed)const{
  if(device_)completed=std::min(completed,device_->gpuCompletedFence());
  for(const auto& s:slots_)if(s.quarantined||s.fence>completed)return false;
  return true;
 }
 void shutdownAfterGpuIdle(){
  for(auto& s:slots_)release(s);
  if(device_){if(gather_.valid())device_->destroyCompute(gather_);if(levels_.valid())device_->destroyCompute(levels_);}
  gather_=levels_={};device_=nullptr;status_=HybridAoPublicationStatus::Idle;
 }
};
}
