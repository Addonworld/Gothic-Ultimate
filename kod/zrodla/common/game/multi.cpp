#include "multi.h"
#include "multiserver.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <unordered_set>

#include "commandline.h"
#include "game/fabula.h"
#include "game/gamesession.h"
#include "game/pastatexts.h"
#include "gothic.h"
#include "resources.h"
#include "utils/gthfont.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

static const uint32_t LocalPeer   = 0xFFFFFFFE; // host plays too
static const float    ClaimDist   = 2800;
static const float    ReleaseDist = 3100;
static const float    TradeDist   = 700;        // to talk with other player about business
static const size_t   MaxGoods    = 12;
static const float    SafeDist    = 1500;       // nothing appears closer to the hero

static uint64_t hash(uint64_t h, std::string_view s) {
  for(char c:s) {
    h ^= uint8_t(c>='a' && c<='z' ? c-'a'+'A' : c);
    h *= 0x100000001b3ull;
    }
  h ^= 0xFF;
  h *= 0x100000001b3ull;
  return h;
  }

static uint64_t hash(uint64_t h, uint64_t v) {
  for(int i=0; i<8; ++i, v>>=8) {
    h ^= v&0xFF;
    h *= 0x100000001b3ull;
    }
  return h;
  }

static zenkit::DaedalusSymbol* symbolOf(World& w, size_t id) {
  return w.script().getVm().find_symbol_by_index(uint32_t(id));
  }

static std::string itemName(World& w, const Item* it) {
  auto* s = it==nullptr ? nullptr : symbolOf(w,it->clsId());
  return s==nullptr ? "" : s->name();
  }

// item or character of that name in scripts of this game; -1 if there is none
static size_t instByName(World& w, const std::string& name, std::string_view base) {
  if(name.empty())
    return size_t(-1);
  auto& vm  = w.script().getVm();
  auto* s   = vm.find_symbol_by_name(name);
  auto* cls = vm.find_symbol_by_name(base);
  if(s==nullptr || cls==nullptr || s->type()!=zenkit::DaedalusDataType::INSTANCE)
    return size_t(-1);
  auto* p = s;
  for(int i=0; i<4 && p!=nullptr && p->parent()!=uint32_t(-1); ++i) {
    p = vm.find_symbol_by_index(uint32_t(p->parent()));
    if(p==cls)
      return s->index();
    }
  return size_t(-1);
  }

static size_t itemByName(World& w, const std::string& name) {
  return instByName(w,name,"C_ITEM");
  }

static size_t npcByName(World& w, const std::string& name) {
  return instByName(w,name,"C_NPC");
  }

// creature, called by the magic of the hero, not by his enemies
static bool isSummoned(World& w, const Npc& n) {
  if(n.isPlayer() || n.multi()!=nullptr || n.isDead())
    return false;
  auto* s = symbolOf(w,n.instanceSymbol());
  return s!=nullptr && s->name().find("SUMMONED")!=std::string::npos && s->name().find("BYNPC")==std::string::npos &&
         w.script().personAttitude(n,*w.player())!=ATT_HOSTILE;
  }

Multi& Multi::inst() {
  static Multi m;
  return m;
  }

void Multi::setup() {
  auto& cmd = CommandLine::inst();
  if(!cmd.isMulti())
    return;
  loot.load("multi_lupy.txt");
  allies.clear();
  std::ifstream al("multi_sojusze.txt");
  for(uint64_t a=0, b=0; al >> std::hex >> a >> b; )
    allies.insert({a,b});
  int  kind = cmd.multiMode();
  auto addr = cmd.multiAddress();
  if(kind==0) {
    // started without the launcher: same choice as the last time
    const auto        last = Gothic::settingsGetS("MULTI","tryb");
    const std::string p    = std::string(Gothic::settingsGetS("MULTI","port"));
    kind = last=="host" ? 1 : (last=="gosc" ? 2 : 0);
    addr = kind==1 ? p : std::string(Gothic::settingsGetS("MULTI","adres"));
    if(kind==2 && addr.find(':')==std::string::npos && !p.empty())
      addr += ":"+p;
    if(kind==0 || (kind==2 && addr.empty())) {
      notices.push_back("Gra sieciowa nie jest ustawiona. Wybierz ją w launcherze");
      return;
      }
    }
  nick = cmd.multiNick();
  if(nick.empty())
    nick = std::string(Gothic::settingsGetS("MULTI","nick"));
  password = std::string(Gothic::settingsGetS("MULTI","haslo"));

  if(kind==1) {
    const int p = std::atoi(addr.c_str());
    if(p>0 && p<65536)
      port = uint16_t(p);
    int64_t sec = 3*60*60;
    if(const double h = std::atof(std::string(Gothic::settingsGetS("MULTI","odrodzenieGodziny")).c_str()); h>0)
      sec = std::max<int64_t>(10,int64_t(h*3600));
    if(const char* e = std::getenv("MULTI_ODRODZENIE_SEK"))
      sec = std::max(1,std::atoi(e));

    std::string err;
    if(!net.host(port,err)) {
      Log::e("[multi] unable to host at port ",port,": ",err);
      notices.push_back("Nie udało się otworzyć gry sieciowej. Port "+std::to_string(port)+" jest zajęty");
      return;
      }
    server = std::make_unique<MultiServer>(password,sec,"multi_swiat.txt",loot,
      [this](uint32_t peer, const std::vector<uint8_t>& msg) {
        if(peer==LocalPeer)
          inbox.push_back(msg); else
          net.send(peer,msg);
        },
      [this](uint32_t peer) { if(peer!=LocalPeer) net.kick(peer);  },
      [this](uint32_t peer) { if(peer!=LocalPeer) net.trust(peer); });
    mode = Host;
    server->opened(LocalPeer);
    MultiWriter w(MultiMsg::Hello);
    w.u32(Protocol);
    w.str(nick);
    w.str(password);
    send(w.d);
    Log::i("[multi] hosting at port ",port);
    notices.push_back("Gra sieciowa jest otwarta, port "+std::to_string(port));
    } else {
    if(auto c = addr.rfind(':'); c!=std::string::npos) {
      const int p = std::atoi(addr.c_str()+c+1);
      if(p>0 && p<65536)
        port = uint16_t(p);
      addr.resize(c);
      }
    address = addr;
    mode    = Join;
    linkUp  = true;
    Log::i("[multi] joining at port ",port);
    net.connect(address,port);
    }
  }

void Multi::shutdown() {
  if(mode==Off)
    return;
  net.close();
  server.reset();
  mode = Off;
  }

void Multi::send(const std::vector<uint8_t>& msg) {
  if(mode==Host)
    server->message(LocalPeer,msg.data(),msg.size());
  else if(linkUp)
    net.send(1,msg);
  }

void Multi::notify(std::string_view s) {
  notices.emplace_back(s);
  }

void Multi::onOffline(const std::string& why) {
  Log::i("[multi] offline: ",why);
  if(online)
    notify("Utracono połączenie z hostem. Próbuję ponownie");
  else if(retry==0 && !refused)
    notify("Host nie odpowiada. Próbuję dalej");
  online = false;
  linkUp = false;
  myId   = 0;
  retry  = Application::tickCount()+5000;
  leaveWorld();
  players.clear();
  }

