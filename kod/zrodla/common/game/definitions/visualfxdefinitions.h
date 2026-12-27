#pragma once

#include <zenkit/DaedalusVm.hh>
#include <zenkit/addon/daedalus.hh>

#include <unordered_map>
#include <memory>

class VisualFx;

// Gothic Saga: definitions of the other part have a prefix in name; without it they are used only, if there is no own one
struct SagaFx final {
  static constexpr std::string_view prefix = "SAGA:";
  // children of a foreign effect are looked up in the foreign definitions first
  static thread_local int           scope;

  explicit SagaFx(bool foreign):old(scope) { scope = foreign ? 1 : 0; }
  ~SagaFx() { scope = old; }
  int old = 0;

  static std::unique_ptr<zenkit::DaedalusVm> load(std::string_view dat);
  // cuts the prefix; returns true, if foreign definition has to be used
  static bool select(std::string_view& name, zenkit::DaedalusVm* vm, zenkit::DaedalusVm* saga);
  };

class VisualFxDefinitions final {
  public:
    VisualFxDefinitions();
    ~VisualFxDefinitions();

    const VisualFx *get(std::string_view name);

  private:
    std::unique_ptr<zenkit::DaedalusVm>                       vm;
    std::unique_ptr<zenkit::DaedalusVm>                       saga; // effects of the other part
    std::unordered_map<std::string,std::unique_ptr<VisualFx>> vfx;

    std::shared_ptr<zenkit::IEffectBase> implGet(zenkit::DaedalusVm* vm, std::string_view name);
  };
