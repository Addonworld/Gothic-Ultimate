#include "kuznia.h"

#include <Tempest/File>
#include <Tempest/Log>

#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "game/constants.h"
#include "game/fabula.h"
#include "game/serialize.h"
#include "utils/fileutil.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

static const int64_t dayMinutes = 24*60;

Kuznia::Kuznia(GameScript& owner, Fabula& story) : owner(owner), story(story) {
  if(Gothic::inst().sagaPart()!=2)
    return;
  sword1h = owner.findSymbolIndex("ITMW_1H_SPECIAL_02");
  sword2h = owner.findSymbolIndex("ITMW_2H_SPECIAL_02");
  loadFile();
  }

void Kuznia::loadFile() {
  auto readFile = [](const std::u16string& path) {
    std::string txt;
    if(!FileUtil::exists(path)) {
      Log::e("[kuznia] no file");
      return txt;
      }
    try {
      RFile f(path);
      txt.resize(f.size());
      txt.resize(f.read(txt.data(),txt.size()));
      }
    catch(...) {
      Log::e("[kuznia] unable to read the file");
      }
    return txt;
    };
  auto each = [](const std::string& txt, auto fn) {
    std::istringstream in(txt);
    for(std::string l; std::getline(in,l); ) {
      while(!l.empty() && (l.back()=='\r' || l.back()==' '))
        l.pop_back();
      const auto eq = l.find('=');
      if(l.empty() || l[0]=='#' || eq==std::string::npos)
        continue;
      fn(l.substr(0,eq),l.substr(eq+1));
      }
    };

  each(readFile(Fabula::rootPath()+u"ustawienia.txt"),[this](const std::string& key, const std::string& val) {
    struct { const char* name; int32_t& out; int32_t min, max; } opt[] = {
      {"kuznia_co_ktora", cfg.share,     1,100000}, {"miecz_ruda",     cfg.swordOre,  1,100000}, {"zbroja_ruda",    cfg.armourOre, 1,100000},
      {"miecz_minuty",    cfg.swordTime, 1,100000}, {"zbroja_minuty",  cfg.armourTime,1,100000}, {"kowal_od",       cfg.from,      0,23},
      {"kowal_do",        cfg.to,        1,24},     {"zbroja_ochrona", cfg.protection,0,200},    {"handlarz_miecze",cfg.tradeLimit,0,10},
      {"handlarz_dni",    cfg.tradeDays, 0,1000},   {"orkowie_pod_zamkiem",cfg.orcs,  0,1000},   {"patrol_minuty",  cfg.leg,      10,1440},
      {"wyprawa_co_dni",  cfg.tripEvery, 2,1000},   {"wyprawa_postoj", cfg.tripStay,  1,1000},
      };
    for(auto& i:opt)
      if(key==i.name)
        i.out = std::clamp(std::atoi(val.c_str()),i.min,i.max);
    });
  cfg.tripStay = std::min(cfg.tripStay,cfg.tripEvery-1);

  each(readFile(Fabula::rootPath()+u"zamek.txt"),[this](const std::string& key, const std::string& val) {
    std::vector<std::string> list;
    std::istringstream       in(val);
    for(std::string i; in>>i; )
      list.push_back(i);
    if(list.empty())
      return;
    if(key=="kowal")          smith     = list[0];
    else if(key=="handlarz")  trader    = list[0];
    else if(key=="miecze")    swordFor  = list;
    else if(key=="zbroje")    armourFor = list;
    else if(key=="wyprawa")   trip      = list;
    else if(key=="wyprawa_zamek")  home = list[0];
    else if(key=="wyprawa_miasto") city = list[0];
    else if(key=="patrol") {
      patrols.emplace_back();
      patrols.back().who = list;
      }
    else if(key=="trasa" && !patrols.empty()) patrols.back().route = list;
    else if(key=="noc"   && !patrols.empty()) patrols.back().home  = list[0];
    else
      Log::e("[kuznia] unknown key ",key);
    });
  }

