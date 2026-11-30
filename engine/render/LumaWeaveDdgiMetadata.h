#pragma once
#include "LumaWeaveDdgiVolume.h"
#include "LumaWeaveDdgiHistoryResources.h"
#include <cstring>
namespace aiverse::render::hybrid {
class DdgiMetadata {
 gfx::Device* device_{};
 gfx::BufferHandle buffer_{};
 std::vector<DdgiProbe> shadow_;
 uint64_t grid_{},volume_{},geometry_{},offset_{},fence_{};
 bool valid_{},unknown_{};
 void mark(){auto f=device_->gpuSubmissionFence();unknown_|=!f;fence_=std::max(fence_,f);}
public:
 DdgiMetadata()=default;
 DdgiMetadata(const DdgiMetadata&)=delete;
 DdgiMetadata& operator=(const DdgiMetadata&)=delete;
 bool initialize(gfx::Device& d,const DdgiVolume& v,uint64_t budget){
  if(device_||!v.size()||v.size()>budget/sizeof(DdgiProbe)||!d.gpuHealthy())return false;
  shadow_.resize(v.size());
  gfx::BufferDesc desc{};desc.type=gfx::BufferType::Storage;desc.usage=gfx::Usage::Dynamic;
  desc.size=v.size()*sizeof(DdgiProbe);desc.label="DDGI probe metadata";
  buffer_=d.createBuffer(desc);if(!buffer_.valid()){shadow_.clear();return false;}
  device_=&d;grid_=v.desc().grid;volume_=v.desc().volume;return true;
 }
 bool sync(const DdgiVolume& v,DdgiHistoryResources& history,uint64_t maxBytes){
  if(!device_||!device_->gpuHealthy()||v.desc().grid!=grid_||v.desc().volume!=volume_||
     v.size()!=shadow_.size()||!v.revision())return false;
  bool reset=!valid_||geometry_!=v.revision()||offset_!=v.offsetRevision();
  if(reset)history.invalidate();
  // Avoid overwriting metadata referenced by outstanding submissions.
  if(unknown_||(fence_&&device_->gpuCompletedFence()<fence_))return false;
  size_t first=v.size(),last=0;
  for(size_t i=0;i<v.size();++i)if(!valid_||std::memcmp(&shadow_[i],v.metadata()+i,sizeof(DdgiProbe))!=0){
   first=std::min(first,i);last=i+1;
  }
  if(first<last){
   size_t bytes=(last-first)*sizeof(DdgiProbe);
   if(bytes>maxBytes)return false;
   mark();
   if(!device_->updateStorageBufferChecked(buffer_,v.metadata()+first,bytes,first*sizeof(DdgiProbe))){valid_=false;return false;}
   std::copy(v.metadata()+first,v.metadata()+last,shadow_.begin()+first);
  }
  geometry_=v.revision();offset_=v.offsetRevision();valid_=true;return true;
 }
 gfx::BufferHandle acquire(const DdgiVolume& v){
  if(!device_||!valid_||v.desc().grid!=grid_||v.desc().volume!=volume_||v.size()!=shadow_.size()||
     geometry_!=v.revision()||offset_!=v.offsetRevision())return {};
  mark();return buffer_;
 }
 void shutdownAfterGpuIdle(){
  if(!device_)return;
  device_->destroyBuffer(buffer_);buffer_={};device_=nullptr;shadow_.clear();
  valid_=false;unknown_=false;fence_=0;
 }
 bool shutdown(){
  if(!device_)return true;
  if(unknown_||(fence_&&device_->gpuCompletedFence()<fence_))return false;
  shutdownAfterGpuIdle();return true;
 }
};
}
