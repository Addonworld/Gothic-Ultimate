#include "commandline.h"

#include <Tempest/Log>
#include <Tempest/TextCodec>
#include <cstring>
#include <cassert>

#include <filesystem>

#ifdef __WINDOWS__
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#endif

#include <algorithm>

#include "utils/installdetect.h"
#include "utils/fileutil.h"
#include "utils/string_frm.h"

using namespace Tempest;
using namespace FileUtil;

static CommandLine* instance = nullptr;

// directory with 'czesc1' and 'czesc2', next to the executable
static std::u16string findSagaRoot() {
#ifdef __WINDOWS__
  wchar_t buf[2048] = {};
  const DWORD len = GetModuleFileNameW(nullptr,buf,2047);
  std::filesystem::path p(std::wstring(buf,len));
  for(int i=0; i<5 && p.has_parent_path(); ++i) {
    p = p.parent_path();
    std::error_code err;
    if(std::filesystem::exists(p/"dane"/"czesc1"/"Data",err) && std::filesystem::exists(p/"dane"/"czesc2"/"Data",err))
      return (p/"dane").generic_u16string() + u"/";
    }
#endif
  return u"";
  }

static const char16_t* toString(ScriptLang lang) {
  switch(lang) {
    case ScriptLang::EN: return u"Scripts_EN";
    case ScriptLang::DE: return u"Scripts_DE";
    case ScriptLang::PL: return u"Scripts_PL";
    case ScriptLang::RU: return u"Scripts_RU";
    case ScriptLang::FR: return u"Scripts_FR";
    case ScriptLang::ES: return u"Scripts_ES";
    case ScriptLang::IT: return u"Scripts_IT";
    case ScriptLang::CZ: return u"Scripts_CZ";
    case ScriptLang::NONE:
      break;
    }
  return u"Scripts";
  }

static bool boolArg(std::string_view v) {
  return std::string_view(v)!="0" && std::string_view(v)!="false";
  }

static int intArg(std::string_view v) {
  if(v=="false")
    return 0;
  return (std::stoi(std::string(v)));
  }

static std::u16string u16Argv(const char** argv, int i) {
#ifdef __WINDOWS__
  // argv is in the system code page, the wide command line is not
  int     wargc = 0;
  LPWSTR* wargv = nullptr;
  try {
    wargv = CommandLineToArgvW(GetCommandLineW(),&wargc);
    std::u16string ret;
    if(wargv!=nullptr && i<wargc)
      ret = std::u16string(reinterpret_cast<const char16_t*>(wargv[i]));
    LocalFree(wargv);
    return ret;
    }
  catch(...) {
    if(wargv!=nullptr)
      LocalFree(wargv);
    throw;
    }
#else
  return TextCodec::toUtf16(argv[i]);
#endif
  }

