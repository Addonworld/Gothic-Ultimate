#include "marvin.h"

#include <charconv>
#include <cstdint>
#include <cctype>
#include <cmath>

#include "commandline.h"
#include "utils/string_frm.h"
#include "world/objects/npc.h"
#include "world/objects/item.h"
#include "world/triggers/abstracttrigger.h"
#include "camera.h"
#include "gamemusic.h"
#include "gothic.h"
#include "world/waymatrix.h"

static bool startsWith(std::string_view str, std::string_view needle) {
  if(needle.size()>str.size())
    return false;
  for(size_t i=0; i<needle.size(); ++i) {
    int n = std::tolower(needle[i]);
    int s = std::tolower(str   [i]);
    if(n!=s)
      return false;
    }
  return true;
  }

static bool compareNoCase(std::string_view sa, std::string_view sb) {
  if(sa.size()!=sb.size())
    return false;
  for(size_t i=0; i<sa.size(); ++i) {
    int a = std::tolower(sa[i]);
    int b = std::tolower(sb[i]);
    if(a!=b)
      return false;
    }
  return true;
  }

template<class T>
static bool fromString(std::string_view str, T& t) {
  auto err = std::from_chars(str.data(), str.data()+str.size(),t).ec;
  if(err!=std::errc())
    return false;
  return true;
  }

static bool fromString(std::string_view str, float& t) {
  t = std::stof(std::string(str));
  return true;
  }

