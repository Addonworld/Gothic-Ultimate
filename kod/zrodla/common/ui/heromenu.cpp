#include "heromenu.h"

#include <Tempest/Painter>
#include <algorithm>
#include <cstdlib>
#include <random>

#include "game/gamesession.h"
#include "game/multi.h"
#include "game/pastatexts.h"
#include "utils/gthfont.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "camera.h"
#include "commandline.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

namespace {
struct PoseDef { const char* name; const char* ani; BodyState bs; bool hold; };

// what does not exist in this part, is not shown
const PoseDef poses[] = {
  {"Usiądź",                "T_STAND_2_SIT",        BS_SIT,   true },
  {"Połóż się",             "T_STAND_2_SLEEPGROUND",BS_LIE,   true },
  {"Załóż ręce",            "T_STAND_2_LGUARD",     BS_STAND, true },
  {"Stań na straży",        "T_STAND_2_HGUARD",     BS_STAND, true },
  {"Módl się",              "T_STAND_2_PRAY",       BS_SIT,   true },
  {"Kibicuj",               "T_STAND_2_WATCHFIGHT", BS_STAND, true },
  {"Umyj się",              "T_STAND_2_WASH",       BS_STAND, true },
  {"Tańcz",                 "T_DANCE_01",           BS_STAND, true },
  {"Klaszcz",               "T_STAND_2_CLAPHANDS",  BS_STAND, true },
  {"Przywitaj się",         "T_GREETCOOL",          BS_STAND, false},
  {"Zasalutuj",             "T_GREETGRD",           BS_STAND, false},
  {"Ukłoń się",             "T_GREETNOV",           BS_STAND, false},
  {"Pomachaj w lewo",       "T_GREETLEFT",          BS_STAND, false},
  {"Pomachaj w prawo",      "T_GREETRIGHT",         BS_STAND, false},
  {"Tak",                   "T_YES",                BS_STAND, false},
  {"Nie",                   "T_NO",                 BS_STAND, false},
  {"Nie wiem",              "T_DONTKNOW",           BS_STAND, false},
  {"Daj spokój",            "T_FORGETIT",           BS_STAND, false},
  {"Spadaj",                "T_GETLOST",            BS_STAND, false},
  {"Jeszcze cię dorwę",     "T_IGETYOU",            BS_STAND, false},
  {"Rozejrzyj się",         "T_SEARCH",             BS_STAND, false},
  {"Kopnij kamyk",          "T_BORINGKICK",         BS_STAND, false},
  {"Pokaż sztuczkę 1",      "T_PRACTICEMAGIC",      BS_STAND, false},
  {"Pokaż sztuczkę 2",      "T_PRACTICEMAGIC2",     BS_STAND, false},
  {"Pokaż sztuczkę 3",      "T_PRACTICEMAGIC3",     BS_STAND, false},
  {"Pokaż sztuczkę 4",      "T_PRACTICEMAGIC4",     BS_STAND, false},
  };
}

HeroMenu::HeroMenu() {
  setSizePolicy(Preferred);
  }

Npc* HeroMenu::hero() const {
  auto* w = Gothic::inst().world();
  return w==nullptr ? nullptr : w->player();
  }

HeroLook& HeroMenu::look() const {
  return Gothic::inst().gameSession()->multiHero().look;
  }

