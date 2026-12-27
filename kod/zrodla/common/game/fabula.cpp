#include "fabula.h"

#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <sstream>

#include "game/pastatexts.h"
#include "game/questlog.h"
#include "game/serialize.h"
#include "physics/dynamicworld.h"
#include "utils/fileutil.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"
#include "commandline.h"
#include "gothic.h"

#if defined(_WIN32)
#include <windows.h>
#endif

using namespace Tempest;

// camps on the plateau behind the palisade (x,z): there are no waypoints
static const Vec2 hordeCamps[] = {
  {17500, -8000}, {20000,-12000}, {22000,-11500}, {21000, -8500}, {22500, -5500},
  {20000, -4000}, {18500, -3000}, {24500,-10500}, {23000, -8500}, {24000, -7000},
  };

static const float gapRadius = 170.f;

static std::string readText(const std::u16string& path) {
  RFile       f(path);
  std::string txt(f.size(),'\0');
  txt.resize(f.read(txt.data(),txt.size()));
  return txt;
  }

std::u16string Fabula::basePath() {
#if defined(_WIN32)
  wchar_t     path[2048] = {};
  const DWORD len        = GetModuleFileNameW(nullptr,path,2047);
  std::u16string exe(reinterpret_cast<const char16_t*>(path),len);
  return exe.substr(0,exe.find_last_of(u"\\/")+1)+u"fabula/";
#else
  return u"fabula/";
#endif
  }

std::u16string Fabula::rootPath() {
  static const std::u16string path = []() {
    const auto base = basePath();
    int        best = 0;
    try {
      if(FileUtil::exists(base+u"numer.txt"))
        best = std::atoi(readText(base+u"numer.txt").c_str());
      if(best<=0)
        for(auto& i:std::filesystem::directory_iterator(std::filesystem::path(base))) {
          const auto name = i.path().filename().string();
          if(i.is_directory() && name.size()>1 && name[0]=='v')
            best = std::max(best,std::atoi(name.c_str()+1));
          }
      }
    catch(...) {
      Log::e("[fabula] unable to find version of the story");
      }
    Log::i("[fabula] version ",best);
    std::u16string num;
    for(auto c:std::to_string(best))
      num.push_back(char16_t(c));
    return base+u"v"+num+u"/";
    }();
  return path;
  }

bool Fabula::isEnabled() {
  static const bool on = Gothic::settingsGetI("SAGA","bezHistorii")==0;
  return on;
  }

bool Fabula::isPastaStory() {
  // game reads it only once: version can't be changed, while game is running
  static const bool pasta = []() {
    if(auto* env = std::getenv("SAGA_OPOWIESC"))
      return std::string_view(env)!="czysta";
    const auto path = basePath()+u"wybor.txt";
    if(!FileUtil::exists(path))
      return true;
    try {
      RFile       f(path);
      std::string txt(f.size(),'\0');
      txt.resize(f.read(txt.data(),txt.size()));
      return txt.find("czysta")==std::string::npos;
      }
    catch(...) {
      return true;
      }
    }();
  return pasta;
  }

std::u16string Fabula::storyPath() {
  return rootPath() + (isPastaStory() ? u"opowiesci/pasty/" : u"opowiesci/czysta/");
  }

Fabula::Fabula(GameScript& owner) : owner(owner), watki(owner,*this), kuznia(owner,*this) {
  loadConfig();
  garond = owner.findSymbolIndex("PAL_250_GAROND");
  nugget = owner.findSymbolIndex("ITMI_NUGGET");
  // ore of part 1, if scripts have a separate item for it
  colonyNugget = owner.findSymbolIndex("G1_ITMINUGGET");
  }

