#include "aitalk.h"
#include "fabula.h"

#include <Tempest/Application>
#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <algorithm>
#include <map>

#include "game/pastatexts.h"
#include "game/gamesession.h"
#include "game/gamescript.h"
#include "game/questlog.h"
#include "utils/fileutil.h"
#include "utils/gthfont.h"
#include "utils/string_frm.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "commandline.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static constexpr float TALK_DIST   = 1000;
static constexpr float LOST_DIST   = 7000;
static constexpr float ARRIVE_DIST = 700;
// busy gpu makes answers really slow
static constexpr uint64_t ANSWER_TIME = 180000;

static ScriptFn stateFn(GameScript& s, std::initializer_list<const char*> names) {
  for(auto* n:names)
    if(auto* sym = s.findSymbol(n))
      return ScriptFn(sym->index());
  return ScriptFn();
  }

static ScriptFn attackState(GameScript& s) { return stateFn(s,{"ZS_ATTACK"}); }
static ScriptFn followState(GameScript& s) { return stateFn(s,{"ZS_FOLLOWPC","ZS_FOLLOW_PLAYER"}); }
static ScriptFn leadState  (GameScript& s) { return stateFn(s,{"ZS_GUIDEPC", "ZS_GUIDE_PLAYER"}); }

static bool isBusyFighting(Npc& n) {
  return n.isDown() || n.isInState(attackState(n.world().script()));
  }

static std::string orderFile(std::string_view slot) {
  const auto dot = slot.rfind('.');
  return std::string(slot.substr(0,dot)) + ".ai.txt";
  }

static std::string slotName(std::string_view slot) {
  const auto sl = slot.find_last_of("\\/");
  if(sl!=std::string_view::npos)
    slot = slot.substr(sl+1);
  // tests share directory of the bridge with real game: keep memory of player's saves untouched
  return (CommandLine::inst().isSagaTest() ? "test_" : "") + std::string(slot.substr(0,slot.rfind('.')));
  }

AiTalk::AiTalk() {
  }

AiTalk::~AiTalk() {
  }

auto AiTalk::instanceName(const Npc& who) -> std::string {
  auto* w   = Gothic::inst().world();
  auto* sym = w!=nullptr ? w->script().findSymbol(size_t(who.instanceSymbol())) : nullptr;
  return sym!=nullptr ? std::string(sym->name()) : std::string();
  }

void AiTalk::onNewGame() {
  pendingNew  = true;
  pendingSlot = "";
  }

void AiTalk::onLoadGame(std::string_view slot) {
  pendingNew  = false;
  pendingSlot = slot;
  }

void AiTalk::onSaveGame(std::string_view slot) {
  // same life-time as a save-file: no orders - no file
  try {
    std::string txt;
    for(auto& o:orders)
      txt += o.inst + "\t" + modeName(o.mode) + "\t" + o.point + "\t" + PastaTexts::toUtf8(o.label) + "\t" + o.home + "\n";
    const auto path = orderFile(slot);
    if(!txt.empty() || FileUtil::exists(TextCodec::toUtf16(path))) {
      WFile f(path);
      f.write(txt.data(),txt.size());
      }
    }
  catch(...) {
    Log::e("[ai] unable to save orders");
    }
  bridge.send({"SAVE",slotName(slot)});
  }

void AiTalk::onWorldLoaded() {
  if(!Gothic::inst().isSaga() || Gothic::settingsGetI("SAGA","wylaczAI")!=0)
    return;

  const int part = Gothic::inst().sagaPart();
  auto root = TextCodec::toUtf8(std::u16string(CommandLine::inst().rootPath()));
  bridge.setHello({"HELLO",Gothic::inst().sagaPart()==1 ? "1" : "2",root});
  if(!bridge.isStarted()) {
    if(!bridge.start())
      return;
    }
  else if(helloPart!=part) {
    bridge.send({"HELLO",Gothic::inst().sagaPart()==1 ? "1" : "2",root});
    }

  helloPart = part;
  watch     = Watch();
  tickBarks(false);
  idleNext  = Application::tickCount()+30000;

  const float volume = Gothic::settingsSoundVolume();
  device.setGlobalVolume(volume);

  if(pendingNew) {
    orders.clear();
    bridge.send({"NEW"});
    }
  else if(!pendingSlot.empty()) {
    orders.clear();
    const auto path = orderFile(pendingSlot);
    if(FileUtil::exists(TextCodec::toUtf16(path))) try {
      RFile       f(path);
      std::string txt(f.size(),'\0');
      txt.resize(f.read(txt.data(),txt.size()));
      std::string_view src = txt;
      while(!src.empty()) {
        const auto e  = src.find('\n');
        auto       ln = src.substr(0,e);
        src = e==std::string_view::npos ? std::string_view() : src.substr(e+1);
        std::string_view fld[5];
        for(auto& i:fld) {
          const auto t = ln.find('\t');
          i  = ln.substr(0,t);
          ln = t==std::string_view::npos ? std::string_view() : ln.substr(t+1);
          }
        if(fld[0].empty())
          continue;
        Order o;
        o.inst  = fld[0];
        for(auto m:{Mode::Lead,Mode::Wait,Mode::Beat,Mode::Go,Mode::Carry,Mode::Fetch,Mode::Distract})
          if(fld[1]==modeName(m))
            o.mode = m;
        o.home  = fld[4];
        o.point = fld[2];
        o.label = PastaTexts::toCp1250(fld[3]);
        orders.emplace_back(std::move(o));
        }
      }
    catch(...) {
      Log::e("[ai] unable to load orders");
      }
    bridge.send({"LOAD",slotName(pendingSlot)});
    }
  pendingNew  = false;
  pendingSlot = "";
  }

void AiTalk::onSessionClosed() {
  cancel(true);
  tickBarks(false);
  tradeInst = "";
  watch = Watch();
  }

void AiTalk::cancel(bool notify) {
  if(notify && (npc!=nullptr || micOn))
    bridge.send({"CANCEL"});
  unhold();
  voice    = SoundEffect();
  npc      = nullptr;
  typing   = false;
  micOn    = false;
  ended    = false;
  subtitle = "";
  heroText = "";
  input    = "";
  phraseEnd = 0;
  phrases.clear();
  actions.clear();
  }

void AiTalk::status(std::string_view text, uint64_t time) {
  statusText = text;
  statusEnd  = Application::tickCount()+time;
  }

// keeps npc in place, facing the hero, until unhold
void AiTalk::hold(Npc& who, std::string_view anim) {
  if(hasMode(who) || isBusyFighting(who) || who.interactive()!=nullptr)
    return;
  auto* pl = Gothic::inst().player();
  who.clearAiQueue();
  if(!held)
    who.stopWalking();
  held = true;
  who.aiPush(AiQueue::aiLookAtNpc(pl));
  who.aiPush(AiQueue::aiTurnToNpc(pl));
  if(!anim.empty())
    who.aiPush(AiQueue::aiPlayAnim(anim));
  for(int i=0; i<40; ++i)
    who.aiPush(AiQueue::aiWait(250));
  }

void AiTalk::unhold() {
  if(!held)
    return;
  held = false;
  if(npc==nullptr || npc->isDown() || hasMode(*npc) || isBusyFighting(*npc))
    return;
  npc->clearAiQueue();
  npc->aiPush(AiQueue::aiStopLookAt());
  npc->aiPush(AiQueue::aiContinueRoutine());
  }

void AiTalk::start(Npc& to) {
  if(npc!=&to)
    unhold();
  voice = SoundEffect();
  phrases.clear();
  actions.clear();
  subtitle  = "";
  phraseEnd = 0;
  ended     = false;
  npc       = &to;
  holdNext  = 0;
  idleEnd   = Application::tickCount()+ANSWER_TIME;
  }

void AiTalk::finish() {
  if(npc==nullptr)
    return;
  Npc& who = *npc;
  auto act = std::move(actions);
  unhold();
  npc      = nullptr;
  ended    = false;
  subtitle = "";
  actions.clear();
  who.stopDlgAnim();
  for(auto& a:act)
    if(!execute(who,a.command,a.target,a.label) && a.command=="PAY")
      break; // no money - no deal
  }

