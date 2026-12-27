#include "mainwindow.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <algorithm>
#include <string>
#include <vector>

#include "game/gamesession.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "gothic.h"

using namespace Tempest;

// Gothic Saga: automatic run of conversations and actions: SAGA_AI=1 GothicSaga.exe -window -sagatest
void MainWindow::aiTestTick() {
  static int      stage = 0;
  static uint64_t since = Application::tickCount();
  static Vec3     startPos;
  static int      base  = 0;

  auto&          g   = Gothic::inst();
  const uint64_t now = Application::tickCount();
  const uint64_t t   = now-since;
  auto*          pl  = g.player();
  auto*          w   = g.world();

  auto next  = [&]() { ++stage; since = now; };
  auto check = [](bool ok, std::string_view what) { Log::i("[test] ",ok ? "OK   " : "BLAD ",std::string(what)); };
  auto find  = [&](const char* inst) -> Npc* {
    auto id = w->script().findSymbolIndex(inst);
    return id!=size_t(-1) ? w->findNpcByInstance(id) : nullptr;
    };
  auto place = [&](Npc& n, const Vec3& at) {
    n.setPosition(at);
    n.updateTransform();
    };
  auto dist  = [&](Npc& n) { return int(std::sqrt(n.qDistTo(*pl))/100); };

  if(stage>0 && rootMenu.isActive())
    rootMenu.closeAll();
  static uint64_t lastSkip = 0;
  if(video.isActive()) {
    since = now;
    if(now-lastSkip>500) {
      lastSkip = now;
      KeyEvent e(Event::K_ESCAPE);
      video.keyDownEvent(e);
      }
    return;
    }

  if(stage>0 && (pl==nullptr || w==nullptr))
    return;
  Npc* diego = stage>0 ? find("PC_THIEF") : nullptr;
  if(stage>1 && diego==nullptr)
    return;

  // regular dialogs: skip lines and pick the last choice
  static uint64_t lastDlg = 0, lastKey = 0;
  if(stage>1 && dialogs.isActive()) {
    lastDlg = now;
    since   = std::max(since,now-1000);
    if(now-lastKey>250) {
      lastKey = now;
      for(auto k:{Event::K_ESCAPE,Event::K_Up,Event::K_Return}) {
        KeyEvent e(k);
        dialogs.keyDownEvent(e);
        dialogs.keyUpEvent(e);
        }
      }
    return;
    }

  static uint64_t lastLog = 0;
  if(stage>3 && now-lastLog>3000) {
    lastLog = now;
    auto p  = diego->position();
    auto fn = w->script().findSymbolIndex("ZS_FOLLOWPC");
    auto gd = w->script().findSymbolIndex("ZS_GUIDEPC");
    Log::i("[test]   stage ",stage," dist ",dist(*diego)," follow ",diego->isInState(fn)," lead ",diego->isInState(gd)," order ",aiTalk.hasMode(*diego),
           " bs ",int(diego->bodyStateMasked())," queue ",!diego->isAiQueueEmpty()," pos ",int(p.x)," ",int(p.y)," ",int(p.z));
    }

  switch(stage) {
    case 0:
      if(t<4000 || g.checkLoading()!=Gothic::LoadState::Idle)
        return;
      {
      KeyEvent e(Event::K_ESCAPE);
      video.keyDownEvent(e);
      }
      rootMenu.closeAll();
      g.onStartGame(g.defaultWorld());
      next();
      break;
    case 1:
      if(t<6000 || g.checkLoading()!=Gothic::LoadState::Idle || diego==nullptr)
        return;
      for(auto p:{"OCR_MAINGATE_OUTSIDE","OCR_NORTHGATE_RAMP_BELOW","OCR_ARENABATTLE_OUTSIDE","OCR_MARKETPLACE_HANGAROUND","OCC_GATE_LEFT_GUARD","OW_PATH_1_16_B","OW_CAVALORN_01","NC_PATH_JARVIS","NC_DAM","NC_TAVERN_BAR","PSI_PATH_9_12","PSI_TEMPLE_NOVIZE_PR","OW_OM_ENTRANCE02_WHEEL_USE","FMC_ENTRANCE","OW_PATH_3_STONES","OW_PATH_018","DT_E3_07","OW_PATH_198_ORCGRAVEYARD8","OW_WOODRUIN_WOLF_SPAWN",})
        if(w->findPoint(p,false)==nullptr)
          Log::i("[test] BLAD no point ",p); else
          Log::i("[test] point ",p);
      if(std::getenv("SAGA_TALIE")!=nullptr) {
        // several versions of one line: all of them are used, never the same twice in a row
        auto& gs = *g.gameSession();
        for(auto id:{"SVM_1_SMALLTALK01","SVM_9_SMALLTALK24","INFO_BAU_2_WICHTIGEPERSONEN_02_01","DIA_Gomez_Hello_11_01"}) {
          std::vector<std::string> said;
          bool twice = false, stable = true;
          for(int i=0;i<200;++i) {
            auto v = gs.messageVariant(id);
            stable &= v==gs.messageVariant(id) && !gs.messageByName(v).empty();
            twice  |= !said.empty() && said.back()==v;
            said.push_back(v);
            gs.messageSpoken(id);
            }
          std::sort(said.begin(),said.end());
          const auto cnt = std::unique(said.begin(),said.end())-said.begin();
          check(!twice && stable && cnt>1,std::string("versions of ")+id+": "+std::to_string(cnt));
          }
        place(*pl,w->findPoint("OCR_MARKETPLACE_HANGAROUND")->position());
        stage = 30;
        since = now;
        return;
        }
      if(std::getenv("SAGA_AKCJE")!=nullptr) {
        place(*pl,w->findPoint("OCR_MARKETPLACE_HANGAROUND")->position());
        stage = 60;
        since = now;
        return;
        }
      if(std::getenv("SAGA_KOMENTARZE")!=nullptr) {
        place(*pl,w->findPoint("OCR_MARKETPLACE_HANGAROUND")->position());
        stage = 40;
        since = now;
        return;
        }
      startPos = diego->position();
      place(*pl,startPos+Vec3(250,20,0));
      next();
      break;
    case 2:
      // Diego starts story dialog by himself
      if(t<8000 || now-lastDlg<3000)
        return;
      place(*pl,diego->position()+Vec3(200,20,0));
      aiTalk.ask(*diego,"Hej, kim jeste\x9C?");
      next();
      break;
    case 3:
      if(!aiTalk.hasAnswer() && t<90000)
        return;
      if(aiTalk.isActive() && t<90000) {
        static bool shot = false;
        if(!shot) {
          sagaTestShot("ai_1_rozmowa");
          shot = true;
          }
        return;
        }
      check(aiTalk.hasAnswer(),"answer of Diego");
      if(std::getenv("SAGA_NAPISY")!=nullptr) {
        static int q = 0;
        static const char* txt[] = {"Opowiedz mi co\x9C o Gomezie.","Opowiedz mi co\x9C o Starym Obozie.","Jak si\xEA tu znalaz\xB3""e\x9C?","Chod\x9F za mn\xB9 do lasu."};
        if(q<4) {
          aiTalk.ask(*diego,txt[q++]);
          since = now;
          return;
          }
        check(aiTalk.hasMode(*diego),"Diego follows after a request");
        aiTalk.keyDown(KeyEvent(Event::K_T,uint32_t('t')),diego,true);
        for(auto c:std::u32string(U"Za\u017C\u00F3\u0142\u0107 g\u0119\u015Bl\u0105 ja\u017A\u0144"))
          aiTalk.keyDown(KeyEvent(Event::K_NoKey,uint32_t(c)),diego,true);
        stage = 20;
        since = now;
        return;
        }
      if(std::getenv("SAGA_WALKA")!=nullptr) {
        stage = 8;
        since = now;
        return;
        }
      check(aiTalk.execute(*diego,"FOLLOW","",""),"follow: accepted");
      startPos = pl->position();
      {
      auto* p = w->findWayPoint(pl->position()+Vec3(3000,0,0));
      if(p!=nullptr)
        place(*pl,p->position());
      }
      Log::i("[test] distance before follow ",dist(*diego)," m");
      base = dist(*diego);
      next();
      break;
    case 4:
      if(t<25000)
        return;
      Log::i("[test] distance after follow ",dist(*diego)," m");
      check(dist(*diego)<9,"follow: Diego is near");
      sagaTestShot("ai_2_podaza");
      g.save("save_slot_14.sav","test ai");
      next();
      break;
    case 5:
      if(t<4000)
        return;
      aiTalk.execute(*diego,"STOP","","");
      check(!aiTalk.hasMode(*diego),"stop");
      g.load("save_slot_14.sav");
      next();
      break;
    case 6:
      if(t<6000)
        return;
      check(aiTalk.hasMode(*diego),"follow order is restored from save");
      check(aiTalk.execute(*diego,"LEAD","Gomez","Gomez"),"lead: accepted");
      startPos = diego->position();
      base     = 0;
      next();
      break;
    case 7: {
      const int moved = int(std::sqrt(diego->qDistTo(startPos))/100);
      if(moved>base)
        base = moved;
      if(dist(*diego)>4)
        place(*pl,diego->position()+Vec3(150,30,0));
      if(t<25000)
        return;
      check(base>15,"lead: Diego has moved away with hero");
      sagaTestShot("ai_3_prowadzi");
      aiTalk.execute(*diego,"STOP","","");
      next();
      break;
      }
    case 8: {
      if(t<1500)
        return;
      auto id = w->script().findSymbolIndex("YWOLF");
      if(id==size_t(-1))
        id = w->script().findSymbolIndex("WOLF");
      auto* wolf = w->addNpc(id,pl->position()+Vec3(300,30,200));
      check(wolf!=nullptr,"wolf is here");
      if(wolf!=nullptr)
        wolf->setTarget(pl);
      check(aiTalk.execute(*diego,"HELP","",""),"help: accepted");
      check(diego->target()==wolf,"help: target is a wolf");
      next();
      break;
      }
    case 9: {
      auto* wolf = diego->target();
      static bool hit = false;
      if(wolf!=nullptr && !wolf->isPlayer() && wolf->attribute(ATR_HITPOINTS)<wolf->attribute(ATR_HITPOINTSMAX))
        hit = true;
      if(wolf!=nullptr && now-lastLog<100)
        Log::i("[test]   target ",std::string(wolf->displayName())," hp ",wolf->attribute(ATR_HITPOINTS)," dist ",int(std::sqrt(wolf->qDistTo(*diego)))," weapon ",int(diego->weaponState()),
               " attack ",diego->isInState(w->script().findSymbolIndex("ZS_ATTACK"))," wolf target ",wolf->target()==pl ? "hero" : wolf->target()==diego ? "diego" : "-"," wolf dead ",wolf->isDead());
      if(t<20000 && !hit)
        return;
      check(hit,"help: wolf is damaged");
      sagaTestShot("ai_4_walka");
      auto* mud = find("VLK_574_MUD");
      check(mud!=nullptr,"Mud exists");
      if(mud!=nullptr) {
        place(*pl,mud->position()+Vec3(200,20,0));
        check(aiTalk.execute(*mud,"ATTACK","",""),"attack: accepted");
        }
      next();
      break;
      }
    case 10: {
      auto* mud = find("VLK_574_MUD");
      static uint64_t mudLog = 0;
      if(mud!=nullptr && now-mudLog>700) {
        mudLog = now;
        Log::i("[test]   mud dist ",dist(*mud)," target hero ",mud->target()==pl," attack ",mud->isInState(w->script().findSymbolIndex("ZS_ATTACK"))," weapon ",int(mud->weaponState())," bs ",int(mud->bodyStateMasked()),
               " queue ",!mud->isAiQueueEmpty()," hero hp ",pl->attribute(ATR_HITPOINTS)," mobsi ",mud->interactive()!=nullptr);
        }
      if(t<9000 && pl->attribute(ATR_HITPOINTS)==pl->attribute(ATR_HITPOINTSMAX))
        return;
      check(mud!=nullptr && pl->attribute(ATR_HITPOINTS)<pl->attribute(ATR_HITPOINTSMAX),"attack: Mud attacks hero");
      sagaTestShot("ai_5_atak");
      next();
      break;
      }
    case 40: {
      // remarks of people: real fight, weapon in hand, then small talk
      static int  step = 0, said = 0;
      static bool shot = false;
      static uint64_t prev = 0;
      if(prev!=0 && now-prev>400)
        Log::i("[test] slow frame ",now-prev," ms");
      prev = now;
      if(pl->attribute(ATR_HITPOINTSMAX)<9000)
        pl->changeAttribute(ATR_HITPOINTSMAX,9000); // guards do not like this test
      pl->changeAttribute(ATR_HITPOINTS,pl->attribute(ATR_HITPOINTSMAX)-pl->attribute(ATR_HITPOINTS));
      if(aiTalk.barkCount()>said && !shot) {
        shot = true;
        sagaTestShot("ai_6_komentarz");
        }
      if(t<20000+uint64_t(step)*24000)
        return;
      check(step==0 || aiTalk.barkCount()>said,"remark after step "+std::to_string(step)+", all: "+std::to_string(aiTalk.barkCount())+", people: "+aiTalk.listeners(2000));
      said = aiTalk.barkCount();
      if(step==0) {
        Npc* victim = nullptr;
        for(uint32_t i=0; i<w->npcCount(); ++i) {
          auto* n = w->npcById(i);
          if(n->isPlayer() || !n->isHuman() || n->isDown() || n->isImmortal())
            continue;
          if(victim==nullptr || n->qDistTo(*pl)<victim->qDistTo(*pl))
            victim = n;
          }
        place(*pl,victim->position()+Vec3(150,20,0));
        victim->changeAttribute(ATR_HITPOINTS,1-victim->attribute(ATR_HITPOINTS));
        pl->changeAttribute(ATR_STRENGTH,100);
        for(int i=0; i<20 && !victim->isDown(); ++i)
          victim->takeDamage(*pl,nullptr);
        Log::i("[test] fight took ",Application::tickCount()-now," ms, people: ",aiTalk.listeners(2000));
        Log::i("[test] victim ",std::string(victim->displayName())," down ",victim->isDown());
        }
      if(step==1)
        aiTalk.deed("SKRZYNIA","",true);
      if(step==2)
        aiTalk.deed("MIJA","",true);
      if(++step==4) {
        stage = 50;
        since = now;
        }
      break;
      }
    case 60: {
      // deals and tasks without companion: SAGA_AKCJE=1
      static int      step = 0;
      static uint64_t at   = 0;
      static Vec3     pos;
      Npc* a = find("VLK_538_HUNO");
      Npc* b = find("VLK_581_SNAF");
      Npc* c = find("STT_311_FISK");
      if(a==nullptr || b==nullptr || c==nullptr) {
        check(false,"people of the test are missing");
        stage = 100;
        return;
        }
      Npc*           d    = b->isDown() ? a : b;
      const uint64_t in   = now-at;
      auto           go   = [&]() { ++step; at = now; };
      const auto     gold = pl->inventory().goldCount();
      const auto     beer = w->script().findSymbolIndex("ItFoBeer"), meat = w->script().findSymbolIndex("ItFoMutton");
      if(step==0) {
        if(t<5000)
          return;
        const auto p = pl->position();
        place(*a,p+Vec3(250,20,0));
        place(*b,p+Vec3(-900,20,0));
        place(*c,p+Vec3(0,20,300));
        pl->addItem(w->script().goldId()->index(),200);
        pl->addItem(meat,5);
        a->addItem(beer,3);
        go();
        }
      else if(step==1 && in>1500) {
        auto name = [](Npc& n, size_t id) {
          for(auto i=n.inventory().iterator(Inventory::T_Inventory); i.isValid(); ++i)
            if(i->clsId()==id)
              return std::string(i->displayName());
          return std::string();
          };
        const auto b0 = pl->inventory().itemCount(beer), m0 = pl->inventory().itemCount(meat);
        const bool ok = aiTalk.execute(*a,"SWAP",name(*a,beer)+"*2",name(*pl,meat)+"*3;"+std::string(w->script().currencyName())+"*7");
        check(ok && pl->inventory().itemCount(beer)==b0+2 && pl->inventory().itemCount(meat)==m0-3 && pl->inventory().goldCount()==gold-7,"swap");
        check(!aiTalk.execute(*a,"SWAP",name(*a,beer)+"*900",name(*pl,meat)+"*1") && pl->inventory().itemCount(meat)==m0-3,"swap without goods gives nothing");
        check(aiTalk.execute(*a,"PAY","50","") && pl->inventory().goldCount()==gold-57,"pay");
        check(!aiTalk.execute(*a,"PAY","99999",""),"pay without money");
        pl->changeAttribute(ATR_HITPOINTS,-5);
        check(aiTalk.execute(*c,"HEAL","","") && pl->attribute(ATR_HITPOINTS)==pl->attribute(ATR_HITPOINTSMAX),"heal");
        check(aiTalk.execute(*a,"TRADE","","") && inventory.isOpen()==InventoryMenu::State::Trade,"trade window");
        check(aiTalk.execute(*c,"WAIT","","") && aiTalk.hasMode(*c),"wait");
        go();
        }
      else if(step==2 && in>3000) {
        pos = c->position();
        sagaTestShot("akcje_handel");
        go();
        }
      else if(step==3 && in>4000) {
        inventory.close();
        check((c->position()-pos).length()<200 && aiTalk.hasMode(*c),"waits in place");
        check(aiTalk.execute(*a,"BEAT",b->displayName(),"PLOTKA"),"beat starts, dist "+std::to_string(int(std::sqrt(a->qDistTo(*b)))));
        go();
        }
      else if(step==4 && (b->isDown() || a->isDown() || in>40000)) {
        sagaTestShot("akcje_bojka");
        check(b->isDown() || a->isDown(),"fight after "+std::to_string(in)+" ms: a down "+std::to_string(a->isDown())+", b down "+std::to_string(b->isDown())+", dead "+std::to_string(b->isDead()||a->isDead()));
        go();
        }
      else if(step==5 && in>2500) {
        check(!aiTalk.hasMode(*a),"task is over");
        place(*d,pl->position()+Vec3(1500,50,0));
        check(aiTalk.execute(*c,"CARRY",d->displayName(),"czekaj na arenie"),"carry");
        go();
        }
      else if(step==6 && (!aiTalk.hasMode(*c) || in>25000)) {
        check(!aiTalk.hasMode(*c),"message is delivered after "+std::to_string(in)+" ms");
        check(aiTalk.execute(*c,"FETCH",d->displayName(),""),"fetch "+std::string(d->displayName())+" from "+std::to_string(dist(*d))+" m");
        go();
        }
      else if(step==7 && in>20000) {
        check(dist(*d)<8 && aiTalk.hasMode(*d),"fetched, dist "+std::to_string(dist(*d))+" m");
        stage = 100;
        since = now;
        }
      break;
      }
    case 30:
      if(t>75000)
        ++stage;
      break;
    case 20:
      if(t>9000)
        ++stage;
      break;
    default:
      Log::i("[test] END");
      SystemApi::exit();
      since = now;
      break;
    }
  }