void Fabula::loadConfig() {
  const auto path = rootPath() + u"ustawienia.txt";
  if(!FileUtil::exists(path))
    return;

  std::string txt;
  try {
    RFile f(path);
    txt.resize(f.size());
    txt.resize(f.read(txt.data(),txt.size()));
    }
  catch(...) {
    Log::e("[fabula] unable to read settings");
    return;
    }

  auto read = [&](std::string_view key, int32_t& out, int32_t min, int32_t max) {
    const auto at = ("\n"+txt).find("\n"+std::string(key)+"=");
    if(at!=std::string::npos)
      out = std::clamp(std::atoi(txt.c_str()+at+key.size()+1),min,max);
    };
  read("cena",    cfg.price,    0,1000);
  read("oddanie_zloto",cfg.giftPrice,0,1000);
  read("oddanie_pd",   cfg.giftXp,   0,1000);
  read("skrzynia",cfg.crateSize,1,100000);
  read("prog1",   cfg.stage[0], 1,100000);
  read("prog2",   cfg.stage[1], cfg.stage[0],100000);
  read("prog3",   cfg.stage[2], cfg.stage[1],100000);
  read("prog4",   cfg.stage[3], cfg.stage[2],100000);
  read("orkowie", cfg.orcs,     0,300);
  }

void Fabula::save(Serialize& fout) const {
  const int32_t version = 5;
  fout.write(version,ore,stage,horde,reported,started,spawned,gapMarked,barrier,cfg.crateSize);
  watki.save(fout);
  kuznia.save(fout);
  fout.write(uint32_t(absent.size()));
  for(auto& i:absent)
    fout.write(i.id,i.at);
  }

void Fabula::load(Serialize& fin) {
  int32_t version = 0;
  fin.read(version,ore,stage,horde,reported,started,spawned,gapMarked);
  if(version>=3)
    fin.read(barrier);
  // size of a crate was 10, then 50: number of crates stays the same
  int32_t size = version==1 ? 50 : 10;
  if(version>=4)
    fin.read(size);
  if(version>=2)
    watki.load(fin);
  if(version>=4)
    kuznia.load(fin);
  else if(stage>=1)
    kuznia.setLegacy();
  if(version>=5) {
    uint32_t cnt = 0;
    fin.read(cnt);
    absent.resize(cnt);
    for(auto& i:absent)
      fin.read(i.id,i.at);
    }
  if(size>0 && size!=cfg.crateSize) {
    ore = int32_t(int64_t(ore)*cfg.crateSize/size);
    kuznia.scaleOre(cfg.crateSize,size);
    Log::i("[fabula] crate ",size," -> ",cfg.crateSize,", ore ",ore);
    }
  }

int32_t Fabula::crates() const {
  return ore/cfg.crateSize;
  }

int32_t Fabula::missing() const {
  return std::max(0,cfg.stage[3]*cfg.crateSize-ore);
  }

int32_t Fabula::chapter() const {
  auto* s = owner.findSymbol("KAPITEL");
  return s!=nullptr ? s->get_int() : 0;
  }

bool Fabula::isValley() const {
  std::string name(owner.world().name());
  for(auto& c:name)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return name=="oldworld.zen";
  }

std::string Fabula::text(std::string_view id, Args args) const {
  std::string ret(owner.messageByName(id));
  for(auto& [key,val]:args) {
    const char tag[] = {'{',key,'}',0};
    for(auto at=ret.find(tag); at!=std::string::npos; at=ret.find(tag))
      ret.replace(at,3,std::to_string(val));
    }
  return ret;
  }

// saves of the game without this story: only the chronicle tells about it
bool Fabula::isEarlyVisit() const {
  auto& log = owner.questLog();
  for(size_t i=0; i<log.questCount(); ++i)
    for(auto& e:log.quest(i).entry)
      if(e.find("nad placem wymian")!=std::string::npos)
        return true;
  return false;
  }

void Fabula::setBarrier(bool b) {
  barrier = b ? 1 : 0;
  Log::i("[fabula] barrier ",barrier);
  }

