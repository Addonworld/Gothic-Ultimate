#include "watki.h"

#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

#include "game/fabula.h"
#include "game/pastatexts.h"
#include "game/questlog.h"
#include "game/serialize.h"
#include "utils/fileutil.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

static std::vector<std::string> split(std::string_view s, char sep) {
  std::vector<std::string> ret;
  while(!s.empty()) {
    const auto at = s.find(sep);
    if(at!=0)
      ret.emplace_back(s.substr(0,at));
    s = at==std::string_view::npos ? std::string_view() : s.substr(at+1);
    }
  return ret;
  }

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

static bool isPrefix(std::string_view s, std::string_view p) {
  return s.substr(0,p.size())==p;
  }

static bool isNumber(std::string_view s) {
  return !s.empty() && std::isdigit(static_cast<unsigned char>(s[0]))!=0;
  }

Watki::Watki(GameScript& owner, Fabula& story) : owner(owner), story(story) {
  // characters are from part 2
  if(Gothic::inst().sagaPart()!=2)
    return;
  loadFile();
  Log::i("[watki] blocks: ",blocks.size());
  }

// file is a list of blocks: [ID], then key=value or lines of a dialog
void Watki::parse(const std::u16string& path, const std::function<void(std::string_view id, std::string_view key, std::string_view val)>& fn) {
  if(!FileUtil::exists(path)) {
    Log::e("[watki] no file: ",TextCodec::toUtf8(path));
    return;
    }
  std::string txt;
  try {
    RFile f(path);
    txt.resize(f.size());
    txt.resize(f.read(txt.data(),txt.size()));
    }
  catch(...) {
    Log::e("[watki] unable to read the file");
    return;
    }

  std::string id;
  for(auto& raw:split(txt,'\n')) {
    std::string_view ln = raw;
    while(!ln.empty() && (ln.back()=='\r' || ln.back()==' '))
      ln.remove_suffix(1);
    if(ln.empty() || ln[0]=='#')
      continue;
    if(ln[0]=='[') {
      id = upper(ln.substr(1,ln.find(']')-1));
      fn(id,"",id);
      }
    else if(id.empty())
      continue;
    else if(isPrefix(ln,"B: ") || isPrefix(ln,"N: "))
      fn(id,ln.substr(0,1),ln.substr(3));
    else if(const auto eq = ln.find('='); eq!=std::string_view::npos)
      fn(id,ln.substr(0,eq),ln.substr(eq+1));
    else
      Log::e("[watki] ",id,": unknown line");
    }
  }

std::u16string Watki::logicPath() {
  return Fabula::rootPath()+u"opowiesci/watki.txt";
  }

std::string Watki::lineId(std::string_view block, bool hero, std::string_view voice, size_t nr) {
  char buf[16] = {};
  std::snprintf(buf,sizeof(buf),"_%02d",int(nr));
  return "DIA_WATEK_"+std::string(block)+"_"+(hero ? std::string("15") : std::string(voice))+buf;
  }