int32_t Kuznia::verify() const {
  int32_t bad = 0;
  auto    sym = [&](const std::string& n) {
    if(owner.findSymbolIndex(n)==size_t(-1)) {
      Log::e("[kuznia] unknown name ",n);
      ++bad;
      }
    };
  auto    wp  = [&](const std::string& n) {
    if(owner.world().findPoint(n,false)==nullptr) {
      Log::e("[kuznia] unknown point ",n);
      ++bad;
      }
    };
  sym(smith);
  sym(trader);
  for(auto* l:{&swordFor,&armourFor,&trip})
    for(auto& i:*l)
      sym(i);
  for(auto& p:patrols) {
    for(auto& i:p.who)
      sym(i);
    for(auto& i:p.route)
      wp(i);
    wp(p.home);
    }
  wp(home);
  return bad;
  }

int64_t Kuznia::minutes() const {
  const auto t = owner.world().time();
  return t.day()*dayMinutes + t.hour()*60 + t.minute();
  }

// only the hours, when smith is at work
int64_t Kuznia::workTime(int64_t from, int64_t to) const {
  const int64_t a = cfg.from*60, b = cfg.to*60;
  auto total = [&](int64_t t) { return (t/dayMinutes)*std::max<int64_t>(b-a,0) + std::clamp<int64_t>(t%dayMinutes-a,0,std::max<int64_t>(b-a,0)); };
  return to>from ? total(to)-total(from) : 0;
  }

int32_t Kuznia::pool() const {
  return story.crates()/cfg.share*story.crateSize() - used;
  }

Npc* Kuznia::find(std::string_view name) const {
  const size_t id = owner.findSymbolIndex(name);
  return id!=size_t(-1) ? owner.world().findNpcByInstance(id) : nullptr;
  }

std::string Kuznia::nameOf(const Npc& npc) const {
  auto* s = owner.findSymbol(npc.instanceSymbol());
  return s!=nullptr ? s->name() : std::string();
  }

bool Kuznia::isTrip(std::string_view name) const {
  return std::find(trip.begin(),trip.end(),name)!=trip.end();
  }

bool Kuznia::isFar(const Npc& npc, float dist) const {
  auto* pl = owner.world().player();
  return pl==nullptr || npc.qDistTo(*pl)>dist*dist;
  }

// weapon in a hand is not a fight: knights are training all day
bool Kuznia::isBusy(const Npc& npc) const {
  return npc.isDown() || npc.isInState(ScriptFn(owner.findSymbolIndex("ZS_ATTACK")));
  }

void Kuznia::sheathe(Npc& npc) {
  if(npc.weaponState()==WeaponState::NoWeapon)
    return;
  npc.closeWeapon(true);
  // training starts again from taking a weapon: TAPOSITION = NOTINPOS
  npc.handle().aivar[19] = 1;
  }

// first one in the list, who is alive and still waits
std::string Kuznia::next(int32_t g, const std::vector<std::string>& list) const {
  for(auto& i:list) {
    const auto it = gear.find(i);
    if(it!=gear.end() && (it->second & g)!=0)
      continue;
    auto*      n    = find(i);
    const bool trav = n==nullptr && isTrip(i) && fallen.find(i)==fallen.end() && isAway();
    if(trav || (n!=nullptr && !n->isDead()))
      return i;
    }
  return "";
  }

Kuznia::Job Kuznia::pick() {
  const int32_t left = pool();
  if(!next(G_Sword,swordFor).empty())
    return left>=cfg.swordOre ? Sword : None;

  // goods for the trader: only after own people, and not too often
  auto*      tr      = find(trader);
  const bool canSell = tr!=nullptr && !tr->isDead() && cfg.tradeLimit>0;
  if(canSell && left>=cfg.swordOre && minutes()>=tradeAt+cfg.tradeDays*dayMinutes && int32_t(tr->itemCount(sword1h))<cfg.tradeLimit)
    return Trade;
  const int32_t keep = canSell ? std::max(0,cfg.tradeLimit-made[Trade])*cfg.swordOre : 0;
  if(left-keep>=cfg.armourOre && !next(G_Armour,armourFor).empty())
    return Armour;
  return None;
  }

bool Kuznia::finish(Job j) {
  if(j==Trade) {
    auto* tr = find(trader);
    if(tr==nullptr || tr->isDead())
      return false;
    tr->addItem(sword1h,1);
    return true;
    }
  const auto who = next(j==Sword ? G_Sword : G_Armour,j==Sword ? swordFor : armourFor);
  if(who.empty())
    return false;
  gear[who] |= j==Sword ? (G_Sword|G_NewSword) : (G_Armour|G_NewArmour);
  return true;
  }

