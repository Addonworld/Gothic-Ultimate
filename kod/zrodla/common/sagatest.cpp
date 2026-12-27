// Gothic Saga: automatic walk trough of both parts (command line: -sagatest).
// Writes "[test]" lines to log.txt and screenshots to current directory. Run it in an empty directory!
#include "mainwindow.h"

#include <algorithm>

#include <Tempest/Application>
#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/Pixmap>
#include <Tempest/SystemApi>

#include "game/gamesession.h"
#include "game/multi.h"
#include "game/gamescript.h"
#include "game/fabula.h"
#include "game/questlog.h"
#include "game/saga.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "commandline.h"
#include "gothic.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace Tempest;

static void check(bool ok, const char* what) {
  if(ok)
    Log::i("[test] OK   ",what); else
    Log::e("[test] FAIL ",what);
  }

static void describe(Npc& pl) {
  Log::i("[test] hero: level=",pl.level()," exp=",pl.experience(),"/",pl.experienceNext()," lp=",pl.learningPoints(),
         " str=",pl.attribute(ATR_STRENGTH)," dex=",pl.attribute(ATR_DEXTERITY)," hp=",pl.attribute(ATR_HITPOINTSMAX)," mana=",pl.attribute(ATR_MANAMAX),
         " armor=",pl.currentArmor()!=nullptr ? pl.currentArmor()->displayName() : "-",
         " melee=",pl.currentMeleeWeapon()!=nullptr ? pl.currentMeleeWeapon()->displayName() : "-",
         " range=",pl.currentRangedWeapon()!=nullptr ? pl.currentRangedWeapon()->displayName() : "-");
  }

void MainWindow::sagaTestShot(std::string_view name) {
  if(Gothic::inst().world()==nullptr)
    return;
  auto tex = renderer.screenshoot(cmdId, Size(int(swapchain.w()),int(swapchain.h())));
  if(std::getenv("SAGA_UI")!=nullptr) { // picture with menus
    device.waitIdle();
    const auto last = uint8_t((cmdId+Resources::MaxFramesInFlight-1u)%Resources::MaxFramesInFlight);
    CommandBuffer cmd;
    {
    auto enc = cmd.startEncoding(device);
    renderer.draw(tex,enc,cmdId,uiMesh[last],numMesh[last],inventory,video);
    }
    device.submit(cmd).wait();
    }
  auto pm  = device.readPixels(textureCast<const Texture2d&>(tex));
  pm.save((std::string(name)+".png").c_str());
  }