void Multi::tick(bool gameRuns) {
  if(!notices.empty() && gameRuns && Gothic::inst().world()!=nullptr && Gothic::inst().player()!=nullptr) {
    for(auto& i:notices)
      Gothic::inst().onPrint(PastaTexts::toCp1250(i));
    notices.clear();
    }
  if(CommandLine::inst().isMulti() && gameRuns && Gothic::inst().checkLoading()==Gothic::LoadState::Idle &&
     Gothic::inst().world()!=nullptr && Gothic::inst().player()!=nullptr)
    tickHero(*Gothic::inst().world()); // also without connection
  if(mode==Off)
    return;

  // world can be touched only when no other thread works with it
  const bool idle = Gothic::inst().checkLoading()==Gothic::LoadState::Idle;
  World*     w    = idle ? Gothic::inst().world() : nullptr;
  if(w!=nullptr && w->player()==nullptr)
    w = nullptr;
  if(idle && (w==nullptr ? 0 : w->netSerial)!=worldSerial) {
    // characters of the old world do not exist any more
    worldSerial = 0;
    worldKey    = 0;
    monsters.clear();
    seen.clear();
    for(auto& [id,p]:players) {
      p.npc = nullptr;
      p.pets.clear();
      }
    myPets.clear();
    petsOut = false;
    if(online) {
      MultiWriter m(MultiMsg::EnterWorld);
      m.u64(0);
      send(m.d);
      }
    }

  if(!idle)
    return; // messages wait in the queue

  for(auto& e:net.poll()) {
    if(mode==Host) {
      if(e.type==NetLink::Type::Opened)
        server->opened(e.peer);
      if(e.type==NetLink::Type::Closed)
        server->closed(e.peer);
      if(e.type==NetLink::Type::Data)
        server->message(e.peer,e.data.data(),e.data.size());
      } else {
      if(e.type==NetLink::Type::Opened) {
        MultiWriter h(MultiMsg::Hello);
        h.u32(Protocol);
        h.str(nick);
        h.str(password);
        send(h.d);
        }
      if(e.type==NetLink::Type::Closed)
        onOffline(e.text);
      if(e.type==NetLink::Type::Data)
        onMessage(e.data);
      }
    }
  if(mode==Host) {
    server->tick();
    auto in = std::move(inbox);
    inbox.clear();
    for(auto& i:in)
      onMessage(i);
    }

  const uint64_t now = Application::tickCount();
  if(mode==Join && !linkUp && !refused && now>retry) {
    linkUp = true;
    net.connect(address,port);
    }
  if(!online || w==nullptr)
    return;

  if(worldSerial==0)
    enterWorld(*w);

  if(now>=nextPlayer) {
    nextPlayer = now+50;
    sendPlayer(*w);
    }
  if(!gameRuns) {
    // menu stops the monsters, so somebody else has to move them
    if(started!=0 && now-started>500)
      sendReleases();
    if(started==0)
      started = now;
    return;
    }
  started = 0;
  if(now>=nextScan) {
    nextScan = now+2000;
    scan(*w);
    }
  if(now>=nextMonsters) {
    nextMonsters = now+100;
    sendMonsters(*w);
    }
  tickAllies();
  tickTrade(*w);
  if(now>=nextPets) {
    nextPets = now+100;
    sendPets(*w);
    }
  }

uint32_t Multi::takeItem(World& w, const std::string& name, uint32_t count) {
  auto&        pl  = *w.player();
  const size_t cls = itemByName(w,name);
  if(cls==size_t(-1))
    return 0;
  return pl.netTake(cls,count);
  }

// hero lies on the ground: one thing of ten belongs to the winner; armors and things of the quests stay
void Multi::robHero(World& w) {
  auto  it = players.find(beatenBy);
  auto& me = Gothic::inst().gameSession()->multiHero();
  beatenBy = 0;
  if(it==players.end() || it->second.hero==0 || it->second.hero==me.id)
    return;

  w.player()->transformBack(); // beast has no bag

  std::map<std::string,uint32_t> all;
  for(auto i=w.player()->inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i)
    if(!i->isMission() && (i->mainFlag() & ITM_CAT_ARMOR)==0)
      all[itemName(w,&*i)] += uint32_t(i.count());
  all.erase("");
  all.erase("ITARRUNETELEPORT_PASS"); // the way to the other part, hero gets it only once

  // every kind gives a tenth of its pieces, the rest of division is a matter of luck
  static const uint32_t Share = 10;
  std::string           any;
  if(!all.empty())
    any = std::next(all.begin(),ptrdiff_t(MultiLoot::random()%all.size()))->first;
  for(auto it=all.begin(); it!=all.end(); ) {
    const uint32_t n = it->second/Share + (MultiLoot::random()%Share < it->second%Share ? 1 : 0);
    it->second = n;
    if(n==0)
      it = all.erase(it); else
      ++it;
    }
  if(all.empty() && !any.empty())
    all[any] = 1;
  if(all.empty()) {
    notify(it->second.nick+" wygrywa bójkę, ale nie ma czego zabrać");
    return;
    }

  MultiRobbery r;
  r.id         = MultiLoot::random();
  r.time       = int64_t(std::time(nullptr));
  r.part       = Gothic::inst().sagaPart();
  r.victim     = me.id;
  r.robber     = it->second.hero;
  r.victimNick = nick;
  r.robberNick = it->second.nick;
  r.items.assign(all.begin(),all.end());
  loot.add(r);
  fresh.insert(r.id);
  applyLoot(w,r);

  MultiWriter m(MultiMsg::Loot);
  writeRobbery(m,r);
  send(m.d);
  }

void Multi::applyLoot(World& w, const MultiRobbery& r) {
  auto& me   = Gothic::inst().gameSession()->multiHero();
  auto& pl   = *w.player();
  bool  live = fresh.erase(r.id)>0;
  if(!me.applied.insert(r.id).second)
    return;
  if(r.victim==me.id) {
    for(auto& [name,count]:r.items) {
      // thing was found after this save, so it is still somewhere in the world: it can not be found twice
      if(const uint32_t n = takeItem(w,name,count); n<count)
        me.debt[name] += count-n;
      }
    if(r.trade)
      notify(live ? "Rzeczy od ciebie ma teraz "+r.robberNick
                  : "Ten zapis jest sprzed wymiany. Oddane rzeczy ma już "+r.robberNick); else
    notify(live ? r.robberNick+" wygrywa bójkę i zabiera ci część rzeczy"
                : "Ten zapis jest sprzed bójki. "+r.robberNick+" ma już twoje rzeczy");
    } else {
    for(auto& [name,count]:r.items)
      if(const size_t cls = itemByName(w,name); cls!=size_t(-1) && count>0)
        pl.addItem(cls,count);
    if(r.trade)
      notify(live ? "Dostajesz rzeczy od gracza "+r.victimNick
                  : "Ten zapis jest sprzed wymiany. Rzeczy od gracza "+r.victimNick+" wracają do plecaka"); else
    notify(live ? "Wygrywasz bójkę. Część rzeczy, które ma "+r.victimNick+", jest twoja"
                : "Ten zapis jest sprzed bójki. Łup od gracza "+r.victimNick+" wraca do plecaka");
    }
  if(live) {
    needSave  = true;
    saveTitle = r.trade ? "Po wymianie" : "Po bójce";
    }
  Log::i("[multi] robbery ",r.id%100000,r.victim==me.id ? ": lost " : ": won ",r.items.size()," kinds",live ? "" : ", old save");
  }

void Multi::tickHero(World& w) {
  auto& pl = *w.player();
  auto& me = Gothic::inst().gameSession()->multiHero();
  if(me.id==0) {
    me.id = MultiLoot::random();
    Log::i("[multi] new hero ",me.id%100000);
    }
  if(online && heroSent!=me.id) {
    heroSent = me.id;
    MultiWriter h(MultiMsg::Hero);
    h.u64(me.id);
    send(h.d);
    // host may be somebody else, than the last time
    for(auto& i:loot.all())
      if(i.victim==me.id || i.robber==me.id) {
        MultiWriter m(MultiMsg::Loot);
        writeRobbery(m,i);
        send(m.d);
        }
    }
  if(beatenBy!=0)
    robHero(w);

  const uint64_t now = Application::tickCount();
  if(now<nextHero || Gothic::inst().isInDialog())
    return;
  nextHero = now+500;
  if(pl.isTransformed())
    return; // bag of the hero is put aside

  for(auto& i:loot.all())
    if((i.victim==me.id || i.robber==me.id) && i.part==Gothic::inst().sagaPart() && me.applied.find(i.id)==me.applied.end())
      applyLoot(w,i);
  for(auto it=me.debt.begin(); it!=me.debt.end(); ) {
    const uint32_t n = takeItem(w,it->first,uint32_t(std::min<uint64_t>(it->second,0x7FFFFFFF)));
    it->second -= n;
    if(n>0 && now>debtSaid) {
      debtSaid = now+30000;
      notify("Ta rzecz przepadła już w bójce, której ten zapis nie pamięta");
      }
    if(it->second==0)
      it = me.debt.erase(it); else
      ++it;
    }
  if(needSave && !pl.isDown() && Gothic::inst().isInGameAndAlive() && w.currentCs()==nullptr) {
    needSave = false;
    Log::i("[multi] save after the robbery");
    Gothic::inst().save(CommandLine::saveFile(0),PastaTexts::toCp1250(saveTitle));
    }
  }

