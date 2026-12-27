// Gothic Saga: automatic test of the story of Garond: FABULA_TEST=1 GothicSaga.exe -window -czesc 2 -sagatest
#include "mainwindow.h"

#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Pixmap>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

#include "game/fabula.h"
#include "game/watki.h"
#include "game/constants.h"
#include "game/gamescript.h"
#include "game/gamesession.h"
#include "physics/dynamicworld.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "world/waypoint.h"
#include "gothic.h"

using namespace Tempest;

static void check(bool ok, std::string_view what) {
  if(ok)
    Log::i("[test] OK   ",std::string(what)); else
    Log::e("[test] FAIL ",std::string(what));
  }

void MainWindow::fabulaTestTick() {
  static int      step  = 0;
  static uint64_t since = Application::tickCount();
  static size_t   view  = 0;
  static int32_t  alive = 0;

  auto&          g   = Gothic::inst();
  const uint64_t now = Application::tickCount();
  static uint64_t lastLog = 0;
  if(now-lastLog>5000) {
    lastLog = now;
    Log::i("[test] pause ",g.isPause()," chapter ",chapter.isActive()," menu ",rootMenu.isActive()," dialog ",dialogs.isActive()," mode ",int(runtimeMode)," ticks ",g.world()!=nullptr ? int(g.world()->tickCount()) : 0);
    }
  auto next = [&]() { ++step; since = now; Log::i("[test] step ",step); };

  if(video.isActive()) {
    video.skip();
    since = now;
    return;
    }
  if(g.checkLoading()!=Gothic::LoadState::Idle || sagaRequest!=SagaRequest::None) {
    since = now;
    return;
    }
  const uint64_t t  = now-since;
  auto*          pl = g.player();
  auto*          w  = g.world();
  if(step>0 && step<99 && (pl==nullptr || w==nullptr))
    return;
  if(step>0 && rootMenu.isActive()) {
    Log::i("[test] menu was open");
    rootMenu.closeAll();
    }
  if(step>0 && pl!=nullptr) {
    pl->handle().attribute[ATR_HITPOINTSMAX] = 100000;
    pl->changeAttribute(ATR_HITPOINTS,pl->attribute(ATR_HITPOINTSMAX));
    if(pl->isDead()) {
      check(false,"hero is alive");
      step = 99;
      }
    }

  // first talk with Xardas starts by itself
  if(step>=40 && step<99 && dialogs.isActive()) {
    static uint64_t skip = 0;
    if(now-skip>150) {
      skip = now;
      for(auto k:{Event::K_ESCAPE,Event::K_Return}) {
        KeyEvent e(k);
        dialogs.keyDownEvent(e);
        dialogs.keyUpEvent(e);
        }
      }
    since = now;
    return;
    }

  // screen of a new chapter pauses the game
  if(step>=10 && chapter.isActive()) {
    KeyEvent e(Event::K_ESCAPE);
    chapter.keyDownEvent(e);
    since = now;
    return;
    }

  auto count  = [&](const char* n) { return int32_t(pl->itemCount(w->script().findSymbolIndex(n))); };
  auto garond = [&]() { return w->findNpcByInstance(w->script().findSymbolIndex("PAL_250_GAROND")); };
  // picks an option by script function, same way as dialog window does
  auto pick   = [&](std::vector<GameScript::DlgChoice>& list, uint32_t fn) {
    for(auto& i:list)
      if(i.scriptFn==fn) {
        auto dlg = i;
        w->script().exec(dlg,*pl,*garond());
        list = w->script().updateDialog(dlg,*pl,*garond());
        return true;
        }
    return false;
    };
  auto talk   = [&]() { return w->script().dialogChoices(pl->handlePtr(),garond()->handlePtr(),{},false); };
  enum : uint32_t { Ore=0x70000001, State, Horde, Sell1, Sell10, Sell100, Sell1000, Crate, AllCrates, Back };

  switch(step) {
    case 0:
      if(t<2500)
        return;
      if(auto* from = std::getenv("FABULA_OD"); from!=nullptr && (std::atoi(from)<40 || std::atoi(from)==70)) {
        g.load("save_slot_14.sav");
        rootMenu.closeAll();
        next();
        step = std::atoi(from);
        return;
        }
      g.onStartGame(g.defaultWorld());
      rootMenu.closeAll();
      next();
      if(auto* from = std::getenv("FABULA_OD"))
        step = std::atoi(from);
      break;
    case 1:
      if(t<2000)
        return;
      check(g.sagaPart()==2,"part 2");
      w->script().findSymbol("KAPITEL")->set_int(2);
      check(w->script().story().hordeSize()==0,"no horde in Khorinis");
      setGameImpl(Gothic::inst().clearGame());
      g.gameSession()->changeWorld("OLDWORLD\\OLDWORLD.ZEN","");
      next();
      break;
    case 2: {
      if(w->name()!="oldworld.zen" || t<2000)
        return;
      auto& f = w->script().story();
      alive   = f.hordeAlive();
      Log::i("[test] horde ",f.hordeSize()," alive ",alive," npc ",w->npcCount()," trade ",w->script().tradeValueMultiplier());
      check(f.hordeSize()==100 && alive==100,"100 orcs behind the palisade");
      check(garond()!=nullptr,"Garond is here");
      // distance to a wooden wall in 16 directions, in meters
      auto wall = [&](const Vec3& at) {
        std::string ret;
        for(int i=0; i<16; ++i) {
          const float a  = float(i)*float(M_PI)/8.f;
          const auto  p  = at+Vec3(0,250,0);
          const auto  rc = w->physic()->ray(p,p+Vec3(std::cos(a),0.f,std::sin(a))*4000.f);
          ret += rc.hasCol && rc.mat==zenkit::MaterialGroup::WOOD ? std::to_string(int((rc.v-p).length()/100.f))+" " : rc.hasCol ? "x " : "- ";
          }
        return ret;
        };
      if(std::getenv("FABULA_PUNKTY")!=nullptr) {
        auto* c = w->findPoint("OC_CENTER_02",false);
        std::set<const WayPoint*> seen;
        std::vector<const WayPoint*> q = {c};
        for(size_t i=0; i<q.size(); ++i) {
          if(!seen.insert(q[i]).second)
            continue;
          std::string to;
          for(auto& l:q[i]->connections()) {
            to += l.point->name+" ";
            q.push_back(l.point);
            }
          const auto p = q[i]->position();
          if((p-c->position()).length()<16000)
            Log::i("[punkt] ",q[i]->name," ",int(p.x)," ",int(p.y)," ",int(p.z)," > ",to);
          }
        for(uint32_t i=0; i<w->npcCount(); ++i)
          if(auto* n = w->npcById(i); n!=nullptr && !n->isDead() && (n->position()-c->position()).length()<16000)
            Log::i("[stwor] ",n->displayName()," ",int(n->guild())," ",int(n->position().x)," ",int(n->position().z));
        }
      for(auto i:{"OC_CENTER_GUARD_01","OC1","OW_GATE_ORCS_01","OW_ORCBARRIER_01","OW_ORCBARRIER_02","OW_ORCBARRIER_03","OW_ORCBARRIER_04","OW_ORCBARRIER_04_01","OW_ORCBARRIER_05","OW_ORCBARRIER_06","OW_ORCBARRIER_07",
                  "OW_ORCBARRIER_08","OW_ORCBARRIER_08_01","OW_ORCBARRIER_09","OW_ORCBARRIER_10","OW_ORCBARRIER_11","OW_ORCBARRIER_12","OW_ORCBARRIER_13","OW_ORCBARRIER_14","OW_ORCBARRIER_15","OW_ORCBARRIER_16",
                  "OW_ORCBARRIER_17","OW_ORCBARRIER_18","OW_ORCBARRIER_19","OW_ORCBARRIER_20"})
        if(auto* p = w->findPoint(i,false)) {
          const auto c = p->position();
          Log::i("[test] point ",i," ",int(c.x)," ",int(c.y)," ",int(c.z)," | ",wall(c));
          }
      if(std::getenv("FABULA_MAPA")!=nullptr) {
        // top view: height, wood is red, water is blue, waypoints are green
        const int   sz = 800;
        const float x0 = 8000, z0 = -28000, st = 50;
        Pixmap      pm(sz,sz,TextureFormat::RGBA8);
        auto*       px = reinterpret_cast<uint8_t*>(pm.data());
        for(int y=0; y<sz; ++y)
          for(int x=0; x<sz; ++x) {
            const Vec3 p(x0+float(x)*st,0,z0+float(y)*st);
            auto  rc = w->physic()->ray(p+Vec3(0,7000,0),p+Vec3(0,-6000,0));
            auto* c  = px+(y*sz+x)*4;
            const auto h = uint8_t(rc.hasCol ? std::clamp((rc.v.y+3000.f)/35.f,20.f,255.f) : 0.f);
            c[0] = rc.mat==zenkit::MaterialGroup::WOOD ? 255 : h;
            c[1] = c[2] = rc.mat==zenkit::MaterialGroup::WOOD ? uint8_t(0) : h;
            c[3] = 255;
            if(rc.hasCol)
              if(auto* wp = w->findWayPoint(rc.v); wp!=nullptr && (wp->position()-rc.v).length()<120.f) {
                c[0] = c[2] = 0;
                c[1] = 255;
                }
            }
        pm.save("mapa.png");
        SystemApi::exit();
        step = 100;
        return;
        }
      int stuck = 0;
      for(uint32_t i=0; i<w->npcCount(); ++i)
        if(auto* n = w->npcById(i); n!=nullptr && n->displayName().find("ordy")!=std::string_view::npos) {
          stuck += n->hasCollision() ? 1 : 0;
          Log::i("[test] orc ",int(n->position().x)," ",int(n->position().y)," ",int(n->position().z)," | ",wall(n->position()));
          }
      check(stuck==0,"orcs are not stuck: "+std::to_string(stuck));
      Vec3 a,b;
      check(f.findGap(a,b),"gap in the palisade");
      Log::i("[test] gap ",int(a.x)," ",int(a.y)," ",int(a.z)," -> ",int(b.x)," ",int(b.y)," ",int(b.z));
      next();
      break;
      }
    case 3: {
      auto& f  = w->script().story();
      auto& pg = *garond();
      check(count("ITMI_NUGGET")==0,"no ore at start");
      auto none = talk();
      check(std::none_of(none.begin(),none.end(),[](auto& c){ return c.scriptFn==Ore; }),"no offer without ore");
      auto ore = [&](int32_t n) {
        const auto id = w->script().findSymbolIndex("ITMI_NUGGET");
        if(auto c = count("ITMI_NUGGET"); c>0)
          pl->delItem(id,uint32_t(c));
        if(n>0)
          pl->addItem(id,size_t(n));
        };
      ore(1500);
      int gold = count("ITMI_GOLD"), exp = pl->experience();

      auto list = talk();
      for(auto& i:list)
        Log::i("[test] option: ",i.title);
      check(pick(list,Ore),"offer of ore");
      for(auto& i:list)
        Log::i("[test] option: ",i.title);
      check(list.size()==7,"menu: 4 x sale, 2 x crates, back: "+std::to_string(list.size()));
      check(pick(list,Sell1)   && count("ITMI_NUGGET")==1499 && count("ITMI_GOLD")==gold+30,  "sell 1");
      check(pick(list,Sell10)  && count("ITMI_NUGGET")==1489 && count("ITMI_GOLD")==gold+330, "sell 10");
      check(pick(list,Sell100) && count("ITMI_NUGGET")==1389 && count("ITMI_GOLD")==gold+3330,"sell 100");
      check(f.crates()==2 && pl->experience()==exp,"sale fills crates, but gives no experience");
      check(pick(list,Crate)   && count("ITMI_NUGGET")==1339 && count("ITMI_GOLD")==gold+3830 && f.crates()==3 && pl->experience()==exp+50,"gift: one crate, less gold, experience");
      // same reward for small and big gifts
      ore(130);
      list = talk();
      check(pick(list,Ore) && pick(list,AllCrates) && count("ITMI_NUGGET")==30 && count("ITMI_GOLD")==gold+4830 && pl->experience()==exp+150 && f.crates()==5,"gift: two crates at once are same as one by one");
      const int str = pg.attribute(ATR_STRENGTH);
      ore(1000);
      list = talk();
      check(pick(list,Ore) && pick(list,Sell1000) && count("ITMI_GOLD")==gold+34830 && f.crates()==25,"sell 1000");
      check(pl->experience()==exp+650,"only the stage gives experience");
      check(garond()->attribute(ATR_STRENGTH)==str && f.forge().swords()==0,"weapons are not ready at once");
      // up to the last nugget
      ore(f.missing()-1);
      gold = count("ITMI_GOLD");
      const int left = count("ITMI_NUGGET");
      list = talk();
      pick(list,Ore);
      for(int i=0; i<100 && count("ITMI_NUGGET")>0; ++i)
        pick(list,Sell1000) || pick(list,Sell100) || pick(list,Sell10) || pick(list,Sell1);
      check(f.crates()==199 && f.missing()==1 && count("ITMI_GOLD")==gold+left*30,"199 crates: no reward yet");
      check(count("ITPO_PERM_HEALTH")==1,"reward");
      ore(2500);
      gold = count("ITMI_GOLD");
      exp  = pl->experience();
      list = talk();
      pick(list,Ore);
      for(auto& i:list)
        Log::i("[test] last nugget: ",i.title);
      check(list.size()==3,"last nugget: one sale, one gift, back: "+std::to_string(list.size()));
      check(pick(list,Sell1) && f.crates()==200 && count("ITMI_NUGGET")==2499 && count("ITMI_GOLD")==gold+5030 && pl->experience()==exp+5000,"200 crates: order is complete, rest of ore stays");
      list = talk();
      check(std::none_of(list.begin(),list.end(),[](auto& c){ return c.scriptFn==Ore; }),"Garond doesn't need more");
      ore(0);
      gold = count("ITMI_GOLD");
      auto& log = w->script().questLog();
      for(size_t i=0; i<log.questCount(); ++i)
        Log::i("[test] quest ",log.quest(i).name," ",int(log.quest(i).status)," entries ",int(log.quest(i).entry.size()));
      auto st = talk();
      check(pick(st,State),"state of crates");
      st = talk();
      check(pick(st,Horde),"report: nobody is killed");
      check(count("ITMI_GOLD")==gold,"no reward for nothing");
      pl->clearAiQueue();
      garond()->clearAiQueue();
      setGameImpl(Gothic::inst().clearGame());
      next();
      break;
      }
    case 4:
      if(t<500)
        return;
      g.save("save_slot_14.sav","fabula");
      next();
      break;
    case 5:
      if(t<1500)
        return;
      g.load("save_slot_14.sav");
      next();
      break;
    case 6: {
      if(t<1500)
        return;
      auto& f = w->script().story();
      Log::i("[test] after load: horde ",f.hordeSize()," alive ",f.hordeAlive());
      check(f.hordeSize()==100 && f.hordeAlive()>=98 && f.crates()==200,"state is restored from save, horde is not doubled");
      auto kill = [&](int n) {
        for(uint32_t i=0; i<w->npcCount() && n>0; ++i)
          if(auto* o = w->npcById(i); o!=nullptr && !o->isDead() && o->displayName().find("ordy")!=std::string_view::npos) {
            o->changeHitpoints(-100000,false);
            --n;
            }
        };
      const int gold = count("ITMI_GOLD");
      kill(50);
      Log::i("[test] alive ",f.hordeAlive());
      auto st = talk();
      check(pick(st,Horde) && count("ITMI_GOLD")==gold+2000,"reward for half of the horde");
      st = talk();
      check(pick(st,Horde) && count("ITMI_GOLD")==gold+2000,"reward is given only once");
      kill(100);
      st = talk();
      check(f.hordeAlive()==0 && pick(st,Horde) && count("ITMI_GOLD")==gold+7000,"reward for whole horde");
      st = talk();
      check(!pick(st,Horde),"quest is over");
      pl->clearAiQueue();
      garond()->clearAiQueue();
      step = 99;
      next();
      break;
      }
    case 7: {
      // horde behind the palisade: way trough the gap, idle time, look around
      auto& f = w->script().story();
      Vec3  a,b;
      f.findGap(a,b);
      auto place = [&](const Vec3& p) {
        pl->setPosition(p);
        pl->updateTransform();
        };
      auto side = [&]() {
        int out = 0;
        for(uint32_t i=0; i<w->npcCount(); ++i)
          if(auto* n = w->npcById(i); n!=nullptr && f.isHorde(*n) && (n->position().x<b.x-200 || n->position().y<-1500))
            ++out;
        return out;
        };
      if(t<1000)
        return;
      switch(view) {
        case 0:
          w->setDayTime(12,0);
          check(side()==0,"whole horde is behind the palisade: "+std::to_string(side()));
          place(a);
          break;
        case 1:
          if(t<2500)
            return;
          sagaTestShot("wyrwa");
          check((pl->position()-b).length()<300,"hero goes trough the gap");
          break;
        case 2:
          if(t<2500)
            return;
          check((pl->position()-b).length()<1500 && pl->position().x>a.x+200,"hero stays inside, until he steps away");
          place(b+Vec3(600,50,300));
          break;
        case 3:
          place(b);
          break;
        case 4:
          if(t<2500)
            return;
          check((pl->position()-a).length()<300,"way back");
          place(w->physic()->ray(Vec3(19500,4000,-8500),Vec3(19500,-3000,-8500)).v+Vec3(0,30,0));
          break;
        case 5: case 6: case 7:
          sagaTestShot("horda_"+std::to_string(view));
          Log::i("[test] alive ",f.hordeAlive()," outside ",side()," hero ",int(pl->position().x)," ",int(pl->position().y)," ",int(pl->position().z));
          break;
        case 8:
          if(t<8000)
            return;
          check(side()==0,"horde stays behind the palisade: "+std::to_string(side()));
          pl->clearAiQueue();
          g.gameSession()->changeWorld("NEWWORLD\\NEWWORLD.ZEN","");
          break;
        case 9:
          if(w->name()!="newworld.zen")
            return;
          g.gameSession()->changeWorld("OLDWORLD\\OLDWORLD.ZEN","");
          break;
        default:
          if(w->name()!="oldworld.zen" || t<3000)
            return;
          Log::i("[test] after return: alive ",f.hordeAlive()," of ",f.hordeSize());
          check(f.hordeSize()==100 && f.hordeAlive()==100 && side()==0,"horde is in place after a trip to Khorinis");
          step = 99;
          return;
        }
      ++view;
      since = now;
      break;
      }
    case 8: {
      // real dialog, with window, voices and options
      auto* gr = garond();
      pl->setPosition(gr->position()+Vec3(150,10,0));
      pl->updateTransform();
      w->setDayTime(12,0);
      w->script().story().setOre(5000,4);
      pl->addItem(w->script().findSymbolIndex("ITMI_NUGGET"),1500);
      {
      auto l = talk();
      w->script().story().stories().setFlag("test_nr",int32_t(std::find_if(l.begin(),l.end(),[](auto& c) { return c.scriptFn==Ore; })-l.begin()));
      pl->clearAiQueue();
      }
      next();
      break;
      }
    case 9:
      if(dialogs.isActive() && dialogs.hasContent() && t>1500) {
        sagaTestShot("dialog_"+std::to_string(view));
        ++view;
        since = now;
        if(view>45 || count("ITMI_NUGGET")<1500) {
          check(count("ITMI_NUGGET")<1500 && w->script().story().crates()>=100,"ore is sold in dialog window, left: "+std::to_string(count("ITMI_NUGGET")));
          check(w->script().messageSound("DIA_FABULA_GAROND_PROG2_10_05",true)->timeLength()>2000,"voice of Garond");
          step = 99;
          return;
          }
        auto key = [&](Event::KeyType k) {
          KeyEvent e(k);
          dialogs.keyDownEvent(e);
          dialogs.keyUpEvent(e);
          };
        if(view%2==0) {
          key(Event::K_Return);
          return;
          }
        key(Event::K_ESCAPE);
        // offer of ore in the main list, then first line of the sale list
        for(int i=0; view%4==1 && i<w->script().story().stories().flag("test_nr"); ++i)
          key(Event::K_Down);
        return;
        }
      if(!dialogs.isActive() && t>2000) {
        pl->setPosition(garond()->position()+Vec3(130,10,0));
        pl->updateTransform();
        garond()->startDialog(*pl);
        Log::i("[test] talk, state ",garond()->displayName()," queue ",!garond()->isAiQueueEmpty()," dist ",int((garond()->position()-pl->position()).length()));
        since = now;
        }
      break;
    case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19: case 20: {
      // branches of the story: FABULA_OD=10 FABULA_DROGA=1,2,3
      static const int road = std::getenv("FABULA_DROGA")!=nullptr ? std::atoi(std::getenv("FABULA_DROGA")) : 1;
      if(t<2000 || w==nullptr)
        return;
      auto& sc = w->script();
      auto& f  = sc.story();
      auto& s  = f.stories();
      auto find = [&](const char* n) { return w->findNpcByInstance(sc.findSymbolIndex(n)); };
      auto var  = [&](const char* n) { return sc.findSymbol(n)->get_int(); };
      auto set  = [&](const char* n, int32_t v) { sc.findSymbol(n)->set_int(v); };
      auto give = [&](const char* n, size_t c) { pl->addItem(sc.findSymbolIndex(n),c); };
      auto have = [&](const char* n, const char* block) {
        auto* p = find(n);
        if(p==nullptr)
          return false;
        auto l = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},false);
        return std::any_of(l.begin(),l.end(),[&](auto& c) { return c.scriptFn==s.choiceId(block); });
        };
      // says the block, then picks one of its choices
      auto say  = [&](const char* n, const char* block, const char* choice = nullptr) {
        auto* p = find(n);
        if(p==nullptr) {
          check(false,std::string(block)+": no "+n);
          return;
          }
        auto l = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},false);
        for(auto* b:{block,choice}) {
          if(b==nullptr)
            continue;
          bool ok = false;
          for(auto& i:l)
            if(i.scriptFn==s.choiceId(b)) {
              auto dlg = i;
              sc.exec(dlg,*pl,*p);
              l  = sc.updateDialog(dlg,*pl,*p);
              ok = true;
              break;
              }
          check(ok,std::string("dialog ")+b);
          }
        pl->clearAiQueue();
        p->clearAiQueue();
        };
      auto kill = [&](std::string_view name) {
        int c = 0;
        for(uint32_t i=0; i<w->npcCount(); ++i)
          if(auto* o = w->npcById(i); o!=nullptr && !o->isDead() && o->displayName().find(name)!=std::string_view::npos) {
            o->changeHitpoints(-100000,false);
            ++c;
            }
        return c;
        };
      auto travel = [&](const char* world) {
        pl->clearAiQueue();
        g.gameSession()->changeWorld(world,"");
        next();
        };
      auto place = [&](const Vec3& p) {
        pl->setPosition(p);
        pl->updateTransform();
        };
      auto gold = [&]() { return count("ITMI_GOLD"); };

      if(step==10) {
        Log::i("[test] road ",road," blocks ",s.size()," pasta ",Fabula::isPastaStory());
        check(s.size()>80 && s.verify()==0,"all names in the file are known");
        kill("ordy");
        auto l = talk();
        pick(l,Horde);
        l = talk();
        pick(l,Horde);
        pl->clearAiQueue();
        garond()->clearAiQueue();
        set("KAPITEL",2);
        check(!have("PAL_250_GAROND","GAROND_CO_TERAZ"),"no decision before letter");
        say("PAL_250_GAROND","GAROND_ZA_WCZESNIE");
        set("KAPITEL",3);
        say("PAL_268_UDAR","UDAR_1");
        say("PAL_250_GAROND","UDAR_GAROND","UDAR_GAROND_PRAWDA");
        const int bolts = count("ITRW_BOLT");
        say("PAL_268_UDAR","UDAR_2");
        check(count("ITRW_BOLT")==bolts+50,"bolts of Udar");
        say("PAL_250_GAROND","GAROND_CO_TERAZ",road==1 ? "GAROND_WRACAJ" : road==2 ? "GAROND_HAGEN" : "GAROND_KOPALNIA");
        check(s.flag("droga")==(road==2 ? 0 : road),"road is chosen");
        check(have("PAL_250_GAROND","GAROND_CO_TERAZ")==(road==2),"decision is final");
        if(find("PC_MAGE_OW")!=nullptr) {
          say("PC_MAGE_OW","MILTEN_RUDA");
          say("PC_MAGE_OW","MILTEN_HORDA");
          }
        if(find("PC_FIGHTER_OW")!=nullptr)
          say("PC_FIGHTER_OW","GORN_ORK");
        auto p = s.progress();
        for(auto& i:p)
          Log::i("[test] people talk about ",i);
        check(!p.empty(),"people talk about progress");
        next();
        return;
        }
      if(step==11) {
        if(road==1) {
          check(garond()!=nullptr,"Garond waits, until hero leaves");
          say("PAL_250_GAROND","GAROND_PAKUJE");
          }
        if(s.flag("gorn_ork")==1) {
          check(kill(sc.messageByName("WATEK_TOPOR"))==1,"orc of Gorn is here");
          }
        next();
        return;
        }
      if(step==12) {
        if(s.flag("gorn_ork")==1)
          say("PC_FIGHTER_OW","GORN_ORK_PADL");
        travel("NEWWORLD\\NEWWORLD.ZEN");
        return;
        }
      if(step==13) {
        if(w->name()!="newworld.zen")
          return;
        auto list = [&](const char* n) {
          if(auto* p = find(n)) {
            auto l = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},false);
            for(auto& i:l)
              Log::i("[test] ",n,": ",i.title);
            return l.size();
            }
          return size_t(0);
          };
        const int32_t money = gold();
        if(road==1) {
          check(garond()!=nullptr,"Garond is in Khorinis");
          if(garond()==nullptr)
            return next();
          Log::i("[test] distance to Hagen ",int((garond()->position()-find("PAL_200_HAGEN")->position()).length()));
          list("PAL_250_GAROND");
          say("PAL_250_GAROND","GAROND_MIASTO_1");
          say("PAL_200_HAGEN","HAGEN_POWROT");
          check(gold()==money+3000 && s.flag("misja")==1,"reward of Hagen");
          }
        if(road==2) {
          say("PAL_200_HAGEN","HAGEN_ZA_WCZESNIE");
          set("KAPITEL",4);
          set("MIS_RESCUEBENNET",1);
          say("PAL_200_HAGEN","HAGEN_BENNET");
          check(!have("PAL_200_HAGEN","HAGEN_RUSZA"),"Hagen waits for the trial");
          set("MIS_RESCUEBENNET",2);
          say("PAL_200_HAGEN","HAGEN_RUSZA");
          }
        if(road==3) {
          say("PAL_200_HAGEN","HAGEN_KOPALNIA");
          check(gold()==money+1500 && s.flag("misja")==1,"reward of Hagen");
          }
        // friends
        auto* wp = w->findPoint("NW_CITY_HAGEN",false);
        if(find("PC_THIEF_NW")==nullptr)
          w->addNpc(sc.findSymbolIndex("PC_THIEF_NW"),wp->position());
        if(find("PC_MAGE_NW")==nullptr)
          w->addNpc(sc.findSymbolIndex("PC_MAGE_NW"),wp->position());
        if(find("PC_FIGHTER_NW_VOR_DJG")==nullptr)
          w->addNpc(sc.findSymbolIndex("PC_FIGHTER_NW_VOR_DJG"),wp->position());
        say("PC_THIEF_NW","DIEGO_SPOTKANIE");
        say("PC_THIEF_NW","DIEGO_CZEKA");
        say("PC_MAGE_NW","MILTEN_SPOTKANIE");
        say("PC_FIGHTER_NW_VOR_DJG","GORN_SPOTKANIE");
        say("PC_PSIONIC","LESTER_SPOTKANIE");
        check(count("ITFO_WINE")>0 && count("ITFO_BOOZE")>0 && count("ITMI_JOINT")>0,"gifts of friends");
        sc.getVm().call_function(sc.findSymbol("DIA_LESTER_HELLO_CONDITION"));
        check(!have("PC_PSIONIC","LESTER_PATELNIA"),"pan: Lester has to say hello first");
        s.setFlag("patelnia",1);
        check(!have("PC_PSIONIC","LESTER_PATELNIA_ODDAJ"),"no pan, no reward");
        give("ITMI_PAN",1);
        say("PC_PSIONIC","LESTER_PATELNIA_ODDAJ");
        check(count("ITMI_PAN")==0,"pan is given");
        s.setFlag("dach",1);
        say("VLK_449_LARES","LARES_RAPORT","LARES_MNIEJ");
        say("VLK_439_VATRAS","VATRAS_KAZANIE","VATRAS_PRZYJACIELE");
        check(!have("VLK_439_VATRAS","VATRAS_PO_PRZYJACIOLACH"),"sermon will be tomorrow");
        if(s.flag("droga")!=0) {
          const auto r = std::to_string(road);
          say("SLD_800_LEE",("LEE_DROGA_"+r).c_str());
          say("VLK_449_LARES",("LARES_DROGA_"+r).c_str());
          say("PC_THIEF_NW",("DIEGO_DROGA_"+r).c_str());
          }
        next();
        return;
        }
      if(step==14) {
        // deed of the tick: all gifts are collected
        check(s.flag("zlot_komplet")==1,"all gifts are collected");
        say("PC_THIEF_NW","DIEGO_FINAL");
        check(s.flag("zlot")==2 && count("ITPO_PERM_DEX")>0,"meeting is over");
        say("PC_MAGE_NW","MILTEN_PO_SPOTKANIU");
        give("ITMI_HAMMER",1);
        travel("OLDWORLD\\OLDWORLD.ZEN");
        return;
        }
      if(step==15) {
        if(w->name()!="oldworld.zen")
          return;
        if(road==1) {
          check(garond()==nullptr,"Garond has left the castle");
          say("PAL_251_ORIC","ORIC_DOWODCA");
          auto* wp = w->findPoint("OC_EBR_HALL_THRONE",false);
          check((find("PAL_251_ORIC")->position()-wp->position()).length()<500,"Oric is on his new place");
          }
        if(road==2) {
          check(find("PAL_200_HAGEN")!=nullptr && find("PAL_206_RITTER")!=nullptr,"Hagen with knights is in the castle");
          auto l = sc.dialogChoices(pl->handlePtr(),find("PAL_200_HAGEN")->handlePtr(),{},false);
          for(auto& i:l)
            Log::i("[test] Hagen: ",i.title);
          say("PAL_200_HAGEN","HAGEN_DOLINA");
          say("PAL_200_HAGEN","HAGEN_WODZ");
          say("PAL_250_GAROND","GAROND_O_HAGENIE");
          }
        if(road==3) {
          const int32_t money = gold();
          check(!have("PAL_250_GAROND","GAROND_UDZIAL"),"share is paid once a day");
          w->script(); g.gameSession()->setTime(gtime(int32_t(w->time().day())+2,12,0));
          say("PAL_250_GAROND","GAROND_UDZIAL");
          check(gold()==money+150 && !have("PAL_250_GAROND","GAROND_UDZIAL"),"share of the mine");
          say("PAL_251_ORIC","ORIC_KOPALNIA");
          }
        // state has to survive save and load
        g.save("save_slot_13.sav","fabula2");
        next();
        return;
        }
      if(step==16) {
        g.load("save_slot_13.sav");
        next();
        return;
        }
      if(step==17) {
        check(s.flag("zlot")==2 && (road==2 ? s.flag("oblezenie") : s.flag("droga"))>0,"stories are restored from save");
        place(w->findPoint("OW_CAVALORN_01",false)->position()+Vec3(0,20,0));
        next();
        return;
        }
      if(step==18) {
        check(s.flag("dach")==2,"roof is repaired");
        if(road==2) {
          check(kill(sc.messageByName("WATEK_WODZ"))==1,"chief of the siege is here");
          s.setFlag("test_orcs",0);
          for(uint32_t i=0; i<w->npcCount(); ++i)
            if(auto* n = w->npcById(i); n!=nullptr && !n->isDead() && n->guild()==GIL_ORC)
              s.setFlag("test_orcs",s.flag("test_orcs")+1);
          }
        next();
        return;
        }
      if(step==19) {
        if(road==2 && s.flag("misja")==0) {
          const int32_t money = gold();
          say("PAL_200_HAGEN","HAGEN_WODZ_PADL");
          check(gold()==money+3000 && s.flag("misja")==1,"reward of Hagen");
          set("KAPITEL",5);
          set("ITWR_SCREADSHALLSOFIRDORATH",1);
          since = now;
          return;
          }
        if(road==2) {
          int32_t orcs = 0;
          for(uint32_t i=0; i<w->npcCount(); ++i)
            if(auto* n = w->npcById(i); n!=nullptr && !n->isDead() && n->guild()==GIL_ORC)
              ++orcs;
          Log::i("[test] orcs in the valley: ",s.flag("test_orcs")," -> ",orcs);
          check(orcs<s.flag("test_orcs")-20,"besiegers are gone");
          check(var("MIS_SCVISITSHIP")==1,"visit on the ship is allowed");
          say("PAL_200_HAGEN","HAGEN_STATEK");
          check(var("MIS_SHIPISFREE")==1,"ship is free");
          }
        travel("NEWWORLD\\NEWWORLD.ZEN");
        return;
        }
      if(step==20) {
        if(w->name()!="newworld.zen")
          return;
        check((find("PAL_200_HAGEN")==nullptr)==(road==2),"place of Hagen");
        if(road==1)
          check(garond()!=nullptr,"Garond is still in Khorinis");
        // characters, whose scripts are using Hagen
        for(auto* n:{"PAL_203_LOTHAR","MIL_311_ANDRE","PAL_201_INGMAR","PAL_202_ALBRECHT","PAL_207_GIRION","MIL_305_TORWACHE","PAL_213_SCHIFFSWACHE"})
          if(auto* p = find(n)) {
            auto a = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},true);
            auto b = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},false);
            Log::i("[test] ",n," important ",a.size()," options ",b.size());
            }
        check(true,"other characters can talk without Hagen");
        if(road!=2) {
          set("KAPITEL",5);
          set("ITWR_SCREADSHALLSOFIRDORATH",1);
          say("PAL_200_HAGEN","HAGEN_STATEK");
          check(var("MIS_SHIPISFREE")==1,"ship is free");
          }
        say("BAU_4300_ADDON_CAVALORN","CAVALORN_DACH_KONIEC");
        g.gameSession()->setTime(gtime(int32_t(w->time().day())+1,12,0));
        say("VLK_439_VATRAS","VATRAS_PO_PRZYJACIOLACH");
        auto& log = sc.questLog();
        for(size_t i=0; i<log.questCount(); ++i)
          Log::i("[test] quest ",log.quest(i).name," ",int(log.quest(i).status)," entries ",int(log.quest(i).entry.size()));
        step = 99;
        since = now;
        return;
        }
      break;
      }
    case 30: {
      // decision in real dialog window
      if(t<2000)
        return;
      auto& s = w->script().story().stories();
      w->script().findSymbol("KAPITEL")->set_int(3);
      for(uint32_t i=0; i<w->npcCount(); ++i)
        if(auto* o = w->npcById(i); o!=nullptr && w->script().story().isHorde(*o))
          o->changeHitpoints(-100000,false);
      for(int i=0; i<2; ++i) {
        auto l = talk();
        pick(l,Horde);
        }
      pl->clearAiQueue();
      garond()->clearAiQueue();
      auto l = talk();
      check(std::any_of(l.begin(),l.end(),[&](auto& c) { return c.scriptFn==s.choiceId("GAROND_CO_TERAZ"); }),"question about the road");
      s.setFlag("test_nr",int32_t(std::find_if(l.begin(),l.end(),[&](auto& c) { return c.scriptFn==s.choiceId("GAROND_CO_TERAZ"); })-l.begin()));
      w->setDayTime(12,0);
      pl->setPosition(garond()->position()+Vec3(150,10,0));
      pl->updateTransform();
      next();
      break;
      }
    case 31:
      if(dialogs.isActive() && dialogs.hasContent() && t>1300) {
        sagaTestShot("okno_"+std::to_string(view));
        since = now;
        if(++view>45 || w->script().story().stories().flag("droga")!=0) {
          Log::i("[test] chosen road ",w->script().story().stories().flag("droga"));
          step = 99;
          return;
          }
        {
        auto& s   = w->script().story().stories();
        auto  key = [&](Event::KeyType k) {
          KeyEvent e(k);
          dialogs.keyDownEvent(e);
          dialogs.keyUpEvent(e);
          };
        if(view%2==1) {
          // even shots are lists or lines, odd ones have the option selected
          key(Event::K_Return);
          return;
          }
        key(Event::K_ESCAPE);
        for(int i=0; s.flag("#GAROND_CO_TERAZ")==0 && i<s.flag("test_nr"); ++i)
          key(Event::K_Down);
        }
        return;
        }
      if(!dialogs.isActive() && t>2000) {
        pl->setPosition(garond()->position()+Vec3(130,10,0));
        pl->updateTransform();
        garond()->startDialog(*pl);
        since = now;
        }
      break;
    case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49: {
      // FABULA_OD=40: hero is in Khorinis, while barrier stands; FABULA_OD=46: same people after the barrier
      if(t<2500 || w==nullptr)
        return;
      auto& sc = w->script();
      auto& f  = sc.story();
      auto& s  = f.stories();
      auto find = [&](const char* n) { return w->findNpcByInstance(sc.findSymbolIndex(n)); };
      auto list = [&](const char* n) {
        std::vector<GameScript::DlgChoice> l;
        if(auto* p = find(n))
          l = sc.dialogChoices(pl->handlePtr(),p->handlePtr(),{},false);
        return l;
        };
      auto have = [&](const char* n, const char* block) {
        auto l = list(n);
        return std::any_of(l.begin(),l.end(),[&](auto& c) { return c.scriptFn==s.choiceId(block); });
        };
      auto say = [&](const char* n, const char* block) {
        auto* p = find(n);
        for(auto& i:list(n))
          if(i.scriptFn==s.choiceId(block)) {
            auto dlg = i;
            sc.exec(dlg,*pl,*p);
            pl->clearAiQueue();
            p->clearAiQueue();
            check(true,std::string("dialog ")+block);
            return;
            }
        check(false,std::string("dialog ")+block+(p==nullptr ? ": nobody" : ""));
        };
      auto give = [&](const char* n, size_t c) { pl->addItem(sc.findSymbolIndex(n),c); };
      auto here = [&]() {
        int c = 0;
        for(auto* n:{"NONE_100_XARDAS","PC_PSIONIC","SLD_800_LEE","VLK_449_LARES","BAU_4300_ADDON_CAVALORN","SLD_801_TORLOF","SLD_805_CORD","SLD_811_WOLF","KDW_1400_ADDON_SATURAS_NW"})
          if(find(n)!=nullptr)
            ++c; else
            Log::i("[test] not here: ",n);
        return c;
        };
      auto small = [&](bool barrier) {
        say("VLK_414_HANNA","HANNA_MIOTLA");
        check(!have("VLK_414_HANNA","HANNA_MIOTLA_ODDAJ"),"no broom, no reward");
        give("ITMI_BROOM",1);
        const int32_t money = count("ITMI_GOLD");
        say("VLK_414_HANNA","HANNA_MIOTLA_ODDAJ");
        check(count("ITMI_BROOM")==0 && count("ITMI_GOLD")==money+30,"broom is given");
        say("VLK_431_KARDIF","KARDIF_WODKA");
        give("ITFO_BOOZE",3);
        say("VLK_431_KARDIF","KARDIF_WODKA_ODDAJ");
        check(have("VLK_437_BRAHIM","BRAHIM_BLASK")==barrier && have("VLK_437_BRAHIM","BRAHIM_TRAKT")!=barrier,"Brahim knows, if barrier stands");
        say("VLK_437_BRAHIM",barrier ? "BRAHIM_BLASK" : "BRAHIM_TRAKT");
        say("BAU_950_LOBART","LOBART_WILK");
        pl->setPosition(w->findPoint("NW_CITY_TO_FARM2_10",false)->position()+Vec3(0,20,0));
        pl->updateTransform();
        };
      auto finish = [&](bool barrier) {
        check(s.flag("blask")==2,"hero has seen the mountains");
        int wolf = 0;
        for(uint32_t i=0; i<w->npcCount(); ++i)
          if(auto* o = w->npcById(i); o!=nullptr && !o->isDead() && o->displayName()==sc.messageByName("WATEK_WILK")) {
            o->changeHitpoints(-100000,false);
            ++wolf;
            }
        check(wolf==1,"wolf of Lobart: "+std::to_string(wolf));
        say("VLK_437_BRAHIM",barrier ? "BRAHIM_BLASK_WROC" : "BRAHIM_TRAKT_WROC");
        };

      if(step==40) {
        check(!f.isBarrier() && here()==9,"new part 2: everyone is here");
        f.setBarrier(true);
        next();
        return;
        }
      if(step==41) {
        check(f.isBarrier() && f.talkChapter()==0 && here()==0,"barrier stands: people of the colony are not here");
        check(find("VLK_439_VATRAS")!=nullptr && find("PAL_200_HAGEN")!=nullptr,"people of Khorinis are here");
        check(s.verify()==0,"all names in the file are known");
        auto p = s.progress();
        auto q = f.progress();
        check(q.size()==1 && q[0]=="P_BARIERA","people talk about the barrier");
        for(auto* n:{"VLK_439_VATRAS","PAL_200_HAGEN","VLK_405_FERNANDO"})
          for(auto& i:list(n))
            Log::i("[test] ",n,": ",i.title);
        int hidden = 0;
        for(auto* n:{"DIA_LORD_HAGEN_MINENTAL","DIA_LORD_HAGEN_PROOF","DIA_FERNANDO_MINENTAL"})
          hidden += f.isHiddenInfo(sc.findSymbolIndex(n)) ? 1 : 0;
        check(hidden==3 && !f.isHiddenInfo(sc.findSymbolIndex("DIA_HANNA_HELLO")),"talks about the valley are hidden");
        small(true);
        next();
        return;
        }
      if(step==42) {
        finish(true);
        next();
        return;
        }
      if(step==43) {
        say("BAU_950_LOBART","LOBART_WILK_PADL");
        g.save("save_slot_12.sav","bariera");
        next();
        return;
        }
      if(step==44) {
        g.load("save_slot_12.sav");
        next();
        return;
        }
      if(step==45) {
        check(f.isBarrier() && here()==0 && s.flag("wilk")==2 && s.flag("blask")==3,"barrier and quests are restored from save");
        step = 99;
        return;
        }
      if(step==46) {
        check(!f.isBarrier() && f.talkChapter()==1 && here()==9,"after the barrier: everyone is here");
        check(!f.isHiddenInfo(sc.findSymbolIndex("DIA_LORD_HAGEN_MINENTAL")),"nothing is hidden");
        auto q = f.progress();
        check(std::find(q.begin(),q.end(),"P_UPADEK")!=q.end(),"people talk about the fall of the barrier");
        small(false);
        next();
        return;
        }
      if(step==47) {
        finish(false);
        next();
        return;
        }
      if(step==48) {
        say("BAU_950_LOBART","LOBART_WILK_PADL");
        g.gameSession()->changeWorld("OLDWORLD\\OLDWORLD.ZEN","");
        next();
        return;
        }
      if(w->name()!="oldworld.zen")
        return;
      check(true,"way to the valley is open");
      check(!have("VLK_4111_GRIMES","GRIMES_PIWO"),"Grimes has to say hello first");
      s.setFlag("grimes",1);
      give("ITFO_BEER",3);
      const int32_t ore = count("ITMI_NUGGET");
      say("VLK_4111_GRIMES","GRIMES_PIWO_ODDAJ");
      check(count("ITMI_NUGGET")==ore+5,"ore of Grimes");
      step = 99;
      break;
      }
    case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57: case 58: case 59: case 60: case 61: case 62: case 63: case 64: case 65: {
      // FABULA_OD=50: smith, patrols and trips
      if(t<2500 || w==nullptr)
        return;
      static int64_t day0 = 0;
      static int32_t prot = 0;
      auto& sc = w->script();
      auto& f  = sc.story();
      auto& k  = f.forge();
      auto find = [&](const char* n) { return w->findNpcByInstance(sc.findSymbolIndex(n)); };
      auto time = [&](int64_t d, int32_t h, int32_t m) { g.gameSession()->setTime(gtime(day0+d,h,m)); };
      auto blade = [&](const char* n) {
        auto* p = find(n);
        return p==nullptr ? -1 : int(p->itemCount(sc.findSymbolIndex("ITMW_1H_SPECIAL_02"))+p->itemCount(sc.findSymbolIndex("ITMW_2H_SPECIAL_02")));
        };
      auto num  = [&]() { return " swords "+std::to_string(k.swords())+" armours "+std::to_string(k.armours())+" trade "+std::to_string(k.traded())+" ore "+std::to_string(k.pool()); };
      auto trip = [&]() {
        int c = 0;
        for(uint32_t i=0; i<w->npcCount(); ++i)
          if(auto* n = w->npcById(i); n!=nullptr && !n->isDead())
            for(auto* m:{"PAL_266_RITTER","PAL_273_RITTER","VLK_4147_WAFFENKNECHT"})
              c += n->instanceSymbol()==sc.findSymbolIndex(m) ? 1 : 0;
        return c;
        };
      auto travel = [&](const char* world) {
        pl->clearAiQueue();
        g.gameSession()->changeWorld(world,"");
        };
      switch(step) {
        case 50:
          sc.findSymbol("KAPITEL")->set_int(2);
          travel("OLDWORLD\\OLDWORLD.ZEN");
          break;
        case 51:
          if(w->name()!="oldworld.zen")
            return;
          check(k.verify()==0,"all names of the castle are known");
          day0 = w->time().day()+1;
          time(0,8,0);
          f.setOre(1000,1);
          break;
        case 52:
          check(k.swords()==0 && (k.pool()==75 || k.pool()==100),"20 crates: 2 of them for the smith, first sword is started:"+num());
          time(0,9,3);
          break;
        case 53: {
          check(k.swords()==1,"one sword after one hour:"+num());
          auto* p = find("PAL_262_WACHE");
          auto* a = p->currentMeleeWeapon();
          check(blade("PAL_262_WACHE")==1 && a!=nullptr && a->clsId()==sc.findSymbolIndex("ITMW_1H_SPECIAL_02"),"guard of the gate has a new sword in use");
          time(0,19,50);
          break;
          }
        case 54:
          check(k.swords()==4 && k.pool()==0,"no ore, no work:"+num());
          time(0,20,5);
          f.setOre(2000,1);
          break;
        case 55:
          time(1,7,30);
          break;
        case 56:
          check(k.swords()==4,"smith sleeps at night:"+num());
          f.setOre(10000,1);
          time(10,12,0);
          break;
        case 57: {
          check(k.swords()==21 && k.traded()==1 && k.armours()>0 && k.pool()>=0,"many days at once: everybody has a sword, trader has only one:"+num());
          check(blade("PAL_260_TANDOR")==1 && find("PAL_260_TANDOR")->currentMeleeWeapon()->clsId()!=sc.findSymbolIndex("ITMW_1H_SPECIAL_02"),"sword of trader is for sale");
          check(21*25+k.traded()*25+k.armours()*50+k.pool()==1000,"nothing is made from nothing");
          int bad = 0;
          for(auto* n:{"PAL_255_RITTER","PAL_256_RITTER","PAL_257_RITTER","PAL_258_KEROLOTH","PAL_268_UDAR","PAL_272_RITTER"})
            if(auto* a = find(n)->currentMeleeWeapon(); blade(n)!=1 || a==nullptr || (a->clsId()!=sc.findSymbolIndex("ITMW_1H_SPECIAL_02") && a->clsId()!=sc.findSymbolIndex("ITMW_2H_SPECIAL_02")))
              ++bad;
          check(bad==0,"new swords are in use, also by those who are training: "+std::to_string(bad));
          prot = find("PAL_262_WACHE")->protection(PROT_EDGE);
          Log::i("[test] about guard: ",k.about(*find("PAL_262_WACHE")));
          Log::i("[test] about smith: ",k.about(*find("VLK_4106_DOBAR")));
          sagaTestShot("miecze");
          g.save("save_slot_11.sav","kuznia");
          break;
          }
        case 58:
          g.load("save_slot_11.sav");
          break;
        case 59: {
          check(k.swords()==21 && k.traded()==1,"smith is restored from save:"+num());
          check(blade("PAL_262_WACHE")==1 && find("PAL_262_WACHE")->protection(PROT_EDGE)==prot,"equipment is not doubled");
          check(blade("PAL_260_TANDOR")==1 && find("PAL_260_TANDOR")->currentMeleeWeapon()->clsId()!=sc.findSymbolIndex("ITMW_1H_SPECIAL_02"),"limit of trader after load");
          find("PAL_263_WACHE")->changeHitpoints(-100000,false);
          time(14,12,0);
          break;
          }
        case 60:
          check(blade("PAL_263_WACHE")==0,"no loot from the dead guard");
          check(k.traded()==2 && blade("PAL_260_TANDOR")==2,"second sword of trader after some days:"+num());
          find("PAL_260_TANDOR")->delItem(sc.findSymbolIndex("ITMW_1H_SPECIAL_02"),2);
          find("VLK_4106_DOBAR")->changeHitpoints(-100000,false);
          prot = k.pool();
          f.setOre(20000,2);
          time(20,12,0);
          break;
        case 61: {
          check(k.traded()==2 && k.pool()==prot+1000,"dead smith doesn't work:"+num());
          check(!k.isClean(),"no patrols, while orcs are here");
          for(uint32_t i=0; i<w->npcCount(); ++i)
            if(auto* o = w->npcById(i); o!=nullptr && f.isHorde(*o))
              o->changeHitpoints(-100000,false);
          for(int i=0; i<2; ++i) {
            auto l = talk();
            pick(l,Horde);
            }
          pl->clearAiQueue();
          garond()->clearAiQueue();
          break;
          }
        case 62: {
          if(t<6000)
            return;
          check(!k.isClean() && k.besiegers()>10,"horde is dead, but siege is not over: "+std::to_string(k.besiegers()));
          for(uint32_t i=0; i<w->npcCount(); ++i)
            if(auto* o = w->npcById(i); o!=nullptr && !o->isDead() && o->guild()==GIL_ORC)
              o->changeHitpoints(-100000,false);
          break;
          }
        case 63: {
          static int  walk = 0;
          static Vec3 was;
          if(walk==1) {
            // hero goes next to the patrol; a jump between two samples would be a teleport
            static int   sec = 0;
            static float maxStep = 0, path = 0;
            static Vec3  last;
            auto* p = find("PAL_256_RITTER");
            if(t<30000) {
              if(t>uint64_t(sec)*1000) {
                const float d = (p->position()-last).length();
                if(sec>0) {
                  maxStep = std::max(maxStep,d);
                  path   += d;
                  }
                last = p->position();
                if(sec%7==6)
                  sagaTestShot("patrol_"+std::to_string(sec/7));
                ++sec;
                if((pl->position()-last).length()>700.f || sec==1) {
                  pl->setPosition(last+Vec3(300,40,0));
                  sc.fixNpcPosition(*pl,0,0);
                  pl->updateTransform();
                  }
                pl->setDirection(last-pl->position());
                }
              return;
              }
            check(path>800.f && maxStep<900.f,"patrol walks, while hero is looking: way "+std::to_string(int(path))+" longest step in a second "+std::to_string(int(maxStep)));
            check(!pl->isDead(),"hero is alive");
            ++walk;
            time(21,9,0);
            break;
            }
          if(t<6000)
            return;
          check(k.isClean() && !k.isAway() && trip()==3,"valley is free, people are still in the castle");
          auto near = [&](const Npc& p) {
            float d = 100000.f;
            for(auto* i:{"OC1","OC4","OC6","OC8","OC9","OC10","OC11","OC12","OC13","OC14","OC3","OC5","OW_PATH_3_01","OW_PATH_268","OW_PATH_OC_NC2"})
              d = std::min(d,(p.position()-w->findPoint(i,false)->position()).length());
            return d;
            };
          for(auto* n:{"PAL_256_RITTER","VLK_4141_WAFFENKNECHT","VLK_4146_WAFFENKNECHT","PAL_274_RITTER","VLK_4140_WAFFENKNECHT","VLK_4145_WAFFENKNECHT"}) {
            auto* p = find(n);
            check(p!=nullptr && !p->isDead() && near(*p)<600.f,std::string("patrol: ")+n+" "+std::to_string(p!=nullptr ? int(near(*p)) : -1));
            }
          auto q = f.progress();
          check(std::find(q.begin(),q.end(),"P_PATROL")!=q.end() && std::find(q.begin(),q.end(),"P_KUZNIA")!=q.end(),"people talk about patrols and swords");
          was = find("PAL_256_RITTER")->position();
          pl->setPosition(was+Vec3(300,40,0));
          pl->updateTransform();
          time(20,14,2);
          ++walk;
          since = now;
          return;
          }
        case 64:
          check(k.isAway() && trip()==0,"group has left the castle: "+std::to_string(trip()));
          travel("NEWWORLD\\NEWWORLD.ZEN");
          break;
        case 65:
          if(w->name()!="newworld.zen")
            return;
          check(trip()==3 && blade("PAL_266_RITTER")==1,"group is in Khorinis with new swords: "+std::to_string(trip()));
          if(auto* p = find("PAL_266_RITTER"))
            Log::i("[test] distance to Hagen ",int((p->position()-find("PAL_200_HAGEN")->position()).length())," | ",k.about(*p));
          time(24,9,0);
          break;
        default:
          break;
        }
      next();
      break;
      }
    case 66: {
      static bool back = false;
      if(t<2500 || w==nullptr)
        return;
      auto& sc = w->script();
      int   c  = 0;
      for(uint32_t i=0; i<w->npcCount(); ++i)
        if(auto* n = w->npcById(i); n!=nullptr && !n->isDead())
          for(auto* m:{"PAL_266_RITTER","PAL_273_RITTER","VLK_4147_WAFFENKNECHT"})
            c += n->instanceSymbol()==sc.findSymbolIndex(m) ? 1 : 0;
      if(!back) {
        check(c==0,"group has left Khorinis: "+std::to_string(c));
        back = true;
        g.gameSession()->changeWorld("OLDWORLD\\OLDWORLD.ZEN","");
        since = now;
        return;
        }
      if(w->name()!="oldworld.zen")
        return;
      auto* p = w->findNpcByInstance(sc.findSymbolIndex("PAL_266_RITTER"));
      check(c==3 && p!=nullptr && p->itemCount(sc.findSymbolIndex("ITMW_1H_SPECIAL_02"))+p->itemCount(sc.findSymbolIndex("ITMW_2H_SPECIAL_02"))==1,"group is back in the castle, one of each: "+std::to_string(c));
      step = 99;
      break;
      }
    case 70: {
      // save of previous version, 200 crates by 10 nuggets
      if(t<2500 || w==nullptr)
        return;
      auto& f = w->script().story();
      auto& k = f.forge();
      static int view2 = 0;
      if(view2++==0) {
        check(f.crates()==200 && f.missing()==0,"old save: 200 crates are still 200, now of 50 nuggets");
        g.gameSession()->setTime(gtime(int64_t(w->time().day())+10,12,0));
        since = now;
        return;
        }
      check(k.swords()>0 && k.armours()==0,"old save: smith makes swords, armours were made already: "+std::to_string(k.swords()));
      auto l = talk();
      check(std::none_of(l.begin(),l.end(),[](auto& c){ return c.scriptFn==Ore; }),"old save: order is complete, no second reward");
      step = 99;
      break;
      }
    default:
      Log::i("[test] END");
      SystemApi::exit();
      since = now;
      break;
    }
  }