Marvin::Marvin() {
  /* Legend:
   %c - instance variable from script
   %v - variable from script
   %s - any string
   %d - integer
   %f - floating point number
   */
  // http://forenarchiv.worldofplayers.de/thread.php?id=85859&post=45890#45890
  cmd = std::vector<Cmd>{
    // animation
    {"play ani %s",                C_PlayAni},
    {"play faceani %s",            C_NoSupport},
    {"remove overlaymds %s",       C_NoSupport},
    {"toggle aniinfo",             C_NoSupport},
    {"zoverlaymds apply",          C_NoSupport},
    {"zoverlaymds remove",         C_NoSupport},
    {"zstartani %s %s",            C_NoSupport},
    {"ztoggle modelskeleton",      C_NoSupport},
    {"ztoggle rootsmoothnode",     C_NoSupport},
    {"ztoggle vobmorph",           C_NoSupport},

    // rendering
    {"set clippingfactor %f",          C_NoSupport},
    {"toggle frame",               C_ToggleFrame},
    {"zfogzone",                   C_NoSupport},
    {"zhighqualityrender",         C_NoSupport},
    {"zmark",                      C_NoSupport},
    {"zprogmeshlod",               C_NoSupport},
    {"zrmode flat",                C_NoSupport},
    {"zrmode mat",                 C_NoSupport},
    {"zrmode wire",                C_NoSupport},
    {"zrmode wmat",                C_NoSupport},
    {"zset levelclipscaler %f",    C_NoSupport},
    {"zset nearclipz %f",          C_NoSupport},
    {"zset vobfarclipscaler %f",   C_NoSupport},
    {"ztoggle ambientvobs",        C_NoSupport},
    {"ztoggle flushambientcol",    C_NoSupport},
    {"ztoggle lightstat",          C_NoSupport},
    {"ztoggle markpmeshmaterials", C_NoSupport},
    {"ztoggle matmorph",           C_NoSupport},
    {"ztoggle renderorder",        C_NoSupport},
    {"ztoggle renderportals",      C_NoSupport},
    {"ztoggle rendervob",          C_NoSupport},
    {"ztoggle showportals",        C_NoSupport},
    {"ztoggle showtraceray",       C_ToggleShowRay},
    {"ztoggle tnl",                C_NoSupport},
    {"ztoggle vobbox",             C_ToggleVobBox},
    {"zvideores %d %d %d",         C_NoSupport},

    // game
    {"LC1",                        C_NoSupport},
    {"LC2",                        C_NoSupport},
    {"load game %d",               C_LoadGame},
    {"save game %d",               C_SaveGame},
    {"save zen",                   C_NoSupport},
    {"set time %d %d",             C_SetTime},
    {"spawnmass giga %d",          C_SpawnMassGiga},
    {"spawnmass %d",               C_SpawnMass},
    {"toggle desktop",             C_ToggleDesktop},
    {"toggle freepoints",          C_ToggleFreepoints},
    {"toggle screen",              C_NoSupport},
    {"toggle time",                C_ToggleTime},
    {"toggle wayboxes",            C_NoSupport},
    {"toggle waynet",              C_ToggleWaynet},
    {"version",                    C_Version},
    {"zstartrain",                 C_NoSupport},
    {"zstartsnow",                 C_NoSupport},
    {"ztimer multiplier %f",       C_TimeMultiplyer},
    {"ztimer realtime",            C_TimeRealtime},
    {"ztoggle helpervisuals",      C_NoSupport},
    {"ztoggle showzones",          C_NoSupport},
    {"ztrigger %s",                C_ZTrigger},
    {"zuntrigger %s",              C_ZUntrigger},

    {"cheat full",                 C_CheatFull},
    {"cheat god",                  C_CheatGod},
    {"kill",                       C_Kill},

    {"aigoto %s",                  C_AiGoTo},
    {"goto waypoint %s",           C_GoToWayPoint},
    {"goto pos %f %f %f",          C_GoToPos},
    {"goto vob %c %d",             C_GoToVob},
    {"goto camera",                C_GoToCamera},

    {"camera autoswitch",          C_CamAutoswitch},
    {"camera mode",                C_CamMode},
    {"toggle camdebug",            C_ToggleCamDebug},
    {"toggle camera",              C_ToggleCamera},
    {"toggle inertiatarget",       C_ToggleInertia},
    {"ztoggle timedemo",           C_ZToggleTimeDemo},
    {"insert %c",                  C_Insert},

    {"debug damage",               C_NoSupport},
    {"edit abilities",             C_NoSupport},
    {"edit ai",                    C_NoSupport},
    {"edit camera",                C_NoSupport},
    {"edit focus",                 C_NoSupport},
    {"edit fx",                    C_NoSupport},
    {"edit sound",                 C_NoSupport},
    {"edit species",               C_NoSupport},
    {"firstperson",                C_FirstPerson},
    {"hero export %s",             C_NoSupport},
    {"hero import %s",             C_NoSupport},
    {"load position %s",           C_LoadPosition},
    {"save position %s",           C_SavePosition},
    {"play sound %s",              C_NoSupport},
    {"play theme %s",              C_NoSupport},
    {"play video %s",              C_PlayVideo},
    {"set guild %s",               C_SetGuild},
    {"set modelfatness %f",        C_SetFatness},
    {"set permattitude %s",        C_SetAttitude},
    {"toggle music",               C_ToggleMusic},
    {"toggle musiccontrol",        C_NoSupport},
    {"toggle noclip",              C_NoClip},
    {"toggle turns",               C_NoSupport},
    };
  }

Marvin::CmdVal Marvin::isMatch(std::string_view inp, const Cmd& cmd) const {
  std::string_view ref  = cmd.cmd;
  CmdVal           ret  = C_Invalid;
  int              argc = 0;

  while(!ref.empty()) {
    size_t wr = ref.find(' ');
    if(wr==std::string_view::npos)
      wr = ref.size();
    size_t wi = inp.find(' ');
    if(wi==std::string_view::npos)
      wi = inp.size();

    auto wref = ref.substr(0,wr);
    auto winp = inp.substr(0,wi);

    bool fullword = true;
    if(wref=="%c")
      wref = completeInstanceName(winp,fullword);
    else if(wref=="%v")
      wref = completeInstanceName(winp,fullword);
    else if(wref=="%s")
      wref = winp;
    else if(wref=="%f" || wref=="%d")
      wref = winp;

    if(!compareNoCase(wref,winp)) {
      if(!startsWith(wref,winp))
        return C_Invalid;
      ret.cmd      = cmd;
      ret.cmd.type = C_Incomplete;
      ret.complete = wref.substr(winp.size());
      ret.fullword = fullword;
      return ret;
      }

    if(ref[0]=='%' && argc<4) {
      ret.argv[argc] = wref;
      ++argc;
      }

    if(ref.size()==wr) {
      if(inp.size()!=winp.size())
        return C_Extra;
      break;
      }

    if(inp.size()==wr)
      return C_Incomplete;

    ref = ref.substr(wr+1);
    inp = inp.substr(std::min(wi+1,inp.size()));
    while(inp.size()>0 && inp[0]==' ')
      inp = inp.substr(1);
    }

  ret.cmd = cmd;
  return ret;
  }