// bariera_postacie.txt: people, who are still in the colony; bariera_dialogi.txt: talks about things, nobody knows yet
void Fabula::loadBarrier() {
  auto read = [this](std::u16string_view name, std::vector<uint32_t>& out) {
    try {
      std::istringstream in(readText(name.find(u'/')!=std::u16string_view::npos ? std::u16string(name) : rootPath()+std::u16string(name)));
      for(std::string l; std::getline(in,l); ) {
        while(!l.empty() && (l.back()=='\r' || l.back()==' '))
          l.pop_back();
        if(l.empty() || l[0]=='#')
          continue;
        const size_t id = owner.findSymbolIndex(l);
        if(id==size_t(-1))
          Log::e("[fabula] unknown name: ",l); else
          out.push_back(uint32_t(id));
        }
      }
    catch(...) {
      Log::e("[fabula] unable to read list for the time of the barrier");
      }
    std::sort(out.begin(),out.end());
    };
  read(u"bariera_postacie.txt",hiddenNpc);
  read(u"bariera_dialogi.txt", hiddenInfo);
  // talks, that have own lines for this time
  const auto shown = std::u16string(CommandLine::inst().rootPath())+u"pasty_rozdzial0/odkryte.txt";
  if(isPastaStory() && Gothic::settingsGetI("SAGA","oryginalneTeksty")==0 && FileUtil::exists(shown)) {
    std::vector<uint32_t> open;
    read(shown,open);
    std::erase_if(hiddenInfo,[&](uint32_t i) { return std::binary_search(open.begin(),open.end(),i); });
    }
  Log::i("[fabula] barrier stands: people ",hiddenNpc.size()," talks ",hiddenInfo.size());
  }

auto Fabula::barrierPeople() -> const std::vector<uint32_t>& {
  if(hiddenNpc.empty())
    loadBarrier();
  return hiddenNpc;
  }

void Fabula::tickBarrier() {
  // scripts may insert people later, so it has to be checked all the time
  const uint64_t now = owner.tickCount();
  if(barrierTime!=0 && now>=barrierTime && now<barrierTime+500)
    return;
  barrierTime = now;
  if(hiddenNpc.empty())
    loadBarrier();

  auto&             world = owner.world();
  std::vector<Npc*> out;
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* n = world.npcById(i); n!=nullptr && !n->isPlayer() && std::binary_search(hiddenNpc.begin(),hiddenNpc.end(),uint32_t(n->instanceSymbol())))
      out.push_back(n);
  for(auto* n:out) {
    if(isValley() && !n->isDead())
      absent.push_back({uint32_t(n->instanceSymbol()),std::string(n->handle().wp)});
    world.removeNpc(*n);
    }
  if(!out.empty())
    Log::i("[fabula] still in the colony: ",out.size());
  }

bool Fabula::isHiddenInfo(size_t info) const {
  return isBarrier() && std::binary_search(hiddenInfo.begin(),hiddenInfo.end(),uint32_t(info));
  }

int32_t Fabula::talkChapter() const {
  return isBarrier() ? 0 : std::max(1,chapter());
  }

auto Fabula::progress() const -> std::vector<std::string> {
  if(!isEnabled())
    return {};
  if(barrier==1)
    return {"P_BARIERA"};
  return watki.progress();
  }

void Fabula::tickAbsent() {
  if(absent.empty() || !isValley())
    return;
  auto& world = owner.world();
  for(auto& i:absent)
    if(world.addNpc(size_t(i.id),i.at)==nullptr)
      Log::e("[fabula] unable to bring ",i.id," to the valley");
  Log::i("[fabula] came to the valley: ",absent.size());
  absent.clear();
  }

void Fabula::tick() {
  // who is in Khorinis does not depend on settings of the story
  if(barrier<0)
    setBarrier(isEarlyVisit());
  PastaTexts::setChapterZero(barrier==1 && Gothic::inst().sagaPart()==2);
  if(barrier==1) {
    tickBarrier();
    } else {
    tickAbsent();
    }
  if(!isEnabled())
    return;
  watki.tick();
  if(barrier==1 && !isValley())
    return;
  kuznia.tick(isValley());
  if(garond==size_t(-1) || owner.world().player()==nullptr || !isValley())
    return;
  if(!spawned)
    spawnHorde();
  if(stage>=2)
    tickGap();
  }