void Multi::onBeaten(Npc& by) {
  if(by.multi()!=nullptr)
    beatenBy = by.multi()->player;
  }

void Multi::enterWorld(World& w) {
  worldSerial = w.netSerial;
  worldKey    = hash(hash(0xcbf29ce484222325ull,uint64_t(Gothic::inst().sagaPart())),w.name());
  if(worldKey==0)
    worldKey = 1;
  findStory();
  MultiWriter m(MultiMsg::EnterWorld);
  m.u64(worldKey);
  send(m.d);
  excluded = 0;
  excludedNames.clear();
  scan(w);
  nextScan = Application::tickCount()+2000;
  Log::i("[multi] world ",w.name(),": ",monsters.size()," shared monsters, ",excluded," left to the story");
  if(CommandLine::inst().isSagaTest()) {
    std::string all;
    for(auto& [name,cnt]:excludedNames)
      all += " "+name+"="+std::to_string(cnt);
    for(size_t i=0; i<all.size(); i+=400)
      Log::i("[multi] story:",all.substr(i,400));
    }
  }

// connection is gone, but the world stays: everything becomes local
void Multi::leaveWorld() {
  for(auto& [id,p]:players) {
    dropPets(p);
    dropAvatar(p);
    }
  myPets.clear();
  petsOut = false;
  for(auto& [key,m]:monsters)
    if(m.npc!=nullptr)
      m.npc->setMulti(nullptr);
  monsters.clear();
  seen.clear();
  worldSerial = 0;
  worldKey    = 0;
  }

void Multi::findStory() {
  auto* s = Gothic::inst().gameSession();
  if(s==nullptr || storyPart==Gothic::inst().sagaPart())
    return;
  storyPart = Gothic::inst().sagaPart();
  story.clear();
  auto& vm = s->script()->getVm();
  // a monster belongs to the story, if any script asks about it; putting it into the world is not a question
  std::unordered_map<uint32_t,uint32_t> begin; // code address -> symbol
  for(auto& i:vm.symbols())
    if(i.type()==zenkit::DaedalusDataType::INSTANCE || i.type()==zenkit::DaedalusDataType::PROTOTYPE ||
       (i.type()==zenkit::DaedalusDataType::FUNCTION && i.is_const() && !i.is_member()))
      if(i.address()!=0)
        begin[uint32_t(i.address())] = i.index();
  uint32_t              self = uint32_t(-1);
  std::vector<uint32_t> args, numbers;
  for(uint32_t at=0; at<vm.size(); ) {
    const auto op = vm.instruction_at(at);
    if(auto b = begin.find(at); b!=begin.end())
      self = b->second;
    at += std::max<uint32_t>(1,op.size);
    if(op.op==zenkit::DaedalusOpcode::PUSHVI) {
      if(op.symbol!=self) // description of a monster speaks about itself
        args.push_back(op.symbol);
      continue;
      }
    if(op.op==zenkit::DaedalusOpcode::PUSHI || op.op==zenkit::DaedalusOpcode::PUSHV) {
      numbers.push_back(op.op==zenkit::DaedalusOpcode::PUSHI ? uint32_t(op.immediate) : op.symbol);
      continue;
      }
    const bool ext = op.op==zenkit::DaedalusOpcode::BE;
    const bool end = op.op==zenkit::DaedalusOpcode::BL || op.op==zenkit::DaedalusOpcode::RSR ||
                     op.op==zenkit::DaedalusOpcode::BZ || op.op==zenkit::DaedalusOpcode::B;
    if(!ext && !end)
      continue;
    const auto* fn   = ext ? vm.find_symbol_by_index(op.symbol) : nullptr;
    const auto  name = fn==nullptr ? std::string() : fn->name();
    if(name.rfind("WLD_INSERT",0)!=0 && name.rfind("WLD_SPAWN",0)!=0)
      for(auto i:args)
        story[i] = true;
    if(name=="HLP_GETNPC" && !numbers.empty())
      story[numbers.back()] = true;
    args.clear();
    numbers.clear();
    }
  for(auto id:s->script()->dialogNpcs())
    story[id] = true;
  }

bool Multi::isShared(Npc& n) {
  if(n.isPlayer() || n.multi()!=nullptr || n.isHuman())
    return false;
  auto* sym   = symbolOf(n.world(),n.instanceSymbol());
  // siege and beasts, put by our own threads: everyone has them in his own story
  auto& story = n.world().script().story();
  const bool ours = story.isHorde(n) || story.stories().isWatched(n);
  if(sym==nullptr || ours || n.isImmortal() || this->story.find(n.instanceSymbol())!=this->story.end() ||
     sym->name().find("SUMMONED")!=std::string::npos) {
    ++excluded;
    if(sym!=nullptr)
      ++excludedNames[sym->name()];
    return false; // the summoned ones: see sendPets
    }
  return true;
  }

void Multi::scan(World& w) {
  MultiWriter                    m(MultiMsg::Census);
  std::unordered_set<const Npc*> exist;
  for(uint32_t i=0; i<w.npcCount(); ++i) {
    auto& n = *w.npcById(i);
    exist.insert(&n);
    if(seen.find(&n)!=seen.end())
      continue;
    seen[&n] = true;
    if(!isShared(n))
      continue;
    const std::string wp   = n.handle().wp;
    const uint64_t    base = hash(hash(worldKey,symbolOf(w,n.instanceSymbol())->name()),wp);
    uint64_t          key  = 0;
    for(uint64_t ord=0; key==0 || monsters.find(key)!=monsters.end(); ++ord)
      key = hash(base,ord);

    auto& mon = monsters[key];
    mon.npc   = &n;
    mon.inst  = n.instanceSymbol();
    mon.wp    = wp;
    mon.dead  = n.isDead();
    auto net  = std::make_unique<MultiNpc>();
    net->key  = key;
    n.setMulti(std::move(net));

    m.u64(key);
    m.u8(mon.dead ? 1 : 0);
    if(m.d.size()>60*1024) {
      send(m.d);
      m.d.resize(1);
      }
    }
  if(m.d.size()>1)
    send(m.d);

  for(auto it=monsters.begin(); it!=monsters.end(); ) {
    if(it->second.npc!=nullptr && exist.find(it->second.npc)==exist.end()) {
      // script has removed it
      it->second.npc->setMulti(nullptr);
      if(it->second.owner==myId) {
        MultiWriter r(MultiMsg::Release);
        r.u64(it->first);
        send(r.d);
        }
      it = monsters.erase(it);
      } else {
      ++it;
      }
    }
  }

auto Multi::packBody(Npc& n) -> std::vector<uint8_t> {
  MultiWriter    m(MultiMsg::Me);
  const auto     p = n.position();
  uint16_t       combo = 0;
  std::vector<MultiNpc::Layer> lay;
  n.netLayers(lay,combo);
  m.f32(p.x);
  m.f32(p.y);
  m.f32(p.z);
  m.f32(n.rotation());
  m.i32(n.attribute(ATR_HITPOINTS));
  m.i32(n.attribute(ATR_HITPOINTSMAX));
  m.u8 (uint8_t(n.weaponState()));
  m.u16(combo);
  const size_t cnt = std::min<size_t>(lay.size(),10);
  m.u8 (uint8_t(cnt));
  for(size_t i=0; i<cnt; ++i) {
    m.str(lay[i].name);
    m.u32(lay[i].age);
    m.i32(lay[i].bs);
    m.u8 (lay[i].comb);
    }
  m.d.erase(m.d.begin());
  return m.d;
  }

