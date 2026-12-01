#pragma once
#include "LumaWeaveHybridAoGpuBuild.h"
#include "RtDeform.h"
#include "Model.h"
#include "Math3D.h"

namespace aiverse::render::hybrid {
// Reuse the engine's triangle geometry descriptor without allocating BLAS.
// Caller supplies coverage/material certification; opaque alone does not
// prove two-sided material semantics or complete world coverage.
inline std::optional<HybridAoGpuIndexedSource> makeHybridAoGpuIndexedSource(
 gfx::Device& d,const gfx::AccelTriangleGeometry& geometry,const float (&world)[16],
 bool storageBindable,uint32_t firstValidVertex=0){
 if(!geometry.opaque||geometry.positionFormat!=gfx::VertexFormat::Float3||
    geometry.indexType!=gfx::IndexType::UInt32||geometry.vertexOffset%4||
    geometry.indexOffset%4||geometry.vertexStride%4||
    geometry.vertexOffset/4>UINT32_MAX||geometry.indexOffset/4>UINT32_MAX)return std::nullopt;
 gfx::BufferInfo vb{},ib{};
 if(!d.bufferInfo(geometry.vertexBuffer,vb)||!d.bufferInfo(geometry.indexBuffer,ib))return std::nullopt;
 HybridAoGpuIndexedSource src{};
 src.vertices={geometry.vertexBuffer,vb.logicalBytes};src.indices={geometry.indexBuffer,ib.logicalBytes};
 src.vertexOffsetWords=uint32_t(geometry.vertexOffset/4);src.vertexStrideWords=geometry.vertexStride/4;
 src.vertexCount=geometry.vertexCount;src.firstIndex=uint32_t(geometry.indexOffset/4);
 src.indexCount=geometry.indexCount;src.firstValidVertex=firstValidVertex;
 std::copy_n(world,16,src.world);src.submissionFence=d.gpuSubmissionFence();
 src.storageBindable=storageBindable;
 if(!src.valid(d,src.submissionFence)||src.submissionFence<=d.gpuCompletedFence())return std::nullopt;
 return src;
}

// STRATA/rigid adapter: use the stable full source model (e.g.
// ModelDraw::rayTracingModel), NEVER a camera-selected index cut or ICB list.
// Effective opaque two-sided material and transform must be certified by the
// caller. The source primitive must have an authoritative nondeforming span.
inline std::optional<HybridAoGpuIndexedSource> makeHybridAoGpuStableModelSource(
 gfx::Device& d,const Model& source,uint32_t meshIndex,uint32_t primitiveIndex,
 const mat4& world,bool storageBindable){
 if(meshIndex>=source.meshes.size()||primitiveIndex>=source.meshes[meshIndex].primitives.size())return std::nullopt;
 const auto& p=source.meshes[meshIndex].primitives[primitiveIndex];
 if(!p.vertexCount||p.morphTargets||!p.jointPalette.empty()||!p.indexCount||p.indexCount%3)return std::nullopt;
 const uint64_t endVertex=uint64_t(p.firstVertex)+p.vertexCount;
 const uint64_t endIndex=uint64_t(p.firstIndex)+p.indexCount;
 if(endVertex>UINT32_MAX||endIndex>UINT32_MAX||
  (source.geometryPoolPage&&(!source.gpuPoolVertexBytes||!source.gpuPoolIndexBytes||
   endVertex*sizeof(ModelVertex)>source.gpuPoolVertexBytes||endIndex*4>source.gpuPoolIndexBytes)))return std::nullopt;
 gfx::AccelTriangleGeometry g{};
 g.vertexBuffer=source.vb;g.vertexOffset=uint64_t(source.gpuBaseVertex)*sizeof(ModelVertex);
 g.vertexStride=sizeof(ModelVertex);g.vertexCount=uint32_t(endVertex);
 g.indexBuffer=source.ib;g.indexOffset=(uint64_t(source.gpuFirstIndex)+p.firstIndex)*4;g.indexCount=p.indexCount;
 return makeHybridAoGpuIndexedSource(d,g,world.m,storageBindable,p.firstVertex);
}

// Dispatch the existing RtDeform job before BVH gathering. No hardware RT
// scene is required (Metal or Vulkan storage-source variant). The index
// buffer must also be storage-bindable on Vulkan. world must match the
// pose space chosen by the job producer (e.g. model space for skinning).
// Distinct jobs whose output ranges overlap with different poses require
// distinct pose keys. Keep the owner and all source buffers/textures alive
// through the submission. Caller certifies that the job is the current pose.
inline std::optional<HybridAoGpuIndexedSource> encodeHybridAoDeformSource(
 gfx::Device& d,RtDeform& deform,uint64_t expectedFrame,uint32_t jobIndex,
 gfx::BufferHandle indices,uint64_t indexOffset,uint32_t indexCount,const mat4& world,
 bool indicesStorageBindable){
 const uint64_t fence=d.gpuSubmissionFence();
 if(!d.gpuHealthy()||!fence||fence<=d.gpuCompletedFence()||!expectedFrame||
    deform.frame()!=expectedFrame||!indices.valid()||indexOffset%4||
    indexOffset/4>UINT32_MAX||!indexCount||indexCount%3||
    (d.info().backend==gfx::Backend::Vulkan&&!indicesStorageBindable))return std::nullopt;
 gfx::BufferInfo ib{};
 if(!d.bufferInfo(indices,ib)||indexOffset>ib.logicalBytes||
    uint64_t(indexCount)*4>ib.logicalBytes-indexOffset)return std::nullopt;
 const auto* j=deform.job(jobIndex);
 if(!j||!j->poseKey||!j->vertexCount||!j->source.valid()||
   !deform.supported(d,j->sourceStorageBindable))return std::nullopt;
 const uint64_t end=uint64_t(j->firstVertex)+j->vertexCount;
 if(end>j->bufferVertices||end>UINT32_MAX||j->bufferVertices>SIZE_MAX/sizeof(ModelVertex))return std::nullopt;
 auto pose=deform.poseBuffer(d,j->poseKey,j->bufferVertices);
 if(!pose.valid()||pose.id==indices.id||pose.id==j->source.id)return std::nullopt;
 if(!deform.dispatch(d,jobIndex,true)||!d.gpuHealthy()||d.gpuSubmissionFence()!=fence)return std::nullopt;
 gfx::AccelTriangleGeometry g{};
 g.vertexBuffer=pose;g.vertexStride=sizeof(ModelVertex);g.vertexCount=uint32_t(end);
 g.indexBuffer=indices;g.indexOffset=indexOffset;g.indexCount=indexCount;
 return makeHybridAoGpuIndexedSource(d,g,world.m,indicesStorageBindable,j->firstVertex);
}
}