void Fabula::spawnHorde() {
  spawned = true;

  auto&        world   = owner.world();
  const size_t warrior = owner.findSymbolIndex("ORCWARRIOR_REST");
  const size_t elite   = owner.findSymbolIndex("ORCELITE_REST");
  const size_t shaman  = owner.findSymbolIndex("ORCSHAMAN_SIT");
  if(warrior==size_t(-1) || elite==size_t(-1) || shaman==size_t(-1)) {
    Log::e("[fabula] no scripts for the horde");
    return;
    }

  const auto    names = hordeNames();
  const int32_t camps = int32_t(std::size(hordeCamps));
  for(int32_t i=0; i<cfg.orcs; ++i) {
    const int    kind = i%20==7 ? 2 : (i%8==3 ? 1 : 0);
    const size_t inst = kind==2 ? shaman : (kind==1 ? elite : warrior);
    const int    ring = i/camps;
    const auto&  c    = hordeCamps[i%camps];
    const Vec3   top  = Vec3(c.x,4000,c.y);
    const auto   land = world.physic()->ray(top,top-Vec3(0,8000,0));
    if(!land.hasCol)
      continue;

    auto* npc = world.addNpc(inst,land.v);
    if(npc==nullptr)
      continue;
    owner.fixNpcPosition(*npc,float(ring*137),float(150+ring*45));
    // the name is stored in a save file: horde is recognized by it
    npc->handle().name[0] = names[size_t(kind)];
    // nearest way-point is on the other side of the palisade
    npc->handle().wp      = "";
    npc->attachToPoint(nullptr);
    ++horde;
    }
  Log::i("[fabula] horde: ",horde," orcs");
  }

std::array<std::string,3> Fabula::hordeNames() const {
  return {text("FABULA_ORK"),text("FABULA_ORK_ELITA"),text("FABULA_ORK_SZAMAN")};
  }

bool Fabula::isHorde(const Npc& npc) const {
  if(!spawned || npc.isPlayer())
    return false;
  const auto names = hordeNames();
  return std::find(names.begin(),names.end(),npc.displayName())!=names.end();
  }

bool Fabula::findGap(Vec3& outside, Vec3& inside) const {
  auto& world = owner.world();
  auto* wp    = world.findPoint("OW_ORCBARRIER_12",false);
  if(wp==nullptr)
    return false;
  const auto from = wp->position()+Vec3(0,150,0);
  const auto wall = world.physic()->ray(from,from+Vec3(2000,0,0));
  if(!wall.hasCol)
    return false;

  auto land = [&](float dx, Vec3& out) {
    const auto p  = wall.v+Vec3(dx,300,0);
    const auto rc = world.physic()->ray(p,p-Vec3(0,1500,0));
    out = rc.v;
    return rc.hasCol;
    };
  return land(-150,outside) && land(500,inside);
  }

void Fabula::tickGap() {
  Vec3 at[2];
  auto& world = owner.world();
  auto* pl    = world.player();
  if(pl->isDead() || world.isInDialog() || !findGap(at[0],at[1])) {
    gapTime = 0;
    return;
    }

  if(!gapMarked) {
    // torch on the ground shows the way
    const size_t torch = owner.findSymbolIndex("ITLSTORCHBURNING");
    if(torch!=size_t(-1))
      world.addItem(torch,at[0]+Vec3(-60,20,120));
    gapMarked = true;
    }

  int side = -1;
  for(int i=0; i<2; ++i)
    if((pl->position()-at[i]).length()<gapRadius)
      side = i;
  if(side<0) {
    gapUsed = false;
    gapTime = 0;
    return;
    }
  if(gapUsed)
    return;

  // hero has to stand for a moment
  if(gapTime==0) {
    gapTime = owner.tickCount();
    Gothic::inst().onPrint(text("FABULA_P_WYRWA"));
    }
  if(owner.tickCount()-gapTime<1500)
    return;
  pl->setPosition(at[1-side]);
  pl->updateTransform();
  gapUsed = true;
  gapTime = 0;
  Log::i("[fabula] hero goes trough the palisade: ",side==0 ? "in" : "out");
  }