Marvin::CmdVal Marvin::recognize(std::string_view inp) {
  while(inp.size()>0 && inp.back()==' ')
    inp = inp.substr(0,inp.size()-1);
  while(inp.size()>0 && inp[0]==' ')
    inp = inp.substr(1);

  if(inp.size()==0)
    return C_None;

  CmdVal suggestion = C_Invalid;

  for(auto& i:cmd) {
    auto m = isMatch(inp,i);
    if(m.cmd.type==C_Invalid)
      continue;
    if(m.cmd.type!=C_Incomplete)
      return m;
    if(suggestion.cmd.type==C_Incomplete) {
      if(suggestion.cmd.cmd!=m.cmd.cmd && suggestion.complete!=m.complete)
        return C_Incomplete; // multiple distinct commands do match - no suggestion
      suggestion = m;
      continue;
      }
    suggestion = m;
    }

  return suggestion;
  }

bool Marvin::autoComplete(std::string& v) {
  auto ret = recognize(v);
  if(ret.cmd.type==C_Incomplete && !ret.complete.empty()) {
    for(auto& i:ret.complete)
      v.push_back(i);
    if(ret.fullword)
      v.push_back(' ');
    return true;
    }
  return false;
  }

bool Marvin::exec(std::string_view v) {
  auto ret = recognize(v);
  switch(ret.cmd.type) {
    case C_None:
      return true;
    case C_Incomplete:
    case C_Invalid:
    case C_Extra:
      return false;
    case C_CheatFull:{
      if(auto pl = Gothic::inst().player()) {
        pl->changeHitpoints(pl->attribute(ATR_HITPOINTSMAX));
        }
      return true;
      }
    case C_CheatGod: {
      auto& fnt = Resources::font(1.0);
      if(Gothic::inst().isGodMode()) {
        Gothic::inst().setGodMode(false);
        Gothic::inst().onPrintScreen("Godmode off",2,4,1,fnt);
        } else {
        Gothic::inst().setGodMode(true);
        Gothic::inst().onPrintScreen("Godmode on",2,4,1,fnt);
        }
      return true;
      }
    case C_Kill: {
      Npc* player = Gothic::inst().player();
      if(player==nullptr || player->target()==nullptr)
        return false;
      auto target = player->target();
      target->changeHitpoints(-target->attribute(ATR_HITPOINTSMAX));
      return true;
      }
    case C_AiGoTo: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      if(world==nullptr || player==nullptr || !player->setInteraction(nullptr))
        return false;
      auto wpoint = world->findPoint(ret.argv[0]);
      if(wpoint==nullptr)
        return false;
      player->aiPush(AiQueue::aiGoToPoint(*wpoint));
      return true;
      }
    case C_GoToPos: {
      Npc* player = Gothic::inst().player();
      if(player==nullptr || !player->setInteraction(nullptr))
        return false;
      int c[3] = {};
      for(int i=0; i<3; ++i) {
        if(!fromString(ret.argv[i], c[i]))
          return false;
        }
      player->setPosition(float(c[0]),float(c[1]),float(c[2]));
      player->updateTransform();
      Gothic::inst().camera()->reset(player);
      return true;
      }
    case C_GoToWayPoint: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      if(world==nullptr || player==nullptr || !player->setInteraction(nullptr))
        return false;
      auto wpoint = world->findPoint(ret.argv[0]);
      if(wpoint==nullptr)
        return false;
      player->setPosition(wpoint->position());
      player->updateTransform();
      Gothic::inst().camera()->reset(player);
      return true;
      }
    case C_GoToVob: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      auto   c      = Gothic::inst().camera();
      if(world==nullptr || c==nullptr || player==nullptr)
        return false;
      size_t n = 1;
      if(!ret.argv[1].empty() && !fromString(ret.argv[1], n)) {
        return false;
        }
      return goToVob(*world,*player,*c,ret.argv[0],--n);
      }
    case C_GoToCamera: {
      auto c      = Gothic::inst().camera();
      Npc* player = Gothic::inst().player();
      if(c==nullptr || player==nullptr)
        return false;
      auto pos = c->destTarget();
      player->setPosition(pos.x,pos.y,pos.z);
      player->updateTransform();
      c->reset();
      return true;
      }
    case C_ToggleFrame:{
      Gothic::inst().setFRate(!Gothic::inst().doFrate());
      return true;
      }
    case C_ToggleShowRay:{
      Gothic::inst().setVobRays(!Gothic::inst().doVobRays());
      return true;
      }
    case C_ToggleVobBox:{
      Gothic::inst().setVobBox(!Gothic::inst().doVobBox());
      return true;
      }
    case C_ToggleTime:{
      Gothic::inst().setClock(!Gothic::inst().doClock());
      return true;
      }
    case C_TimeMultiplyer: {
      if(auto g = Gothic::inst().gameSession()) {
        float mul = 1;
        if(!fromString(ret.argv[0], mul))
          return false;
        mul = std::max(mul, 0.f);
        g->setTimeMultiplyer(mul);
        return true;
        }
      return false;
      }
    case C_TimeRealtime:{
      if(auto g = Gothic::inst().gameSession()) {
        g->setTimeMultiplyer(1);
        return true;
        }
      return false;
      }
    case C_CamAutoswitch:
      return true;
    case C_CamMode:
      return true;
    case C_ToggleCamDebug:
      if(auto c = Gothic::inst().camera())
        c->toggleDebug();
      return true;
    case C_ToggleCamera: {
      if(auto c = Gothic::inst().camera())
        c->setToggleEnable(!c->isToggleEnabled());
      return true;
      }
    case C_ToggleInertia: {
      if(auto c = Gothic::inst().camera())
        c->setInertiaTargetEnable(!c->isInertiaTargetEnabled());
      return true;
      }
    case C_ZToggleTimeDemo: {
      World* world = Gothic::inst().world();
      if(world==nullptr)
        return false;
      const TriggerEvent evt("TIMEDEMO","",world->tickCount(),TriggerEvent::T_Trigger);
      world->triggerEvent(evt);
      return true;
      }
    case C_ToggleDesktop: {
      Gothic::inst().toggleDesktop();
      return true;
      }
    case C_ZTrigger: {
      World* world = Gothic::inst().world();
      if(world==nullptr)
        return false;
      const TriggerEvent evt(std::string(ret.argv[0]),"",world->tickCount(),TriggerEvent::T_Trigger);
      world->triggerEvent(evt);
      return true;
      }
    case C_ZUntrigger: {
      World* world = Gothic::inst().world();
      if(world==nullptr)
        return false;
      const TriggerEvent evt(std::string(ret.argv[0]),"",world->tickCount(),TriggerEvent::T_Untrigger);
      world->triggerEvent(evt);
      return true;
      }
    case C_Insert: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      if(world==nullptr || player==nullptr)
        return false;
      return addItemOrNpcBySymbolName(world, ret.argv[0], player->position());
      }
    case C_SetTime: {
      World* world = Gothic::inst().world();
      if(world==nullptr)
        return false;
      return setTime(*world, ret.argv[0], ret.argv[1]);
      }
    case C_PlayAni: {
      Npc*   player = Gothic::inst().player();
      if(player==nullptr)
        return false;
      return player->playAnimByName(ret.argv[0], BS_NONE) != nullptr;
      }

    case C_NoSupport:
      print("command of original game, not available in this engine");
      return true;
    case C_Version:
      print(Gothic::inst().sagaPart()==1 ? "Gothic - 1.08k" : "Gothic II - 2.6");
      return true;
    case C_FirstPerson: {
      auto c = Gothic::inst().camera();
      if(c==nullptr)
        return false;
      c->setFirstPerson(!c->isFirstPerson());
      return true;
      }
    case C_NoClip:
      Camera::noClip = !Camera::noClip;
      print(Camera::noClip ? "Camera collision disabled" : "Camera collision enabled");
      return true;
    case C_ToggleWaynet:
      WayMatrix::showWaynet = !WayMatrix::showWaynet;
      return true;
    case C_ToggleFreepoints:
      WayMatrix::showFreepoints = !WayMatrix::showFreepoints;
      return true;
    case C_ToggleMusic:
      GameMusic::inst().setEnabled(!GameMusic::inst().isEnabled());
      return true;
    case C_PlayVideo: {
      std::string name(ret.argv[0]);
      if(name.empty())
        return false;
      if(name.find('.')==std::string::npos)
        name += ".bik";
      Gothic::inst().onVideo(name);
      return true;
      }
    case C_SaveGame:
    case C_LoadGame: {
      int slot = 0;
      if(Gothic::inst().player()==nullptr || !fromString(ret.argv[0],slot) || slot<0 || slot>15)
        return false;
      const std::string file = CommandLine::saveFile(slot);
      if(ret.cmd.type==C_LoadGame) {
        Gothic::inst().load(file);
        return true;
        }
      if(!Gothic::inst().isInGameAndAlive() || Gothic::inst().isInDialog())
        return false;
      Gothic::inst().save(file,string_frm("Marvin ",slot));
      return true;
      }
    case C_SavePosition: {
      Npc* player = Gothic::inst().player();
      if(player==nullptr || ret.argv[0].empty())
        return false;
      positions[std::string(ret.argv[0])] = player->position();
      return true;
      }
    case C_LoadPosition: {
      Npc* player = Gothic::inst().player();
      auto p      = positions.find(std::string(ret.argv[0]));
      if(player==nullptr || p==positions.end() || !player->setInteraction(nullptr))
        return false;
      player->setPosition(p->second);
      player->updateTransform();
      Gothic::inst().camera()->reset(player);
      return true;
      }
    case C_SpawnMass:
    case C_SpawnMassGiga: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      if(world==nullptr || player==nullptr)
        return false;
      return spawnMass(*world,*player,ret.argv[0],ret.cmd.type==C_SpawnMassGiga);
      }
    case C_SetGuild: {
      World* world  = Gothic::inst().world();
      Npc*   player = Gothic::inst().player();
      if(world==nullptr || player==nullptr)
        return false;
      return setGuild(*world,*player,ret.argv[0]);
      }
    case C_SetFatness: {
      Npc*  player = Gothic::inst().player();
      float f      = 0;
      if(player==nullptr || std::from_chars(ret.argv[0].data(),ret.argv[0].data()+ret.argv[0].size(),f).ec!=std::errc())
        return false;
      player->setFatness(f);
      return true;
      }
    case C_SetAttitude: {
      Npc* player = Gothic::inst().player();
      Npc* npc    = player!=nullptr ? player->target() : nullptr;
      if(npc==nullptr)
        return false;
      const std::pair<std::string_view,Attitude> att[] = {{"hostile",ATT_HOSTILE},{"angry",ATT_ANGRY},{"neutral",ATT_NEUTRAL},{"friendly",ATT_FRIENDLY}};
      for(auto& i:att)
        if(compareNoCase(i.first,ret.argv[0])) {
          npc->setAttitude(i.second);
          npc->setTempAttitude(i.second);
          return true;
          }
      return false;
      }
    }

  return true;
  }