void MainWindow::sagaTestTick() {
  static int      step   = std::getenv("SAGA_PRZESIADKI")!=nullptr ? 6 : 0;
  static int      loops  = std::getenv("SAGA_PRZESIADKI")!=nullptr ? std::atoi(std::getenv("SAGA_PRZESIADKI")) : 0;
  static uint64_t since  = Application::tickCount();
  static size_t   wrldId = std::getenv("SAGA_KROTKI")!=nullptr ? 5 : 0;
  static const char* worlds[] = {"OLDMINE.ZEN","FREEMINE.ZEN","ORCGRAVEYARD.ZEN","ORCTEMPEL.ZEN","WORLD.ZEN"};
  static int32_t  refStr=0, refLvl=0, refLp=0, refExp=0;

  auto&          g    = Gothic::inst();
  const uint64_t now  = Application::tickCount();
  const bool     idle = g.checkLoading()==Gothic::LoadState::Idle;
  auto next = [&](){ ++step; since = now; Log::i("[test] step ",step); };

  if(video.isActive()) {
    // short look on each video
    static uint64_t vid = 0;
    if(vid==0)
      vid = now;
    if(now-vid>1500) {
      vid = 0;
      video.skip();
      }
    since = now;
    return;
    }
  if(!idle || sagaRequest!=SagaRequest::None) {
    since = now;
    return;
    }
  const uint64_t t  = now-since;
  auto*          pl = g.player();

  if(const char* scout = std::getenv("SAGA_ZWIAD"); scout!=nullptr && step>=1 && pl!=nullptr) {
    // look around; lines of the file: "H x0 x1 dx z0 z1 dz y" - heights, "P x y z angle name" - place hero and take a picture,
    // "W x z sec" - walk to the point with keys, "U sec" - use the ladder nearby, "S name" - picture
    static std::ifstream in(scout);
    static std::string   shot;
    static Vec3          walk;
    static uint64_t      walkEnd = 0, walkLog = 0;
    static bool          ladder  = false;
    if(walkEnd!=0) {
      const auto  p    = pl->position();
      const Vec3  d    = {walk.x-p.x,0,walk.z-p.z};
      const bool  done = ladder ? pl->interactive()==nullptr : d.length()<60;
      if(!ladder)
        pl->setDirection(d);
      if(now-walkLog>500) {
        walkLog = now;
        Log::i("[test] walk: ",p.x," ",p.y," ",p.z," rot=",pl->rotation()," bs=",int(pl->bodyStateMasked()),pl->interactive()!=nullptr ? " on ladder" : "");
        }
      if(done || now>walkEnd) {
        Log::i("[test] ",done ? "OK   " : "FAIL ",ladder ? "ladder: " : "walk: ",p.x," ",p.y," ",p.z);
        player.onKeyReleased(KeyCodec::Forward,KeyCodec::Mapping::Primary);
        walkEnd = 0;
        ladder  = false;
        since   = now;
        } else {
        player.onKeyPressed(KeyCodec::Forward,Event::K_W,KeyCodec::Mapping::Primary);
        }
      return;
      }
    static uint64_t      castSince = 0;
    static uint64_t      hold = 0;
    static std::string benchName;
    static uint64_t    benchEnd = 0, benchStart = 0;
    if(benchEnd!=0) {
      if(benchStart==0)
        benchStart = now+1500; // let it settle
      if(now<benchStart)
        return;
      if(!frameLog) {
        frameLog = true;
        frameUs.clear();
        }
      if(now<benchEnd)
        return;
      frameLog = false;
      if(!frameUs.empty())
        frameUs.erase(frameUs.begin());
      std::sort(frameUs.begin(),frameUs.end());
      double sum = 0;
      for(auto i:frameUs)
        sum += double(i);
      const size_t n = frameUs.size();
      if(n>0)
        Log::i("[test] fps ",benchName,": ",1e6*double(n)/sum," median ms=",double(frameUs[n/2])/1000.0," p99 ms=",double(frameUs[n*99/100])/1000.0," max ms=",double(frameUs[n-1])/1000.0," size=",swapchain.w(),"x",swapchain.h());
      benchEnd   = 0;
      benchStart = 0;
      shot       = benchName;
      since      = now;
      return;
      }
    if(castSince!=0) {
      const uint64_t c = now-castSince;
      const auto     p = pl->position();
      static bool pressed = false;
      if(c<500) {
        pressed = false;
        }
      else if(c<3000) {
        // once only: second press puts the rune away
        if(!pressed) {
          pressed = true;
          Log::i("[test] rune in slot: ",int(pl->inventory().currentSpell(0)!=nullptr));
          player.onKeyPressed(KeyCodec::WeaponMage3,Event::K_3,KeyCodec::Mapping::Primary);
          player.onKeyReleased(KeyCodec::WeaponMage3,KeyCodec::Mapping::Primary);
          }
        }
      else if(c<9000) {
        player.onKeyPressed(KeyCodec::ActionGeneric,Event::K_LControl,KeyCodec::Mapping::Primary);
        player.onKeyPressed(KeyCodec::Forward,Event::K_W,KeyCodec::Mapping::Primary);
        } else {
        player.onKeyReleased(KeyCodec::ActionGeneric,KeyCodec::Mapping::Primary);
        player.onKeyReleased(KeyCodec::Forward,KeyCodec::Mapping::Primary);
        castSince = 0;
        since     = now;
        }
      if(now-walkLog>700) {
        walkLog = now;
        Log::i("[test] cast: npc ",g.world()->npcCount()," ",p.x," ",p.y," ",p.z," mana=",pl->attribute(ATR_MANA)," ws=",int(pl->weaponState()));
        }
      return;
      }
    if(now<hold)
      return;
    if(t<(shot.empty() ? 5000u : 3000u) && step<100)
      return;
    if(!shot.empty()) {
      const auto p = pl->position();
      Log::i("[test] ",shot,": ",p.x," ",p.y," ",p.z);
      sagaTestShot(shot);
      }
    for(std::string line; std::getline(in,line); ) {
      std::istringstream s(line);
      char               op = 0;
      s >> op;
      if(op=='z') { // tunnel of Khorinis; z world waypoint: any other passage
        std::string world="OLDWORLD\\OLDWORLD.ZEN", at="START";
        s >> world >> at;
        g.gameSession()->changeWorld(world,at);
        shot.clear();
        since = now;
        return;
        }
      if(op=='e') { // end of part 1
        g.enterFinale();
        shot.clear();
        since = now;
        return;
        }
      if(op=='k') {
        // quick save and quick load: K 5, K 9
        int k = 0;
        s >> k;
        Log::i("[test] key F",k," pause=",g.isPause()," game=",g.isInGameAndAlive()," marvin=",g.isMarvinEnabled()," talk=",dialogs.isActive());
        if(k==9)
          onMarvinKey<Event::K_F9>(); else
          onMarvinKey<Event::K_F5>();
        shot.clear();
        since = now;
        return;
        }
      if(op=='i') {
        // give an item: name count
        std::string name; int n=1;
        s >> name >> n;
        if(auto id = g.gameSession()->script()->findSymbolIndex(name); id!=size_t(-1))
          pl->addItem(id,size_t(n)); else
          Log::e("[test] FAIL no item ",name);
        }
      if(op=='q') { // wear an item
        std::string name;
        s >> name;
        if(auto id = g.gameSession()->script()->findSymbolIndex(name); id!=size_t(-1))
          pl->useItem(id,Item::NSLOT,true); else
          Log::e("[test] FAIL unable to wear ",name);
        }
      if(op=='u') { // use an item: potion, book
        std::string name;
        s >> name;
        auto& sc = *g.gameSession()->script();
        const size_t id = sc.findSymbolIndex(name);
        auto print = [&](const char* when) {
          Log::i("[test] ",when," ",name,": str ",pl->attribute(ATR_STRENGTH)," dex ",pl->attribute(ATR_DEXTERITY)," hp ",pl->attribute(ATR_HITPOINTS),"/",pl->attribute(ATR_HITPOINTSMAX),
                 " mana ",pl->attribute(ATR_MANA),"/",pl->attribute(ATR_MANAMAX)," 1h ",pl->hitChance(TALENT_1H)," 2h ",pl->hitChance(TALENT_2H)," exp ",pl->experience()," lp ",pl->learningPoints());
          };
        if(id==size_t(-1)) {
          Log::e("[test] FAIL no item ",name);
          continue;
          }
        print("before");
        auto* it = pl->addItem(id,1);
        if(it!=nullptr)
          for(size_t i=0; i<6; ++i)
            Log::i("[test] text ",i==0 ? it->handle().description : std::string(),"|",it->handle().text[i]," ",it->handle().count[i]);
        if(it!=nullptr) {
          for(auto fn:it->handle().on_state)
            if(fn>0)
              sc.invokeItem(pl,ScriptFn(size_t(fn)));
          if(it->handle().on_equip>0)
            sc.invokeItem(pl,ScriptFn(size_t(it->handle().on_equip)));
          }
        print("after");
        continue;
        }
      if(op=='E' || op=='y') { // E NAME n: eat n pieces; y NAME n: how many scripts see, then they take n
        std::string name; int n=0;
        s >> name >> n;
        auto&        sc = *g.gameSession()->script();
        const size_t id = sc.findSymbolIndex(name);
        if(id==size_t(-1)) {
          Log::e("[test] FAIL no item ",name);
          continue;
          }
        auto print = [&](const char* when) {
          Log::i("[test] ",when," ",name,": own ",pl->itemCount(id)," shared ",sc.sharedItemCount(*pl,id)," str ",pl->attribute(ATR_STRENGTH)," hp ",pl->attribute(ATR_HITPOINTS),"/",pl->attribute(ATR_HITPOINTSMAX),
                 " mana ",pl->attribute(ATR_MANA),"/",pl->attribute(ATR_MANAMAX)," lp ",pl->learningPoints());
          };
        print("before");
        if(op=='y')
          sc.delSharedItem(*pl,id,size_t(n));
        for(int i=0; op=='E' && i<n; ++i) {
          pl->addItem(id,1);
          auto* it = pl->getItem(id);
          if(i==0)
            Log::i("[test] scheme ",sc.useScheme(*pl,*it));
          sc.invokeUse(*pl,*it);
          pl->delItem(id,1);
          }
        print("after");
        continue;
        }
      if(op=='v') { // v NAME [index value]: variable of scripts
        std::string name; int i=-1, v=0;
        s >> name >> i;
        const bool set = bool(s >> v);
        if(auto* sym = g.gameSession()->script()->getVm().find_symbol_by_name(name)) {
          if(set)
            sym->set_int(v,uint16_t(i));
          Log::i("[test] var ",name,"[",std::max(i,0),"] = ",sym->get_int(uint16_t(std::max(i,0))));
          } else {
          Log::e("[test] FAIL no variable ",name);
          }
        continue;
        }
      if(op=='M') { // M SCHEME sec: go to the nearest table and use it
        std::string scheme; float sec=0;
        s >> scheme >> sec;
        Interactive* best = nullptr;
        for(uint32_t i=0; g.world()->mobsiById(i)!=nullptr; ++i) {
          auto& m = *g.world()->mobsiById(i);
          if(m.checkMobName(scheme) && (m.nearestPoint(*pl)-m.displayPosition()).length()>1 /* not a decoration */ && (best==nullptr || (m.position()-pl->position()).length()<(best->position()-pl->position()).length()))
            best = &m;
          }
        if(best==nullptr) {
          Log::e("[test] FAIL no ",scheme);
          continue;
          }
        pl->closeWeapon(true);
        auto at = best->nearestPoint(*pl);
        at.y -= 95; // point is at the height of hips
        if((at-pl->position()).length()>200) // use P before to stand in a tight place
          pl->setPosition(at);
        pl->updateTransform();
        const auto mp = best->position();
        Log::i("[test] table at ",mp.x," ",mp.y," ",mp.z);
        const bool ok = player.interact(*best);
        Log::i("[test] table ",scheme," ",at.x," ",at.y," ",at.z," use=",ok);
        shot.clear();
        hold  = now+uint64_t(sec*1000);
        since = now;
        return;
        }
      if(op=='D') { // D n: choice in a talk; -1 only prints
        int n = -1;
        s >> n;
        if(s.fail()) { // D text: choice with this text
          std::string all = dialogs.testChoice(-1), txt;
          s.clear();
          std::getline(s>>std::ws,txt);
          if(const auto at = all.find(txt); at!=std::string::npos && !txt.empty())
            n = int(std::count(all.begin(),all.begin()+int(at),'['))-1; else {
            Log::e("[test] FAIL no choice ",txt," in ",all);
            if(std::getenv("SAGA_STOP")!=nullptr)
              SystemApi::exit();
            }
          }
        if(auto* m = pl->interactive())
          Log::i("[test] table state ",m->stateId(),"/",m->stateCount()," ",m->schemeName());
        Log::i("[test] talk ",dialogs.isActive()," ",n,": ",dialogs.testChoice(n));
        shot.clear();
        since = now-4000;
        return;
        }
      if(op=='Y') { // Y n: open the bag, n-th thing
        int n = 0;
        s >> n;
        for(int i=0; i>n; --i) { // Y -n: n lines down in a talk
          KeyEvent e(Event::K_Down,Event::M_NoModifier,Event::KeyDown);
          dialogs.keyDownEvent(e);
          }
        if(n<0) {
          shot.clear();
          since = now;
          return;
          }
        inventory.open(*pl);
        for(int i=0; i<n; ++i) {
          KeyEvent e(Event::K_D,Event::M_NoModifier,Event::KeyDown);
          inventory.keyDownEvent(e);
          }
        shot.clear();
        since = now;
        return;
        }
      if(op=='h') { // h KEYS: menu of the hero; 6 F6, u d l r arrows, e Enter, x Esc, q turn, L creator, 0 without armor, m code of marvin
        std::string keys;
        s >> keys;
        for(char c:keys) {
          if(c=='6') { onMarvinKey<Event::K_F6>(); continue; }
          if(c=='0') { // without armor
            if(auto* a = pl->currentArmor())
              pl->unequipItem(a->clsId());
            continue;
            }
          if(c=='L') { heroMenu.openLook();        continue; }
          if(c=='m') { // type the cheat code
            for(auto i:{Event::K_M,Event::K_A,Event::K_R,Event::K_V,Event::K_I,Event::K_N}) {
              KeyEvent e(i,Event::M_NoModifier,Event::KeyDown);
              rootMenu.keyDownEvent(e);
              }
            Log::i("[test] marvin ",g.isMarvinEnabled());
            continue;
            }
          const auto k = c=='u' ? Event::K_Up : c=='d' ? Event::K_Down : c=='l' ? Event::K_Left : c=='r' ? Event::K_Right :
                         c=='e' ? Event::K_Return : c=='q' ? Event::K_Q : c=='p' ? Event::K_E : Event::K_ESCAPE;
          KeyEvent e(k,Event::M_NoModifier,Event::KeyDown);
          heroMenu.keyDownEvent(e);
          }
        shot.clear();
        since = now;
        return;
        }
      if(op=='b') { // b: beast is a human again
        pl->transformBack();
        continue;
        }
      if(op=='o') { // o WAYPOINT radius: chests around
        std::string at;
        float       rad = 5000;
        s >> at >> rad;
        auto* w = g.world();
        auto* p = w->findPoint(at,false);
        const auto c = p!=nullptr ? p->position() : pl->position();
        Log::i("[test] chests around ",at,p!=nullptr ? "" : " (hero)");
        for(uint32_t i=0; auto* m = w->mobsiById(i); ++i) {
          if(!m->isContainer() || (m->position()-c).length()>rad)
            continue;
          std::string in;
          for(auto it=m->inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it)
            in += " "+std::string(g.gameSession()->script()->getVm().find_symbol_by_index(uint32_t(it->clsId()))->name())+":"+std::to_string(it.count());
          const auto v = m->position();
          Log::i("[test] chest ",i," ",m->tag()," ",v.x," ",v.y," ",v.z," lock ",m->pickLockCode()," in",in);
          }
        continue;
        }
      if(op=='l') { // l ITEM: use a thing from the bag, as in the menu; without a name only close the bag
        std::string name;
        s >> name;
        if(name.empty())
          inventory.close();
        else if(auto id = g.gameSession()->script()->findSymbolIndex(name); id!=size_t(-1)) {
          if(pl->itemCount(id)==0)
            pl->addItem(id,1);
          pl->useItem(id,Item::NSLOT,false);
          }
        shot.clear();
        since = now;
        return;
        }
      if(op=='w') { // w 1: hold the key of walk forward, w 0: release it
        int on = 0;
        s >> on;
        if(on)
          player.onKeyPressed(KeyCodec::Forward,KeyEvent::K_NoKey,KeyCodec::Mapping::Primary); else
          player.onKeyReleased(KeyCodec::Forward,KeyCodec::Mapping::Primary);
        shot.clear();
        since = now;
        return;
        }
      if(op=='s') { // state of the hero
        std::string        slot;
        std::vector<MultiNpc::Layer> lay;
        uint16_t           combo = 0;
        pl->netLayers(lay,combo);
        auto* hand = pl->inventory().itemInHand(slot);
        Log::i("[test] hero: pose ",int(pl->isPosing())," bs ",int(pl->bodyStateMasked())," ani ",lay.empty() ? "-" : lay[0].name,
               " ws ",int(pl->weaponState())," hand ",hand!=nullptr ? hand->displayName() : "-"," ",slot," spells ",pl->spellEffects(),
               " body ",pl->bodyMesh()," head ",pl->headMesh()," menu ",int(heroMenu.isActive())," pause ",int(g.isPause()));
        continue;
        }
      if(op=='X') { // end of test
        Log::i("[test] end of the plan");
        SystemApi::exit();
        return;
        }
      if(op=='J') { // state of the network game
        Log::i("[test] multi: ",Multi::inst().describe());
        shot.clear();
        since = now;
        return;
        }
      if(op=='A') { // A dist: go to the other player, weapon in hand
        float dist = 150;
        s >> dist;
        if(auto* n = Multi::inst().nearestPlayer()) {
          pl->setPosition(n->position()+Vec3(dist,20,0));
          pl->setDirection(Vec3(-1,0,0));
          pl->clearSpeed();
          pl->updateTransform();
          pl->drawWeaponFist();
          if(auto* c = g.camera())
            c->reset(pl);
          } else {
          Log::e("[test] FAIL no other player");
          }
        shot.clear();
        since = now;
        return;
        }
      if(op=='c') { // c THING spell count: shoot at the other player
        std::string name;
        int         spell = 0, count = 1;
        s >> name >> spell >> count;
        const size_t id = g.gameSession()->script()->findSymbolIndex(name);
        for(int i=0; i<count; ++i)
          if(spell==2)
            Multi::inst().onCast(*pl,Multi::inst().nearestPlayer(),id); else
            Multi::inst().onShot(*pl,Multi::inst().nearestPlayer(),id,spell!=0,1);
        shot.clear();
        since = now;
        return;
        }
      if(op=='a') { // a count: hit the other player
        int count = 1;
        s >> count;
        auto* n = Multi::inst().nearestPlayer();
        auto  f = g.world()->findFocus(*pl,Focus()).npc;
        Log::i("[test] ",n!=nullptr && f==n ? "OK   " : "FAIL ","other player is in focus, weapon ",int(pl->weaponState()));
        for(int i=0; i<count && n!=nullptr; ++i)
          n->takeDamage(*pl,nullptr);
        shot.clear();
        since = now;
        return;
        }
      if(op=='j') { // j dist: go to the nearest shared monster
        float dist = 400;
        s >> dist;
        if(auto* n = Multi::inst().nearestShared()) {
          pl->setPosition(n->position()+Vec3(dist,50,0));
          pl->clearSpeed();
          pl->updateTransform();
          if(auto* c = g.camera())
            c->reset(pl);
          }
        Log::i("[test] multi: ",Multi::inst().describe());
        shot.clear();
        since = now;
        return;
        }
      if(op=='t') { // t SPELL: tell the others, that hero shoots it at the nearest monster
        std::string name;
        int         kind = 1;
        s >> name >> kind;
        const size_t id = g.gameSession()->script()->findSymbolIndex(name);
        if(kind==2)
          Multi::inst().onCast(*pl,Multi::inst().nearestShared(),id); else
          Multi::inst().onShot(*pl,Multi::inst().nearestShared(),id,true,1);
        }
      if(op=='T') { // T value: wound the nearest shared monster
        int value = 10;
        s >> value;
        if(auto* n = Multi::inst().nearestShared()) {
          n->takeDamage(*pl,nullptr);
          n->changeHitpoints(-value);
          Log::i("[test] multi: hit ",value,", ",Multi::inst().describe()," exp ",pl->experience());
          }
        shot.clear();
        since = now;
        return;
        }
      if(op=='x')
        pl->handle().exp += 100;
      if(op=='d') {
        std::string all;
        for(auto it=pl->inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it)
          if(auto* sym = g.gameSession()->script()->getVm().find_symbol_by_index(uint32_t(it->clsId())))
            all += " "+std::string(sym->name())+"="+std::to_string(it.count())+(it.isEquipped() ? "*" : "");
        const auto p = pl->position();
        Log::i("[test] state: part ",g.sagaPart()," world ",g.world()->name()," npc ",g.world()->npcCount()," exp ",pl->experience()," hp ",pl->attribute(ATR_HITPOINTS)," down ",pl->isDown()," str ",pl->attribute(ATR_STRENGTH),
               " pos ",int(p.x)," ",int(p.y)," ",int(p.z)," at ",pl->interactive()!=nullptr ? pl->interactive()->tag() : "-"" time ",int(g.gameSession()->time().hour())," other ",g.gameSession()->otherPart()!=nullptr," items");
        // log cuts long lines
        for(size_t i=0; i<all.size(); ) {
          const size_t e = std::min(all.find(' ',i+180),all.size());
          Log::i("[test] eq:",all.substr(i,e-i));
          i = e;
          }
        for(auto id : {"DIA_VLK_1_STANDARD_01_01","DIA_SLD_7_PEOPLE_07_01","DIA_Lobart_Hallo_05_00","DIA_Malak_PASS_08_01","DIA_PAL_9_STANDARD_09_03"})
          Log::i("[test] line ",id," ",g.gameSession()->messageTime(id)," ms: ",g.gameSession()->messageByName(id));
        }
      if(op=='H') {
        int x0,x1,dx,z0,z1,dz,y;
        s >> x0 >> x1 >> dx >> z0 >> z1 >> dz >> y;
        for(int z=z0; z<=z1; z+=dz) {
          std::string row = std::to_string(z)+":";
          for(int x=x0; x<=x1; x+=dx) {
            auto r = g.world()->physic()->landRay(Vec3(float(x),float(y),float(z)));
            row += " "+(r.hasCol ? std::to_string(int(r.v.y)) : std::string("-"));
            if(std::getenv("SAGA_KTO")!=nullptr && r.hasCol)
              row += r.vob!=nullptr ? "V"+std::to_string(int(r.vob->position().x))+"_"+std::to_string(int(r.vob->position().y))+"_"+std::to_string(int(r.vob->position().z)) : std::string("w");
            }
          Log::i("[mapa] ",row);
          }
        }
      if(op=='R') {
        // wall: distance along z, for each height
        int x0,x1,dx,y0,y1,dy,z0,z1;
        s >> x0 >> x1 >> dx >> y0 >> y1 >> dy >> z0 >> z1;
        for(int y=y1; y>=y0; y-=dy) {
          std::string row = std::to_string(y)+":";
          for(int x=x0; x<=x1; x+=dx) {
            auto r = g.world()->physic()->ray(Vec3(float(x),float(y),float(z0)),Vec3(float(x),float(y),float(z1)));
            row += " "+(r.hasCol ? std::to_string(int(r.v.z)) : std::string("-"));
            }
          Log::i("[mapa] ",row);
          }
        }
      if(op=='W') {
        float x=0,z=0,sec=0;
        s >> x >> z >> sec;
        walk    = Vec3(x,0,z);
        walkEnd = now+uint64_t(sec*1000);
        shot.clear();
        return;
        }
      if(op=='U') {
        float sec=0;
        s >> sec;
        auto* it = g.world()->findFocus(*pl,Focus()).interactive;
        Log::i("[test] focus: ",it!=nullptr ? it->tag() : "-", it!=nullptr && it->isLadder() ? " ladder" : "");
        if(it!=nullptr) {
          const auto a = it->nearestPoint(*pl), b = it->position();
          Log::i("[test] ladder at ",b.x," ",b.y," ",b.z," attach ",a.x," ",a.y," ",a.z);
          }
        shot.clear();
        if(it==nullptr || !player.interact(*it))
          continue;
        ladder  = true;
        walkEnd = now+uint64_t(sec*1000);
        return;
        }
      if(op=='O') {
        // O section key value: setting
        std::string sec, key;
        int         v = 0;
        s >> sec >> key >> v;
        Gothic::settingsSetI(sec,key,v);
        continue;
        }
      if(op=='G' || op=='L') {
        // G slot: save game; L slot: load game
        std::string slot;
        s >> slot;
        slot = CommandLine::saveFile(std::atoi(slot.c_str()));
        Log::i("[test] ",op=='G' ? "save " : "load ",slot);
        if(op=='G')
          g.save(slot,"test"); else
          g.load(slot);
        shot.clear();
        since = now;
        return;
        }
      if(op=='Q') {
        // diary: Q status name|entry; cp1250
        int st = 1;
        s >> st;
        std::string q, e;
        std::getline(s>>std::ws,q,'|');
        std::getline(s,e);
        auto& log = g.gameSession()->script()->questLogRef();
        log.add(q,QuestLog::Mission);
        if(!e.empty())
          log.addEntry(q,e);
        log.setStatus(q,QuestLog::Status(st));
        continue;
        }
      if(op=='I') {
        // state of hero, rune included
        const size_t id = g.gameSession()->script()->findSymbolIndex("ITARRUNETELEPORT_PASS");
        describe(*pl);
        Log::i("[test] part=",g.sagaPart()," runes=",int(id==size_t(-1) ? 0 : pl->itemCount(id))," world=",g.world()->name());
        continue;
        }
      if(op=='F') {
        // open or close window of settings
        if(gfxMenu.isActive())
          gfxMenu.close(); else
          gfxMenu.open();
        continue;
        }
      if(op=='K') {
        // key for window of settings
        int k = 0;
        s >> k;
        KeyEvent e(KeyEvent::KeyType(k),Event::M_NoModifier,Event::KeyDown);
        gfxMenu.keyDownEvent(e);
        continue;
        }
      if(op=='B') {
        // frame rate: B name sec
        float sec = 5;
        s >> benchName >> sec;
        benchEnd = now+1500+uint64_t(sec*1000);
        frameLog = false;
        return;
        }
      if(op=='g') {
        // hour of the day: g HOUR
        int h = 12;
        s >> h;
        if(auto* gs = g.gameSession())
          gs->setTime(gtime(gs->time().day(),h,0));
        continue;
        }
      if(op=='N') {
        // who is around: N radius
        float r = 5000;
        s >> r;
        g.world()->detectNpc(pl->position(),r,[&](Npc& n) {
          if(&n==pl)
            return;
          const auto p = n.position();
          Log::i("[test] near: ",n.displayName()," ",int((p-pl->position()).length())," lvl=",n.level()," dead=",int(n.isDead())," att=",int(n.attitude())," ",int(p.x)," ",int(p.y)," ",int(p.z));
          });
        continue;
        }
      if(op=='C') {
        // cast the rune
        std::string name;
        s >> name;
        if(name.empty())
          name = "ITARRUNETELEPORT_PASS";
        for(int i=0; i<8; ++i)
          if(auto* old = pl->inventory().currentSpell(uint8_t(i)))
            pl->unequipItem(old->clsId());
        const size_t id = g.gameSession()->script()->findSymbolIndex(name);
        if(id!=size_t(-1) && pl->itemCount(id)==0)
          pl->addItem(id,1);
        pl->setTalentSkill(TALENT_MAGE,6);
        pl->handle().attribute[ATR_MANAMAX] = 500;
        pl->handle().attribute[ATR_MANA]    = 500;
        pl->handle().attribute[ATR_HITPOINTSMAX] = 9999; // wolves at the pass
        pl->handle().attribute[ATR_HITPOINTS]    = 9999;
        Log::i("[test] spell ",name," npc ",g.world()->npcCount());
        Log::i("[test] rune in inventory: ",int(id==size_t(-1) ? 0 : pl->itemCount(id))," mana=",pl->attribute(ATR_MANA));
        if(id==size_t(-1))
          continue;
        pl->useItem(id);
        castSince = now;
        return;
        }
      if(op=='S') {
        s >> shot;
        since = now;
        return;
        }
      if(op=='P') {
        float x=0,y=0,z=0,a=0;
        s >> x >> y >> z >> a >> shot;
        pl->setPosition(x,y,z);
        pl->setDirection(a);
        pl->clearSpeed();
        pl->updateTransform();
        pl->setDirection(a);
        if(auto* c = g.camera())
          c->reset(pl);
        since = now;
        return;
        }
      }
    SystemApi::exit();
    return;
    }

  switch(step) {
    case 0:
      if(t<3000)
        return;
      if(std::getenv("SAGA_ZWIAD")!=nullptr && !CommandLine::inst().defaultSave().empty()) {
        // scout in a loaded game
        next();
        break;
        }
      check(g.sagaPart()==1,"starts with part 1");
      sagaTestShot("0_menu");
      g.onStartGame(g.defaultWorld());
      rootMenu.closeAll();
      next();
      break;
    case 1: {
      if(t<6000)
        return;
      check(pl!=nullptr && g.sagaPart()==1,"new game in the colony");
      sagaTestShot("1_kolonia");
      auto& s   = *g.gameSession()->script();
      auto& npc = pl->handle();
      npc.level = 27;
      npc.exp   = 189500;
      npc.exp_next = 203000;
      npc.lp    = 13;
      npc.attribute[ATR_STRENGTH]     = 95;
      npc.attribute[ATR_DEXTERITY]    = 60;
      npc.attribute[ATR_MANAMAX]      = 70;
      npc.attribute[ATR_HITPOINTSMAX] = 364;
      npc.attribute[ATR_HITPOINTS]    = 364;
      pl->setTalentSkill(TALENT_1H,2);
      pl->setTalentSkill(TALENT_2H,1);
      pl->setTalentSkill(TALENT_BOW,1);
      pl->setTalentSkill(TALENT_PICKLOCK,2);
      pl->setTalentSkill(TALENT_SNEAK,1);
      pl->setTalentSkill(TALENT_MAGE,3);
      pl->setTalentSkill(Talent(6),1);
      if(auto* k = s.findSymbol("KNOWS_GETTEETH"))
        k->set_int(1);
      const std::pair<const char*,size_t> it[] = {
        {"ORE_ARMOR_H",1},{"MYTHRILKLINGE03",1},{"ITRW_BOW_WAR_05",1},{"ITAMARROW",77},{"ITMINUGGET",512},{"ITMI_STUFF_OLDCOIN_01",123},{"ITMI_STUFF_OLDCOIN_02",4},{"STAERKERING",1},
        {"ITFO_POTION_HEALTH_03",9},{"ITARRUNEFIREBALL",1},{"ITARSCROLLHEAL",4},{"ITKELOCKPICK",12},{"FOCUS_1",1},{"ITMI_STUFF_IDOL_SLEEPER_01",2}};
      for(auto& i:it) {
        const size_t id = s.findSymbolIndex(i.first);
        check(id!=size_t(-1) && pl->addItem(id,i.second)!=nullptr, i.first);
        }
      for(auto i:{"ORE_ARMOR_H","MYTHRILKLINGE03","ITRW_BOW_WAR_05","STAERKERING"})
        pl->useItem(s.findSymbolIndex(i));
      s.questLogRef().add("Test zadania",QuestLog::Mission);
      s.questLogRef().addEntry("Test zadania","Wpis testowy.");
      s.questLogRef().setStatus("Test zadania",QuestLog::Status::Success);
      check(pl->attribute(ATR_STRENGTH)>95,"ring gives strength in part 1");
      describe(*pl);
      next();
      break;
      }
    case 2:
      if(t<2000)
        return;
      if(dialogs.isActive() || t<6000) {
        // Diego talks to hero at once: a save is not possible in dialog
        static bool once = true;
        if(t>4000 && once) {
          once = false;
          sagaTestShot("2_kolonia_ekwipunek");
          setGameImpl(Gothic::inst().clearGame());
          }
        if(t<20000)
          return;
        }
      g.save("save_slot_14.sav","test czesc 1");
      next();
      break;
    case 3: {
      // all worlds of part 1
      if(t<3000)
        return;
      if(wrldId>0 && std::getenv("SAGA_KROTKI")==nullptr) {
        std::string want = worlds[wrldId-1];
        for(auto& c:want)
          c = char(std::tolower(c));
        if((g.world()==nullptr || g.world()->name()!=want) && t<25000)
          return;
        check(g.world()!=nullptr && pl!=nullptr && g.world()->name()==want, worlds[wrldId-1]);
        Log::i("[test] world: ",g.world()->name());
        sagaTestShot(std::string("3_")+worlds[wrldId-1]);
        }
      if(static bool once = true; once) {
        // two dead friends and a camp: Khorinis has to know it
        once = false;
        for(auto* i:{"PC_THIEF","ORG_801_LARES"})
          if(auto* n = g.world()->findNpcByInstance(g.gameSession()->script()->findSymbolIndex(i))) {
            n->handle().flags = zenkit::NpcFlag(0); // Diego is immortal
            n->changeHitpoints(-n->attribute(ATR_HITPOINTS),false);
            } else
            Log::e("[test] FAIL no ",i);
        pl->setTrueGuild(GIL_G1_TPL);
        const auto& dead = g.gameSession()->fallenPeople();
        check(dead.count("diego")==1 && dead.count("lares")==1 && dead.count("lee")==0,"dead people are remembered");
        }
      if(wrldId<std::size(worlds)) {
        g.gameSession()->changeWorld(worlds[wrldId],"");
        ++wrldId;
        since = now;
        return;
        }
      describe(*pl);
      auto& s = *g.gameSession()->script();
      check(s.hasSymbolName("DIA_Extro_Avi"),"finale function exists");
      s.getVm().call_function("DIA_Extro_Avi");
      next();
      break;
      }
    case 4: {
      if(g.sagaPart()!=2) {
        if(t>5000) {
          check(false,"finale -> part 2");
          step = 100;
          }
        return;
        }
      if(t<8000)
        return;
      check(pl!=nullptr && g.sagaPart()==2,"finale -> part 2");
      describe(*pl);
      auto& s = *g.gameSession()->script();
      check(pl->level()==27 && pl->experience()==189500 && pl->experienceNext()==203000 && pl->learningPoints()==13,"level, exp, lp");
      check(pl->attribute(ATR_HITPOINTSMAX)==364 && pl->attribute(ATR_MANAMAX)==70 && pl->attribute(ATR_DEXTERITY)==60,"attributes");
      Log::i("[test] hitchance: ",pl->hitChance(TALENT_1H)," ",pl->hitChance(TALENT_2H)," ",pl->hitChance(TALENT_BOW)," ",pl->hitChance(TALENT_CROSSBOW));
      check(pl->hitChance(TALENT_1H)==60 && pl->hitChance(TALENT_2H)==30 && pl->hitChance(TALENT_BOW)==30 && pl->hitChance(TALENT_CROSSBOW)==10,"fight talents");
      check(pl->talentSkill(TALENT_PICKLOCK)==1 && pl->talentSkill(TALENT_PICKPOCKET)==1 && pl->talentSkill(TALENT_SNEAK)==1 && pl->talentSkill(TALENT_MAGE)==3,"other talents");
      auto cnt = [&](const char* n){ return int(pl->itemCount(s.findSymbolIndex(n))); };
      Log::i("[test] gold=",cnt("ITMI_GOLD")," ore=",cnt("ITMI_NUGGET")," arrows=",cnt("ITRW_ARROW")," potions=",cnt("G1_ITFO_POTION_HEALTH_03")," lockpicks=",cnt("ITKE_LOCKPICK"));
      check(cnt("ITMI_NUGGET")>=512 && cnt("ITMI_GOLD")==127 && cnt("G1_ITMI_STUFF_OLDCOIN_01")==0 && cnt("ITRW_ARROW")==77 && cnt("G1_ITFO_POTION_HEALTH_03")==9 && cnt("G1_FOCUS_1")==1 && cnt("G1_ITMI_STUFF_IDOL_SLEEPER_01")==2 && cnt("G1_ORE_ARMOR_H")==1 && cnt("G1_MYTHRILKLINGE03")==1 && cnt("G1_STAERKERING")==1 && cnt("ITKE_LOCKPICK")==12 && cnt("ITRU_INSTANTFIREBALL")==1 && cnt("ITSC_LIGHTHEAL")==4,"items");
      check(pl->currentArmor()!=nullptr && pl->currentMeleeWeapon()!=nullptr && pl->currentRangedWeapon()!=nullptr,"equipment is worn");
      check(pl->guild()==0,"no guild");
      if(std::getenv("SAGA_PRZEDMIOTY")!=nullptr) {
        // every item of the colony: create, look, wear, use
        int all = 0, bad = 0;
        for(size_t id=0; id<s.getVm().symbols().size(); ++id) {
          auto* sym = s.getVm().find_symbol_by_index(uint32_t(id));
          if(sym->type()!=zenkit::DaedalusDataType::INSTANCE || !sym->is_const() || sym->name().rfind("G1_",0)!=0)
            continue;
          ++all;
          try {
            auto* it = pl->addItem(id,1);
            if(it==nullptr) {
              Log::e("[test] FAIL no item ",sym->name());
              ++bad;
              continue;
              }
            const auto vis = std::string(it->handle().visual);
            if(!vis.empty() && Resources::loadMesh(vis)==nullptr) {
              Log::e("[test] no mesh ",sym->name()," ",vis);
              ++bad;
              }
            if((it->mainFlag() & (ITM_CAT_NF|ITM_CAT_FF|ITM_CAT_ARMOR|ITM_CAT_MAGIC))!=0) {
              pl->useItem(id,Item::NSLOT,true);
              pl->unequipItem(id);
              }
            for(auto fn:{it->handle().on_equip,it->handle().on_unequip})
              if(fn>0 && size_t(fn)>=s.getVm().symbols().size())
                Log::e("[test] FAIL function of ",sym->name());
            if(it->handle().on_state[0]>0)
              s.invokeItem(pl,uint32_t(it->handle().on_state[0]));
            }
          catch(const std::exception& e) {
            Log::e("[test] FAIL ",sym->name(),": ",e.what());
            ++bad;
            }
          }
        Log::i("[test] colony items: ",all," bad: ",bad," rot=",pl->rotation()," bs=",int(pl->bodyStateMasked())," str=",pl->attribute(ATR_STRENGTH));
        }
      bool note = false;
      for(size_t i=0; i<s.questLog().questCount(); ++i)
        note |= s.questLog().quest(i).name=="Kolonia Karna - kronika";
      check(note,"chronicle in quest log");
      {
      auto& w      = s.story().stories();
      auto  titles = [&](const char* name) {
        std::string ret;
        auto*       n = g.world()->findNpcByInstance(s.findSymbolIndex(name));
        if(n!=nullptr)
          for(auto& c:s.dialogChoices(pl->handlePtr(),n->handlePtr(),{},false))
            ret += "["+c.title+"]";
        Log::i("[test] ",name,": ",ret);
        return ret;
        };
      auto pick = [&](const char* name, const char* id) {
        auto* n = g.world()->findNpcByInstance(s.findSymbolIndex(name));
        if(n!=nullptr)
          for(auto& c:s.dialogChoices(pl->handlePtr(),n->handlePtr(),{},false))
            if(c.scriptFn==w.choiceId(id)) {
              s.exec(c,*pl,*n);
              return true;
              }
        return false;
        };
      auto var = [&](const char* name) -> zenkit::DaedalusSymbol& { return *s.findSymbol(name); };
      check(w.verify()==0,"stories: all names are known");
      check(w.flag("zginal_diego")==1 && w.flag("zginal_lares")==1 && w.flag("zginal_lee")==0 && w.flag("oboz")==3,"dead people and camp of the hero came along");
      titles("VLK_449_LARES");
      titles("SLD_800_LEE");
      check(pick("VLK_449_LARES","LARES_ZYJE") && !pick("VLK_449_LARES","LARES_ZYJE"),"Lares explains himself once");
      check(pick("SLD_800_LEE","LEE_BRACTWO") && !pick("SLD_800_LEE","LEE_ZYJE"),"Lee remembers the camp");
      // Torlof, when the castle is safe
      const int kap = var("KAPITEL").get_int();
      var("KAPITEL").set_int(5);
      var("MIS_SCKNOWSWAYTOIRDORATH").set_int(1);
      titles("SLD_801_TORLOF");
      const size_t known = s.findSymbolIndex("DIA_TORLOF_BEMYCAPTAIN");
      auto has = [&](size_t info) {
        auto* n = g.world()->findNpcByInstance(s.findSymbolIndex("SLD_801_TORLOF"));
        for(auto& c:s.dialogChoices(pl->handlePtr(),n->handlePtr(),{},false))
          if(c.handle!=nullptr && c.scriptFn<0x70000000 && s.getVm().find_symbol_by_instance(*c.handle)->index()==info)
            return true;
        return false;
        };
      check(has(known),"Torlof: original task, while castle is besieged");
      w.setFlag("zamek_wolny",1);
      check(!has(known),"Torlof: original task is hidden");
      check(pick("SLD_801_TORLOF","TORLOF_ZEGLARZ") && !pick("SLD_801_TORLOF","TORLOF_GIN"),"Torlof: other task");
      pl->addItem(s.findSymbolIndex("ITFO_BOOZE"),6);
      check(pick("SLD_801_TORLOF","TORLOF_GIN") && pl->itemCount(s.findSymbolIndex("ITFO_BOOZE"))==0,"Torlof: gin");
      check(has(s.findSymbolIndex("DIA_TORLOF_BEMYCAPTAIN3")) && !has(known),"Torlof: may become a captain");
      titles("SLD_801_TORLOF");
      std::string st;
      for(auto& i:w.states())
        st += i+" ";
      Log::i("[test] states: ",st);
      check(st.find("ZAMEK_WOLNY")!=std::string::npos && st.find("OBOZ_BRACTWO")!=std::string::npos && st.find("KRUK_PADL")==std::string::npos,"states for the companion");
      w.setFlag("zamek_wolny",0);
      var("KAPITEL").set_int(kap);
      var("MIS_SCKNOWSWAYTOIRDORATH").set_int(0);
      }
      refStr = pl->attribute(ATR_STRENGTH);
      refLvl = pl->level();
      refLp  = pl->learningPoints();
      refExp = pl->experience();
      sagaTestShot("4_khorinis");
      next();
      break;
      }
    case 5:
      if(t<1000)
        return;
      if(dialogs.isActive()) {
        // Xardas talks to hero at once: a save is not possible in dialog
        if(t>4000) {
          sagaTestShot("5_rozmowa");
          Log::i("[test] in dialog, reposition for a save");
          setGameImpl(Gothic::inst().clearGame());
          since = now;
          }
        return;
        }
      g.save("save_slot_15.sav","test czesc 2");
      next();
      break;
    case 6:
      if(t<2000)
        return;
      check(Saga::savePart("save_slot_14.sav")==1 && Saga::savePart("save_slot_15.sav")==2,"both saves are written");
      g.load("save_slot_14.sav");
      next();
      break;
    case 7:
      if(t<(loops>0 ? 700 : 4000))
        return;
      check(pl!=nullptr && g.sagaPart()==1 && pl->level()==27,"load part 1 out of part 2");
      if(pl!=nullptr)
        describe(*pl);
      sagaTestShot("7_wczytana_czesc1");
      g.load("save_slot_15.sav");
      next();
      break;
    case 8:
      if(t<(loops>0 ? 700 : 4000))
        return;
      if(loops>0) { // SAGA_PRZESIADKI: change parts of the game over and over
        --loops;
        Log::i("[test] switches left ",loops);
        g.load("save_slot_14.sav");
        next();
        step = 7;
        break;
        }
      check(pl!=nullptr && g.sagaPart()==2 && pl->level()==refLvl && pl->attribute(ATR_STRENGTH)==refStr && pl->learningPoints()==refLp && pl->experience()==refExp,
            "load part 2 out of part 1");
      check(g.gameSession()->script()->story().stories().flag("zginal_diego")==1 && g.gameSession()->script()->story().stories().flag("oboz")==3,"past survives a save");
      if(pl!=nullptr)
        describe(*pl);
      sagaTestShot("8_wczytana_czesc2");
      g.onStartGame(g.defaultWorld());
      next();
      break;
    case 9:
      if(t<4000)
        return;
      check(pl!=nullptr && g.sagaPart()==1 && pl->level()==0,"new game out of part 2 starts in the colony");
      sagaTestShot("9_nowa_gra");
      next();
      break;
    default:
      Log::i("[test] END");
     
      SystemApi::exit();
      since = now;
      break;
    }
  }
