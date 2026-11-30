#pragma once
#include "../gfx/Gfx.h"
namespace aiverse::render::hybrid {
enum class HybridTraceBackend {Disabled,ScreenOnly,SoftwareCompute,NativeRayQuery};
struct HybridBackendRequest {
 bool enabled=true,allowNative=true,allowSoftware=true,allowScreen=true;
 bool requireHardware=true;
};
struct HybridBackendResources {
 bool screenReady=false,softwareReady=false,nativeSceneReady=false,nativeKernelReady=false;
};
inline HybridTraceBackend selectHybridBackend(gfx::Device& dev,const HybridBackendRequest& req,const HybridBackendResources& res){
 if(!req.enabled||!dev.gpuHealthy())return HybridTraceBackend::Disabled;
 const auto& info=dev.info();
 bool compute=dev.supportsCompute();
 bool portable=info.backend==gfx::Backend::Metal||info.backend==gfx::Backend::Vulkan;
 if(req.allowNative&&portable&&compute&&info.rayTracing&&(!req.requireHardware||info.rayTracingHardware)&&res.nativeSceneReady&&res.nativeKernelReady)return HybridTraceBackend::NativeRayQuery;
 if(req.allowSoftware&&portable&&compute&&res.softwareReady)return HybridTraceBackend::SoftwareCompute;
 if(req.allowScreen&&res.screenReady)return HybridTraceBackend::ScreenOnly;
 return HybridTraceBackend::Disabled;
}
// Native scene and kernels must be certified for the requested effect and
// current world/camera snapshot. Screen-only is a capability selection, not
// a GLES implementation. Missing evidence remains unknown.
}