void HeroMenu::setup(Page p) {
  rows.clear();
  cursor = 0;
  turn   = 0;
  page   = p;
  auto add = [this](Kind k, const char* name, size_t pose=0) { rows.push_back({k,PastaTexts::toCp1250(name),pose}); };
  if(p==Trade) {
    add(Ready,"Zgoda na wymianę");
    for(auto& g:Multi::inst().goods()) {
      Row r;
      r.kind  = Thing;
      r.name  = g.title;
      r.thing = g.name;
      r.have  = g.count;
      rows.push_back(std::move(r));
      }
    }
  if(p==Main) {
    other = CommandLine::inst().isMulti() ? Multi::inst().playerNear() : 0;
    if(other!=0) {
      add(ToTrade,("Handluj: "+Multi::inst().nickOf(other)).c_str());
      add(Ally,   ("Sojusz: "+Multi::inst().nickOf(other)).c_str());
      }
    add(Walk,"Chód");
    if(CommandLine::inst().isMulti())
      add(ToLook,"Zmień wygląd...");
    for(size_t i=0; i<std::size(poses); ++i)
      if(hero()->hasAnim(poses[i].ani))
        add(Pose,poses[i].name,i);
    }
  if(p==Look) {
    add(Sex,   "Płeć");
    add(Skin,  "Karnacja");
    add(Face,  "Twarz");
    add(Head,  "Głowa i włosy");
    add(Body,  "Ciało");
    add(Fat,   "Sylwetka");
    add(Height,"Wzrost");
    add(Random,"Wylosuj");
    add(Done,  "Gotowe");
    }
  update();
  }

void HeroMenu::open() {
  auto* pl = hero();
  if(isActive() || pl==nullptr || pl->isDown() || pl->isMonster())
    return;
  setup(Main);
  }

void HeroMenu::openLook() {
  auto* pl = hero();
  if(page==Look || pl==nullptr || pl->isDown() || pl->isMonster())
    return;
  pl->endPose();
  before       = look();
  orig.body    = pl->bodyMesh();
  orig.head    = pl->headMesh();
  pl->bodyTextures(orig.vHead,orig.vTeeth,orig.vColor,orig.bdColor);
  orig.fat     = pl->fatness();
  orig.scale   = pl->scale();
  look().custom = 1;
  look().clean();
  setup(Look);
  Gothic::inst().pushPause();
  refresh();
  }

void HeroMenu::leaveLook(bool keep) {
  auto& l  = look();
  auto* pl = hero();
  if(!keep) {
    l = before;
    if(pl!=nullptr) {
      if(!before.custom) {
        pl->setLook(-1,false);
        pl->setFatness(orig.fat);
        pl->setScale(orig.scale.x,orig.scale.y,orig.scale.z);
        pl->setVisualBody(orig.vHead,orig.vTeeth,orig.vColor,orig.bdColor,orig.body,orig.head);
        }
      refresh();
      }
    }
  l.asked = 1;
  page    = Closed;
  first   = false;
  Gothic::inst().popPause();
  if(auto* c = Gothic::inst().camera(); c!=nullptr && pl!=nullptr)
    c->reset(pl);
  update();
  }

uint32_t HeroMenu::offered(const Row& r) const {
  for(auto& i:Multi::inst().trade().mine)
    if(i.name==r.thing)
      return i.count;
  return 0;
  }

void HeroMenu::offer(Row& r, int64_t count) {
  const uint32_t n = uint32_t(std::clamp<int64_t>(count,0,r.have));
  if(n!=offered(r))
    Multi::inst().tradeOffer({r.thing,r.name,n});
  }

void HeroMenu::close() {
  if(page==Trade)
    Multi::inst().tradeCancel();
  if(page==Look)
    leaveLook(false);
  page = Closed;
  update();
  }

void HeroMenu::refresh() {
  auto* pl = hero();
  if(pl==nullptr)
    return;
  look().apply(*pl);
  pl->updateTransform();
  }