void Kuznia::work(int64_t from, int64_t to) {
  int64_t time = workTime(from,to);
  while(time>0) {
    if(job==None) {
      job  = pick();
      done = 0;
      if(job==None)
        return; // no ore or nobody waits: time is lost
      used += job==Armour ? cfg.armourOre : cfg.swordOre;
      if(job==Trade)
        tradeAt = int32_t(to);
      }
    const int32_t need = (job==Armour ? cfg.armourTime : cfg.swordTime)-done;
    if(time<need) {
      done += int32_t(time);
      return;
      }
    time -= need;
    if(finish(Job(job)))
      made[job]++;
    else
      used -= job==Armour ? cfg.armourOre : cfg.swordOre;
    Log::i("[kuznia] done: swords ",made[Sword]," armours ",made[Armour]," trade ",made[Trade]," ore left ",pool());
    job  = None;
    done = 0;
    }
  }

void Kuznia::equip(Npc& npc, int32_t& g) {
  if((g & G_NewSword)!=0) {
    sheathe(npc);
    auto*        old = npc.currentMeleeWeapon();
    const size_t id  = old!=nullptr && old->is2H() ? sword2h : sword1h;
    if(id!=size_t(-1)) {
      if((g & G_OldBoost)!=0)
        npc.handle().attribute[ATR_STRENGTH] -= 30;
      if(npc.itemCount(id)==0)
        npc.addItem(id,1);
      if(auto* it = npc.getItem(id)) {
        // engine puts on the best weapon after loading, if npc is strong enough
        auto& str = npc.handle().attribute[ATR_STRENGTH];
        for(size_t i=0; i<zenkit::IItem::condition_count; ++i)
          if(it->handle().cond_atr[i]==ATR_STRENGTH)
            str = std::max(str,it->handle().cond_value[i]);
        }
      npc.useItem(id,Item::NSLOT,true);
      }
    g &= ~(G_NewSword|G_OldBoost);
    }
  if((g & G_NewArmour)!=0) {
    for(auto p:{PROT_BLUNT,PROT_EDGE,PROT_POINT})
      npc.changeProtection(p,npc.protection(p)+cfg.protection);
    g &= ~G_NewArmour;
    }
  }

void Kuznia::tickGear() {
  for(auto& [name,g]:gear) {
    if((g & (G_Sword|G_NewArmour))==0)
      continue;
    auto* n = find(name);
    if(n==nullptr)
      continue;
    if(n->isDead()) {
      // blades of the king are numbered: they return to the armoury
      for(auto id:{sword1h,sword2h})
        if(id!=size_t(-1) && n->itemCount(id)>0)
          n->delItem(id,uint32_t(n->itemCount(id)));
      continue;
      }
    if((g & (G_NewSword|G_NewArmour))!=0 && !isBusy(*n))
      equip(*n,g);
    }

  // goods are for sale, not for the trader
  if(auto* tr = find(trader); tr!=nullptr && !tr->isDead() && tr->weaponState()==WeaponState::NoWeapon)
    if(auto* w = tr->currentMeleeWeapon(); w!=nullptr && w->clsId()==sword1h) {
      const size_t own = owner.findSymbolIndex("ITMW_1H_PAL_SWORD");
      if(own!=size_t(-1) && tr->itemCount(own)>0)
        tr->useItem(own,Item::NSLOT,true);
      }
  }

void Kuznia::tickSiege() {
  if(clean>=0 || story.reported<2 || owner.tickCount()<nextSiege)
    return;
  nextSiege = owner.tickCount()+4000;
  auto& world = owner.world();
  auto* wp    = world.findPoint("OC_CENTER_02",false);
  if(wp==nullptr)
    return;
  orcs = 0;
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* n = world.npcById(i); n!=nullptr && !n->isDead() && n->guild()==GIL_ORC && (n->position()-wp->position()).length()<14000.f)
      ++orcs;
  if(orcs>cfg.orcs)
    return;
  clean = int32_t(minutes());
  for(auto& i:trip)
    if(auto* n = find(i); n==nullptr || n->isDead())
      fallen.insert(i);
  Log::i("[kuznia] valley is free, orcs near the castle: ",orcs);
  }