int32_t Fabula::hordeAlive() const {
  auto&   world = owner.world();
  int32_t ret   = 0;
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* npc = world.npcById(i); npc!=nullptr && !npc->isDead() && isHorde(*npc))
      ++ret;
  return ret;
  }

void Fabula::option(std::vector<GameScript::DlgChoice>& out, std::string_view id, Fn fn, int32_t sort) {
  GameScript::DlgChoice ch;
  ch.title    = text(id);
  ch.scriptFn = fn;
  ch.handle   = &menu;
  ch.sort     = sort;
  out.push_back(std::move(ch));
  }

void Fabula::addChoices(Npc& npc, Npc& player, std::vector<GameScript::DlgChoice>& out) {
  if(!isEnabled())
    return;
  watki.addChoices(npc,player,out);
  if(barrier==1 || npc.instanceSymbol()!=garond || chapter()<2)
    return;
  menu.choices.clear();
  if(oreCount(player)>0 && missing()>0)
    option(out,started ? "FABULA_M_ZNOWU" : "FABULA_M_RUDA",F_Ore,5);
  if(started)
    option(out,"FABULA_M_STAN",F_State,6);
  if(stage>=2 && reported<2)
    option(out,"FABULA_M_HORDA",F_Horde,7);
  }

void Fabula::oreMenu(Npc& player) {
  menu.choices.clear();
  const auto have = oreCount(player);
  auto       add  = [&](std::string title, Fn fn) {
    zenkit::IInfoChoice c {};
    c.text     = std::move(title);
    c.function = int32_t(fn);
    menu.choices.push_back(std::move(c));
    };

  const std::pair<int32_t,Fn> sale[] = {{1,F_Sell1},{10,F_Sell10},{100,F_Sell100},{1000,F_Sell1000}};
  int32_t last = 0;
  for(auto& [count,fn]:sale)
    if(have>=count && last<missing()) {
      // Garond takes only as much, as king has ordered
      last = std::min(count,missing());
      add(text("FABULA_M_SPRZEDAJ",{{'n',last},{'z',last*cfg.price}}),fn);
      }
  const int32_t one = giftSize(player,false), all = giftSize(player,true);
  if(one>0)
    add(text("FABULA_M_SKRZYNIA",{{'n',one},{'z',one*cfg.giftPrice},{'p',one*cfg.giftXp}}),F_Crate);
  if(all>one)
    add(text("FABULA_M_SKRZYNIE",{{'n',all},{'z',all*cfg.giftPrice},{'p',all*cfg.giftXp}}),F_AllCrates);
  if(!menu.choices.empty())
    add(text("FABULA_M_WROC"),F_Back);
  }

bool Fabula::exec(const GameScript::DlgChoice& dlg, Npc& player, Npc& npc) {
  if(!isEnabled())
    return false;
  if(watki.exec(dlg,player,npc))
    return true;
  if(dlg.handle!=&menu)
    return false;

  menu.choices.clear();
  switch(dlg.scriptFn) {
    case F_Ore:
      if(!started) {
        started = true;
        say(player,npc,"DIA_Fabula_Garond_Ruda_15_00");
        for(auto i:{"DIA_Fabula_Garond_Ruda_10_01","DIA_Fabula_Garond_Ruda_10_02","DIA_Fabula_Garond_Ruda_10_03",
                    "DIA_Fabula_Garond_Ruda_10_04","DIA_Fabula_Garond_Ruda_10_05"})
          say(npc,player,i);
        journal("FABULA_T_RUDA","FABULA_D_START",{{'n',cfg.crateSize},{'m',cfg.stage[3]}});
        } else {
        say(player,npc,"DIA_Fabula_Garond_Znowu_15_00");
        say(npc,player,"DIA_Fabula_Garond_Znowu_10_01");
        }
      oreMenu(player);
      break;
    case F_State:
      say(player,npc,"DIA_Fabula_Garond_Stan_15_00");
      say(npc,player,stage>=4 ? "DIA_Fabula_Garond_StanKomplet_10_01" : stage>=3 ? "DIA_Fabula_Garond_StanDobry_10_01" : "DIA_Fabula_Garond_Stan_10_01");
      Gothic::inst().onPrint(text("FABULA_P_SKRZYNIE",{{'n',crates()},{'m',cfg.stage[3]}}));
      break;
    case F_Horde:
      reportHorde(player,npc);
      break;
    case F_Sell1:
      sell(player,npc,1);
      break;
    case F_Sell10:
      sell(player,npc,10);
      break;
    case F_Sell100:
      sell(player,npc,100);
      break;
    case F_Sell1000:
      sell(player,npc,1000);
      break;
    case F_Crate:
      pack(player,npc,giftSize(player,false));
      break;
    case F_AllCrates:
      pack(player,npc,giftSize(player,true));
      break;
    default:
      break;
    }
  return true;
  }