static bool readBody(MultiReader& r, MultiNpc& n, int32_t& hp, int32_t& hpMax) {
  MultiNpc t;
  t.pos.x = r.f32();
  t.pos.y = r.f32();
  t.pos.z = r.f32();
  t.rot   = r.f32();
  hp      = r.i32();
  hpMax   = r.i32();
  t.ws    = r.u8();
  t.combo = r.u16();
  const size_t cnt = r.u8();
  for(size_t i=0; i<cnt && r.ok; ++i) {
    MultiNpc::Layer l;
    l.name = r.str();
    l.age  = r.u32();
    l.bs   = r.i32();
    l.comb = r.u8();
    t.layers.push_back(std::move(l));
    }
  if(!r.ok || t.ws>uint8_t(WeaponState::Mage) || cnt>10 || std::fabs(t.rot)>1e5f)
    return false;
  n.pos    = t.pos;
  n.rot    = t.rot;
  n.ws     = t.ws;
  n.combo  = t.combo;
  n.layers = std::move(t.layers);
  n.hasPos = true;
  n.fresh  = true;
  return true;
  }

void Multi::sendPlayer(World& w) {
  auto&       pl   = *w.player();
  MultiWriter m(MultiMsg::Me);
  const auto  body = packBody(pl);
  m.d.insert(m.d.end(),body.begin(),body.end());
  m.u8 (pl.isDead() ? 1 : 0);
  m.i32(int32_t(pl.guild()));
  auto& inv = pl.inventory();
  m.str(itemName(w,pl.currentArmor()));
  m.str(itemName(w,pl.currentMeleeWeapon()));
  m.str(itemName(w,pl.currentRangedWeapon()));
  m.str(itemName(w,inv.currentShield()));
  const auto s = pl.netSkill();
  m.u64(Gothic::inst().gameSession()->multiHero().id);
  m.i32(s.str);
  m.i32(s.dex);
  for(auto i:s.hit)
    m.i32(i);
  for(auto i:s.val)
    m.i32(i);
  for(auto i:std::bit_cast<std::array<uint8_t,HeroLook::Size>>(Gothic::inst().gameSession()->multiHero().look))
    m.u8(i);
  std::string slot;
  m.str(itemName(w,inv.itemInHand(slot)));
  m.str(slot);
  auto* form = pl.isTransformed() ? symbolOf(w,pl.instanceSymbol()) : nullptr;
  m.str(form==nullptr ? "" : form->name());
  uint8_t invest = 0;
  auto*   spell  = symbolOf(w,pl.netSpell(invest));
  m.str(spell==nullptr ? "" : spell->name());
  m.u8 (invest);
  send(m.d);
  }

void Multi::sendPets(World& w) {
  for(auto it=myPets.begin(); it!=myPets.end(); )
    it = isSummoned(w,*it->first) ? std::next(it) : myPets.erase(it);
  for(uint32_t i=0; i<w.npcCount() && myPets.size()<16; ++i) {
    auto& n = *w.npcById(i);
    if(isSummoned(w,n) && myPets.find(&n)==myPets.end())
      myPets[&n] = ++petId;
    }
  if(myPets.empty() && !petsOut)
    return;
  petsOut = !myPets.empty();

  MultiWriter m(MultiMsg::Pets);
  for(auto& [n,id]:myPets) {
    const auto body = packBody(const_cast<Npc&>(*n));
    m.u32(id);
    m.str(symbolOf(w,n->instanceSymbol())->name());
    m.blob(body.data(),body.size());
    if(m.d.size()>7*1024)
      break;
    }
  send(m.d);
  }

void Multi::applyPets(uint32_t id, MultiReader& r) {
  auto it = players.find(id);
  if(it==players.end() || id==myId || it->second.npc==nullptr)
    return;
  auto& p = it->second;
  auto& w = *Gothic::inst().world();
  std::unordered_set<uint32_t> alive;
  while(!r.end() && alive.size()<16) {
    const uint32_t pet  = r.u32();
    const auto     name = r.str();
    const uint8_t* d    = nullptr;
    size_t         size = 0;
    if(!r.blob(d,size))
      break;
    MultiReader b(d,size);
    MultiNpc    st;
    int32_t     hp = 0, hpMax = 0;
    if(!readBody(b,st,hp,hpMax))
      continue;
    alive.insert(pet);
    auto& n = p.pets[pet];
    if(n==nullptr) {
      n = addAvatar(w,id,npcByName(w,name),st.pos,true);
      if(n==nullptr)
        continue;
      Log::i("[multi] ",p.nick," has summoned ",name);
      }
    readBody(b = MultiReader(d,size),*n->multi(),hp,hpMax);
    n->netSetHealth(std::max(1,hp),std::max(1,hpMax));
    }
  if(!r.ok)
    return;
  for(auto i=p.pets.begin(); i!=p.pets.end(); ) {
    if(alive.find(i->first)!=alive.end()) {
      ++i;
      continue;
      }
    if(i->second!=nullptr)
      w.removeNpc(*i->second);
    i = p.pets.erase(i);
    }
  }

void Multi::dropPets(Player& p) {
  for(auto& [id,n]:p.pets)
    if(n!=nullptr)
      n->world().removeNpc(*n);
  p.pets.clear();
  }

Npc* Multi::addAvatar(World& w, uint32_t id, size_t inst, const Vec3& pos, bool pet) {
  auto* sym = symbolOf(w,inst);
  if(sym==nullptr)
    return nullptr;
  // variable of the scripts has to point to the real character
  const auto prev = sym->get_instance();
  auto*      npc  = w.addNpc(inst,pos);
  sym->set_instance(prev);
  if(npc==nullptr)
    return nullptr;
  auto net = std::make_unique<MultiNpc>();
  net->kind   = MultiNpc::Avatar;
  net->player = id;
  net->pet    = pet;
  npc->setMulti(std::move(net));
  npc->netMakeAvatar(pet ? std::string(npc->displayName()) : PastaTexts::toCp1250(players[id].nick));
  seen[npc] = true;
  return npc;
  }

void Multi::sendMonsters(World& w) {
  auto&          pl   = *w.player();
  const uint64_t now  = Application::tickCount();
  const bool     away = pl.isDead();
  MultiWriter    claim(MultiMsg::Claim), rel(MultiMsg::Release), st(MultiMsg::Monsters);

  for(auto& [key,m]:monsters) {
    if(m.npc==nullptr)
      continue;
    if(m.respawn) {
      applyRespawn(w,m,false);
      continue;
      }
    if(m.dead)
      continue;
    if(m.npc->isDead()) {
      m.dead  = true;
      m.owner = 0;
      MultiWriter d(MultiMsg::Dead);
      d.u64(key);
      send(d.d);
      continue;
      }
    const float dist = std::sqrt(pl.qDistTo(*m.npc));
    if(m.owner==0 && dist<ClaimDist && !away && now-m.claimed>1000) {
      m.claimed = now;
      claim.u64(key);
      }
    if(m.owner!=myId)
      continue;
    if(dist>ReleaseDist || away) {
      rel.u64(key);
      continue;
      }
    const auto body = packBody(*m.npc);
    // age of animation always changes, so it is not a reason to send
    const auto pos  = m.npc->position();
    uint64_t   sum  = hash(hash(hash(hash(7,uint64_t(int64_t(pos.x))),uint64_t(int64_t(pos.y))),uint64_t(int64_t(pos.z))),
                           uint64_t(int64_t(m.npc->rotation())));
    sum = hash(sum,uint64_t(m.npc->attribute(ATR_HITPOINTS)));
    std::vector<MultiNpc::Layer> lay;
    uint16_t                     combo = 0;
    m.npc->netLayers(lay,combo);
    for(auto& l:lay)
      sum = hash(sum,l.name);
    if(sum==m.sum && now-m.sent<1000)
      continue;
    m.sum  = sum;
    m.sent = now;
    st.u64(key);
    st.blob(body.data(),body.size());
    if(st.d.size()>32*1024) {
      send(st.d);
      st.d.resize(1);
      }
    }
  if(st.d.size()>1)
    send(st.d);
  if(claim.d.size()>1)
    send(claim.d);
  if(rel.d.size()>1)
    send(rel.d);
  }