void Kuznia::tickPatrols() {
  if(clean<0)
    return;
  const int64_t now = minutes(), day = now%dayMinutes;
  for(size_t id=0; id<patrols.size(); ++id) {
    auto& p = patrols[id];
    if(p.route.empty())
      continue;
    const bool  night = day<cfg.from*60 || day>=cfg.to*60;
    // groups are not at the same place
    const int   at    = night ? int(p.route.size()) : int((size_t(now/cfg.leg)+id*2)%p.route.size());
    if(at==p.at)
      continue;
    const auto& point = night ? p.home : p.route[size_t(at)];
    auto*       wp    = owner.world().findPoint(point,false);
    if(wp==nullptr)
      continue;

    bool ready = true, busy = false;
    for(auto& i:p.who)
      if(auto* n = find(i); n!=nullptr && !n->isDead()) {
        busy |= isBusy(*n);
        // gate of the castle may be closed: nobody walks trough it, while hero is looking
        ready &= isFar(*n,5000.f) || (p.at>=0 && p.at<int(p.route.size()) && !night);
        }
    if(busy || !ready)
      continue;
    for(size_t r=0; r<p.who.size(); ++r) {
      auto* n = find(p.who[r]);
      if(n==nullptr || n->isDead())
        continue;
      auto* pl = owner.world().player();
      sheathe(*n);
      n->setRoutine(uint32_t(owner.findSymbolIndex("ZS_STAND_GUARDING")),point);
      if(isFar(*n,5000.f) && (pl->position()-wp->position()).length()>5000.f) {
        n->resetPositionToTA();
        // engine takes next point, if this one is occupied: it may be behind the wall of the castle
        n->setPosition(wp->position());
        owner.fixNpcPosition(*n,float(r*140),r==0 ? 0.f : 120.f);
        n->updateTransform();
        }
      }
    Log::i("[kuznia] patrol ",id," -> ",point);
    p.at = at;
    }
  }

bool Kuznia::isAway() const {
  if(clean<0)
    return false;
  // people are leaving in the morning
  const int64_t d = (minutes()-cfg.from*60)/dayMinutes - (clean-cfg.from*60)/dayMinutes;
  const int64_t c = d%cfg.tripEvery;
  return d>0 && c>=1 && c<=cfg.tripStay;
  }

void Kuznia::tickTrip(bool valley, bool enter) {
  if(clean<0)
    return;
  auto&      world = owner.world();
  auto*      pl    = world.player();
  const bool here  = isAway()!=valley;
  auto*      wp    = world.findPoint(valley ? home : city,false);
  if(wp==nullptr)
    return;
  const bool watched = !enter && (pl->position()-wp->position()).length()<3000.f;
  int32_t    nr      = 0;
  for(auto& i:trip) {
    ++nr;
    if(fallen.find(i)!=fallen.end())
      continue;
    auto* n = find(i);
    if(n!=nullptr && n->isDead()) {
      fallen.insert(i);
      continue;
      }
    if(!here) {
      if(n!=nullptr && (enter || (isFar(*n,3000.f) && !isBusy(*n)))) {
        world.removeNpc(*n);
        Log::i("[kuznia] left: ",i);
        }
      continue;
      }
    if(n!=nullptr || watched)
      continue;
    // new body in this world: everything, that he had, is given again
    n = world.addNpc(owner.findSymbolIndex(i),wp->position());
    if(n==nullptr)
      continue;
    if(!valley)
      n->setRoutine(uint32_t(owner.findSymbolIndex("ZS_STAND_GUARDING")),city);
    owner.fixNpcPosition(*n,float(nr*120),150.f);
    n->updateTransform();
    if(auto it = gear.find(i); it!=gear.end()) {
      auto& g = it->second;
      g &= ~G_OldBoost;
      if((g & G_Sword)!=0)
        g |= G_NewSword;
      if((g & G_Armour)!=0)
        g |= G_NewArmour;
      equip(*n,g);
      }
    Log::i("[kuznia] came: ",i);
    }
  }