bool Marvin::addItemOrNpcBySymbolName(World* world, std::string_view name, const Tempest::Vec3& at) {
  auto&  sc  = world->script();
  size_t id  = sc.findSymbolIndex(name);
  if(id==size_t(-1))
    return false;

  auto*  sym = sc.findSymbol(id);
  if(sym==nullptr || sym->parent()==uint32_t(-1))
    return false;

  if(sym->type()!=zenkit::DaedalusDataType::INSTANCE || sym->address()==0)
    return false;

  const auto* cls = sym;
  while(cls!=nullptr && cls->parent()!=uint32_t(-1)) {
    cls = sc.findSymbol(cls->parent());
    }

  if(cls==nullptr)
    return false;

  if(cls->name()=="C_NPC")
    return (world->addNpc(id, at)!=nullptr);
  if(cls->name()=="C_ITEM")
    return (world->addItem(id, at)!=nullptr);
  return false;
  }

bool Marvin::spawnMass(World& world, Npc& player, std::string_view count, bool giga) {
  static const char* small[] = {"WOLF","SCAVENGER","MOLERAT","BLOODFLY","GIANT_RAT","WARAN","LURKER","SNAPPER","MINECRAWLER"};
  static const char* large[] = {"TROLL","SHADOWBEAST","FIREWARAN","SWAMPSHARK","DRAGONSNAPPER","STONEGOLEM","FIREGOLEM","ICEGOLEM"};
  int num = 0;
  if(!fromString(count,num) || num<=0)
    return false;
  num = std::min(num,100);

  std::vector<size_t> inst;
  auto add = [&](const char* name) {
    const size_t id = world.script().findSymbolIndex(name);
    if(id!=size_t(-1))
      inst.push_back(id);
    };
  if(giga) {
    for(auto i:large)
      add(i);
    } else {
    for(auto i:small)
      add(i);
    }
  if(inst.empty())
    return false;

  for(int i=0; i<num; ++i) {
    const float a   = float(world.script().rand(360))*float(M_PI)/180.f;
    const float r   = 500.f + float(world.script().rand(1500));
    auto        pos = player.position() + Tempest::Vec3(std::cos(a)*r,300,std::sin(a)*r);
    auto        ray = world.physic()->landRay(pos);
    if(ray.hasCol)
      pos = ray.v;
    world.addNpc(inst[world.script().rand(uint32_t(inst.size()))],pos);
    }
  return true;
  }