void Watki::loadFile() {
  using sv = std::string_view;
  // conditions and effects are same for every version of the story
  parse(logicPath(),[this](sv id, sv key, sv val) {
    if(key.empty()) {
      if(find(id)!=nullptr)
        Log::e("[watki] ",std::string(id),": second block with this name");
      blocks.emplace_back();
      blocks.back().id = std::string(id);
      return;
      }
    auto& b = blocks.back();
    if(key=="kto") {
      for(auto& i:split(val,' ')) {
        const size_t sym = owner.findSymbolIndex(i);
        if(sym==size_t(-1))
          Log::e("[watki] ",b.id,": no such character ",i);
        b.npc.push_back(sym);
        }
      }
    else if(key=="glos")     b.voice  = std::string(val);
    else if(key=="warunek")  b.cond   = split(val,' ');
    else if(key=="skutek")   b.effect = split(val,' ');
    else if(key=="wybory")   b.choice = split(upper(val),' ');
    else if(key=="zostaw")   b.keep   = split(upper(val),' ');
    else if(key=="ukryj")    b.hide   = split(upper(val),' ');
    else if(key=="temat")    b.topic  = PastaTexts::toCp1250(val);
    else if(key=="nr")       b.sort   = std::atoi(std::string(val).c_str());
    else if(key=="koniec")   b.finish = val=="tak";
    else if(key=="stale")    b.always = val=="tak";
    else if(key=="typ") {
      b.sub    = val=="wybor";
      b.tick   = val=="zdarzenie";
      b.filter = val=="filtr";
      b.topicOfTalk = val=="postep";
      b.state  = val=="stan";
      }
    else
      Log::e("[watki] ",b.id,": unknown key ",std::string(key));
    });
  // words depend on a version
  parse(Fabula::storyPath()+u"watki.txt",[this](sv id, sv key, sv val) {
    Block* b = nullptr;
    for(auto& i:blocks)
      if(i.id==id)
        b = &i;
    if(b==nullptr) {
      if(key.empty())
        Log::e("[watki] text without a story: ",std::string(id));
      return;
      }
    if(key.empty())
      return;
    if(key=="B" || key=="N")
      b->lines.push_back({key=="B",lineId(b->id,key=="B",b->voice,b->lines.size())});
    else if(key=="opcja") b->option = PastaTexts::toCp1250(val);
    else if(key=="wpis")  b->entry  = PastaTexts::toCp1250(val);
    else if(key=="napis") b->print  = PastaTexts::toCp1250(val);
    else
      Log::e("[watki] ",b->id,": unknown key ",std::string(key));
    });
  }


std::string Watki::worldName() const {
  std::string name(owner.world().name());
  for(auto& c:name)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return name.substr(0,name.find('.'));
  }

int32_t Watki::flag(std::string_view name) const {
  auto it = flags.find(name);
  return it!=flags.end() ? it->second : 0;
  }

void Watki::setFlag(std::string_view name, int32_t v) {
  flags[std::string(name)] = v;
  }

bool Watki::isDone(const Block& b) const {
  return !b.always && flag("#"+b.id)!=0;
  }

const Watki::Block* Watki::find(std::string_view id) const {
  for(auto& b:blocks)
    if(b.id==id)
      return &b;
  return nullptr;
  }

Npc* Watki::findAlive(size_t instance) const {
  auto& world = owner.world();
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* n = world.npcById(i); n!=nullptr && n->instanceSymbol()==instance && !n->isDead())
      return n;
  return nullptr;
  }

bool Watki::isDead(size_t instance) const {
  auto& world = owner.world();
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* n = world.npcById(i); n!=nullptr && n->instanceSymbol()==instance && n->isDead())
      return true;
  return false;
  }

bool Watki::isWatched(const Npc& npc) const {
  return std::any_of(watch.begin(),watch.end(),[&](const Watch& w) { return isNamed(npc,w.name); });
  }

// name is written to a save: it may come from the other version of the story
bool Watki::isNamed(const Npc& npc, std::string_view id) const {
  const auto name  = npc.displayName();
  const auto other = owner.messageByName(std::string(id)+"_INNA");
  return name==owner.messageByName(id) || (!other.empty() && name==other);
  }

int32_t Watki::countByName(std::string_view id) const {
  auto&             world = owner.world();
  int32_t           ret   = 0;
  for(uint32_t i=0; i<world.npcCount(); ++i)
    if(auto* n = world.npcById(i); n!=nullptr && !n->isDead() && isNamed(*n,id))
      ++ret;
  return ret;
  }