void HeroMenu::tick(bool uiFree) {
  auto* pl = hero();
  auto* w  = Gothic::inst().world();
  if(pl==nullptr || Gothic::inst().gameSession()==nullptr) {
    if(page==Look)
      Gothic::inst().popPause();
    page    = Closed;
    dressed = nullptr;
    return;
    }
  if(dressed!=pl || worldId!=w->netSerial) {
    // game was loaded, or hero came to other world
    dressed = pl;
    worldId = w->netSerial;
    auto& l = look();
    l.clean();
    l.apply(*pl);
    if(l.walk!=0)
      l.applyWalk(*pl);
    }

  if(page==Trade) {
    update();
    if(!Multi::inst().trade().here)
      page = Closed; // it is over
    }
  if((page==Main || page==Trade) && (pl->isDown() || !uiFree))
    close();
  if(page==Closed && uiFree && CommandLine::inst().isMulti() && !look().asked && !Gothic::inst().isPause() &&
     !pl->isDown() && !pl->isMonster() && !CommandLine::inst().isSagaTest()) {
    first = true;
    openLook();
    }

  if(page==Look)
    if(auto* c = Gothic::inst().camera()) {
      const Kind k    = rows[cursor].kind;
      const bool near = k==Face || k==Head || k==Skin;
      auto       at   = near ? pl->mapHeadBone() : pl->centerPosition();
      // hero stands to the right of the window
      const float yaw = pl->rotation()+turn;
      const float a   = yaw*float(M_PI)/180.f;
      const float d   = near ? 80.f : 330.f;
      const float s   = this->w()>0 && h()>0 ? std::min(0.32f,0.18f*float(this->w())/float(h())) : 0.25f;
      at += Vec3(std::sin(a),0,-std::cos(a))*(d*s);
      c->lookAt(at,Vec3(std::cos(a),0.08f,std::sin(a)),d);
      }
  }

std::string HeroMenu::valueOf(const Row& r) const {
  static const char* sex[]    = {"Mężczyzna","Kobieta"};
  static const char* skin[]   = {"Blada","Jasna","Śniada","Ciemna"};
  static const char* fat[]    = {"Chuda","Szczupła","Zwykła","Krępa","Gruba"};
  static const char* height[] = {"Bardzo niski","Niski","Zwykły","Wysoki","Bardzo wysoki"};
  auto& l = look();
  const char* v = "";
  switch(r.kind) {
    case ToTrade: v = "Enter"; break;
    case Ally: {
      static const char* st[] = {"zaproponuj","czeka na zgodę","przyjmij","zerwij"};
      v = st[int(Multi::inst().ally(other))];
      break;
      }
    case Ready: {
      auto& t = Multi::inst().trade();
      v = !t.there ? "czekasz na drugą osobę" : (t.ready ? "tak, czekasz" : "Enter");
      break;
      }
    case Thing:
      return std::to_string(offered(r))+" / "+std::to_string(r.have);
    case Walk:   v = HeroLook::walks()[l.walk]; break;
    case Sex:    v = sex[l.female]; break;
    case Skin:   v = skin[l.skin]; break;
    case Head:   v = HeroLook::heads(l.female!=0)[l.head]; break;
    case Body:   v = HeroLook::bodies(l.female!=0,l.skin)[l.body]; break;
    case Fat:    v = fat[l.fat]; break;
    case Height: v = height[l.height]; break;
    case Face: {
      const auto f = HeroLook::faces(l.female!=0,l.skin);
      const auto i = std::find(f.begin(),f.end(),l.face)-f.begin();
      return std::to_string(i+1)+" z "+std::to_string(f.size());
      }
    default:
      break;
    }
  return PastaTexts::toCp1250(v);
  }

static uint8_t step(uint8_t v, int dir, size_t count) {
  return uint8_t((int(v)+dir+int(count))%int(count));
  }