bool Marvin::setGuild(World& world, Npc& player, std::string_view name) {
  auto* g  = world.script().findSymbol("TXT_GUILDS");
  int   id = -1;
  if(name.empty() || g==nullptr)
    return false;
  if(std::isdigit(uint8_t(name[0])))
    fromString(name,id); else
    for(uint16_t i=0; i<g->count() && i<GIL_SEPERATOR_HUM; ++i)
      if(startsWith(g->get_string(i),name)) {
        id = i;
        break;
        }
  if(id<0 || id>=GIL_SEPERATOR_HUM || id>=int(g->count()))
    return false;
  player.handle().guild = id;
  player.setTrueGuild(id);
  print(g->get_string(uint16_t(id)));
  return true;
  }

bool Marvin::setTime(World& world, std::string_view hh, std::string_view mm) {
  int hv = 0, mv = 0;

  auto err = std::from_chars(hh.data(), hh.data()+hh.size(), hv, 10).ec;
  if(err!=std::errc())
    return false;

  err = std::from_chars(mm.data(), mm.data()+mm.size(), mv, 10).ec;
  if(err!=std::errc()) {
    mv = 0;
    }

  if(hv<0 || hv>=24 || mv<0 || mv>=60)
    return false;

  world.setDayTime(hv,mv);
  return true;
  }