void AiTalk::ask(Npc& to, std::string_view text) {
  start(to);
  heroText = text;
  heroEnd  = Application::tickCount()+PastaTexts::readTime(text);
  status(ready ? "..." : "AI si\xEA uruchamia...",ANSWER_TIME);
  bridge.send({"ASK",instanceName(to),PastaTexts::toUtf8(to.displayName()),context(to),PastaTexts::toUtf8(text)});
  }

bool AiTalk::keyDown(const KeyEvent& e, Npc* focus, bool uiFree) {
  if(!bridge.isStarted())
    return false;

  if(typing) {
    downKeys.push_back(uint32_t(e.key));
    if(e.key==Event::K_ESCAPE) {
      cancel(false);
      return true;
      }
    if(e.key==Event::K_Return) {
      typing = false;
      auto  txt = std::move(input);
      Npc*  to  = npc;
      input = "";
      if(to!=nullptr && txt.find_first_not_of(' ')!=std::string::npos)
        ask(*to,txt); else
        cancel(false);
      return true;
      }
    return keyRepeat(e);
    }

  if(!uiFree || (e.key!=Event::K_T && e.key!=Event::K_V) || micOn)
    return false;

  auto* pl = Gothic::inst().player();
  if(pl==nullptr || pl->isDown())
    return false;
  if(focus==nullptr && npc!=nullptr)
    focus = npc;
  if(focus==nullptr || focus->isPlayer() || focus->isDown() || (!focus->isHuman() && instanceName(*focus)!="ORC_2200_SHAMAN" && instanceName(*focus)!="FREEMINEORC"))
    return false;
  if(focus->qDistTo(*pl)>TALK_DIST*TALK_DIST) {
    status("Podejd\x9F bli\xBF""ej.",2000);
    return true;
    }

  downKeys.push_back(uint32_t(e.key));
  if(npc!=nullptr)
    bridge.send({"CANCEL"});
  start(*focus);
  if(e.key==Event::K_T) {
    typing = true;
    input  = "";
    statusText = "";
    } else {
    micOn    = true;
    micStart = Application::tickCount();
    bridge.send({"MIC"});
    status("S\xB3ucham... (pu\x9C\xE6 V, \xBF""eby wys\xB3""a\xE6)",60000);
    }
  // model reads about this person, while player is still typing or speaking
  bridge.send({"WARM",instanceName(*focus),PastaTexts::toUtf8(focus->displayName()),context(*focus)});
  return true;
  }

bool AiTalk::keyRepeat(const KeyEvent& e) {
  if(!typing)
    return false;
  if(e.key==Event::K_Back) {
    if(!input.empty())
      input.pop_back();
    return true;
    }
  if(e.code>=0x20 && input.size()<220) {
    const char32_t c = e.code;
    std::u16string s(1,char16_t(c));
    input += PastaTexts::toCp1250(TextCodec::toUtf8(s));
    }
  return true;
  }

bool AiTalk::keyUp(const KeyEvent& e) {
  if(micOn && e.key==Event::K_V) {
    micOn = false;
    if(npc!=nullptr && Application::tickCount()-micStart>250) {
      idleEnd = Application::tickCount()+ANSWER_TIME;
      status("...",ANSWER_TIME);
      bridge.send({"MICEND",instanceName(*npc),PastaTexts::toUtf8(npc->displayName()),context(*npc)});
      } else {
      cancel(false);
      bridge.send({"CANCEL"});
      status("Przytrzymaj V, kiedy m\xF3wisz.",2500);
      }
    }
  auto it = std::find(downKeys.begin(),downKeys.end(),uint32_t(e.key));
  if(it==downKeys.end())
    return false;
  downKeys.erase(it);
  return true;
  }

// what has already happened in Khorinis: lines like II&!KRUK_PADL depend on it
static std::string worldState(GameScript& sc) {
  std::string ret;
  for(auto& i:sc.story().stories().states())
    ret += (ret.empty() ? "" : ",") + i;
  return ret;
  }

std::string AiTalk::context(Npc& to) const {
  auto&       world = to.world();
  auto&       sc    = world.script();
  auto&       pl    = *Gothic::inst().player();
  const auto  time  = world.time();
  std::string ret;

  auto add = [&](const char* key, std::string_view val) {
    if(!ret.empty())
      ret.push_back('|');
    ret += key;
    ret.push_back('=');
    for(char c:val)
      ret.push_back(c=='|' ? ' ' : c);
    };
  auto addN = [&](const char* key, int64_t v) { add(key,std::to_string(v)); };
  auto guild = [&](const Npc& n) {
    auto* g = sc.findSymbol("TXT_GUILDS");
    if(n.guild()==0 || g==nullptr || n.guild()>=g->count())
      return std::string();
    return PastaTexts::toUtf8(g->get_string(uint16_t(n.guild())));
    };

  addN("day",time.day());
  addN("hour",time.hour());
  addN("min",time.minute());
  addN("chapter",sc.story().talkChapter());
  add ("stan",worldState(sc));
  add ("guild",guild(to));
  add ("hero_guild",guild(pl));
  addN("hero_level",pl.level());
  addN("hero_hp",pl.attribute(ATR_HITPOINTS));
  addN("hero_hpmax",pl.attribute(ATR_HITPOINTSMAX));
  if(auto* a = pl.currentArmor())
    add("armor",PastaTexts::toUtf8(a->displayName()));
  addN("bron",pl.weaponState()!=WeaponState::NoWeapon);
  addN("friend",to.isFriend());
  addN("walczy",to.isInState(attackState(sc)));

  const auto inst = instanceName(to);
  addN("spokojny",isCalm(to));
  if(auto own = !Fabula::isEnabled() ? std::string() : sc.story().forge().about(to); !own.empty())
    add("wlasne",PastaTexts::toUtf8(own));
  for(auto& o:orders)
    if(o.inst==inst) {
      add("tryb",modeName(o.mode));
      add("cel",PastaTexts::toUtf8(o.label));
      }

  std::string inv;
  for(auto i=to.inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i) {
    if(i.isEquipped())
      continue;
    auto name = PastaTexts::toUtf8(i->displayName());
    std::erase_if(name,[](char c) { return c==';' || c=='*'; });
    if(!inv.empty())
      inv += ";";
    // third field: item of a quest, companion does not let it go for free
    inv += name + "*" + std::to_string(i.count()) + (i->isMission() ? "*M" : "");
    }
  add("inv",inv);

  // for a deal: things of both sides with their price
  auto goods = [](Npc& n, bool quest) {
    std::string ret;
    for(auto i=n.inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i) {
      if(i.isEquipped() || (!quest && i->isMission()))
        continue;
      auto name = PastaTexts::toUtf8(i->displayName());
      std::erase_if(name,[](char c) { return c==';' || c=='*'; });
      ret += (ret.empty() ? "" : ";") + name + "*" + std::to_string(i.count()) + "*" + std::to_string(i->cost());
      }
    return ret;
    };
  add("ceny",goods(to,false));
  add("hero_inv",goods(pl,false));
  if(auto* g = sc.goldId(); g!=nullptr)
    add("waluta",PastaTexts::toUtf8(sc.currencyName()));

  std::map<std::string,int>  names;
  std::string                near, dead, all, safe, strong;
  int                        nearCnt = 0;
  for(uint32_t i=0; i<world.npcCount(); ++i) {
    auto* n = world.npcById(i);
    if(n==nullptr || n->isPlayer() || !n->isHuman())
      continue;
    names[std::string(n->displayName())]++;
    }
  for(uint32_t i=0; i<world.npcCount(); ++i) {
    auto* n = world.npcById(i);
    if(n==nullptr || n->isPlayer() || !n->isHuman() || n==&to)
      continue;
    const auto name   = std::string(n->displayName());
    const auto utf    = PastaTexts::toUtf8(name);
    const bool unique = names[name]==1;
    if(unique) {
      auto& dst = n->isDead() ? dead : all;
      dst += (dst.empty() ? "" : ";") + utf;
      if(!n->isDead() && isCalm(*n))
        safe += (safe.empty() ? "" : ";") + utf;
      if(!n->isDead() && n->level()>=to.level()+8)
        strong += (strong.empty() ? "" : ";") + utf;
      }
    if(!n->isDead() && nearCnt<4 && n->qDistTo(to)<800*800) {
      near += (near.empty() ? "" : ";") + utf;
      ++nearCnt;
      }
    }
  add("osoby",all);
  add("martwi",dead);
  add("obok",near);
  add("chronieni",safe);
  add("silniejsi",strong);

  // what is around
  if(auto* wp = world.findWayPoint(to.position()))
    add("wp",wp->name);
  if(auto* mob = to.interactive())
    add("zajecie",mob->schemeName());
  if(auto* mob = pl.interactive())
    add("hero_zajecie",mob->schemeName());
  if(auto* wpn = pl.activeWeapon())
    add("hero_bron",PastaTexts::toUtf8(wpn->displayName()));
  std::string beasts;
  int         beastCnt = 0;
  for(uint32_t i=0; i<world.npcCount() && beastCnt<4; ++i) {
    auto* n = world.npcById(i);
    if(n==nullptr || n->isHuman() || n->isPlayer() || n->qDistTo(to)>2500*2500)
      continue;
    beasts += (beasts.empty() ? "" : ";") + PastaTexts::toUtf8(n->displayName()) + (n->isDead() ? " (martwe)" : "");
    ++beastCnt;
    }
  add("zwierzeta",beasts);
  return ret;
  }

