// Random test of the hot pages in the SDK (src/gpu/xenos/shared_memory.cpp): after every request the GPU copy must
// equal guest memory, and textures must hear of writes. In rexglue-sdk, on a Mac (16 KiB pages):
//   T=../game/ps5/tests; clang++ -std=c++23 -O2 -DREX_PHYSICAL_OFFSET_IN_CODE=0 -Isrc -Iinclude $T/hot-pages-test.cpp \
//     $T/hot-pages-stubs.cpp src/base/utility.cpp src/gpu/xenos/shared_memory.cpp -o /tmp/hot-pages-test
//   /tmp/hot-pages-test 1 1000000 1   (hot pages 0 or 1, steps, seed)
#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <chrono>
#include <cstring>
#include <expected>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <sys/mman.h>
#define private public
#define protected public
#include "gpu/xenos/shared_memory.h"
#undef private
#undef protected
using namespace rex; using namespace rex::gpu;
constexpr u32 PS=16384, NP=200, BASE=PS*100;  // 200 pages, over several 64 page blocks
u8 *guest,*gpucopy,*truth;
struct Mem:IPhysicalMemory{
  Result<void> CopyFromPhysical(u32,std::span<std::byte>)override{abort();}
  Result<void> CopyToPhysical(u32,std::span<const std::byte>)override{abort();}
  Result<std::span<const std::byte>> GetReadOnlyPhysicalSpan(PhysicalRange r)override{return std::span<const std::byte>((std::byte*)guest+r.address,r.length);}
  Result<std::span<std::byte>> GetWritablePhysicalSpan(PhysicalRange r)override{return std::span<std::byte>((std::byte*)guest+r.address,r.length);}
  Result<void> StoreRelease32(u32,u32)override{abort();}
  Result<u32> LoadAcquire32(u32)override{abort();}
};
struct Watch:IPhysicalWriteWatch{
  std::vector<u8> prot=std::vector<u8>(32768); IPhysicalWriteListener* l=nullptr; long calls=0,faults=0; std::recursive_mutex m;
  ScopeGuard AddWriteListener(IPhysicalWriteListener& x)override{l=&x;return ScopeGuard();}
  void WatchPhysicalWrites(PhysicalRange r)override{++calls;for(u32 p=r.address/PS;p<=(r.address+r.length-1)/PS;++p)prot[p]=1;}
  ScopeGuard LockWriteWatches()override{return ScopeGuard();}
  void Fault(u32 a,u32 n){++faults;auto r=l->OnPhysicalWrite({a,n},false);
    u32 f=std::min(r.address/PS,a/PS),e=std::max<u64>((u64(r.address)+r.length-1)/PS,(a+n-1)/PS);
    if(r.length==UINT32_MAX){f=a/PS;e=f;} for(u32 p=f;p<=e;++p)prot[p]=0;}
};
struct SM:SharedMemory{ using SharedMemory::SharedMemory; long uploads=0;
  bool UploadRanges(const std::vector<std::pair<u32,u32>>& v)override{for(auto[p,n]:v){++uploads;MarkRangeValid(p*PS,n*PS,false);memcpy(gpucopy+p*PS,guest+p*PS,size_t(n)*PS);}return true;}
};
struct Tex{u32 a=0,n=0;bool live=false;SharedMemory::WatchHandle h{};};
Tex tex[12];
void Cb(void*,void* d,u64,bool){((Tex*)d)->live=false;}
template<class F> struct CbOf;
int main(int c,char**v){ bool hot=atoi(v[1]); long steps=atol(v[2]); std::mt19937 g(atoi(v[3])); auto R=[&](u32 n){return u32(g()%n);};
  auto mm=[]{return (u8*)mmap(0,512u<<20,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0);}; guest=mm();gpucopy=mm();truth=mm();
  Mem mem;Watch w;SM s(mem,w);s.InitializeCommon();
  if(s.page_size_log2_!=14)return puts("page size"),1;
  s.hot_pages_enabled_=hot; if(hot){s.hot_pages_.assign(s.num_system_page_flags_,0);s.hot_page_faults_.assign(size_t(s.num_system_page_flags_)<<6,0);s.hot_page_shadows_.clear();s.hot_page_shadows_.resize(size_t(s.num_system_page_flags_)<<6);}
  std::vector<u8> gp(32768); long draws=0,maxshadow=0; ScopeGuard sg;
  auto check=[&](u32 a,u32 n,const char* k,long i){for(u32 x=a;x<a+n;){u32 p=x/PS,e=std::min(a+n,(p+1)*PS);if(memcmp(gpucopy+x,(gp[p]?truth:guest)+x,e-x)){printf("STALE %s step %ld page %u gpu %d\n",k,i,p,gp[p]);exit(1);}x=e;}};
  for(long i=0;i<steps;++i){ u32 op=R(100);
    if(op<45){ // guest writes: often the same few pages, small alphabet so that contents return to old values
      u32 p=R(3)?R(20)*3:R(NP),o=R(64)*256+(R(2)?R(200):0),n=1+R(R(8)?300:6000); u32 a=BASE+p*PS+o; n=std::min(n,BASE+NP*PS-a);
      for(u32 x=a;x<a+n;){u32 q=x/PS,e=std::min(a+n,(q+1)*PS);if(w.prot[q])w.Fault(x,e-x);gp[q]=0;memset(guest+x,R(3),e-x);x=e;}
      for(auto&t:tex)if(t.live&&a<((t.a+t.n-1)/PS+1)*PS&&a+n>t.a/PS*PS){printf("TEXTURE NOT TOLD step %ld\n",i);return 1;}
      s.AdvanceHotCheckEpoch();
    }else if(op<88){++draws;u32 p=R(3)?R(20)*3:R(NP),o=R(16000),n=1+R(R(6)?3000:100000);u32 a=BASE+p*PS+o;n=std::min(n,BASE+NP*PS-a);if(!s.RequestRange(a,n))abort();check(a,n,"draw",i);
    }else if(op<94){Tex&t=tex[R(12)];if(t.live){s.UnwatchMemoryRange(sg,t.h);t.live=false;} t.a=BASE+R(NP-8)*PS+R(4)*4096;t.n=4096*(1+R(20));std::pair<u32,u32> r(t.a,t.n);if(!s.RequestRanges(&r,1))abort();check(t.a,t.n,"texture",i);
      if(!s.IsRangeValid(sg,t.a,t.n)){printf("TEXTURE NOT VALID step %ld\n",i);return 1;} t.h=s.WatchMemoryRange(sg,t.a,t.n,
      Cb
      ,nullptr,&t,0);t.live=true;
    }else if(op<97){u32 a=BASE+R(NP-8)*PS+R(16)*1024,n=1024*(1+R(60));if(!s.RequestRange(a,n,true))abort();check(a,n,"gpu write",i);memset(gpucopy+a,100+R(50),n);s.RangeWrittenByGPU(a,n);for(u32 q=a/PS;q<=(a+n-1)/PS;++q){ // the rest of a page the GPU wrote must have been current
        u32 b=std::max(a,q*PS),e=std::min(a+n,(q+1)*PS);const u8* src=(gp[q]?truth:guest);if(memcmp(gpucopy+q*PS,src+q*PS,b-q*PS)||memcmp(gpucopy+e,src+e,(q+1)*PS-e)){printf("STALE REST step %ld\n",i);return 1;}
        memcpy(truth+q*PS,gpucopy+q*PS,PS);gp[q]=1;}
    }else {s.OnFrameSwapped(); if(!R(400))s.ClearCache();}
    maxshadow=std::max<long>(maxshadow,s.hot_page_shadow_count_);
  }
  printf("hot %d: ok, %ld draws, watch calls %ld, faults %ld, uploads %ld, shadows %ld\n",hot,draws,w.calls,w.faults,s.uploads,maxshadow);
}