bool Marvin::goToVob(World& world, Npc& player, Camera& c, std::string_view name, size_t n) {
  auto&  sc = world.script();
  size_t id = sc.findSymbolIndex(name);
  if(id==size_t(-1))
    return false;

  Tempest::Vec3 pos;
  if(auto npc = world.findNpcByInstance(id,n))
     pos = npc->position();
  else if(auto it = world.findItemByInstance(id,n))
     pos = it->position();
  else
    return false;

  if(!player.setInteraction(nullptr))
    return false;
  player.setPosition(pos);
  player.updateTransform();
  c.reset();
  return true;
  }

std::string_view Marvin::completeInstanceName(std::string_view inp, bool& fullword) const {
  World* world  = Gothic::inst().world();
  if(world==nullptr || inp.size()==0)
    return "";

  auto&            sc    = world->script();
  std::string_view match = "";
  for(size_t i=0; i<sc.symbolsCount(); ++i) {
    auto*  sym  = sc.findSymbol(i);
    auto   name = std::string_view(sym->name());
    if(!startsWith(name,inp))
      continue;

    if(match.empty()) {
      match   = name;
      fullword = true;
      continue;
      }
    if(name.size()>match.size())
      name = name.substr(0,match.size());
    for(size_t i=0; i<name.size(); ++i) {
      int n = std::tolower(name [i]);
      int m = std::tolower(match[i]);
      if(m!=n) {
        name     = name.substr(0,i);
        fullword = false;
        break;
        }
      }
    match = name;
    }
  return match;
  }