void AiTalk::process(const std::vector<std::string>& msg) {
  auto arg = [&](size_t i) { return i<msg.size() ? std::string_view(msg[i]) : std::string_view(); };

  if(msg[0]=="READY") {
    ready = true;
    Log::i("[ai] ready");
    return;
    }
  if(msg[0]=="STATE") {
    const bool err = arg(1)=="error";
    status(PastaTexts::toCp1250(arg(2)),err ? 5000 : ANSWER_TIME);
    if(err) {
      Log::e("[ai] ",std::string(arg(2)));
      if(phrases.empty() && phraseEnd==0 && !typing && !micOn)
        cancel(false);
      }
    return;
    }
  if(msg[0]=="BARK") {
    if(npc==nullptr && barks.size()<8)
      barks.push_back({std::string(arg(1)),PastaTexts::toCp1250(arg(2)),TextCodec::toUtf16(std::string(arg(3)))});
    return;
    }
  if(npc==nullptr || typing || micOn)
    return;

  if(msg[0]=="HEARD") {
    heroText = PastaTexts::toCp1250(arg(1));
    heroEnd  = Application::tickCount()+PastaTexts::readTime(heroText);
    return;
    }
  if(arg(1)!=instanceName(*npc))
    return;

  if(msg[0]=="SAY") {
    statusText = "";
    phrases.push_back({PastaTexts::toCp1250(arg(2)),TextCodec::toUtf16(std::string(arg(3)))});
    return;
    }
  if(msg[0]=="ACT") {
    if(!arg(2).empty())
      npc->startFaceAnim(arg(2),1,uint64_t(-1));
    if(!arg(3).empty() && npc->bodyStateMasked()==BS_STAND && npc->weaponState()==WeaponState::NoWeapon)
      hold(*npc,arg(3));
    if(!arg(4).empty())
      give(*npc,PastaTexts::toCp1250(arg(4)),size_t(std::max(1,std::atoi(std::string(arg(5)).c_str()))));
    if(!arg(6).empty())
      actions.push_back({std::string(arg(6)),PastaTexts::toCp1250(arg(7)),PastaTexts::toCp1250(arg(8))});
    return;
    }
  if(msg[0]=="END") {
    statusText = "";
    ended      = true;
    ++answers;
    }
  }

void AiTalk::give(Npc& from, std::string_view item, size_t count) {
  auto* pl = Gothic::inst().player();
  if(pl==nullptr)
    return;
  for(auto i=from.inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i) {
    if(i.isEquipped() || i->displayName()!=item)
      continue;
    const size_t id  = i->clsId();
    const size_t num = std::min(count,i.count());
    pl->addItem(id,from,num);
    string_frm txt("Otrzymano: ",item," (",int(num),")");
    Gothic::inst().onPrint(txt);
    return;
    }
  }

void AiTalk::tick(uint64_t dt, bool inDialog) {
  if(!bridge.isStarted())
    return;

  for(auto& m:bridge.receive())
    if(!m.empty())
      process(m);

  auto* pl = Gothic::inst().player();
  if(pl==nullptr)
    return;

  if(npc!=nullptr) {
    auto* w     = Gothic::inst().world();
    bool  valid = false;
    for(uint32_t i=0; i<w->npcCount() && !valid; ++i)
      valid = w->npcById(i)==npc;
    if(!valid) {
      held = false;
      npc  = nullptr;
      cancel(true);
      return;
      }
    const float maxDist = hasMode(*npc) ? 2500.f : TALK_DIST*1.5f;
    if(inDialog || pl->isDead() || npc->isDown() || npc->qDistTo(*pl)>maxDist*maxDist || Application::tickCount()>idleEnd)
      cancel(true);
    }

  if(inDialog && !wasTalk) {
    auto* w = Gothic::inst().world();
    for(uint32_t i=0; i<w->npcCount(); ++i) {
      auto* n = w->npcById(i);
      if(n!=nullptr && !n->isPlayer() && Gothic::inst().isNpcInDialog(*n)) {
        talkInst = instanceName(*n);
        wasTalk  = true;
        break;
        }
      }
    }
  if(inDialog)
    talkEnd = Application::tickCount(); else
    wasTalk = false;

  tickSpeech();
  tickHold();
  tickTrade();
  tickBarks(!inDialog && npc==nullptr && !pl->isDead());
  if(!inDialog) {
    tickOrders(dt);
    const uint64_t t0 = Application::tickCount();
    tickWorld(dt);
    if(Application::tickCount()-t0>15)
      Log::i("[ai] slow watch ",Application::tickCount()-t0," ms");
    }
  }

void AiTalk::tickSpeech() {
  if(npc==nullptr || typing || micOn)
    return;
  const uint64_t now = Application::tickCount();
  if(now<phraseEnd)
    return;
  if(phrases.empty()) {
    if(phraseEnd!=0) {
      npc->stopDlgAnim();
      phraseEnd = 0;
      subtitle  = "";
      }
    if(ended)
      finish();
    return;
    }

  auto ph = std::move(phrases.front());
  phrases.pop_front();
  uint64_t time = PastaTexts::readTime(ph.txt);
  try {
    Tempest::Sound snd(ph.file);
    voice = device.load(snd);
    if(!voice.isEmpty() && snd.timeLength()>0) {
      auto* pl = Gothic::inst().player();
      const float d = std::sqrt(npc->qDistTo(*pl));
      voice.setVolume(std::clamp(1.2f-d/2500.f,0.25f,1.f));
      voice.play();
      time = snd.timeLength();
      }
    }
  catch(...) {
    Log::e("[ai] unable to play voice");
    }
  subtitle  = std::move(ph.txt);
  heroText  = "";
  phraseEnd = now+time+120;
  idleEnd   = phraseEnd+60000;
  npc->startFaceAnim("VISEME",1,time);
  }

void AiTalk::tickHold() {
  if(npc==nullptr)
    return;
  const uint64_t now = Application::tickCount();
  if(now<holdNext)
    return;
  holdNext = now+8000;
  hold(*npc,"");
  }

bool AiTalk::hasMode(const Npc& who) const {
  const auto inst = instanceName(who);
  for(auto& o:orders)
    if(o.inst==inst)
      return true;
  return false;
  }

void AiTalk::release(Npc& who) {
  const auto inst = instanceName(who);
  std::erase_if(orders,[&](const Order& o) { return o.inst==inst; });
  if(who.isDown())
    return;
  who.setTempAttitude(who.attitude());
  who.setTarget(nullptr);
  who.clearAiQueue();
  if(who.weaponState()!=WeaponState::NoWeapon)
    who.aiPush(AiQueue::aiRemoveWeapon());
  who.aiPush(AiQueue::aiContinueRoutine());
  }

