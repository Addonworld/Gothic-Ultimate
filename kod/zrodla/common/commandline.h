#pragma once

#include <Tempest/Platform>
#include <Tempest/Dir>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <set>

#include "game/constants.h"

class VersionInfo;
class GothicNotFoundException : std::logic_error {
  using logic_error::logic_error;
  };

class CommandLine {
  public:
    CommandLine(int argc,const char** argv);
    static const CommandLine& inst();

    // Gothic Saga: both games in one process
    bool                isSaga() const { return saga; }
    int                 startPart() const { return sagaStart; }
    static void         setPart(int part);
    bool                isSagaTest() const { return sagaTest; }

    enum GraphicBackend : uint8_t {
      Vulkan,
      DirectX12
      };
    auto                graphicsApi() const -> GraphicBackend;
    std::u16string_view rootPath() const;
    std::u16string      scriptPath() const;
    std::u16string      scriptPath(ScriptLang lang) const;
    std::u16string      cutscenePath() const;
    std::u16string      cutscenePath(ScriptLang lang) const;
    std::u16string_view modPath() const { return gmod; }
    std::u16string      nestedPath(const std::initializer_list<const char16_t*> &name, Tempest::Dir::FileType type) const;

    bool                isDevMode()         const { return devmode;      }
    bool                isValidationMode()  const { return isDebug;      }
    bool                isWindowMode()      const { return isWindow;     }
    bool                isRayQuery()        const { return isRQuery;     }
    GiMethod            isRtGi()            const { return isGi;         }
    bool                isMeshShading()     const { return isMeshSh;     }
    bool                isBindless()        const { return isBindlessSh; }
    ShadowMethod        isShadowsEnabled()  const { return shadowEnable; }
    ShadowMethod        isShadowsDisabled() const { return shadowDisable; }
    bool                doStartMenu()       const { return !noMenu;      }
    Benchmark           isBenchmarkMode()   const { return isBenchmark;  }
    bool                doForceG1()         const { return forceG1;      }
    bool                doForceG2()         const { return forceG2;      }
    bool                doForceG2NR()       const { return forceG2NR;    }
    uint32_t            aaPreset()          const { return aaPresetId;   }
    // option was given in command line, and has priority over Gothic.ini
    bool                hasOption(std::string_view o) const { return given.find(std::string(o))!=given.end(); }
    std::string_view    defaultSave()       const { return saveDef;      }

    int                 multiMode()         const { return multi;        } // 0 - alone, 1 - host, 2 - join
    const std::string&  multiAddress()      const { return multiAddr;    }
    const std::string&  multiNick()         const { return multiName;    }
    bool                isMulti()           const { return multi!=0 || multiExe; }
    // network game has saves of its own: slot 0 is the quick one
    static std::string  saveFile(int slot);

    std::string         wrldDef;

  private:
    bool                validateGothicPath() const;
    void                implSetPath(std::u16string path);

    bool                saga      = false;
    bool                sagaTest  = false;
    int                 sagaStart = 0;
    int                 multi     = 0;
    bool                multiExe  = false; // started as GothicSagaMulti.exe
    std::string         multiAddr, multiName;
    std::u16string      sagaRoot;

    GraphicBackend      graphics = GraphicBackend::Vulkan;
    std::u16string      gpath, gmod;
    std::u16string      gscript;
    std::u16string      gcutscene;
    std::string         saveDef;
    bool                devmode       = false;
    bool                noMenu        = false;
    Benchmark           isBenchmark   = Benchmark::None;
    bool                isWindow      = false;
    bool                isDebug       = false;
#if defined(__OSX__) || defined(__ANDROID__)
    bool                isRQuery      = false;
    bool                isMeshSh      = false;
#else
    bool                isRQuery      = true;
    bool                isMeshSh      = true;
#endif
    bool                isBindlessSh  = true;
    GiMethod            isGi          = GiMethod::None;
    ShadowMethod        shadowEnable  = ShadowMethod::None;
    ShadowMethod        shadowDisable = ShadowMethod::SoftwareRayTracing; // hangs GPU on dx12/amd; -rtsm 1 to enable
    bool                forceG1       = false;
    bool                forceG2       = false;
    bool                forceG2NR     = false;
    uint32_t            aaPresetId    = 0;
    std::set<std::string> given;
    };