void HeroMenu::change(int dir) {
  auto& l = look();
  switch(rows[cursor].kind) {
    case Thing:
      offer(rows[cursor],int64_t(offered(rows[cursor]))+dir);
      return;
    case ToTrade:
    case Ally:
    case Ready:
      return;
    case Walk:
      do
        l.walk = step(l.walk,dir,HeroLook::walks().size());
        while(!HeroLook::hasWalk(l.walk));
      l.applyWalk(*hero());
      return;
    case Sex:
      l.female = l.female ? 0 : 1;
      l.head   = 0;
      l.body   = l.female ? 2 : 0;
      break;
    case Skin:   l.skin   = step(l.skin,dir,4); break;
    case Head:   l.head   = step(l.head,dir,HeroLook::heads(l.female!=0).size()); break;
    case Body:   l.body   = step(l.body,dir,HeroLook::bodies(l.female!=0,l.skin).size()); break;
    case Fat:    l.fat    = step(l.fat,dir,5); break;
    case Height: l.height = step(l.height,dir,5); break;
    case Face: {
      const auto f = HeroLook::faces(l.female!=0,l.skin);
      const auto i = std::find(f.begin(),f.end(),l.face)-f.begin();
      l.face = f[step(uint8_t(i),dir,f.size())];
      break;
      }
    default:
      return;
    }
  l.clean();
  refresh();
  }

void HeroMenu::activate() {
  auto& r = rows[cursor];
  switch(r.kind) {
    case ToTrade:
      Multi::inst().tradeStart(other);
      setup(Trade);
      break;
    case Ally: {
      const auto st = Multi::inst().ally(other);
      Multi::inst().setAlly(other,st==Multi::Ally::None || st==Multi::Ally::Invited);
      break;
      }
    case Ready:
      Multi::inst().tradeReady(!Multi::inst().trade().ready);
      break;
    case Thing:
      offer(r,offered(r)==0 ? r.have : 0);
      break;
    case Pose: {
      auto& p = poses[r.pose];
      hero()->startPose(p.ani,p.bs,p.hold);
      break;
      }
    case ToLook:
      openLook();
      break;
    case Done:
      leaveLook(true);
      break;
    case Random: {
      static std::mt19937 rnd(std::random_device{}());
      auto& l  = look();
      auto  of = [](size_t n) { return uint8_t(rnd()%n); };
      l.female = of(2);
      l.skin   = of(4);
      const auto f = HeroLook::faces(l.female!=0,l.skin);
      l.face   = f[of(f.size())];
      l.head   = of(HeroLook::heads(l.female!=0).size());
      l.body   = of(HeroLook::bodies(l.female!=0,l.skin).size());
      l.fat    = of(5);
      l.height = of(5);
      refresh();
      break;
      }
    default:
      change(1);
      break;
    }
  }

void HeroMenu::keyDownEvent(KeyEvent& e) {
  e.accept();
  if(!isActive() || hero()==nullptr)
    return;
  switch(e.key) {
    case Event::K_ESCAPE:
    case Event::K_F6:
      close();
      return;
    case Event::K_Up:
    case Event::K_W:
      cursor = (cursor+rows.size()-1)%rows.size();
      break;
    case Event::K_Down:
    case Event::K_S:
      cursor = (cursor+1)%rows.size();
      break;
    case Event::K_Left:
    case Event::K_A:
      change(-1);
      break;
    case Event::K_Right:
    case Event::K_D:
      change(1);
      break;
    case Event::K_Q:
      if(page==Trade)
        change(-10); else
        turn -= 30;
      break;
    case Event::K_E:
      if(page==Trade)
        change(10); else
        turn += 30;
      break;
    case Event::K_Return:
    case Event::K_Space:
      activate();
      break;
    default:
      break;
    }
  update();
  }