Npc* AiTalk::findEnemy(Npc& who) const {
  auto* pl    = Gothic::inst().player();
  Npc*  ret   = nullptr;
  float best  = 3000.f*3000.f;
  who.world().detectNpc(pl->position(),3000,[&](Npc& n) {
    if(&n==&who || n.isPlayer() || n.isDown() || hasMode(n))
      return;
    const bool attacks = n.target()==pl && (isBusyFighting(n) || n.isMonster());
    if(!attacks && !(n.isMonster() && n.isEnemy(*pl)))
      return;
    float d = n.qDistTo(*pl);
    if(attacks)
      d *= 0.1f;
    if(d<best) {
      best = d;
      ret  = &n;
      }
    });
  return ret;
  }

bool AiTalk::applyOrder(Npc& who, const Order& o) {
  auto& sc = who.world().script();
  auto  fn = o.mode==Mode::Follow ? followState(sc) : leadState(sc);
  if(!fn.isValid())
    return false;
  if(who.interactive()!=nullptr)
    who.setInteraction(nullptr);
  who.clearAiQueue();
  return who.startState(fn,o.point);
  }

bool AiTalk::execute(Npc& who, std::string_view command, std::string_view target, std::string_view label) {
  auto* pl = Gothic::inst().player();
  if(pl==nullptr || who.isDown() || who.isPlayer())
    return false;
  auto&      world = who.world();
  const auto inst  = instanceName(who);
  Log::i("[ai] ",inst,": ",std::string(command)," ",std::string(target));

  if(command=="STOP") {
    release(who);
    return true;
    }

  if(command=="FOLLOW" || command=="LEAD") {
    Order o;
    o.inst  = inst;
    o.label = label;
    if(command=="LEAD") {
      o.mode = Mode::Lead;
      const WayPoint* p = nullptr;
      if(target.starts_with("WP:")) {
        p = world.findPoint(target.substr(3),false);
        } else {
        for(uint32_t i=0; i<world.npcCount() && p==nullptr; ++i) {
          auto* n = world.npcById(i);
          if(n!=nullptr && n!=&who && n->isHuman() && !n->isDead() && n->displayName()==target)
            p = world.findWayPoint(n->position());
          }
        }
      if(p==nullptr) {
        string_frm txt(who.displayName()," nie zna drogi.");
        Gothic::inst().onPrint(txt);
        bridge.send({"NOTE",inst,"Nie umia\xC5\x82""e\xC5\x9B go tam zaprowadzi\xC4\x87."});
        return false;
        }
      o.point = p->name;
      }
    std::erase_if(orders,[&](const Order& i) { return i.inst==inst; });
    if(!applyOrder(who,o))
      return false;
    orders.emplace_back(std::move(o));
    return true;
    }

  if(command=="HELP") {
    auto* enemy = findEnemy(who);
    if(enemy==nullptr) {
      // nobody to fight with: goes with hero and joins next fight
      return hasMode(who) || execute(who,"FOLLOW","","");
      }
    who.clearAiQueue();
    who.setTarget(enemy);
    return who.startState(attackState(world.script()),"");
    }

  if(command=="TRADE") {
    if(!onTrade || !onTrade(*pl,who))
      return false;
    tradeInst = inst;
    return true;
    }

  if(command=="SWAP")
    return swap(who,target,label);

  if(command=="PAY") {
    auto*        g   = world.script().goldId();
    const size_t num = size_t(std::max(0,std::atoi(std::string(target).c_str())));
    if(g==nullptr || num==0 || pl->inventory().goldCount()<num) {
      Gothic::inst().onPrint("Nie masz czym zap\xB3""aci\xE6.");
      note(who,"Bezimienny obieca\xB3 ci zap\xB3""at\xEA, ale nie mia\xB3 pieni\xEA""dzy. Nic z umowy.");
      return false;
      }
    who.addItem(g->index(),*pl,num);
    string_frm txt("Zap\xB3""acono: ",int(num));
    Gothic::inst().onPrint(txt);
    note(who,"Bezimienny zap\xB3""aci\xB3 ci: " + std::to_string(num) + ".");
    return true;
    }

  if(command=="HEAL") {
    pl->changeAttribute(ATR_HITPOINTS,pl->attribute(ATR_HITPOINTSMAX)-pl->attribute(ATR_HITPOINTS));
    string_frm txt(who.displayName()," leczy twoje rany.");
    Gothic::inst().onPrint(txt);
    note(who,"Wyleczy\xB3""e\x9C rany Bezimiennego.");
    return true;
    }

  if(command=="PEACE") {
    if(who.attitude()==ATT_HOSTILE)
      who.setAttitude(ATT_NEUTRAL);
    release(who);
    note(who,"Pogodzi\xB3""e\x9C si\xEA z Bezimiennym.");
    return true;
    }

  if(command=="HUNT") {
    Npc*  beast = nullptr;
    float best  = 3500.f*3500.f;
    for(uint32_t i=0; i<world.npcCount(); ++i) {
      auto* n = world.npcById(i);
      if(n==nullptr || n->isPlayer() || n->isHuman() || n->isDown() || n->displayName()!=target || n->qDistTo(who)>=best)
        continue;
      best  = n->qDistTo(who);
      beast = n;
      }
    if(beast==nullptr)
      return execute(who,"HELP","","");
    if(who.interactive()!=nullptr)
      who.setInteraction(nullptr);
    who.clearAiQueue();
    who.setTarget(beast);
    return who.startState(attackState(world.script()),"");
    }

  for(auto m:{Mode::Wait,Mode::Beat,Mode::Go,Mode::Carry,Mode::Fetch,Mode::Distract})
    if(command==modeName(m))
      return startTask(who,m,target,label);

  if(command=="ATTACK") {
    std::erase_if(orders,[&](const Order& i) { return i.inst==inst; });
    who.clearAiQueue();
    who.setTempAttitude(ATT_HOSTILE);
    who.setTarget(pl);
    return who.startState(attackState(world.script()),"");
    }
  return false;
  }

auto AiTalk::modeName(Mode m) -> const char* {
  switch(m) {
    case Mode::Follow:   return "FOLLOW";
    case Mode::Lead:     return "LEAD";
    case Mode::Wait:     return "WAIT";
    case Mode::Beat:     return "BEAT";
    case Mode::Go:       return "GO";
    case Mode::Carry:    return "CARRY";
    case Mode::Fetch:    return "FETCH";
    case Mode::Distract: return "DISTRACT";
    }
  return "FOLLOW";
  }

// story depends on them: they do not fight for hero, and nobody fights with them
bool AiTalk::isCalm(const Npc& who) {
  const auto inst = instanceName(who);
  return who.isImmortal() || inst.starts_with("PC_") || inst.starts_with("KD") || inst.starts_with("GUR_") || inst.starts_with("EBR_100");
  }

void AiTalk::note(const Npc& who, const std::string& txt) {
  bridge.send({"NOTE",instanceName(who),PastaTexts::toUtf8(txt)});
  }

Npc* AiTalk::findPerson(Npc& who, std::string_view name) const {
  auto& world = who.world();
  Npc*  ret   = nullptr;
  for(uint32_t i=0; i<world.npcCount(); ++i) {
    auto* n = world.npcById(i);
    if(n==nullptr || n==&who || n->isPlayer() || !n->isHuman() || n->isDead() || n->displayName()!=name)
      continue;
    if(ret==nullptr || n->qDistTo(who)<ret->qDistTo(who))
      ret = n;
    }
  return ret;
  }

