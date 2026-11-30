#pragma once
#include "LumaWeaveHybridSdfBvhCompose.h"
#include "LumaWeaveHybridSdfGpuDispatch.h"
#include <cstring>
#include <type_traits>
namespace aiverse::render::hybrid {
class SdfBvhUpload {
 gfx::Device* dev_{};
 gfx::BufferHandle nodes_{},triangles_{};
 SdfGpuBvhPacket mirror_;
 uint64_t fence_{};
 bool pending_{},used_{},valid_{};
public:
 SdfBvhUpload()=default;
 SdfBvhUpload(const SdfBvhUpload&)=delete;
 SdfBvhUpload& operator=(const SdfBvhUpload&)=delete;
 bool upload(gfx::Device& dev,const SdfGpuBvhPacket& p,uint64_t budget,uint64_t completed){
  if((dev_&&dev_!=&dev)||pending_||(used_&&(!fence_||fence_>completed))||
   !dev.gpuHealthy()||!dev.supportsCompute()||p.nodes.empty()||p.triangles.empty())return false;
  uint64_t nb=uint64_t(p.nodes.size())*sizeof(SdfGpuNode),tb=uint64_t(p.triangles.size())*sizeof(SdfGpuTriangle);
  if(nb>budget||tb>budget-nb||nb>SIZE_MAX||tb>SIZE_MAX)return false;
  if(!dev_){
   dev_=&dev;pending_=true;
   gfx::BufferDesc d{};d.type=gfx::BufferType::Storage;d.usage=gfx::Usage::Dynamic;
   d.size=size_t(nb);d.data=p.nodes.data();d.label="SDF BVH nodes";nodes_=dev.createBuffer(d);
   d.size=size_t(tb);d.data=p.triangles.data();d.label="SDF BVH triangles";triangles_=dev.createBuffer(d);
   valid_=nodes_.valid()&&triangles_.valid();
   if(valid_)mirror_=p;return valid_;
  }
  if(!valid_||p.nodes.size()!=mirror_.nodes.size()||p.triangles.size()!=mirror_.triangles.size())return false;
  pending_=true;
  auto update=[&](auto& old,const auto& next,gfx::BufferHandle h){
   using T=typename std::decay_t<decltype(old)>::value_type;
   size_t i=0;
   while(i<old.size()){
    if(std::memcmp(&old[i],&next[i],sizeof(T))==0){++i;continue;}
    size_t start=i++;
    while(i<old.size()&&std::memcmp(&old[i],&next[i],sizeof(T))!=0)++i;
    if(!dev.updateStorageBufferChecked(h,next.data()+start,(i-start)*sizeof(T),start*sizeof(T)))return false;
   }
   return true;
  };
  if(!update(mirror_.nodes,p.nodes,nodes_)||!update(mirror_.triangles,p.triangles,triangles_)){valid_=false;return false;}
  mirror_=p;return true;
 }
 bool markUse(){if(!valid_)return false;pending_=true;return true;}
 void markSubmitted(uint64_t fence){if(pending_){pending_=false;used_=true;fence_=fence;}}
 gfx::BufferHandle nodes()const{return valid_?nodes_:gfx::BufferHandle{};}
 gfx::BufferHandle triangles()const{return valid_?triangles_:gfx::BufferHandle{};}
 bool shutdown(uint64_t completed){if(pending_||(used_&&(!fence_||fence_>completed)))return false;shutdownAfterGpuIdle();return true;}
 void shutdownAfterGpuIdle(){
  if(dev_){if(nodes_.valid())dev_->destroyBuffer(nodes_);if(triangles_.valid())dev_->destroyBuffer(triangles_);}
  dev_=nullptr;nodes_={};triangles_={};mirror_={};fence_=0;pending_=used_=valid_=false;
 }
};
}