void Multi::sendReleases() {
  MultiWriter rel(MultiMsg::Release);
  for(auto& [key,m]:monsters)
    if(m.owner==myId) {
      m.owner = 0;
      rel.u64(key);
      }
  if(rel.d.size()>1)
    send(rel.d);
  }

Npc* Multi::avatar(uint32_t id) {
  auto it = players.find(id);
  return it==players.end() ? nullptr : it->second.npc;
  }

void Multi::dropAvatar(Player& p) {
  if(p.npc==nullptr)
    return;
  if(auto* n = p.npc->multi())
    n->dead = true; // monsters lose interest
  p.npc->world().removeNpc(*p.npc);
  p.npc = nullptr;
  p.spell.clear();
  p.invest = 0;
  }

void Multi::applyPlayer(uint32_t id, uint64_t world, const uint8_t* d, size_t size) {
  auto it = players.find(id);
  if(it==players.end() || id==myId)
    return;
  Player& p = it->second;
  p.world = world;
  if(size==0 || world!=worldKey || worldKey==0) {
    dropPets(p);
    dropAvatar(p);
    return;
    }

  MultiReader r(d,size);
  MultiNpc    st;
  int32_t     hp = 0, hpMax = 0;
  if(!readBody(r,st,hp,hpMax))
    return;
  const bool    dead  = r.u8()!=0;
  const int32_t guild = r.i32();
  std::string   wear[4];
  for(auto& i:wear)
    i = r.str();
  const uint64_t hero = r.u64();
  MultiSkill     skill;
  skill.str = std::clamp(r.i32(),0,10000);
  skill.dex = std::clamp(r.i32(),0,10000);
  for(auto& i:skill.hit)
    i = std::clamp(r.i32(),0,1000);
  for(auto& i:skill.val)
    i = std::clamp(r.i32(),0,1000);
  std::array<uint8_t,HeroLook::Size> lk = {};
  for(auto& i:lk)
    i = r.u8();
  auto look = std::bit_cast<HeroLook>(lk);
  look.clean();
  const std::string hold = r.str(), holdSlot = r.str();
  const std::string form = r.str(), spell = r.str();
  const uint8_t     invest = std::min<uint8_t>(r.u8(),5);
  if(!r.ok || guild<0 || guild>200)
    return;

  auto&      w       = *Gothic::inst().world();
  const bool changed = p.npc!=nullptr && p.form!=form;
  if(changed)
    dropAvatar(p);
  if(p.npc==nullptr) {
    size_t inst = form.empty() ? size_t(-1) : npcByName(w,form);
    if(inst==size_t(-1))
      inst = w.player()->humanSymbol();
    p.npc = addAvatar(w,id,inst,st.pos,false);
    if(p.npc==nullptr)
      return;
    p.form = form;
    for(auto& i:p.wear)
      i.clear();
    p.hold.clear();
    p.holdSlot.clear();
    p.look = HeroLook();
    Log::i("[multi] ",p.nick," is visible",form.empty() ? "" : " as ",form);
    if(changed && Application::tickCount()-p.castAt<2000)
      p.npc->netCast(p.cast,nullptr); // smoke of the spell belongs to the new body too
    }

  auto& n   = *p.npc->multi();
  n.pos     = st.pos;
  n.rot     = st.rot;
  n.ws      = st.ws;
  n.combo   = st.combo;
  n.layers  = std::move(st.layers);
  n.dead    = dead;
  n.fresh   = true;
  n.hasPos  = true;
  p.hero    = hero;
  p.hp      = hp;
  p.hpMax   = hpMax;
  p.npc->netSetHealth(dead ? 0 : std::max(1,hp),std::max(1,hpMax));
  p.npc->netSetGuild(guild);
  for(size_t i=0; i<4; ++i) {
    if(p.wear[i]==wear[i])
      continue;
    const size_t before = itemByName(w,p.wear[i]);
    const size_t after  = itemByName(w,wear[i]);
    p.wear[i] = wear[i];
    p.npc->netWear(before,after);
    }
  if(form.empty() && !(p.look==look)) {
    if(p.look.custom && !look.custom) {
      dropAvatar(p); // next message brings him back as he was
      return;
      }
    look.apply(*p.npc);
    if(p.look.walk!=look.walk)
      look.applyWalk(*p.npc);
    p.look = look;
    Log::i("[multi] look of ",p.nick,": ",p.npc->bodyMesh()," ",p.npc->headMesh()," ",int(look.face)," walk ",int(look.walk));
    }
  if(p.spell!=spell || p.invest!=invest) {
    p.spell    = spell;
    p.invest   = invest;
    n.spell    = itemByName(w,spell);
    n.invest   = invest;
    n.spellNew = true;
    }
  if(p.hold!=hold || p.holdSlot!=holdSlot) {
    p.hold     = hold;
    p.holdSlot = holdSlot;
    p.npc->netHold(itemByName(w,hold),holdSlot);
    if(!hold.empty())
      Log::i("[multi] ",p.nick," holds ",hold," ",holdSlot);
    }
  p.npc->netSetSkill(skill); // after equipment: it has own bonuses
  }

void Multi::applyMonster(Mon& m, const uint8_t* d, size_t size) {
  if(m.npc==nullptr || size==0)
    return;
  if(m.respawn && Gothic::inst().world()!=nullptr)
    applyRespawn(*Gothic::inst().world(),m,true); // it is alive and somebody sees it
  auto* n = m.npc->multi();
  if(m.dead || n==nullptr)
    return;
  MultiReader r(d,size);
  int32_t     hp = 0, hpMax = 0;
  if(!readBody(r,*n,hp,hpMax))
    return;
  m.npc->netSetHealth(std::clamp(hp,1,std::max(1,m.npc->attribute(ATR_HITPOINTSMAX))),0);
  }

void Multi::applyDeath(Mon& m, bool silent) {
  m.owner   = 0;
  m.respawn = false;
  if(m.npc!=nullptr) {
    m.dead = true;
    m.npc->netKill(silent);
    }
  }

void Multi::applyRespawn(World& w, Mon& m, bool force) {
  if(!m.dead || m.npc==nullptr) {
    m.respawn = false;
    return;
    }
  auto* wp  = w.findPoint(m.wp,false);
  auto  pos = wp!=nullptr ? wp->position() : m.npc->position();
  auto& pl  = *w.player();
  if(!force && (pl.qDistTo(pos)<SafeDist*SafeDist || pl.qDistTo(*m.npc)<SafeDist*SafeDist)) {
    m.respawn = true;
    return;
    }
  auto  net = std::make_unique<MultiNpc>();
  net->key  = m.npc->multi()!=nullptr ? m.npc->multi()->key : 0;
  m.npc->setMulti(nullptr);
  w.removeNpc(*m.npc);
  m.npc     = wp!=nullptr ? w.addNpc(m.inst,m.wp) : w.addNpc(m.inst,pos);
  m.dead    = false;
  m.respawn = false;
  m.owner   = 0;
  if(m.npc==nullptr)
    return;
  w.script().fixNpcPosition(*m.npc,0,0);
  seen[m.npc] = true;
  m.npc->setMulti(std::move(net));
  }

