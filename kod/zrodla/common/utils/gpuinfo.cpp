#include "gpuinfo.h"

#include <Tempest/Log>
#include <string>
#include <algorithm>

#if defined(_MSC_VER)
#define NOMINMAX
#include <windows.h>
#include <dxgi.h>
#pragma comment(lib,"dxgi.lib")
#endif

using namespace Tempest;

uint64_t GpuInfo::videoMemory(const char* name) {
  uint64_t ret = 0;
#if defined(_MSC_VER)
  IDXGIFactory1* dxgi = nullptr;
  if(FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&dxgi))))
    return 0;
  IDXGIAdapter1* ad = nullptr;
  for(UINT i=0; dxgi->EnumAdapters1(i,&ad)!=DXGI_ERROR_NOT_FOUND; ++i) {
    DXGI_ADAPTER_DESC1 desc = {};
    if(SUCCEEDED(ad->GetDesc1(&desc))) {
      char n[256] = {};
      WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,n,sizeof(n)-1,nullptr,nullptr);
      if(std::string(n)==name)
        ret = std::max<uint64_t>(ret,desc.DedicatedVideoMemory);
      }
    ad->Release();
    }
  dxgi->Release();
#else
  (void)name;
#endif
  return ret;
  }

GpuInfo::Tier GpuInfo::tier(const Device::Props& gpu) {
  const uint64_t gb  = videoMemory(gpu.name)/(1000ull*1000ull*1000ull);
  Tier           ret = Tier::Medium;
  if(gpu.type!=DeviceType::Discrete)
    ret = Tier::Low;
  else if(!gpu.raytracing.rayQuery || gb<6)
    ret = Tier::Medium;
  else if(!gpu.meshlets.meshShader || gb<12)
    ret = Tier::High;
  else
    ret = Tier::Max;
  Log::i("[saga] graphics: ",gpu.name,", ",gb," GB, tier ",int(ret));
  return ret;
  }