// "name*count;name*count": checks everything first, so nobody gives anything for nothing
bool AiTalk::swap(Npc& who, std::string_view get, std::string_view put) {
  struct Part { size_t id; size_t count; std::string name; };
  auto parse = [](Npc& from, std::string_view txt, std::vector<Part>& out) {
    while(!txt.empty()) {
      const auto e  = txt.find(';');
      auto       it = txt.substr(0,e);
      txt = e==std::string_view::npos ? std::string_view() : txt.substr(e+1);
      const auto s = it.rfind('*');
      if(s==std::string_view::npos)
        return false;
      const auto   name = it.substr(0,s);
      const size_t need = size_t(std::max(1,std::atoi(std::string(it.substr(s+1)).c_str())));
      bool         ok   = false;
      for(auto i=from.inventory().iterator(Inventory::T_Inventory); i.isValid() && !ok; ++i) {
        auto nm = std::string(i->displayName());
        std::erase_if(nm,[](char c) { return c==';' || c=='*'; });
        if(i.isEquipped() || i->isMission() || nm!=name || i.count()<need)
          continue;
        out.push_back({i->clsId(),need,std::move(nm)});
        ok = true;
        }
      if(!ok)
        return false;
      }
    return true;
    };

  auto*             pl = Gothic::inst().player();
  std::vector<Part> mine, his;
  if(!parse(*pl,put,mine) || !parse(who,get,his) || (mine.empty() && his.empty())) {
    Gothic::inst().onPrint("Wymiana nie dosz\xB3""a do skutku.");
    note(who,"Wymiana z Bezimiennym nie dosz\xB3""a do skutku, bo czego\x9C zabrak\xB3o.");
    return false;
    }
  auto list = [](const std::vector<Part>& l) {
    std::string ret;
    for(auto& i:l)
      ret += (ret.empty() ? "" : ", ") + i.name + " (" + std::to_string(i.count) + ")";
    return ret;
    };
  for(auto& i:mine)
    who.addItem(i.id,*pl,i.count);
  for(auto& i:his)
    pl->addItem(i.id,who,i.count);
  if(!mine.empty())
    Gothic::inst().onPrint("Oddano: " + list(mine));
  if(!his.empty())
    Gothic::inst().onPrint("Otrzymano: " + list(his));
  note(who,his.empty() ? "Bezimienny da\xB3 ci w prezencie: " + list(mine) + "."
                       : "Wymieni\xB3""e\x9C si\xEA z Bezimiennym: ty da\xB3""e\x9C " + list(his) + ", on da\xB3 " + list(mine) + ".");
  return true;
  }

bool AiTalk::startTask(Npc& who, Mode m, std::string_view target, std::string_view label) {
  auto& world = who.world();
  Order o;
  o.inst  = instanceName(who);
  o.mode  = m;
  o.label = label;
  if(m==Mode::Go) {
    const WayPoint* p = nullptr;
    if(target.starts_with("WP:"))
      p = world.findPoint(target.substr(3),false);
    else if(auto* n = findPerson(who,target))
      p = world.findWayPoint(n->position());
    if(p==nullptr) {
      string_frm txt(who.displayName()," nie zna drogi.");
      Gothic::inst().onPrint(txt);
      note(who,"Nie wiesz, jak tam doj\x9C\xE6.");
      return false;
      }
    o.point = p->name;
    }
  else if(m!=Mode::Wait) {
    auto* n = findPerson(who,target);
    if(n==nullptr || (m==Mode::Beat && (isCalm(*n) || isCalm(who)))) {
      string_frm txt(who.displayName()," rezygnuje.");
      Gothic::inst().onPrint(txt);
      note(who,"Nic z tego nie wysz\xB3o: " + std::string(target) + " jest poza twoim zasi\xEAgiem.");
      return false;
      }
    o.point = instanceName(*n);
    if(m==Mode::Fetch) {
      auto* p = world.findWayPoint(Gothic::inst().player()->position());
      if(p==nullptr)
        return false;
      o.home = p->name;
      }
    // context for companion: name of a person
    if(m==Mode::Beat)
      o.home = label;
    if(m!=Mode::Carry)
      o.label = target;
    }
  std::erase_if(orders,[&](const Order& i) { return i.inst==o.inst; });
  if(who.interactive()!=nullptr)
    who.setInteraction(nullptr);
  who.clearAiQueue();
  who.clearGoTo();
  if(m==Mode::Wait)
    who.stopWalking();
  orders.emplace_back(std::move(o));
  return true;
  }

void AiTalk::walkTo(Order& o, Npc& who, const Vec3& to, Npc* person) {
  if(o.age<o.walkNext)
    return;
  const bool close = person!=nullptr && who.qDistTo(*person)<900.f*900.f && who.canSeeNpc(*person,true);
  o.walkNext = o.age + (close ? 1000 : 3000);
  if(who.interactive()!=nullptr)
    who.setInteraction(nullptr);
  if(!who.isAiQueueEmpty())
    who.clearAiQueue();
  if(who.weaponState()!=WeaponState::NoWeapon)
    who.aiPush(AiQueue::aiRemoveWeapon());
  who.aiPush(AiQueue::aiSetWalkMode(o.mode==Mode::Go || o.mode==Mode::Distract ? WalkBit::WM_Walk : WalkBit::WM_Run));
  if(close)
    who.aiPush(AiQueue::aiGoToNpc(person));
  else if(auto* p = who.world().findWayPoint(to))
    who.aiPush(AiQueue::aiGoToPoint(*p));
  }

void AiTalk::face(Npc& who, Npc& to) {
  if(who.interactive()!=nullptr || who.isDown() || isBusyFighting(who) || !who.isAiQueueEmpty())
    return;
  who.clearGoTo();
  who.stopWalking();
  who.aiPush(AiQueue::aiTurnToNpc(&to));
  for(int i=0; i<6; ++i)
    who.aiPush(AiQueue::aiWait(250));
  }