void Multi::onMessage(const std::vector<uint8_t>& msg) {
  if(msg.empty())
    return;
  MultiReader r(msg.data()+1,msg.size()-1);
  auto*       w  = Gothic::inst().world();
  auto*       pl = w==nullptr ? nullptr : w->player();
  const bool  in = worldSerial!=0 && pl!=nullptr;

  switch(MultiMsg(msg[0])) {
    case MultiMsg::Welcome:
      myId   = r.u32();
      online = r.ok;
      heroSent = 0;
      retry  = 0;
      Log::i("[multi] online as player ",myId,", monsters come back after ",r.i32()," s");
      if(mode==Join)
        notify("Połączono z hostem");
      break;
    case MultiMsg::Refuse:
      refused = true;
      notify("Host odmówił: "+r.str());
      break;
    case MultiMsg::Joined: {
      const uint32_t id = r.u32();
      const auto     nm = r.str();
      if(!r.ok)
        break;
      players[id].nick = nm;
      nextAllies = 0;
      notify("Gracz "+nm+" jest w grze");
      break;
      }
    case MultiMsg::Left: {
      auto it = players.find(r.u32());
      if(it==players.end())
        break;
      notify("Gracz "+it->second.nick+" wychodzi");
      if(in) {
        dropPets(it->second);
        dropAvatar(it->second);
        }
      if(deal.here && deal.peer==it->first)
        deal = Trade();
      if(askedBy==it->first)
        askedBy = 0;
      players.erase(it);
      break;
      }
    case MultiMsg::Player: {
      const uint32_t id    = r.u32();
      const uint64_t world = r.u64();
      const uint8_t* d     = nullptr;
      size_t         n     = 0;
      if(r.blob(d,n) && in)
        applyPlayer(id,world,d,n);
      break;
      }
    case MultiMsg::Owner: {
      const uint64_t key   = r.u64();
      const uint32_t owner = r.u32();
      const uint8_t* d     = nullptr;
      size_t         n     = 0;
      auto           it    = monsters.find(key);
      if(!r.blob(d,n) || !in || it==monsters.end() || it->second.npc==nullptr)
        break;
      Mon& m = it->second;
      if(m.dead && !m.respawn)
        break;
      const uint32_t was = m.owner;
      if(was!=myId || owner!=myId)
        applyMonster(m,d,n);
      m.owner = owner;
      if(auto* net = m.npc->multi(); net!=nullptr)
        m.npc->netSetPuppet(owner!=0 && owner!=myId);
      break;
      }
    case MultiMsg::MonsterState:
      while(in && !r.end()) {
        const uint64_t key = r.u64();
        const uint8_t* d   = nullptr;
        size_t         n   = 0;
        if(!r.blob(d,n))
          break;
        auto it = monsters.find(key);
        if(it!=monsters.end() && it->second.owner!=myId)
          applyMonster(it->second,d,n);
        }
      break;
    case MultiMsg::MonsterDead: {
      const bool silent = r.u8()!=0;
      while(in && !r.end()) {
        auto it = monsters.find(r.u64());
        if(r.ok && it!=monsters.end() && !it->second.dead)
          applyDeath(it->second,silent);
        }
      break;
      }
    case MultiMsg::MonsterAlive:
      while(in && !r.end()) {
        auto it = monsters.find(r.u64());
        if(r.ok && it!=monsters.end())
          applyRespawn(*w,it->second,false);
        }
      break;
    case MultiMsg::MonsterHurt: {
      const uint32_t who   = r.u32();
      const uint64_t key   = r.u64();
      const int32_t  value = r.i32();
      auto           it    = monsters.find(key);
      if(r.ok && in && it!=monsters.end() && it->second.owner==myId && it->second.npc!=nullptr && value>0)
        it->second.npc->netHit(avatar(who),value);
      break;
      }
    case MultiMsg::YouHurt: {
      const uint32_t who = r.u32();
      const uint64_t key = r.u64();
      if(key==0) {
        // nobody can defend himself in a talk or in the menu
        auto* by = avatar(who);
        if(r.ok && in && by!=nullptr && !isAlly(*by) && !Gothic::inst().isInDialog() && !Gothic::inst().isPause() && pl->qDistTo(*by)<SafeDist*SafeDist) {
          pl->takeDamage(*by,nullptr);
          if(CommandLine::inst().isSagaTest())
            Log::i("[multi] other player hits, hp ",pl->attribute(ATR_HITPOINTS));
          }
        break;
        }
      auto it = monsters.find(key);
      if(r.ok && in && it!=monsters.end() && it->second.npc!=nullptr && !it->second.dead &&
         pl->qDistTo(*it->second.npc)<SafeDist*SafeDist) {
        pl->takeDamage(*it->second.npc,nullptr);
        if(CommandLine::inst().isSagaTest())
          Log::i("[multi] monster of other player hits, hp ",pl->attribute(ATR_HITPOINTS));
        }
      break;
      }
    case MultiMsg::LootNews: {
      // host shares one list with the server, so only server can tell, that it is new
      const bool isNew = r.u8()!=0;
      const auto rob   = readRobbery(r);
      // the next tick of the hero puts it into the bag
      if(rob.id!=0 && (loot.add(rob) || isNew))
        fresh.insert(rob.id);
      break;
      }
    case MultiMsg::ShotBy: {
      const uint32_t who    = r.u32();
      const uint64_t key    = r.u64();
      const uint32_t tPl    = r.u32();
      const uint64_t tKey   = r.u64();
      const uint8_t  kind   = r.u8();
      const bool     spell  = kind==1;
      const int      level  = r.u8();
      const auto     name   = r.str();
      if(!r.ok || !in)
        break;
      Npc* by = nullptr;
      Npc* to = nullptr;
      if(key==0)
        by = avatar(who);
      else if(auto it = monsters.find(key); it!=monsters.end() && !it->second.dead)
        by = it->second.npc;
      if(tPl!=0)
        to = tPl==myId ? pl : avatar(tPl);
      else if(auto it = monsters.find(tKey); it!=monsters.end())
        to = it->second.npc;
      const size_t itm = itemByName(*w,name);
      if(CommandLine::inst().isSagaTest())
        Log::i("[multi] shot ",name," from ",key==0 ? "player" : "monster"," known ",by!=nullptr);
      if(by!=nullptr && by->multi()!=nullptr && by->multi()->kind!=MultiNpc::Local && itm!=size_t(-1))
        {
        if(kind==2) {
          by->netCast(itm,to);
          if(key==0) {
            players[who].cast   = itm;
            players[who].castAt = Application::tickCount();
            }
          } else {
          by->netShot(itm,spell,std::clamp(level,1,10),to);
          }
        }
      break;
      }
    case MultiMsg::FromPlayer: {
      const uint32_t who = r.u32();
      if(r.ok)
        onTalk(who,r);
      break;
      }
    case MultiMsg::PetsBy: {
      const uint32_t who = r.u32();
      if(r.ok && in)
        applyPets(who,r);
      break;
      }
    default:
      break;
    }
  }

void Multi::onPuppetHurt(Npc& npc, Npc* by, int32_t value) {
  auto* n = npc.multi();
  if(n==nullptr || value<=0)
    return;
  if(by!=nullptr && (by->isPlayer() || myPets.find(by)!=myPets.end()))
    onCredit(npc);
  MultiWriter m(MultiMsg::Hurt);
  m.u64(n->key);
  m.i32(value);
  send(m.d);
  }

void Multi::onAvatarHurt(Npc& avatar, Npc& by) {
  auto* a = avatar.multi();
  auto* b = by.multi();
  if(a==nullptr || (!by.isPlayer() && (b==nullptr || b->key==0)))
    return;
  MultiWriter m(MultiMsg::HurtPlayer);
  m.u32(a->player);
  m.u64(by.isPlayer() ? 0 : b->key);
  send(m.d);
  }

void Multi::onShot(Npc& by, const Npc* target, size_t item, bool spell, int level) {
  sendShot(by,target,item,spell ? 1 : 0,level);
  }

void Multi::onCast(Npc& by, const Npc* target, size_t item) {
  sendShot(by,target,item,2,1);
  }

void Multi::sendShot(Npc& by, const Npc* target, size_t item, uint8_t kind, int level) {
  if(!online || worldSerial==0)
    return;
  const auto* n = by.multi();
  if(!by.isPlayer() && (n==nullptr || n->kind!=MultiNpc::Local || n->key==0))
    return;
  auto* sym = symbolOf(by.world(),item);
  if(sym==nullptr)
    return;
  const auto* t = target==nullptr ? nullptr : target->multi();
  MultiWriter m(MultiMsg::Shot);
  m.u64(by.isPlayer() ? 0 : n->key);
  m.u32(target!=nullptr && target->isPlayer() ? myId : (t!=nullptr && !t->pet ? t->player : 0));
  m.u64(t!=nullptr ? t->key : 0);
  m.u8 (kind);
  m.u8 (uint8_t(std::clamp(level,1,10)));
  m.str(sym->name());
  send(m.d);
  }