int32_t Watki::value(std::string_view name) const {
  if(isNumber(name))
    return std::atoi(std::string(name).c_str());

  auto* pl = owner.world().player();
  if(name=="rozdzial") return story.chapter();
  if(name=="bariera")  return story.isBarrier() ? 1 : 0;
  if(name=="etap")     return story.stage;
  if(name=="skrzynie") return story.crates();
  if(name=="horda")    return story.reported; // 1 - half of the horde is reported to Garond, 2 - all
  if(name=="miecze")   return story.kuznia.swords();
  if(name=="zbroje")   return story.kuznia.armours();
  if(name=="towar")    return story.kuznia.traded();
  if(name=="patrole")  return story.kuznia.isClean() ? 1 : 0;
  if(name=="wyprawa")  return story.kuznia.isAway() ? 1 : 0;
  if(name=="orkowie")  return story.kuznia.besiegers(); // near the castle, -1: not counted yet
  if(name=="dzien")    return int32_t(owner.world().time().day());
  if(name=="godzina")  return int32_t(owner.world().time().hour());
  if(name=="zloto")    return pl!=nullptr && owner.goldId()!=nullptr ? int32_t(pl->itemCount(owner.goldId()->index())) : 0;

  const auto at = name.find(':');
  if(at==std::string_view::npos)
    return flag(name);

  const auto   kind = name.substr(0,at);
  const auto   arg  = name.substr(at+1);
  if(kind=="swiat")
    return worldName()==arg ? 1 : 0;
  if(kind=="blisko") {
    auto* wp = owner.world().findPoint(arg,false);
    return wp!=nullptr && pl!=nullptr && (pl->position()-wp->position()).length()<1500.f ? 1 : 0;
    }
  const size_t id   = owner.findSymbolIndex(arg);
  if(id==size_t(-1) || pl==nullptr)
    return 0;
  if(kind=="ma")
    return int32_t(owner.sharedItemCount(*pl,id));
  if(kind=="tu")
    return findAlive(id)!=nullptr ? 1 : 0;
  if(kind=="wie")
    return owner.doesNpcKnowInfo(pl->handle(),id) ? 1 : 0;
  if(kind=="gra") {
    auto* s = owner.findSymbol(arg);
    return s!=nullptr && s->type()==zenkit::DaedalusDataType::INT && !s->is_member() ? s->get_int() : 0;
    }
  return 0;
  }

bool Watki::check(std::string_view c) const {
  if(c[0]=='!')
    return value(c.substr(1))==0;
  const auto at = c.find_first_of("<>=");
  if(at==std::string_view::npos)
    return value(c)!=0;
  const bool eq = at+1<c.size() && c[at+1]=='=';
  const auto l  = value(c.substr(0,at));
  const auto r  = value(c.substr(at+(eq ? 2 : 1)));
  if(c[at]=='<')
    return eq ? l<=r : l<r;
  if(c[at]=='>')
    return eq ? l>=r : l>r;
  return l==r;
  }

bool Watki::check(const Block& b) const {
  return std::all_of(b.cond.begin(),b.cond.end(),[this](const auto& c) { return check(c); });
  }

int32_t Watki::verify() const {
  int32_t bad = 0;
  auto    err = [&](const Block& b, std::string_view what) {
    Log::e("[watki] ",b.id,": unknown name ",std::string(what));
    ++bad;
    };
  auto symbol = [&](const Block& b, std::string_view n) {
    if(owner.findSymbolIndex(n)==size_t(-1))
      err(b,n);
    };
  for(auto& b:blocks) {
    for(auto i:b.npc)
      if(i==size_t(-1))
        err(b,"kto");
    if(!b.filter && !b.tick && !b.topicOfTalk && !b.state && (b.npc.empty() || b.option.empty() || b.lines.empty()))
      err(b,"kto, opcja, tekst");
    for(auto& i:b.choice)
      if(find(i)==nullptr)
        err(b,i);
    for(auto* list:{&b.keep,&b.hide})
      for(auto& i:*list)
        symbol(b,i);
    for(auto& ln:b.lines)
      if(owner.messageByName(ln.id).empty())
        err(b,ln.id);
    for(auto* list:{&b.cond,&b.effect})
      for(auto& i:*list) {
        const auto at = i.find(':');
        if(at==std::string::npos)
          continue;
        const auto kind = i.substr(i[0]=='!' ? 1 : 0,at-(i[0]=='!' ? 1 : 0));
        const auto arg  = i.substr(at+1,i.find_first_of("<>=+-",at)-at-1);
        if(kind=="ma" || kind=="tu" || kind=="wie" || kind=="gra")
          symbol(b,arg);
        else if(kind=="postac" || kind=="usun" || kind=="stwor" || kind=="poloz") {
          const auto p = split(arg,'/');
          if(p.size()<(kind=="usun" ? 2u : 3u))
            err(b,i); else
            symbol(b,p[1]);
          }
        else if(kind!="swiat" && kind!="blisko" && kind!="rozgon")
          err(b,i);
        }
    }
  return bad;
  }

