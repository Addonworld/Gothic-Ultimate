#if defined(TEMPEST_BUILD_DIRECTX12)

#include "dxshader.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

#include <Tempest/Log>
#include <Tempest/Except>

#include <libspirv/libspirv.h>

#include <dxcapi.h>

#include "gapi/shaderreflection.h"
#include "thirdparty/spirv_cross/spirv_hlsl.hpp"
#include "thirdparty/spirv_cross/spirv_msl.hpp"

#include "dxdevice.h"
#include "guid.h"

using namespace Tempest;
using namespace Tempest::Detail;

static const char* target(spv::ExecutionModel exec, uint32_t sm, char* buf) {
  switch(exec) {
    case spv::ExecutionModelGLCompute:
      std::snprintf(buf,32,"cs_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelVertex:
      std::snprintf(buf,32,"vs_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelTessellationControl:
      std::snprintf(buf,32,"hs_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelTessellationEvaluation:
      std::snprintf(buf,32,"ds_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelGeometry:
      std::snprintf(buf,32,"gs_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelFragment:
      std::snprintf(buf,32,"ps_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelTaskEXT:
      std::snprintf(buf,32,"as_%d_%d", sm/10, sm%10);
      return buf;
    case spv::ExecutionModelMeshEXT:
      std::snprintf(buf,32,"ms_%d_%d", sm/10, sm%10);
      return buf;
    default: // unimplemented
      throw std::system_error(Tempest::GraphicsErrc::InvalidShaderModule);
    }
  }

// Compiled shaders, kept in "shadery.pak" next to exe: compiling all of them takes seconds at every start.
// File is a list of records: magic, key, size, checksum, dxil. Anything damaged is compiled again.
class ShaderCache {
  public:
    using Key = std::array<uint64_t,2>;

    static ShaderCache& inst() {
      static ShaderCache c;
      return c;
      }

    static Key mkKey(std::string_view target, std::string_view hlsl) {
      // change version, when arguments of the compiler are changed
      static const std::string_view version = "dxil-1;";
      Key k = {0xcbf29ce484222325ull, 0x9e3779b97f4a7c15ull};
      for(auto s:{version, target, hlsl}) {
        k[0] = hash(k[0],s.data(),s.size(),0x100000001b3ull);
        k[1] = hash(k[1],s.data(),s.size(),0xff51afd7ed558ccdull);
        }
      return k;
      }

    bool find(const Key& key, std::vector<uint8_t>& out) {
      std::lock_guard<std::mutex> guard(sync);
      auto it = data.find(key);
      if(it==data.end())
        return false;
      out = it->second;
      return true;
      }

    void add(const Key& key, const std::vector<uint8_t>& dxil) {
      std::lock_guard<std::mutex> guard(sync);
      if(path.empty() || dxil.empty() || !data.emplace(key,dxil).second)
        return;
      if(damaged) {
        // start over with entries, that are good
        damaged = false;
        std::vector<uint8_t> all;
        for(auto& i:data)
          append(all,i.first,i.second);
        write(L"wb",all);
        return;
        }
      std::vector<uint8_t> rec;
      append(rec,key,dxil);
      write(L"ab",rec);
      }

  private:
    struct Header {
      uint32_t magic = 0;
      uint32_t size  = 0;
      Key      key   = {};
      uint64_t sum   = 0;
      };
    static constexpr uint32_t Magic   = 0x31485347; // GSH1
    static constexpr uint64_t MaxSize = 128*1024*1024;

    ShaderCache() {
      wchar_t     buf[2048] = {};
      const DWORD len       = GetModuleFileNameW(nullptr,buf,2047);
      std::wstring p(buf,len);
      const auto   sep = p.find_last_of(L"\\/");
      if(sep==std::wstring::npos)
        return;
      path = p.substr(0,sep+1)+L"shadery.pak";

      FILE* f = _wfopen(path.c_str(),L"rb");
      if(f==nullptr)
        return;
      uint64_t total = 0;
      for(;;) {
        Header h;
        const size_t rd = std::fread(&h,1,sizeof(h),f);
        if(rd==0)
          break;
        total += sizeof(h)+h.size;
        if(rd!=sizeof(h) || h.magic!=Magic || h.size==0 || total>MaxSize) {
          damaged = true;
          break;
          }
        std::vector<uint8_t> dxil(h.size);
        if(std::fread(dxil.data(),1,dxil.size(),f)!=dxil.size() || sum(dxil)!=h.sum) {
          damaged = true;
          break;
          }
        data[h.key] = std::move(dxil);
        }
      std::fclose(f);
      if(damaged)
        Log::e("\"shadery.pak\" is damaged, missing shaders will be compiled again");
      }

    static uint64_t hash(uint64_t h, const void* ptr, size_t size, uint64_t mul) {
      auto* b = reinterpret_cast<const uint8_t*>(ptr);
      for(size_t i=0; i<size; ++i) {
        h ^= b[i];
        h *= mul;
        h ^= h>>47;
        }
      return h;
      }

    static uint64_t sum(const std::vector<uint8_t>& v) {
      return hash(0xcbf29ce484222325ull,v.data(),v.size(),0x100000001b3ull);
      }

    static void append(std::vector<uint8_t>& out, const Key& key, const std::vector<uint8_t>& dxil) {
      const Header h  = {Magic,uint32_t(dxil.size()),key,sum(dxil)};
      const auto   at = out.size();
      out.resize(at+sizeof(h)+dxil.size());
      std::memcpy(out.data()+at,&h,sizeof(h));
      std::memcpy(out.data()+at+sizeof(h),dxil.data(),dxil.size());
      }

    void write(const wchar_t* mode, const std::vector<uint8_t>& bytes) {
      // folder may be read-only: game works as before then
      FILE* f = _wfopen(path.c_str(),mode);
      if(f==nullptr)
        return;
      std::fwrite(bytes.data(),1,bytes.size(),f);
      std::fclose(f);
      }

    std::mutex                          sync;
    std::map<Key,std::vector<uint8_t>>  data;
    std::wstring                        path;
    bool                                damaged = false;
  };

static int calcShaderModel(const spirv_cross::CompilerHLSL& comp) {
  //uint32_t shader_model = 50;
  uint32_t shader_model = 65;
  for(auto& cap:comp.get_declared_capabilities()) {
    switch(cap) {
      case spv::CapabilityRayQueryKHR:
        shader_model = std::max<uint32_t>(65,shader_model);
        break;
      default:
        break;
      }
    }
  return shader_model;
  }

DxShader::DxShader(const void *source, const size_t src_size)
  : Shader(source, src_size){
  spirv_cross::CompilerHLSL::Options optHLSL;

  spirv_cross::CompilerGLSL::Options optGLSL;
  optGLSL.vertex.flip_vert_y = false;

  std::string hlsl;
  spv::ExecutionModel exec = spv::ExecutionModelMax;

  try {
    libspirv::Bytecode code(reinterpret_cast<const uint32_t*>(source),src_size/4);
    exec = code.findExecutionModel();

    spirv_cross::CompilerHLSL comp(reinterpret_cast<const uint32_t*>(source),src_size/4);
    if(stage==ShaderReflection::Stage::Vertex || stage==ShaderReflection::Stage::Mesh)
      optGLSL.vertex.flip_vert_y = true;
    optHLSL.shader_model = calcShaderModel(comp);
    optHLSL.support_nonzero_base_vertex_base_instance = vert.has_baseVertex_baseInstance;
    optHLSL.point_size_compat = true;

    comp.set_hlsl_options  (optHLSL);
    comp.set_common_options(optGLSL);
    comp.set_hlsl_aux_buffer_binding(spirv_cross::HLSL_AUX_BINDING_BASE_VERTEX_INSTANCE, HLSL_BASE_VERTEX_INSTANCE, 0);

    spirv_cross::HLSLResourceBinding push_binding;
    push_binding.stage = exec;
    push_binding.desc_set = spirv_cross::ResourceBindingPushConstantDescriptorSet;
    push_binding.binding = spirv_cross::ResourceBindingPushConstantBinding;
    push_binding.cbv.register_binding = HLSL_PUSH;
    push_binding.cbv.register_space = 0;
    comp.add_hlsl_resource_binding(push_binding);

    for(auto& i:lay)
      if(i.isArray()) {
        spirv_cross::HLSLResourceBinding bindless = {};
        bindless.stage    = exec;
        bindless.desc_set = 0;
        bindless.binding  = i.layout;

        // bindless.*.register_binding = 0
        bindless.cbv    .register_space = i.layout+1;
        bindless.uav    .register_space = i.layout+1;
        bindless.srv    .register_space = i.layout+1;
        bindless.sampler.register_space = i.layout+1;

        comp.add_hlsl_resource_binding(bindless);
        }

    // comp.remap_num_workgroups_builtin();
    hlsl = comp.compile();
    }
  catch(const std::bad_alloc&) {
    throw;
    }
  catch(const spirv_cross::CompilerError& err) {
#if !defined(NDEBUG)
    Log::d("cross-compile error: \"",err.what(),"\"");
#else
    (void)err;
#endif
    throw std::system_error(Tempest::GraphicsErrc::InvalidShaderModule);
    }
  catch(...) {
    throw std::system_error(Tempest::GraphicsErrc::InvalidShaderModule);
    }

  HRESULT hr = compile(shader,hlsl.c_str(),hlsl.size(),exec,optHLSL.shader_model);
  if(hr!=S_OK) {
#if !defined(NDEBUG)
    Log::d(hlsl);
#endif
    throw std::system_error(Tempest::GraphicsErrc::InvalidShaderModule, "\"" + dbg.source + "\"");
    }

  if(stage==ShaderReflection::Stage::Compute) {
    //Log::d(hlsl);
    //disasm();
    }
  }

DxShader::~DxShader() {
  }

D3D12_SHADER_BYTECODE DxShader::bytecode() const {
  return D3D12_SHADER_BYTECODE{shader.data(),shader.size()};
  }

HRESULT DxShader::compile(std::vector<uint8_t>& shader, const char* hlsl, size_t len, spv::ExecutionModel exec, uint32_t sm) const {
  char target[32] = {};
  ::target(exec,sm,target);

  const auto key = ShaderCache::mkKey(target,std::string_view(hlsl,len));
  if(ShaderCache::inst().find(key,shader))
    return S_OK;

  // crash inside of dxcompiler.dll was seen, while world loading and shader thread both had work for it
  static std::mutex sync;
  std::lock_guard<std::mutex> guard(sync);

  ComPtr<IDxcCompiler3> compiler;

  HRESULT hr = S_OK;
  //hr = dx.dllApi.DxcCreateInstance(CLSID_DxcCompiler, uuid<IDxcCompiler3>(), reinterpret_cast<void**>(&compiler.get()));
  hr = DxcCreateInstance(CLSID_DxcCompiler, uuid<IDxcCompiler3>(), reinterpret_cast<void**>(&compiler.get()));
  if(FAILED(hr))
    return hr;

  wchar_t targetW[32] = {};
  for(size_t i=0; i<32 && target[i]; ++i)
    targetW[i] = target[i];

  LPCWSTR  argv[] = {
    L"-E",
    L"main",
    L"-T",
    targetW,
    L"-res-may-alias",
    L"-Wno-ambig-lit-shift", // bitextract in spirv-cross
#if !defined(NDEBUG)
    DXC_ARG_DEBUG,
#else
    L"-Qstrip_reflect",
#endif
    };
  uint32_t argc = _countof(argv);

  DxcBuffer srcBuffer;
  srcBuffer.Ptr      = hlsl;
  srcBuffer.Size     = len;
  srcBuffer.Encoding = DXC_CP_ACP;

  ComPtr<IDxcResult> result;
  hr = compiler->Compile(&srcBuffer,argv,argc,nullptr,uuid<IDxcResult>(),reinterpret_cast<void**>(&result.get()));
  if(FAILED(hr))
    return hr;

#if !defined(NDEBUG)
  {
  ComPtr<IDxcBlobUtf8> pErrors;
  result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&pErrors.get()), nullptr);
  if(pErrors.get()!=nullptr && pErrors->GetStringLength()>0)
    Log::d(reinterpret_cast<const char*>(pErrors->GetStringPointer()));
  }
#endif

  HRESULT hrStatus = 0;
  result->GetStatus(&hrStatus);
  if(FAILED(hrStatus)) {
    return hrStatus;
    }

  ComPtr<IDxcBlob> blob;
  hr = result->GetResult(&blob.get());
  if(FAILED(hr) || blob.get()==nullptr)
    return FAILED(hr) ? hr : E_FAIL;
  auto* ptr = reinterpret_cast<const uint8_t*>(blob->GetBufferPointer());
  shader.assign(ptr,ptr+blob->GetBufferSize());
  ShaderCache::inst().add(key,shader);
  return S_OK;
  }

#endif