AiTalk::Task AiTalk::tickTask(Order& o, Npc& who) {
  static constexpr uint64_t PERIOD = 500;
  auto* pl    = Gothic::inst().player();
  auto& world = who.world();
  auto& sc    = world.script();
  auto  name  = [](const Npc& n) { return std::string(n.displayName()); };
  o.age += PERIOD;

  if(o.mode==Mode::Wait) {
    if(o.age>40*60*1000)
      return Task::Done;
    if(!isBusyFighting(who) && !who.isTalk() && who.isAiQueueEmpty()) {
      if(who.qDistTo(*pl)<800.f*800.f)
        face(who,*pl);
      else {
        who.stopWalking();
        for(int i=0; i<4; ++i)
          who.aiPush(AiQueue::aiWait(500));
        }
      }
    return Task::Active;
    }

  // nobody sees them: engine does not move people, who are so far from hero
  const bool hidden = who.qDistTo(*pl)>6000.f*6000.f;

  if(o.mode==Mode::Go) {
    auto* p = world.findPoint(o.point,false);
    if(p==nullptr || (o.phase==0 && o.age>10*60*1000) || (o.phase==1 && o.age>5*60*1000))
      return Task::Done;
    if(isBusyFighting(who))
      return Task::Active;
    if(o.phase==1) {
      if(who.isAiQueueEmpty()) {
        who.stopWalking();
        for(int i=0; i<4; ++i)
          who.aiPush(AiQueue::aiWait(500));
        }
      return Task::Active;
      }
    if(hidden && o.age>20000 && (pl->position()-p->position()).length()>6000.f) {
      who.clearAiQueue();
      who.setPosition(p->position());
      who.updateTransform();
      }
    if(who.qDistTo(p)<400.f*400.f) {
      who.clearAiQueue();
      who.clearGoTo();
      o.phase = 1;
      o.age   = 0;
      note(who,"Doszed\xB3""e\x9C tam, gdzie wys\xB3""a\xB3 ci\xEA Bezimienny: " + o.label + ".");
      return Task::Active;
      }
    walkTo(o,who,p->position(),nullptr);
    return Task::Active;
    }

  const auto id  = sc.findSymbolIndex(o.point);
  Npc*       oth = id!=size_t(-1) ? world.findNpcByInstance(id) : nullptr;
  const char* kind = o.mode==Mode::Beat ? o.home.c_str() : (o.mode==Mode::Carry ? "WIADOMOSC" : (o.mode==Mode::Fetch ? "ZAWOLANIE" : "ZAGADUJE"));
  auto shout = [&]() { bridge.send({"KRZYK",instanceName(who),kind,PastaTexts::toUtf8(oth->displayName())}); };

  if(oth==nullptr || oth->isDead()) {
    note(who,"Nic z tego, o co prosi\xB3 Bezimienny. Tej osoby ju\xBF nie ma.");
    return Task::Done;
    }
  const float dist = std::sqrt(who.qDistTo(*oth));

  if(o.mode==Mode::Beat) {
    auto grudge = [&]() { bridge.send({"ZAL",instanceName(*oth),PastaTexts::toUtf8(who.displayName()),o.home=="PLOTKA" ? "PLOTKA" : "ZLECENIE"}); };
    if(who.isDown()) {
      if(o.phase==1) {
        note(who,"Poszed\xB3""e\x9C pobi\xE6 kogo\x9C dla Bezimiennego i sam oberwa\xB3""e\x9C. Bi\xB3 ci\xEA " + name(*oth) + ".");
        note(*oth,name(who) + " rzuci\xB3 si\xEA na ciebie i przegra\xB3.");
        }
      return Task::Done;
      }
    if(oth->isDown()) {
      if(o.phase==1) {
        note(who,"Pobi\xB3""e\x9C dla Bezimiennego: " + name(*oth) + ".");
        grudge();
        string_frm txt(who.displayName()," wyr\xF3wna\xB3 rachunki: ",oth->displayName(),".");
        Gothic::inst().onPrint(txt);
        }
      return Task::Done;
      }
    if(o.age>10*60*1000 || o.tries>8) {
      note(who,"Odpu\x9C""ci\xB3""e\x9C sobie bijatyk\xEA. To by\xB3 " + name(*oth) + ".");
      return Task::Done;
      }
    if(hidden && oth->qDistTo(*pl)>6000.f*6000.f && o.age>20000) {
      const bool won = int(rnd()%100)<std::clamp(50+5*(who.level()-oth->level()),10,90);
      string_frm txt("Podobno ",won ? oth->displayName() : who.displayName()," oberwa\xB3. Bi\xB3: ",won ? who.displayName() : oth->displayName(),".");
      Gothic::inst().onPrint(txt);
      note(who,(won ? "Pobi\xB3""e\x9C dla Bezimiennego: " : "Przez Bezimiennego oberwa\xB3""e\x9C w bijatyce. Bi\xB3 ci\xEA ") + name(*oth) + ".");
      if(won)
        grudge();
      return Task::Done;
      }
    if(who.isInState(attackState(sc)) && who.target()==oth)
      return Task::Active;
    if(isBusyFighting(who) && who.target()!=nullptr && !who.target()->isDown())
      return Task::Active; // somebody else attacks him
    if(dist>700.f) {
      walkTo(o,who,oth->position(),oth);
      return Task::Active;
      }
    if(o.phase==0)
      shout();
    o.phase = 1;
    o.tries++;
    o.walkNext = 0;
    who.clearAiQueue();
    who.clearGoTo();
    who.stopWalking();
    who.setTarget(oth);
    who.startState(attackState(sc),"");
    return Task::Active;
    }

  // message, invitation or a chat
  if(who.isDown() || o.age>10*60*1000)
    return Task::Done;
  if(isBusyFighting(who))
    return Task::Active;
  if(o.phase==0) {
    const bool sees = !hidden || oth->qDistTo(*pl)<6000.f*6000.f;
    if(dist>350.f && (sees || o.age<20000)) {
      walkTo(o,who,oth->position(),oth);
      return Task::Active;
      }
    who.clearAiQueue();
    if(!hidden)
      shout();
    if(o.mode==Mode::Carry) {
      note(*oth,name(who) + " przekaza\xB3 ci wiadomo\x9C\xE6 od Bezimiennego: \"" + o.label + "\".");
      note(who,"Przekaza\xB3""e\x9C wiadomo\x9C\xE6. Dosta\xB3 j\xB9 " + name(*oth) + ".");
      string_frm txt(oth->displayName()," zna ju\xBF twoj\xB9 wiadomo\x9C\xE6.");
      Gothic::inst().onPrint(txt);
      }
    if(o.mode==Mode::Fetch) {
      note(*oth,name(who) + " przyprowadzi\xB3 ci\xEA do Bezimiennego, bo ten chcia\xB3 z tob\xB9 m\xF3wi\xE6.");
      o.phase = 1;
      return Task::Done;
      }
    o.phase = 1;
    o.age   = 0;
    }
  const uint64_t talk = o.mode==Mode::Distract ? 45000 : 4000;
  const bool     calm = !oth->isDown() && !isBusyFighting(*oth) && oth!=npc;
  if(o.age>=talk || dist>800.f || !calm) {
    if(calm && !hasMode(*oth)) {
      oth->clearAiQueue();
      oth->aiPush(AiQueue::aiContinueRoutine());
      }
    if(o.mode==Mode::Distract)
      note(who,"Zagadywa\xB3""e\x9C dla Bezimiennego: " + name(*oth) + ".");
    return Task::Done;
    }
  face(who,*oth);
  face(*oth,who);
  return Task::Active;
  }

// trader waits, until hero closes the window
void AiTalk::tickTrade() {
  if(tradeInst.empty())
    return;
  auto*      world = Gothic::inst().world();
  auto*      pl    = Gothic::inst().player();
  const auto id    = world->script().findSymbolIndex(tradeInst);
  auto*      who   = id!=size_t(-1) ? world->findNpcByInstance(id) : nullptr;
  if(who!=nullptr && isTrading && isTrading() && !who->isDown() && !isBusyFighting(*who)) {
    face(*who,*pl);
    return;
    }
  tradeInst = "";
  if(who!=nullptr && !who->isDown() && !isBusyFighting(*who) && !hasMode(*who) && who!=npc) {
    who->clearAiQueue();
    who->aiPush(AiQueue::aiContinueRoutine());
    }
  }

void AiTalk::tickOrders(uint64_t dt) {
  static constexpr uint64_t PERIOD = 500;
  if(ordersNext>dt) {
    ordersNext -= dt;
    return;
    }
  ordersNext = PERIOD;

  auto* pl    = Gothic::inst().player();
  auto* world = Gothic::inst().world();
  if(pl==nullptr || world==nullptr || pl->isDead())
    return;
  auto& sc = world->script();

  for(size_t i=0; i<orders.size(); ++i) {
    auto&      o   = orders[i];
    const auto id  = sc.findSymbolIndex(o.inst);
    auto*      who = id!=size_t(-1) ? world->findNpcByInstance(id) : nullptr;
    if(who==nullptr)
      continue; // other world
    if(who->isDead()) {
      orders.erase(orders.begin()+ptrdiff_t(i));
      --i;
      continue;
      }

    if(o.mode>=Mode::Wait) {
      if(who==npc && o.phase==0 && !isBusyFighting(*who)) {
        face(*who,*pl);
        o.walkNext = 0;
        continue;
        }
      if(tickTask(o,*who)==Task::Done) {
        const Order end = o;
        release(*who);
        std::erase_if(orders,[&](const Order& i) { return i.inst==end.inst; });
        if(end.mode==Mode::Fetch && end.phase==1) {
          // both go to a place, where hero has asked for it
          for(auto& in:{end.inst,end.point}) {
            Order g;
            g.inst  = in;
            g.mode  = Mode::Go;
            g.point = end.home;
            g.label = "miejsce spotkania";
            std::erase_if(orders,[&](const Order& i) { return i.inst==in; });
            orders.emplace_back(std::move(g));
            }
          }
        return;
        }
      continue;
      }

    const float dist = std::sqrt(who->qDistTo(*pl));
    o.lost = dist>LOST_DIST ? o.lost+PERIOD : 0;
    if(o.lost>30000) {
      string_frm txt(who->displayName()," zosta\xB3 w tyle i wraca do siebie.");
      Gothic::inst().onPrint(txt);
      release(*who);
      return;
      }

    if(o.mode==Mode::Lead) {
      auto* p = world->findPoint(o.point,false);
      if(p==nullptr || (who->qDistTo(p)<ARRIVE_DIST*ARRIVE_DIST && dist<1200)) {
        const auto label = o.label;
        release(*who);
        if(npc==nullptr) {
          start(*who);
          bridge.send({"EVENT",instanceName(*who),PastaTexts::toUtf8(who->displayName()),context(*who),
                       "Doprowadzi\xC5\x82""e\xC5\x9B go na miejsce: " + PastaTexts::toUtf8(label) + "."});
          }
        return;
        }
      }

    if(isBusyFighting(*who) || who->isTalk()) {
      o.offState = 0;
      continue;
      }

    // hero is attacked: companion joins, unless attacker is one of his own people
    if(auto* enemy = findEnemy(*who)) {
      const bool own = enemy->isHuman() && enemy->guild()==who->guild();
      if(enemy->target()==pl && !own) {
        execute(*who,"HELP","","");
        continue;
        }
      }

    const auto fn = o.mode==Mode::Follow ? followState(sc) : leadState(sc);
    if(who->isInState(fn)) {
      o.offState = 0;
      continue;
      }
    // scripts have interrupted the order: give them some time to finish
    o.offState += PERIOD;
    if(o.offState>=3000) {
      o.offState = 0;
      applyOrder(*who,o);
      }
    }
  }