void Watki::effect(std::string_view cmd) {
  for(auto p:{"postac:","usun:","stwor:","poloz:","rozgon:"})
    if(isPrefix(cmd,p)) {
      orders.push_back({std::string(cmd),visit});
      if(isPrefix(cmd,"stwor:")) {
        const auto a = split(cmd.substr(6),'/');
        if(a.size()>3)
          setFlag("padl_"+a[3],0);
        }
      return;
      }

  const auto at = cmd.find_first_of("=+-");
  if(at==std::string_view::npos) {
    Log::e("[watki] bad effect ",std::string(cmd));
    return;
    }
  auto*      pl   = owner.world().player();
  const auto name = cmd.substr(0,at);
  const auto val  = value(cmd.substr(at+1));
  const int  sign = cmd[at]=='-' ? -1 : 1;

  if(name=="pd") {
    story.giveXp(val);
    return;
    }
  if(name=="zloto" || isPrefix(name,"ma:")) {
    const size_t id = name=="zloto" ? (owner.goldId()!=nullptr ? owner.goldId()->index() : size_t(-1)) : owner.findSymbolIndex(name.substr(3));
    if(id==size_t(-1) || pl==nullptr || val<=0)
      return;
    if(sign>0)
      pl->addItem(id,size_t(val)); else
      owner.delSharedItem(*pl,id,size_t(val));
    if(name=="zloto")
      Gothic::inst().onPrint(story.text(sign>0 ? "FABULA_P_ZLOTO" : "FABULA_P_ZLOTO_MINUS",{{'n',val}}));
    return;
    }
  if(isPrefix(name,"wie:")) {
    // as if hero had already talked about it
    const size_t id = owner.findSymbolIndex(name.substr(4));
    if(id!=size_t(-1) && pl!=nullptr)
      owner.dlgKnownInfos.insert(std::make_pair(owner.getVm().find_symbol_by_instance(pl->handle())->index(),id));
    return;
    }
  if(isPrefix(name,"gra:")) {
    if(auto* s = owner.findSymbol(name.substr(4)))
      s->set_int(cmd[at]=='=' ? val : s->get_int()+sign*val);
    return;
    }
  setFlag(name,cmd[at]=='=' ? val : flag(name)+sign*val);
  }

void Watki::apply(const Block& b) {
  Log::i("[watki] ",b.id);
  setFlag("#"+b.id,1);
  for(auto& i:b.effect)
    effect(i);
  if(!b.print.empty())
{
    std::string s = b.print;
    if(const auto at = s.find("{o}"); at!=std::string::npos)
      s.replace(at,3,std::to_string(story.kuznia.besiegers()));
    Gothic::inst().onPrint(s);
    }
  if(b.topic.empty())
    return;
  owner.questLogRef().add(b.topic,QuestLog::Mission);
  if(!b.entry.empty()) {
    auto& vm = owner.getVm();
    if(auto* fn = vm.find_symbol_by_name("B_LOGENTRY"))
      vm.call_function(fn,std::string_view(b.topic),std::string_view(b.entry));
    }
  if(b.finish)
    owner.questLogRef().setStatus(b.topic,QuestLog::Status::Success);
  }