void Multi::paint(Painter& p, const Matrix4x4& vp, int w, int h, float scale) {
  auto* world = Gothic::inst().world();
  auto* pl    = world==nullptr ? nullptr : world->player();
  if(mode==Off || worldSerial==0 || pl==nullptr || world->netSerial!=worldSerial)
    return;
  for(auto& [id,i]:players) {
    auto& fnt = Resources::font(ally(id)==Ally::Both ? Resources::FontType::Yellow : Resources::FontType::Normal,scale);
    if(i.npc==nullptr || pl->qDistTo(*i.npc)>4000.f*4000.f)
      continue;
    auto  pos = i.npc->displayPosition();
    float pw  = 1;
    vp.project(pos.x,pos.y,pos.z,pw);
    if(pw<=0)
      continue;
    pos /= pw;
    const auto name = PastaTexts::toCp1250(i.nick+(i.npc->isDead() ? " (nie żyje)" : ""));
    const auto sz   = fnt.textSize(name);
    const int  x    = int((0.5f*pos.x+0.5f)*float(w))-sz.w/2;
    const int  y    = int((0.5f*pos.y+0.5f)*float(h));
    if(x+sz.w>0 && x<w && y>0 && y<h)
      fnt.drawText(p,x,y,name);
    }
  }

Npc* Multi::nearestPlayer() {
  for(auto& [id,p]:players)
    if(p.npc!=nullptr)
      return p.npc;
  return nullptr;
  }

Npc* Multi::nearestShared() {
  auto* w  = Gothic::inst().world();
  auto* pl = w==nullptr ? nullptr : w->player();
  Npc*  ret = nullptr;
  if(pl==nullptr || worldSerial!=w->netSerial)
    return nullptr;
  for(auto& [key,m]:monsters)
    if(m.npc!=nullptr && !m.dead && (ret==nullptr || pl->qDistTo(*m.npc)<pl->qDistTo(*ret)))
      ret = m.npc;
  return ret;
  }

std::string Multi::describe() {
  size_t mine = 0, other = 0, dead = 0, visible = 0;
  for(auto& [key,m]:monsters) {
    dead  += m.dead;
    mine  += (m.owner!=0 && m.owner==myId);
    other += (m.owner!=0 && m.owner!=myId);
    }
  std::string who;
  for(auto& [id,p]:players)
    if(id!=myId && p.npc!=nullptr) {
      ++visible;
      const auto v = p.npc->position();
      who += " "+p.nick+"@"+std::to_string(int(v.x))+","+std::to_string(int(v.y))+","+std::to_string(int(v.z))+" hp "+std::to_string(p.hp)+(p.form.empty() ? "" : " as "+p.form)+
             (p.spell.empty() ? "" : " spell "+p.spell+" "+std::to_string(p.invest))+(p.pets.empty() ? "" : " pets "+std::to_string(p.pets.size()))+
             " ally "+std::to_string(int(ally(id)))+(deal.peer==id ? " trade "+std::to_string(deal.mine.size())+"/"+std::to_string(deal.theirs.size()) : "");
      }
  std::string near;
  if(auto* n = nearestShared()) {
    const auto v = n->position();
    const auto o = monsters[n->multi()->key].owner;
    near = " nearest "+symbolOf(n->world(),n->instanceSymbol())->name()+" key "+std::to_string(n->multi()->key%100000)+
           " at "+std::to_string(int(v.x))+","+std::to_string(int(v.z))+" hp "+std::to_string(n->attribute(ATR_HITPOINTS))+
           (o==0 ? " free" : (o==myId ? " mine" : " puppet"));
    }
  return std::string(online ? "online" : "offline")+" players "+std::to_string(players.size())+" visible "+std::to_string(visible)+who+
         " monsters "+std::to_string(monsters.size())+" mine "+std::to_string(mine)+" other "+std::to_string(other)+" dead "+std::to_string(dead)+near;
  }

// ---- messages from one player to another, server only passes them on

void Multi::talk(uint32_t whom, Talk t, const std::vector<uint8_t>& body) {
  MultiWriter m(MultiMsg::ToPlayer);
  m.u32(whom);
  m.u8 (uint8_t(t));
  m.d.insert(m.d.end(),body.begin(),body.end());
  send(m.d);
  }

std::string Multi::nickOf(uint32_t id) const {
  auto it = players.find(id);
  return it==players.end() ? "" : it->second.nick;
  }

uint32_t Multi::playerNear() const {
  auto*    w    = Gothic::inst().world();
  auto*    pl   = w==nullptr ? nullptr : w->player();
  uint32_t ret  = 0;
  float    best = TradeDist*TradeDist;
  if(pl==nullptr || worldSerial!=w->netSerial)
    return 0;
  for(auto& [id,p]:players)
    if(id!=myId && p.npc!=nullptr && p.hero!=0 && pl->qDistTo(*p.npc)<best) {
      best = pl->qDistTo(*p.npc);
      ret  = id;
      }
  return ret;
  }

// ---- alliance

static uint64_t myHero() {
  auto* s = Gothic::inst().gameSession();
  return s==nullptr ? 0 : s->multiHero().id;
  }

Multi::Ally Multi::ally(uint32_t id) const {
  auto it = players.find(id);
  if(it==players.end() || it->second.hero==0)
    return Ally::None;
  const bool me = allies.find({myHero(),it->second.hero})!=allies.end();
  return me ? (it->second.ally ? Ally::Both : Ally::Asked) : (it->second.ally ? Ally::Invited : Ally::None);
  }

bool Multi::isAlly(const Npc& n) const {
  return n.isAvatar() && ally(n.multi()->player)==Ally::Both;
  }

void Multi::setAlly(uint32_t id, bool yes) {
  auto it = players.find(id);
  if(it==players.end() || it->second.hero==0 || myHero()==0)
    return;
  const auto pair = std::make_pair(myHero(),it->second.hero);
  if(yes)
    allies.insert(pair); else
    allies.erase(pair);
  storeAllies();
  nextAllies = 0;
  if(!yes)
    notify("Sojusz zerwany. "+it->second.nick+" nie jest już twoim sojusznikiem");
  else if(it->second.ally)
    notify("Macie sojusz: "+it->second.nick+" i ty dostajecie razem doświadczenie");
  else
    notify("Czekasz na zgodę: "+it->second.nick);
  }

void Multi::storeAllies() {
  std::ofstream out("multi_sojusze.txt",std::ios::trunc);
  for(auto& [a,b]:allies)
    out << std::hex << a << ' ' << b << '\n';
  if(!out.good())
    Log::e("[multi] unable to write multi_sojusze.txt");
  }

void Multi::tickAllies() {
  // said again and again: hero of any side may change after loading of a save
  const uint64_t now = Application::tickCount();
  if(!online || now<nextAllies || myHero()==0)
    return;
  nextAllies = now+2000;
  for(auto& [id,p]:players)
    if(id!=myId) {
      MultiWriter b{MultiMsg(0)};
      b.u64(myHero());
      b.u8 (allies.find({myHero(),p.hero})!=allies.end() ? 1 : 0);
      b.d.erase(b.d.begin());
      talk(id,Talk::Ally,b.d);
      }
  }

void Multi::onCredit(Npc& monster) {
  auto* n = monster.multi();
  if(n==nullptr || n->credit)
    return;
  n->credit = true;
  if(n->key==0)
    return;
  MultiWriter b{MultiMsg(0)};
  b.u64(n->key);
  b.d.erase(b.d.begin());
  for(auto& [id,p]:players)
    if(id!=myId && p.world==worldKey && ally(id)==Ally::Both)
      talk(id,Talk::Credit,b.d);
  }

// ---- trade

