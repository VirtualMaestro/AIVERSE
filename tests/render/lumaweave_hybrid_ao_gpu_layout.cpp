#include "engine/render/LumaWeaveHybridAoGpuGeometryOwner.h"
#include "engine/render/LumaWeaveHybridAoGpuSources.h"
#include <iostream>

using namespace aiverse::render::hybrid;
int main(){
 unsigned fails=0,checks=0;
 auto check=[&](bool ok,const char* name){++checks;if(!ok){++fails;std::cerr<<"FAIL "<<name<<'\n';}};
 check(!hybridAoGpuTreeLayout(0).valid(),"empty tree refused");
 check(!hybridAoGpuTreeLayout(UINT32_MAX).valid(),"overflow refused");
 for(uint32_t n=1;n<=8192;++n){
  const auto t=hybridAoGpuTreeLayout(n);
  bool ok=t.valid()&&t.triangles==n&&t.leaves<=n&&
    (t.leaves&(t.leaves-1))==0&&t.nodes==2*t.leaves-1&&
    t.bytes==uint64_t(n)*sizeof(SdfGpuTriangle)+uint64_t(t.nodes)*sizeof(SdfGpuNode)&&
    t.work==uint64_t(n)*2+t.nodes;
  uint32_t covered=0;
  for(uint32_t leaf=0;leaf<t.leaves;++leaf){
   const uint32_t q=n/t.leaves,r=n%t.leaves;
   const uint32_t first=leaf*q+std::min(leaf,r),count=q+(leaf<r?1u:0u);
   ok=ok&&first==covered&&count>=1&&count<=8;
   covered+=count;
  }
  uint32_t encoded=0;
  for(uint32_t level=t.leaves;level;level/=2)encoded+=level;
  check(ok&&covered==n&&encoded==t.nodes,"exact heap/leaf coverage");
 }
 const auto large=hybridAoGpuTreeLayout(4000000);
 check(large.valid()&&large.leaves==524288&&large.nodes==1048575,"portable maximum layout");
 const auto g=hybridAoGpuGatherGlsl(),m=hybridAoGpuGatherMsl();
 const auto bg=hybridAoGpuBuildGlsl(),bm=hybridAoGpuBuildMsl();
 // Structural shader contracts only; real driver compilation and readback
 // parity are covered by the future Metal/Vulkan acceptance fixture.
 for(const auto* src:{&g,&m}){
  check(src->find("ids[k]<counts.w||ids[k]>=ranges.z")!=std::string::npos,"fresh pose range guard");
  check(src->find("triangles[dst]=t;")!=std::string::npos,"invalid triangle written first");
 }
 for(const auto* src:{&bg,&bm}){
  check(src->find("n.lo=vec4(1.0);n.hi=vec4(-1.0)")!=std::string::npos,"invalid bounds sentinel");
  check(src->find("x.lo[k]<=x.hi[k]&&y.lo[k]<=y.hi[k]")!=std::string::npos,"invalid child propagates");
 }
 std::cout<<"Hybrid AO GPU layout "<<(checks-fails)<<"/"<<checks<<" passed\n";
 return fails?1:0;
}