void Watki::addChoices(Npc& npc, Npc& player, std::vector<GameScript::DlgChoice>& out) {
  (void)player;
  menu.choices.clear();
  std::vector<std::string_view> titles;
  for(size_t i=0; i<blocks.size(); ++i) {
    auto& b = blocks[i];
    if(b.tick || b.sub || b.topicOfTalk || b.state || std::find(b.npc.begin(),b.npc.end(),npc.instanceSymbol())==b.npc.end() || isDone(b) || !check(b))
      continue;
    if(b.filter) {
      auto& vm = owner.getVm();
      std::erase_if(out,[&](const GameScript::DlgChoice& c) {
        auto* sym = c.handle!=nullptr && c.scriptFn<Fabula::F_Base ? vm.find_symbol_by_instance(*c.handle) : nullptr;
        if(sym==nullptr)
          return false;
        const auto name = upper(sym->name());
        if(!b.hide.empty())
          return std::find(b.hide.begin(),b.hide.end(),name)!=b.hide.end();
        return name.find("_EXIT")==std::string::npos && std::find(b.keep.begin(),b.keep.end(),name)==b.keep.end();
        });
      continue;
      }
    // several blocks with same option: one by one
    if(std::find(titles.begin(),titles.end(),b.option)!=titles.end())
      continue;
    titles.push_back(b.option);

    GameScript::DlgChoice ch;
    ch.title    = b.option;
    ch.scriptFn = F_Base+uint32_t(i);
    ch.handle   = &menu;
    ch.sort     = b.sort;
    out.push_back(std::move(ch));
    }
  }

bool Watki::exec(const GameScript::DlgChoice& dlg, Npc& player, Npc& npc) {
  if(dlg.handle!=&menu)
    return false;
  menu.choices.clear();
  const size_t id = dlg.scriptFn-F_Base;
  if(id>=blocks.size())
    return true;

  auto& b = blocks[id];
  for(auto& ln:b.lines) {
    if(ln.hero)
      owner.ai_output(player.handlePtr(),npc.handlePtr(),ln.id); else
      owner.ai_output(npc.handlePtr(),player.handlePtr(),ln.id);
    }
  apply(b);
  for(auto& i:b.choice) {
    auto* c = find(i);
    if(c==nullptr || isDone(*c) || !check(*c))
      continue;
    zenkit::IInfoChoice ch {};
    ch.text     = c->option;
    ch.function = int32_t(F_Base+uint32_t(c-blocks.data()));
    menu.choices.push_back(std::move(ch));
    }
  return true;
  }

auto Watki::progress() const -> std::vector<std::string> {
  std::vector<std::string> ret;
  for(auto& b:blocks)
    if(b.topicOfTalk && check(b))
      ret.push_back(b.id);
  return ret;
  }

auto Watki::states() const -> std::vector<std::string> {
  std::vector<std::string> ret;
  for(auto& b:blocks)
    if(b.state && check(b))
      ret.push_back(isPrefix(b.id,"S_") ? b.id.substr(2) : b.id);
  return ret;
  }

uint32_t Watki::choiceId(std::string_view id) const {
  auto* b = find(id);
  return b!=nullptr ? F_Base+uint32_t(b-blocks.data()) : 0;
  }

void Watki::settle(Npc& npc, std::string_view point, std::string_view state) {
  const size_t fn = owner.findSymbolIndex(state);
  if(owner.world().findPoint(point,false)==nullptr || fn==size_t(-1)) {
    Log::e("[watki] no way-point or state: ",std::string(point)," ",std::string(state));
    return;
    }
  npc.setRoutine(uint32_t(fn),point);
  npc.resetPositionToTA();
  npc.updateTransform();
  }