void HeroMenu::paintEvent(PaintEvent& e) {
  if(!isActive() || rows.empty() || hero()==nullptr)
    return;

  Painter      p(e);
  const float  scale = Gothic::interfaceScale(this)*std::clamp(float(h())/900.f,1.f,2.f);
  auto&        fnt   = Resources::font(scale);
  auto&        sel   = Resources::font(Resources::FontType::Hi,scale);
  auto&        yel   = Resources::font(Resources::FontType::Yellow,scale);
  const int    line  = fnt.pixelSize()+int(6*scale);
  const int    pad   = int(20*scale);
  const int    dw    = std::min(w(),int(470*scale));
  const size_t fit   = size_t(std::max(4,(h()-2*pad)/line-6));
  const size_t count = std::min(rows.size(),fit);
  const size_t from  = std::min(cursor>count/2 ? cursor-count/2 : 0,rows.size()-count);
  const int    dh    = line*(int(count)+5)+2*pad;
  const int    x     = std::min(pad,std::max(0,w()-dw));
  const int    y     = std::max(0,(h()-dh)/2);

  p.setBrush(Color(0,0,0,0.78f));
  p.drawRect(x,y,dw,dh);

  int ty = y+pad+fnt.pixelSize();
  yel.drawText(p,x+pad,ty,PastaTexts::toCp1250(page==Trade ? "Wymiana: "+Multi::inst().nickOf(Multi::inst().trade().peer) : page==Main ? "Menu postaci" : (first ? "Stwórz swoją postać" : "Wygląd postaci")));
  ty += line*3/2;
  for(size_t i=from; i<from+count; ++i) {
    auto&       r = rows[i];
    auto&       f = i==cursor ? sel : fnt;
    std::string v = valueOf(r);
    if(i==cursor && !v.empty())
      v = "<  "+v+"  >";
    f.drawText(p,x+pad,ty,r.name);
    if(!v.empty())
      f.drawText(p,x+dw-pad-f.textSize(v).w,ty,v);
    ty += line;
    }
  ty += line/2;
  if(page==Trade) {
    fnt.drawText(p,x+pad,ty,PastaTexts::toCp1250("Strzałki - 1 szt.   Q, E - 10 szt."));
    fnt.drawText(p,x+pad,ty+line,PastaTexts::toCp1250("Enter - wszystko lub nic   Esc - przerwij"));
    paintOffer(p,x+dw+pad,y,std::min(dw,w()-x-dw-2*pad),scale);
    }
  else if(page==Main) {
    fnt.drawText(p,x+pad,ty,PastaTexts::toCp1250("Chód widać, gdy postać idzie, a nie biegnie"));
    fnt.drawText(p,x+pad,ty+line,PastaTexts::toCp1250("Enter - wybierz   F6 lub Esc - zamknij"));
    } else {
    fnt.drawText(p,x+pad,ty,PastaTexts::toCp1250("Strzałki - zmiana   Q, E - obrót"));
    fnt.drawText(p,x+pad,ty+line,PastaTexts::toCp1250("Esc - bez zmian"));
    }
  }

// what the other player gives
void HeroMenu::paintOffer(Painter& p, int x, int y, int dw, float scale) {
  auto&     t    = Multi::inst().trade();
  auto&     fnt  = Resources::font(scale);
  auto&     yel  = Resources::font(Resources::FontType::Yellow,scale);
  const int line = fnt.pixelSize()+int(6*scale);
  const int pad  = int(20*scale);
  if(dw<pad*4)
    return;
  p.setBrush(Color(0,0,0,0.78f));
  p.drawRect(x,y,dw,line*(int(std::max<size_t>(t.theirs.size(),1))+4)+2*pad);
  int ty = y+pad+fnt.pixelSize();
  yel.drawText(p,x+pad,ty,PastaTexts::toCp1250("Dostajesz"));
  ty += line*3/2;
  if(t.theirs.empty())
    fnt.drawText(p,x+pad,ty,PastaTexts::toCp1250("na razie nic"));
  for(auto& i:t.theirs) {
    const auto v = std::to_string(i.count);
    fnt.drawText(p,x+pad,ty,i.title);
    fnt.drawText(p,x+dw-pad-fnt.textSize(v).w,ty,v);
    ty += line;
    }
  if(t.theirs.empty())
    ty += line;
  ty += line/2;
  (t.readyThere ? yel : fnt).drawText(p,x+pad,ty,PastaTexts::toCp1250(t.readyThere ? "Druga osoba się zgadza" : "Druga osoba jeszcze wybiera"));
  }