bool AiTalk::isFemale(Npc& who) {
  // lines and voices are male only
  const auto v = who.handle().voice;
  return v==16 || v==17;
  }

// people able to notice and comment: "INSTANCE,meters;..."
std::string AiTalk::listeners(float dist) const {
  auto* pl    = Gothic::inst().player();
  auto* world = Gothic::inst().world();
  if(pl==nullptr || world==nullptr)
    return "";
  std::vector<std::pair<float,Npc*>> list;
  for(uint32_t i=0; i<world->npcCount(); ++i) {
    auto* n = world->npcById(i);
    if(n==nullptr || n->isPlayer() || !n->isHuman() || n->isDown() || isFemale(*n))
      continue;
    const float d = n->qDistTo(*pl);
    if(d>dist*dist || n->isTalk() || isBusyFighting(*n) || n->bodyStateMasked()==BS_LIE || !n->canSeeNpc(*pl,true))
      continue;
    list.emplace_back(d,n);
    }
  std::sort(list.begin(),list.end(),[](const auto& a, const auto& b) { return a.first<b.first; });
  if(list.size()>10)
    list.resize(10);
  std::string ret;
  for(auto& [d,n]:list)
    ret += (ret.empty() ? "" : ";") + instanceName(*n) + "," + std::to_string(int(std::sqrt(d)/100));
  return ret;
  }

void AiTalk::deed(std::string_view tag, std::string_view detail, bool talk, const Npc* who) {
  auto* world = Gothic::inst().world();
  if(world==nullptr || !bridge.isStarted())
    return;
  const uint64_t now  = Application::tickCount();
  const auto     time = world->time();
  auto&          next = tagNext[std::string(tag)];
  if(npc!=nullptr || !barks.empty() || now<barkEnd || now<barkNext || now<next || Gothic::settingsGetI("SAGA","wylaczKomentarze")!=0)
    talk = false;
  bridge.send({"DEED",std::string(tag),PastaTexts::toUtf8(detail),std::to_string(time.day()),std::to_string(time.hour()),std::to_string(time.minute()),
               std::to_string(world->script().story().talkChapter()),listeners(2000),talk ? "1" : "0",who!=nullptr ? instanceName(*who) : "",
               worldState(world->script())});
  if(talk) {
    barkNext = now+18000+rnd()%10000;
    next     = now+60000;
    }
  }

// diary of hero goes to files of people, who are involved. Companion remembers entries by number, so after loading whole diary is sent again
void AiTalk::tickStory(bool first) {
  auto*       world = Gothic::inst().world();
  auto&       log   = world->script().questLog();
  const auto  time  = world->time();
  const auto  day   = std::to_string(first ? -1 : int(time.day()));
  const auto  chap  = std::to_string(world->script().story().talkChapter());
  const auto  who   = !first && Application::tickCount()-talkEnd<3000 ? talkInst : std::string();
  bool        any   = false;

  if(first) {
    std::unordered_map<std::string,int> names;
    for(uint32_t i=0; i<world->npcCount(); ++i)
      if(auto* n = world->npcById(i); n!=nullptr && n->isHuman() && !n->isPlayer())
        names[std::string(n->displayName())]++;
    std::string people;
    for(uint32_t i=0; i<world->npcCount(); ++i)
      if(auto* n = world->npcById(i); n!=nullptr && n->isHuman() && !n->isPlayer() && names[std::string(n->displayName())]==1)
        people += (people.empty() ? "" : ";") + PastaTexts::toUtf8(n->displayName()) + "," + instanceName(*n);
    bridge.send({"PEOPLE",people});
    watch.quests.clear();
    }

  watch.quests.resize(log.questCount(),{0,uint8_t(QuestLog::Status::Running)});
  for(size_t i=0; i<log.questCount(); ++i) {
    auto& q    = log.quest(i);
    auto& seen = watch.quests[i];
    if(q.section!=QuestLog::Mission)
      continue;
    const auto name = PastaTexts::toUtf8(q.name);
    const auto st   = std::to_string(int(q.status));
    for(; seen.first<q.entry.size(); ++seen.first) {
      bridge.send({"STORY","WPIS",name,st,PastaTexts::toUtf8(q.entry[seen.first]),std::to_string(seen.first),day,chap,who});
      any = true;
      }
    if(seen.second!=uint8_t(q.status)) {
      seen.second = uint8_t(q.status);
      bridge.send({"STORY","STAN",name,st,"","0",day,chap,who});
      any = true;
      }
    }
  if(any)
    bridge.send({"STORYEND"});
  }