// returns false, if order has to wait
bool Watki::perform(const Order& o) {
  const auto at   = o.cmd.find(':');
  const auto kind = std::string_view(o.cmd).substr(0,at);
  const auto a    = split(std::string_view(o.cmd).substr(at+1),'/');
  if(a.size()<2 || a[0]!=worldName())
    return false;

  auto&        world = owner.world();
  const size_t inst  = owner.findSymbolIndex(a[1]);
  if(kind=="usun") {
    // nobody disappears, while hero is looking
    if(o.visit==visit)
      return false;
    if(auto* n = findAlive(inst))
      world.removeNpc(*n);
    }
  else if(kind=="postac" && a.size()>3) {
    // "potem": after next visit
    if(a.size()>4 && a[4]=="potem" && o.visit==visit)
      return false;
    auto* n = findAlive(inst);
    if(n==nullptr && isDead(inst)) {
      Log::i("[watki] is dead: ",a[1]);
      return true;
      }
    if(n==nullptr)
      if(auto* wp = world.findPoint(a[2],false)) // not by name: engine looks for a point from original routine, it is in other world
        n = world.addNpc(inst,wp->position());
    if(n==nullptr)
      Log::e("[watki] unable to insert: ",o.cmd); else
      settle(*n,a[2],a[3]);
    }
  else if(kind=="stwor" && a.size()>3) {
    const int count = a.size()>4 ? std::atoi(a[4].c_str()) : 1;
    for(int i=0; i<count; ++i) {
      auto* wp = world.findPoint(a[2],false);
      auto* n  = wp!=nullptr ? world.addNpc(inst,wp->position()) : nullptr;
      if(n==nullptr) {
        Log::e("[watki] unable to insert: ",o.cmd);
        continue;
        }
      n->handle().name[0] = std::string(owner.messageByName(a[3]));
      if(i>0)
        owner.fixNpcPosition(*n,float(i*90),200);
      }
    watch.push_back({a[0],a[3]});
    }
  else if(kind=="poloz" && a.size()>2) {
    world.addItem(inst,a[2]);
    }
  else if(kind=="rozgon" && a.size()>2) {
    // besiegers run away
    auto*       wp    = world.findPoint(a[1],false);
    const float dist  = float(std::atoi(a[2].c_str()));
    int         count = 0;
    std::vector<Npc*> gone;
    for(uint32_t i=0; wp!=nullptr && i<world.npcCount(); ++i) {
      auto* n = world.npcById(i);
      if(n==nullptr || n->isPlayer() || n->isDead() || n->guild()!=GIL_ORC || story.isHorde(*n) || isWatched(*n))
        continue;
      if((n->position()-wp->position()).length()<dist)
        gone.push_back(n);
      }
    for(auto* n:gone) {
      world.removeNpc(*n);
      ++count;
      }
    Log::i("[watki] orcs are gone: ",count);
    }
  Log::i("[watki] done: ",o.cmd);
  return true;
  }

void Watki::tick() {
  if(blocks.empty() || owner.world().player()==nullptr || owner.tickCount()<nextTick)
    return;
  nextTick = owner.tickCount()+500;
  if(owner.world().isInDialog())
    return;

  const auto name = worldName();
  if(name!=lastWorld) {
    lastWorld = name;
    ++visit;
    }

  // orders may not add new ones
  for(size_t i=0; i<orders.size();) {
    if(perform(orders[i]))
      orders.erase(orders.begin()+int(i)); else
      ++i;
    }

  for(size_t i=0; i<watch.size();) {
    if(watch[i].world==name && countByName(watch[i].name)==0) {
      setFlag("padl_"+watch[i].name,1);
      Log::i("[watki] killed: ",watch[i].name);
      watch.erase(watch.begin()+int(i));
      } else {
      ++i;
      }
    }

  for(auto& b:blocks)
    if(b.tick && !isDone(b) && check(b))
      apply(b);
  }

void Watki::save(Serialize& fout) const {
  const int32_t version = 1;
  fout.write(version,lastWorld,visit,uint32_t(flags.size()),uint32_t(orders.size()),uint32_t(watch.size()));
  for(auto& [k,v]:flags)
    fout.write(k,v);
  for(auto& i:orders)
    fout.write(i.cmd,i.visit);
  for(auto& i:watch)
    fout.write(i.world,i.name);
  }

void Watki::load(Serialize& fin) {
  int32_t  version = 0;
  uint32_t nFlags = 0, nOrders = 0, nWatch = 0;
  fin.read(version,lastWorld,visit,nFlags,nOrders,nWatch);
  flags.clear();
  for(uint32_t i=0; i<nFlags; ++i) {
    std::string k;
    int32_t     v = 0;
    fin.read(k,v);
    flags[k] = v;
    }
  orders.resize(nOrders);
  for(auto& i:orders)
    fin.read(i.cmd,i.visit);
  watch.resize(nWatch);
  for(auto& i:watch)
    fin.read(i.world,i.name);
  nextTick = 0;
  }