void Fabula::say(Npc& from, Npc& to, std::string_view id) {
  owner.ai_output(from.handlePtr(),to.handlePtr(),id);
  }

void Fabula::journal(std::string_view topic, std::string_view entry, Args args) {
  const auto name = text(topic);
  owner.questLogRef().add(name,QuestLog::Mission);
  auto& vm = owner.getVm();
  if(auto* fn = vm.find_symbol_by_name("B_LOGENTRY"))
    vm.call_function(fn,std::string_view(name),std::string_view(text(entry,args)));
  }

void Fabula::giveXp(int32_t xp) {
  auto& vm = owner.getVm();
  if(auto* fn = vm.find_symbol_by_name("B_GIVEPLAYERXP"))
    vm.call_function(fn,xp);
  }

void Fabula::giveGold(Npc& player, int32_t count) {
  if(owner.goldId()!=nullptr && count>0)
    player.addItem(owner.goldId()->index(),size_t(count));
  }

int32_t Fabula::oreCount(const Npc& player) const {
  int32_t ret = 0;
  for(auto id:{colonyNugget,nugget})
    if(id!=size_t(-1))
      ret += int32_t(player.itemCount(id));
  return ret;
  }

void Fabula::takeOre(Npc& player, int32_t count) {
  ore += count;
  for(auto id:{colonyNugget,nugget}) {
    const int32_t n = id==size_t(-1) ? 0 : std::min(count,int32_t(player.itemCount(id)));
    if(n>0)
      player.delItem(id,uint32_t(n));
    count -= n;
    }
  }

void Fabula::sell(Npc& player, Npc& npc, int32_t count) {
  count = std::min(count,missing());
  if(count<=0 || oreCount(player)<count)
    return;
  takeOre(player,count);
  giveGold(player,count*cfg.price);
  if(count>=1000)
    say(npc,player,"DIA_Fabula_Garond_SprzedazDuza_10_01");
  else if(count>=100)
    say(npc,player,"DIA_Fabula_Garond_Sprzedaz_10_01");
  Gothic::inst().onPrint(text("FABULA_P_SPRZEDANO",{{'n',count},{'z',count*cfg.price}}));
  advance(player,npc);
  oreMenu(player);
  }

// one crate or everything; the last crate may be partly filled
int32_t Fabula::giftSize(const Npc& player, bool all) const {
  const int32_t have = oreCount(player), left = missing();
  if(have>=left && (all || left<=cfg.crateSize))
    return left;
  const int32_t full = have/cfg.crateSize*cfg.crateSize;
  return all ? full : std::min(full,cfg.crateSize);
  }

void Fabula::pack(Npc& player, Npc& npc, int32_t count) {
  if(count<=0 || oreCount(player)<count)
    return;
  takeOre(player,count);
  giveGold(player,count*cfg.giftPrice);
  say(player,npc,"DIA_Fabula_Garond_Skrzynie_15_00");
  say(npc,player,"DIA_Fabula_Garond_Skrzynie_10_01");
  Gothic::inst().onPrint(text("FABULA_P_ODDANO",{{'n',count},{'z',count*cfg.giftPrice},{'p',count*cfg.giftXp}}));
  giveXp(count*cfg.giftXp);
  advance(player,npc);
  oreMenu(player);
  }