void Kuznia::tick(bool valley) {
  if(swordFor.empty() || owner.world().player()==nullptr || owner.tickCount()<nextTick)
    return;
  nextTick = owner.tickCount()+500;
  if(owner.world().isInDialog())
    return;

  const auto name  = std::string(owner.world().name());
  const bool enter = name!=lastWorld;
  lastWorld = name;
  if(enter) {
    nextSiege = 0;
    for(auto& p:patrols)
      p.at = -1;
    }

  if(!valley) {
    if(name=="newworld.zen")
      tickTrip(false,enter);
    return;
    }

  tickSiege();
  tickTrip(true,enter);
  tickPatrols();
  if(story.stage<1)
    return;

  const int64_t now = minutes();
  if(last<0) {
    last    = int32_t(now);
    tradeAt = last;
    }
  if(auto* s = find(smith); s!=nullptr && !s->isDead())
    work(last,now);
  last = int32_t(now);
  tickGear();
  }

void Kuznia::setLegacy() {
  // everybody got both things at once: strength is given back, when the real sword comes
  for(auto& i:swordFor)
    gear[i] |= G_OldBoost;
  for(auto* l:{&swordFor,&armourFor,&trip})
    for(auto& i:*l)
      gear[i] |= G_Armour;
  }

std::string Kuznia::about(const Npc& npc) const {
  if(swordFor.empty())
    return "";
  const auto  name = nameOf(npc);
  std::string ret;
  auto add = [&](std::string_view id, Fabula::Args args = {}) {
    if(!ret.empty())
      ret += " ";
    ret += story.text(id,args);
    };
  if(name=="PAL_250_GAROND" && story.ore>0)
    add("FABULA_W_GAROND",{{'n',story.crates()},{'m',story.cfg.stage[3]}});
  if(name==smith && story.stage>=1) {
    add("FABULA_W_KOWAL",{{'n',made[Sword]},{'m',made[Armour]}});
    if(job==None && pool()<cfg.swordOre)
      add("FABULA_W_BRAK_RUDY");
    }
  if(name==trader && made[Trade]>0)
    add(npc.itemCount(sword1h)>0 ? "FABULA_W_TOWAR" : "FABULA_W_TOWAR_BRAK");
  if(auto it = gear.find(name); it!=gear.end()) {
    if((it->second & G_Sword)!=0 && (it->second & G_NewSword)==0)
      add(npc.itemCount(sword1h)+npc.itemCount(sword2h)>0 ? "FABULA_W_MIECZ" : "FABULA_W_MIECZ_BRAK");
    if((it->second & G_Armour)!=0 && (it->second & G_NewArmour)==0)
      add("FABULA_W_ZBROJA");
    }
  if(clean>=0) {
    for(auto& p:patrols)
      if(std::find(p.who.begin(),p.who.end(),name)!=p.who.end())
        add("FABULA_W_PATROL");
    if(isTrip(name))
      add(owner.world().name()=="newworld.zen" ? "FABULA_W_WYPRAWA_MIASTO" : "FABULA_W_WYPRAWA");
    }
  return ret;
  }

void Kuznia::save(Serialize& fout) const {
  const int32_t version = 1;
  fout.write(version,made[Sword],made[Armour],made[Trade],used,job,done,last,tradeAt,clean,lastWorld,uint32_t(gear.size()),uint32_t(fallen.size()));
  for(auto& [k,v]:gear)
    fout.write(k,v);
  for(auto& i:fallen)
    fout.write(i);
  }

void Kuznia::load(Serialize& fin) {
  int32_t  version = 0;
  uint32_t nGear = 0, nFallen = 0;
  fin.read(version,made[Sword],made[Armour],made[Trade],used,job,done,last,tradeAt,clean,lastWorld,nGear,nFallen);
  gear.clear();
  fallen.clear();
  for(uint32_t i=0; i<nGear; ++i) {
    std::string k;
    int32_t     v = 0;
    fin.read(k,v);
    gear[k] = v;
    }
  for(uint32_t i=0; i<nFallen; ++i) {
    std::string k;
    fin.read(k);
    fallen.insert(k);
    }
  nextTick = nextSiege = 0;
  }