auto Multi::goods() -> std::vector<Goods> {
  std::vector<Goods> ret;
  auto*              w = Gothic::inst().world();
  if(w==nullptr || w->player()==nullptr || w->player()->isTransformed())
    return ret;
  for(auto i=w->player()->inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i) {
    if(i->isMission() || i.isEquipped())
      continue;
    Goods g;
    g.name  = itemName(*w,&*i);
    g.title = std::string(i->displayName());
    g.count = uint32_t(i.count());
    if(g.name.empty() || g.name=="ITARRUNETELEPORT_PASS")
      continue;
    auto it = std::find_if(ret.begin(),ret.end(),[&](const Goods& x){ return x.name==g.name; });
    if(it==ret.end())
      ret.push_back(std::move(g)); else
      it->count += g.count;
    }
  return ret;
  }

void Multi::tradeStart(uint32_t id) {
  if(players.find(id)==players.end())
    return;
  tradeCancel();
  deal          = Trade();
  deal.peer     = id;
  deal.here     = true;
  deal.rev      = uint32_t(MultiLoot::random());
  if(askedBy==id) {
    deal.there    = true;
    deal.revThere = askedRev;
    }
  askedBy = 0;
  MultiWriter b{MultiMsg(0)};
  b.u32(deal.rev);
  b.d.erase(b.d.begin());
  talk(id,Talk::TradeAsk,b.d);
  }

void Multi::tradeOffer(const Goods& g) {
  if(!deal.here || !deal.there)
    return;
  auto it = std::find_if(deal.mine.begin(),deal.mine.end(),[&](const Goods& x){ return x.name==g.name; });
  if(it==deal.mine.end()) {
    if(g.count==0 || deal.mine.size()>=MaxGoods)
      return;
    deal.mine.push_back(g);
    }
  else if(g.count==0)
    deal.mine.erase(it);
  else
    it->count = g.count;
  ++deal.rev;
  deal.ready = deal.readyThere = false;
  MultiWriter b{MultiMsg(0)};
  b.u32(deal.rev);
  for(auto& i:deal.mine) {
    b.str(i.name);
    b.str(i.title);
    b.u32(i.count);
    }
  b.d.erase(b.d.begin());
  talk(deal.peer,Talk::TradeOffer,b.d);
  }

void Multi::tradeReady(bool yes) {
  if(!deal.here || !deal.there || (yes && deal.mine.empty() && deal.theirs.empty()))
    return;
  deal.ready = yes;
  MultiWriter b{MultiMsg(0)};
  b.u32(deal.rev);
  b.u32(deal.revThere);
  b.u8 (yes ? 1 : 0);
  b.d.erase(b.d.begin());
  talk(deal.peer,Talk::TradeReady,b.d);
  }

void Multi::tradeCancel() {
  if(deal.here)
    talk(deal.peer,Talk::TradeCancel);
  deal = Trade();
  }

void Multi::tickTrade(World& w) {
  if(!deal.here)
    return;
  auto& pl = *w.player();
  auto* he = avatar(deal.peer);
  if(he==nullptr || pl.isDown() || pl.isTransformed() || pl.qDistTo(*he)>TradeDist*TradeDist*2.25f) {
    notify("Wymiana przerwana");
    tradeCancel();
    return;
    }
  // one computer decides, so there can not be two different answers
  if(deal.there && deal.ready && deal.readyThere && myId<deal.peer)
    commitTrade(w);
  }

void Multi::commitTrade(World& w) {
  auto& he = players[deal.peer];
  auto& me = Gothic::inst().gameSession()->multiHero();
  if(he.hero==0 || me.id==0 || he.hero==me.id) {
    tradeCancel();
    return;
    }
  const auto have = goods();
  for(auto& i:deal.mine) {
    auto it = std::find_if(have.begin(),have.end(),[&](const Goods& x){ return x.name==i.name; });
    if(it==have.end() || it->count<i.count) {
      notify("Wymiana przerwana: nie masz już tego, co dajesz");
      tradeCancel();
      return;
      }
    }

  auto give = [&](const std::vector<Goods>& list, bool mine) {
    if(list.empty())
      return;
    MultiRobbery r;
    r.id         = MultiLoot::random();
    r.time       = int64_t(std::time(nullptr));
    r.part       = Gothic::inst().sagaPart();
    r.trade      = true;
    r.victim     = mine ? me.id : he.hero;
    r.robber     = mine ? he.hero : me.id;
    r.victimNick = mine ? nick : he.nick;
    r.robberNick = mine ? he.nick : nick;
    for(auto& i:list)
      r.items.push_back({i.name,i.count});
    loot.add(r);
    fresh.insert(r.id);
    MultiWriter m(MultiMsg::Loot);
    writeRobbery(m,r);
    send(m.d);
    };
  give(deal.mine,  true);
  give(deal.theirs,false);
  Log::i("[multi] trade with ",he.nick,": gives ",deal.mine.size()," takes ",deal.theirs.size());
  talk(deal.peer,Talk::TradeDone);
  deal = Trade();
  (void)w;
  }

void Multi::onTalk(uint32_t who, MultiReader& r) {
  auto it = players.find(who);
  if(it==players.end() || who==myId)
    return;
  auto&      p    = it->second;
  const auto t    = Talk(r.u8());
  const bool mine = deal.here && deal.peer==who;
  switch(t) {
    case Talk::Ally: {
      const uint64_t hero = r.u64();
      const bool     yes  = r.u8()!=0;
      if(!r.ok || hero==0)
        break;
      if(p.hero!=hero)
        p.ally = false;
      p.hero = hero;
      const auto was = ally(who);
      p.ally = yes;
      if(was!=ally(who)) {
        if(was==Ally::Both) {
          // he has left the alliance
          allies.erase({myHero(),hero});
          storeAllies();
          nextAllies = 0;
          notify(p.nick+" zrywa sojusz");
          }
        else if(ally(who)==Ally::Both)
          notify("Macie sojusz: "+p.nick+" i ty dostajecie razem doświadczenie");
        else if(ally(who)==Ally::Invited)
          notify(p.nick+" proponuje sojusz. Podejdź i naciśnij F6");
        }
      break;
      }
    case Talk::Credit: {
      const uint64_t key = r.u64();
      auto           m   = monsters.find(key);
      if(r.ok && worldSerial!=0 && ally(who)==Ally::Both && m!=monsters.end() && !m->second.dead && m->second.npc!=nullptr && m->second.npc->multi()!=nullptr)
        m->second.npc->multi()->credit = true;
      break;
      }
    case Talk::TradeAsk: {
      const uint32_t rev = r.u32();
      if(!r.ok)
        break;
      if(mine) {
        // it may also be a new beginning
        const bool open = deal.there;
        deal.there    = true;
        deal.revThere = rev;
        deal.theirs.clear();
        deal.ready = deal.readyThere = false;
        if(open) {
          deal.mine.clear();
          deal.rev++;
          MultiWriter b{MultiMsg(0)};
          b.u32(deal.rev);
          b.d.erase(b.d.begin());
          talk(who,Talk::TradeAsk,b.d);
          }
        break;
        }
      askedBy  = who;
      askedRev = rev;
      notify(p.nick+" chce handlować. Podejdź i naciśnij F6");
      break;
      }
    case Talk::TradeOffer: {
      Trade n;
      n.revThere = r.u32();
      while(!r.end() && n.theirs.size()<MaxGoods) {
        Goods g;
        g.name  = r.str();
        g.title = r.str();
        g.count = r.u32();
        for(auto& c:g.title)
          if(uint8_t(c)<' ')
            c = ' ';
        n.theirs.push_back(std::move(g));
        }
      if(!r.ok || !mine)
        break;
      deal.there    = true;
      deal.revThere = n.revThere;
      deal.theirs   = std::move(n.theirs);
      deal.ready    = deal.readyThere = false;
      break;
      }
    case Talk::TradeReady: {
      const uint32_t his = r.u32(), my = r.u32();
      const bool     yes = r.u8()!=0;
      if(r.ok && mine)
        deal.readyThere = yes && his==deal.revThere && my==deal.rev;
      break;
      }
    case Talk::TradeCancel:
      if(askedBy==who)
        askedBy = 0;
      if(mine) {
        deal = Trade();
        notify(p.nick+" przerywa wymianę");
        }
      break;
    case Talk::TradeDone:
      if(mine)
        deal = Trade();
      break;
    }
  }
