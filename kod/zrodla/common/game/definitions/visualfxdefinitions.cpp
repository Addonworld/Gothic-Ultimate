#include "visualfxdefinitions.h"

#include <Tempest/Log>

#include "graphics/visualfx.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

VisualFxDefinitions::VisualFxDefinitions() {
  vm   = Gothic::inst().createPhoenixVm("VisualFx.dat");
  saga = SagaFx::load("SAGA_VISUALFX.DAT");
  }

thread_local int SagaFx::scope = 0;

std::unique_ptr<zenkit::DaedalusVm> SagaFx::load(std::string_view dat) {
  if(!Gothic::inst().isSaga() || !Resources::hasFile(dat))
    return nullptr;
  try {
    return Gothic::inst().createPhoenixVm(dat);
    }
  catch(const std::exception& e) {
    Log::e("[saga] ",dat,": ",e.what());
    return nullptr;
    }
  }

bool SagaFx::select(std::string_view& name, zenkit::DaedalusVm* vm, zenkit::DaedalusVm* saga) {
  const bool forced = name.starts_with(prefix);
  if(forced)
    name = name.substr(prefix.size());
  if(saga==nullptr || name.empty() || saga->find_symbol_by_name(name)==nullptr)
    return false;
  return forced || scope!=0 || vm==nullptr || vm->find_symbol_by_name(name)==nullptr;
  }

VisualFxDefinitions::~VisualFxDefinitions() {
  }

const VisualFx* VisualFxDefinitions::get(std::string_view name) {
  const bool  foreign = SagaFx::select(name,vm.get(),saga.get());
  auto*       src     = foreign ? saga.get() : vm.get();
  std::string cname   = foreign ? std::string(SagaFx::prefix)+std::string(name) : std::string(name);
  auto it = vfx.find(cname);
  if(it!=vfx.end())
    return it->second.get();

  auto def = implGet(src,name);
  if(def == nullptr)
    return nullptr;

  auto ret = vfx.insert(std::make_pair<std::string,std::unique_ptr<VisualFx>>(std::move(cname),nullptr));
  auto& slot = ret.first->second;
  SagaFx scope(foreign);
  slot.reset(new VisualFx(*def,*src,name));

  auto& vfx = *slot;
  vfx.foreign = foreign;
  if(foreign) {
    // these are looked up later on, outside of the scope
    if(auto n = std::string(SagaFx::prefix)+vfx.visName_S; !vfx.visName_S.empty() && Gothic::inst().loadParticleFx(n,true)!=nullptr)
      vfx.visName_S = n;
    for(auto* i:{&vfx.emFXInvestOrigin,&vfx.emFXInvestTarget})
      if(!i->empty() && saga->find_symbol_by_name(*i)!=nullptr)
        *i = std::string(SagaFx::prefix)+*i;
    }
  vfx.dbgName = name.data();

  return &vfx;
  }

std::shared_ptr<zenkit::IEffectBase> VisualFxDefinitions::implGet(zenkit::DaedalusVm* vm, std::string_view name) {
  if(vm==nullptr || name.empty())
    return nullptr;

  auto id = vm->find_symbol_by_name(name);
  if(id==nullptr) {
    Log::e("invalid visual effect: \"",name,"\"");
    return nullptr;
    }

  try {
    return vm->init_instance<zenkit::IEffectBase>(id);
    }
  catch (const zenkit::DaedalusScriptError&) {
    return nullptr;
    }
  }