CommandLine::CommandLine(int argc, const char** argv) {
  instance = this;
  if(argc<1)
    return;

  std::string exe = argv[0];
  exe = exe.substr(exe.find_last_of("/\\")+1);
  for(auto& i:exe)
    i = char(std::tolower(uint8_t(i)));
  multiExe = exe.find("multi")!=std::string::npos;

  std::string_view mod, slot;
  for(int i=1;i<argc;++i) {
    std::string_view arg = argv[i];
    given.insert(std::string(arg));
    if(arg.find("-game:")==0) {
      if(!mod.empty())
        Log::e("-game specified twice");
      mod = arg.substr(6);
      }
    else if(arg=="-g") {
      ++i;
      if(i<argc)
        gpath = u16Argv(argv,i);
      }
    else if(arg=="-czesc") {
      ++i;
      if(i<argc)
        sagaStart = intArg(argv[i])==2 ? 2 : 1;
      }
    else if(arg=="-host" || arg=="-join") {
      multi = arg=="-host" ? 1 : 2;
      if(i+1<argc)
        multiAddr = argv[++i];
      }
    else if(arg=="-nick") {
      if(i+1<argc)
        multiName = argv[++i];
      }
    else if(arg=="-sagatest") {
      sagaTest = true;
      }
    else if(arg=="-devmode") {
      // http://www.gothic-library.ru/publ/marvin/1-1-0-547
      devmode = true;
      }
    else if(arg=="-save") {
      ++i;
      if(i<argc)
        slot = argv[i];
      }
    else if(arg=="-w") {
      ++i;
      if(i<argc)
        wrldDef = argv[i];
      }
    else if(arg=="-window") {
      isWindow = true;
      }
    else if(arg=="-nomenu") {
      noMenu = true;
      }
    else if(arg=="-benchmark") {
      isBenchmark = Benchmark::Normal;
      if(i+1<argc && argv[i+1][0]!='-') {
        ++i;
        isBenchmark = std::string_view(argv[i])=="ci" ? Benchmark::CiTooling : isBenchmark;
        }
      }
    else if(arg=="-g1") {
      forceG1 = true;
      }
    else if(arg=="-g2c") {
      forceG2 = true;
      }
    else if(arg=="-g2") {
      forceG2NR = true;
      }
    else if(arg=="-dx12") {
      graphics = GraphicBackend::DirectX12;
      }
    else if(arg=="-validation" || arg=="-v") {
      isDebug  = true;
      }
    else if(arg=="-rt") {
      ++i;
      if(i<argc)
        isRQuery = boolArg(argv[i]);
      }
    else if(arg=="-aa") {
      ++i;
      if(i<argc) {
        try {
          const int arg = std::max(0, intArg(argv[i]));
          aaPresetId = std::clamp(uint32_t(arg), 0u, uint32_t(AaPreset::PRESETS_COUNT)-1u);
          }
        catch (const std::exception& e) {
          Log::i("failed to read cmaa2 preset: \"", std::string(argv[i]), "\"");
          }
        }
      }
    else if(arg=="-gi") {
      ++i;
      if(i<argc) {
        const int arg = std::max(0, intArg(argv[i]));
        isGi = GiMethod(std::clamp(arg, 0, int(GiMethod::Count)-1));
        }
      }
    else if(arg=="-ms") {
      ++i;
      if(i<argc)
        isMeshSh = boolArg(argv[i]);
      }
    else if(arg=="-bl") {
      // not to document - debug only
      ++i;
      if(i<argc)
        isBindlessSh = boolArg(argv[i]);
      }
    else if(arg=="-vsm" || arg=="-rtsm") {
      const auto method = arg == "-vsm" ? ShadowMethod::VirtualShadowMap : ShadowMethod::SoftwareRayTracing;
      ++i;
      if(i<argc) {
        if(boolArg(argv[i])) {
          shadowEnable  = shadowEnable | method;
          shadowDisable = shadowDisable & ~method;
          }
        else {
          shadowEnable  = shadowEnable & ~method;
          shadowDisable = shadowDisable | method;
          }
        }
      }
    else {
      Log::i("unrecognized commandline option: \"", arg, "\"");
      }
    }

  if(!slot.empty())
    saveDef = saveFile(slot=="q" ? 0 : intArg(slot));

  if(gpath.empty()) {
    sagaRoot = findSagaRoot();
    if(!sagaRoot.empty()) {
      saga  = true;
      gpath = sagaRoot + (sagaStart==2 ? u"czesc2/" : u"czesc1/");
      }
    }

  if(gpath.empty()) {
    InstallDetect inst;
    gpath = inst.detectG2();
#if defined(__APPLE__)
    if(!gpath.empty() && gpath==inst.applicationSupportDirectory()) {
      std::filesystem::current_path(gpath);
      }
#endif
    }

  implSetPath(gpath);

  gmod    = TextCodec::toUtf16(mod);
  if(!gmod.empty())
    gmod = nestedPath({u"system",gmod.c_str()},Dir::FT_File);

  if(!validateGothicPath()) {
    if(gpath.empty()) {
      Log::e("Gothic path is not provided. Please use command line argument -g <path>");
      } else {
      Log::e("Invalid gothic path: \"",TextCodec::toUtf8(gpath),"\"");
      }
    throw GothicNotFoundException("gothic not found!"); // TODO: user-friendly message-box
    }
  }

std::string CommandLine::saveFile(int slot) {
  return (inst().isMulti() ? "multi_slot_" : "save_slot_")+std::to_string(slot)+".sav";
  }

void CommandLine::implSetPath(std::u16string path) {
  gpath = std::move(path);
  for(auto& i:gpath)
    if(i=='\\')
      i='/';

  if(gpath.size()>0 && gpath.back()!='/')
    gpath.push_back('/');

  gscript   = nestedPath({u"_work",u"Data",u"Scripts",   u"_compiled"},Dir::FT_Dir);
  gcutscene = nestedPath({u"_work",u"Data",u"Scripts",   u"content",u"CUTSCENE"},Dir::FT_Dir);
  }

void CommandLine::setPart(int part) {
  assert(instance!=nullptr && instance->saga);
  instance->implSetPath(instance->sagaRoot + (part==2 ? u"czesc2/" : u"czesc1/"));
  }

const CommandLine& CommandLine::inst() {
  assert(instance!=nullptr);
  return *instance;
  }

CommandLine::GraphicBackend CommandLine::graphicsApi() const {
  return graphics;
  }

std::u16string_view CommandLine::rootPath() const {
  return gpath;
  }

std::u16string CommandLine::scriptPath() const {
  return gscript;
  }

std::u16string CommandLine::scriptPath(ScriptLang lang) const {
  const char16_t* scripts = toString(lang);
  return nestedPath({u"_work",u"Data",scripts,u"_compiled"},Dir::FT_Dir);
  }

std::u16string CommandLine::cutscenePath() const {
  return gcutscene;
  }

std::u16string CommandLine::cutscenePath(ScriptLang lang) const {
  const char16_t* scripts = toString(lang);
  return nestedPath({u"_work",u"Data",scripts},Dir::FT_Dir);
  }

std::u16string CommandLine::nestedPath(const std::initializer_list<const char16_t*>& name, Tempest::Dir::FileType type) const {
  return FileUtil::nestedPath(gpath, name, type);
  }

bool CommandLine::validateGothicPath() const {
  if(gpath.empty())
    return false;
  if(!FileUtil::exists(gscript))
    return false;
  if(!FileUtil::exists(nestedPath({u"Data"},Dir::FT_Dir)))
    return false;
  if(!FileUtil::exists(nestedPath({u"_work",u"Data"},Dir::FT_Dir)))
    return false;
  return true;
  }