void AiTalk::tickWorld(uint64_t dt) {
  static constexpr uint64_t PERIOD = 200;
  if(watchNext>dt) {
    watchNext -= dt;
    return;
    }
  watchNext = PERIOD;

  auto* pl    = Gothic::inst().player();
  auto* world = Gothic::inst().world();
  if(pl==nullptr || world==nullptr || pl->isDead())
    return;

  const uint64_t now   = Application::tickCount();
  const bool     first = !watch.valid;
  watch.valid = true;

  tickStory(first);

  // fights
  bool danger = false;
  std::unordered_map<const Npc*,uint8_t> people;
  for(uint32_t i=0; i<world->npcCount(); ++i) {
    auto* n = world->npcById(i);
    if(n==nullptr || n->isPlayer() || n->qDistTo(*pl)>5000.f*5000.f)
      continue;
    const uint8_t st  = n->isDead() ? 2 : (n->isUnconscious() ? 1 : 0);
    const auto    old = watch.people.find(n);
    people[n] = st;
    if(st==0 && n->target()==pl && (isBusyFighting(*n) || n->isMonster()))
      danger = true;
    if(first || old==watch.people.end() || st<=old->second || n->lastHitBy()!=pl)
      continue;
    if(n->isHuman())
      deed(st==2 ? "ZABIL" : "POBIL",n->displayName(),true,n);
    else if(st==2)
      deed("ZWIERZ",n->displayName(),rnd()%2==0);
    }
  watch.people = std::move(people);

  const bool down = pl->isUnconscious();
  if(down && !watch.down) {
    watch.winner    = "";
    watch.winnerNpc = nullptr;
    for(auto& [n,st]:watch.people)
      if(n==pl->lastHitBy()) {
        watch.winner    = std::string(n->displayName());
        watch.winnerNpc = n->isHuman() ? n : nullptr;
        }
    }
  if(!first && !down && watch.down)
    deed("LEZAL",watch.winner,true,watch.people.find(watch.winnerNpc)!=watch.people.end() ? watch.winnerNpc : nullptr);
  watch.down = down;

  // habits
  const bool inAir = pl->isJump();
  if(inAir && !watch.inAir && !danger) {
    if(now-watch.jumpsFrom>12000) {
      watch.jumps     = 0;
      watch.jumpsFrom = now;
      }
    if(++watch.jumps==3)
      deed("SKACZE","",true);
    }
  watch.inAir = inAir;

  const void* mob = pl->interactive();
  if(mob!=watch.mob && mob!=nullptr && !first) {
    const auto& m = *pl->interactive();
    std::string scheme(m.schemeName());
    for(auto& c:scheme)
      c = char(std::toupper(uint8_t(c)));
    if(m.isContainer())
      deed("SKRZYNIA","",true);
    else if(scheme.starts_with("BED"))
      deed("LOZKO","",true);
    else if(scheme.starts_with("STOVE") || scheme.starts_with("PAN"))
      deed("SMAZY","",true);
    else if(scheme.starts_with("BSANVIL"))
      deed("KUJE","",true);
    }
  watch.mob = mob;

  const std::string room(pl->portalName());
  if(room!=watch.room && !room.empty() && !first && world->guildOfRoom(room)!=GIL_NONE)
    deed("WLAZL","",true);
  watch.room = room;

  if(pl->itemsTaken()>watch.items && !first && !listeners(1200).empty())
    deed("PODNOSI","",rnd()%2==0);
  watch.items = pl->itemsTaken();

  const bool weapon = pl->weaponState()!=WeaponState::NoWeapon;
  if(weapon && !watch.weapon && !first && !danger)
    deed("BRON","",true);
  watch.weapon = weapon;

  // state
  const bool wounded = pl->attribute(ATR_HITPOINTS)*4<pl->attribute(ATR_HITPOINTSMAX);
  if(wounded && !watch.wounded && !first && !down)
    deed("RANNY","",true);
  watch.wounded = wounded;

  auto*        a     = pl->currentArmor();
  const size_t armor = a!=nullptr ? a->clsId() : 0;
  if(armor!=watch.armor && armor!=0 && !first)
    deed("ZBROJA",a->displayName(),true);
  watch.armor = armor;

  if(pl->guild()!=watch.guild && !first) {
    auto* g = world->script().findSymbol("TXT_GUILDS");
    deed("AWANS",g!=nullptr && pl->guild()<g->count() ? std::string_view(g->get_string(uint16_t(pl->guild()))) : std::string_view(),true);
    }
  watch.guild = pl->guild();
  if(pl->level()>watch.level && !first)
    deed("POZIOM",std::to_string(pl->level()),true);
  watch.level = pl->level();

  // small talk of people around
  if(now>idleNext) {
    idleNext = now+55000+rnd()%60000;
    if(!danger && now>=barkNext && !listeners(900).empty()) {
      const auto h = world->time().hour();
      std::string tag = (h>=23 || h<4) && rnd()%2==0 ? "NOC" : "MIJA";
      // half of the talks is about progress of the story, rarely said things first
      auto progress = world->script().story().progress();
      if(!progress.empty() && rnd()%2==0) {
        std::shuffle(progress.begin(),progress.end(),rnd);
        tag = *std::min_element(progress.begin(),progress.end(),[this](const auto& a, const auto& b) { return progressSaid[a]<progressSaid[b]; });
        progressSaid[tag]++;
        }
      deed(tag,"",true);
      } else {
      idleNext = now+8000;
      }
    }
  }

void AiTalk::tickBarks(bool allowed) {
  const uint64_t now = Application::tickCount();
  auto*          w   = Gothic::inst().world();
  auto person = [&](const std::string& inst) -> Npc* {
    if(w==nullptr || inst.empty())
      return nullptr;
    const auto id = w->script().findSymbolIndex(inst);
    return id!=size_t(-1) ? w->findNpcByInstance(id) : nullptr;
    };
  auto silence = [&]() {
    if(auto* who = barkText.empty() ? nullptr : person(barkInst))
      who->stopDlgAnim();
    barkText = "";
    barkName = "";
    barkInst = "";
    barkEnd  = 0;
    };

  if(!allowed) {
    if(!barkText.empty() || !barks.empty()) {
      silence();
      barks.clear();
      barkVoice = SoundEffect();
      }
    return;
    }
  if(now<barkEnd)
    return;
  silence();
  if(barks.empty())
    return;

  auto  b   = std::move(barks.front());
  barks.pop_front();
  auto* pl  = Gothic::inst().player();
  auto* who = person(b.inst);
  if(pl==nullptr || who==nullptr || who->isDown() || who->isTalk() || isBusyFighting(*who) || who->qDistTo(*pl)>2500.f*2500.f) {
    Log::i("[ai] bark dropped: ",b.inst,who==nullptr ? " missing" : who->isDown() ? " down" : who->isTalk() ? " talks" : isBusyFighting(*who) ? " fights" : " far");
    barks.clear(); // rest makes no sense without it
    return;
    }
  uint64_t time = PastaTexts::readTime(b.txt);
  try {
    Tempest::Sound snd(b.file);
    barkVoice = device.load(snd);
    if(!barkVoice.isEmpty() && snd.timeLength()>0) {
      const float d = std::sqrt(who->qDistTo(*pl));
      barkVoice.setVolume(std::clamp(1.1f-d/2500.f,0.15f,1.f));
      barkVoice.play();
      time = snd.timeLength();
      }
    }
  catch(...) {
    Log::e("[ai] unable to play remark");
    }
  Log::i("[ai] bark ",b.inst);
  ++barksSaid;
  barkInst = std::move(b.inst);
  barkName = std::string(who->displayName());
  barkText = std::move(b.txt);
  barkEnd  = now+time+250;
  who->startFaceAnim("VISEME",1,time);
  }

static void drawBox(Painter& p, int x, int y, int w, int h) {
  if(auto* t = Resources::loadTexture("DLG_AMBIENT.TGA")) {
    p.setBrush(*t);
    p.drawRect(x,y,w,h, 0,0,t->w(),t->h());
    }
  }

void AiTalk::paint(Painter& p, const Rect& area, float scale, Npc* focus) {
  if(!bridge.isStarted())
    return;
  const uint64_t now  = Application::tickCount();
  const int      dw   = std::min(area.w,int(700*scale));
  const int      dx   = area.x+(area.w-dw)/2;
  const int      pad  = int(12*scale);

  auto block = [&](std::string_view name, std::string_view text, int y, Resources::FontType type) {
    const auto& fName = Resources::font(scale);
    const auto& fText = Resources::font(type,scale);
    const int nameH = name.empty() ? 0 : fName.pixelSize()+pad/2;
    const int textH = fText.textSize(dw-2*pad,text).h;
    const int dh    = nameH+textH+2*pad;
    if(y<0)
      y = area.y+area.h+y-dh;
    drawBox(p,dx,y,dw,dh);
    if(!name.empty())
      fName.drawText(p,dx+(dw-fName.textSize(name).w)/2,y+pad+fName.pixelSize(),name);
    fText.drawText(p,dx+pad,y+pad+nameH+fText.pixelSize(),dw-2*pad,textH,text,AlignHCenter);
    };

  if(!subtitle.empty() && npc!=nullptr)
    block(npc->displayName(),subtitle,area.y+int(45*scale),Resources::FontType::Yellow);
  else if(!heroText.empty() && now<heroEnd)
    block("",heroText,area.y+int(45*scale),Resources::FontType::Normal);
  else if(!barkText.empty())
    block(barkName,barkText,area.y+int(45*scale),Resources::FontType::Normal);

  if(typing && npc!=nullptr) {
    const std::string cursor = (now/500)%2==0 ? "_" : " ";
    string_frm title("Do: ",npc->displayName(),"   (Enter - wy\x9Clij, Esc - anuluj)");
    block(title,input+cursor,-int(60*scale),Resources::FontType::Normal);
    }
  else if(!statusText.empty() && now<statusEnd) {
    const auto& f = Resources::font(scale);
    f.drawText(p,area.x+(area.w-f.textSize(statusText).w)/2,area.y+area.h-int(70*scale),statusText);
    }
  else if(npc==nullptr && focus!=nullptr && focus->isHuman() && !focus->isDown() && Gothic::settingsGetI("SAGA","ukryjPodpowiedzi")==0) {
    const std::string_view txt = "T - napisz   V - m\xF3w";
    const auto& f = Resources::font(scale);
    f.drawText(p,area.x+(area.w-f.textSize(txt).w)/2,area.y+area.h-int(40*scale),txt);
    }
  }