void Fabula::advance(Npc& player, Npc& npc) {
  Gothic::inst().onPrint(text("FABULA_P_SKRZYNIE",{{'n',crates()},{'m',cfg.stage[3]}}));

  if(stage<1 && crates()>=cfg.stage[0]) {
    stage = 1;
    for(auto i:{"DIA_Fabula_Garond_Prog1_10_01","DIA_Fabula_Garond_Prog1_10_02","DIA_Fabula_Garond_Prog1_10_03"})
      say(npc,player,i);
    journal("FABULA_T_RUDA","FABULA_D_PROG1",{{'n',crates()},{'m',cfg.stage[3]}});
    giveXp(500);
    }
  if(stage<2 && crates()>=cfg.stage[1]) {
    stage = 2;
    for(auto i:{"DIA_Fabula_Garond_Prog2_10_01","DIA_Fabula_Garond_Prog2_10_02","DIA_Fabula_Garond_Prog2_10_03","DIA_Fabula_Garond_Prog2_10_04","DIA_Fabula_Garond_Prog2_10_05"})
      say(npc,player,i);
    journal("FABULA_T_HORDA","FABULA_D_PROG2",{{'n',horde}});
    giveXp(1000);
    }
  if(stage<3 && crates()>=cfg.stage[2]) {
    stage = 3;
    for(auto i:{"DIA_Fabula_Garond_Prog3_10_01","DIA_Fabula_Garond_Prog3_10_02","DIA_Fabula_Garond_Prog3_10_03","DIA_Fabula_Garond_Prog3_10_04"})
      say(npc,player,i);
    journal("FABULA_T_RUDA","FABULA_D_PROG3",{{'n',crates()},{'m',cfg.stage[3]}});
    giveXp(2500);
    const size_t potion = owner.findSymbolIndex("ITPO_PERM_HEALTH");
    if(potion!=size_t(-1))
      player.addItem(potion,1);
    }
  if(stage<4 && crates()>=cfg.stage[3]) {
    // whole order of the king
    stage = 4;
    for(auto i:{"DIA_Fabula_Garond_Prog4_10_01","DIA_Fabula_Garond_Prog4_10_02","DIA_Fabula_Garond_Prog4_10_03"})
      say(npc,player,i);
    journal("FABULA_T_RUDA","FABULA_D_PROG4",{{'n',crates()},{'m',cfg.stage[3]}});
    owner.questLogRef().setStatus(text("FABULA_T_RUDA"),QuestLog::Status::Success);
    giveGold(player,5000);
    giveXp(5000);
    }
  }

void Fabula::reportHorde(Npc& player, Npc& npc) {
  const int32_t killed = std::max(0,horde-hordeAlive());

  say(player,npc,"DIA_Fabula_Garond_Horda_15_00");
  Gothic::inst().onPrint(text("FABULA_P_HORDA",{{'n',killed},{'m',horde}}));

  if(killed>=horde) {
    for(auto i:{"DIA_Fabula_Garond_HordaKoniec_10_01","DIA_Fabula_Garond_HordaKoniec_10_02","DIA_Fabula_Garond_HordaKoniec_10_03"})
      say(npc,player,i);
    say(player,npc,"DIA_Fabula_Garond_HordaKoniec_15_04");
    journal("FABULA_T_HORDA","FABULA_D_KONIEC");
    owner.questLogRef().setStatus(text("FABULA_T_HORDA"),QuestLog::Status::Success);
    giveGold(player,reported==0 ? 7000 : 5000);
    giveXp(reported==0 ? 7500 : 5000);
    reported = 2;
    }
  else if(killed*2>=horde && reported==0) {
    say(npc,player,"DIA_Fabula_Garond_HordaPolowa_10_01");
    say(npc,player,"DIA_Fabula_Garond_HordaPolowa_10_02");
    journal("FABULA_T_HORDA","FABULA_D_POLOWA");
    giveGold(player,2000);
    giveXp(2500);
    reported = 1;
    }
  else {
    say(npc,player,"DIA_Fabula_Garond_HordaDuzo_10_01");
    }
  }
