#include "menuroot.h"

#include <Tempest/Log>

#include "ui/gamemenu.h"
#include "gothic.h"
#include "commandline.h"
#include "resources.h"
#include "world/objects/npc.h"

using namespace Tempest;

MenuRoot::MenuRoot(KeyCodec& keyCodec)
  :keyCodec(keyCodec) {
  setCursorShape(CursorShape::Hidden);

  Gothic::inst().onSettingsChanged.bind(this,&MenuRoot::initSettings);
  initSettings();
  }

MenuRoot::~MenuRoot() {
  Gothic::inst().onSettingsChanged.ubind(this,&MenuRoot::initSettings);
  }

void MenuRoot::initSettings() {
  const auto lang = Gothic::inst().settingsGetI("GAME", "language");
  if(lang==vmLang && vm!=nullptr)
    return;

  // clear pointer to vm-objects
  for(auto& i:menuStack)
    i->resetVm(nullptr);
  if(current!=nullptr)
    current->resetVm(nullptr);

  vmLang = lang;
  vm     = Gothic::inst().createPhoenixVm("MENU.DAT", ScriptLang(vmLang));
  vm->register_external("apply_options_video",[](){
    Log::d("TODO: apply_options_video");
    });

  for(auto& i:menuStack)
    i->resetVm(vm.get());
  if(current!=nullptr)
    current->resetVm(vm.get());

  update();
  }

void MenuRoot::reloadVm() {
  removeAllWidgets();
  current = nullptr;
  menuStack.clear();
  vm.reset();
  initSettings();
  }

void MenuRoot::setMainMenu() {
  setMenu(Gothic::inst().menuMain());
  showVersion(true);
  }

void MenuRoot::setMenu(std::string_view menuEv, KeyCodec::Action key) {
  if(vm->find_symbol_by_name(menuEv) == nullptr){
    Log::e("invalid menu-id: ",menuEv);
    return;
    }
  setMenu(new GameMenu(*this,keyCodec,*vm,menuEv,key));
  isStatus = menuEv=="MENU_STATUS";
  cheatText.clear();
  }

void MenuRoot::setMenu(GameMenu *w) {
  removeAllWidgets();
  if(w)
    addWidget(w);
  current=w;
  }

void MenuRoot::pushMenu(GameMenu *w) {
  if(widgetsCount()>0) {
    takeWidget(current);
    menuStack.emplace_back(current);
    }
  if(w) {
    addWidget(w);
    w->onTick();
    }
  current = w;
  }

void MenuRoot::popMenu() {
  if(menuStack.size()==0) {
    if(Gothic::inst().isInGame() || Gothic::inst().checkLoading()!=Gothic::LoadState::Idle) {
      current=nullptr;
      removeAllWidgets();
      owner()->setFocus(true);
      }
    return;
    }
  GameMenu* w = menuStack.back().release();

  removeAllWidgets();
  addWidget(w);
  current=w;
  current->onTick();

  menuStack.pop_back();
  }

void MenuRoot::closeAll() {
  menuStack.clear();
  if(Gothic::inst().isInGame() || Gothic::inst().checkLoading()!=Gothic::LoadState::Idle) {
    current=nullptr;
    removeAllWidgets();
    }
  }

bool MenuRoot::isActive() const {
  return current!=nullptr;
  }

void MenuRoot::setPlayer(const Npc &pl) {
  if(current!=nullptr)
    current->setPlayer(pl);
  }

void MenuRoot::processMusicTheme() {
  if(current!=nullptr)
    current->processMusicTheme();
  }

void MenuRoot::showVersion(bool s) {
  showVersionHint = s;
  update();
  }

bool MenuRoot::hasVersionLine() const {
  return showVersionHint;
  }

void MenuRoot::mouseDownEvent(MouseEvent& event) {
  // Only the first pointer interacts; ignoring others keeps their drag and up events away.
  if(current==nullptr || event.mouseID!=0) {
    event.ignore();
    return;
    }
  if(event.button==Event::ButtonRight) {
    popMenu();
    return;
    }
#if defined(__MOBILE_PLATFORM__)
  touchStart = event.pos();
  touchMoved = false;
  current->onBeginTouch(touchStart-current->pos());
#else
  current->onKeyboard(KeyCodec::ActionGeneric);
#endif
  }

void MenuRoot::mouseDragEvent(MouseEvent& event) {
#if defined(__MOBILE_PLATFORM__)
  if(current==nullptr)
    return;
  const int step = std::max(1, int(20.f*Gothic::interfaceScale(this)));
  const auto delta = event.pos()-touchStart;
  touchMoved |= std::max(std::abs(delta.x),std::abs(delta.y))>=step;
  current->onDragTouch(event.pos()-current->pos());
#else
  (void)event;
#endif
  }

void MenuRoot::mouseUpEvent(MouseEvent& event) {
#if defined(__MOBILE_PLATFORM__)
  if(current==nullptr)
    return;
  mouseDragEvent(event);
  current->onEndTouch(!touchMoved);
#else
  (void)event;
#endif
  }

void MenuRoot::mouseWheelEvent(MouseEvent &event) {
  if(current!=nullptr) {
    if(event.delta>0)
      current->onKeyboard(KeyCodec::Forward); else
    if(event.delta<0)
      current->onKeyboard(KeyCodec::Back);
    } else {
    event.ignore();
    }
  }

void MenuRoot::keyRepeatEvent(Tempest::KeyEvent &e) {
  if(current==nullptr) {
    e.ignore();
    return;
    }

  if(e.key == Event::K_A || e.key == Event::K_Left)
    current->onKeyboard(KeyCodec::Left);
  else if(e.key == Event::K_D || e.key == Event::K_Right)
    current->onKeyboard(KeyCodec::Right);
  else if(e.key == Event::K_W || e.key == Event::K_Up)
    current->onKeyboard(KeyCodec::Forward);
  else if(e.key == Event::K_S || e.key == Event::K_Down)
    current->onKeyboard(KeyCodec::Back);
  }

// codes of original game, typed on the screen of character
void MenuRoot::statusCheats(float scale) {
  auto is = [this](std::string_view s) { return std::string_view(cheatText).ends_with(s); };
  auto& g    = Gothic::inst();
  auto* pl   = g.player();
  auto* w    = g.world();
  auto* game = g.gameSession();
  if(pl==nullptr || w==nullptr || game==nullptr || CommandLine::inst().isMulti())
    return;

  std::string_view text;
  auto each = [&](float x, float y, float z, float fat) {
    for(uint32_t i=0; i<w->npcCount(); ++i)
      if(auto n = w->npcById(i)) {
        n->setScale(x,y,z);
        n->setFatness(fat);
        }
    };

  if(is("GUARDIAN")) {
    g.setGodMode(!g.isGodMode());
    text = g.isGodMode() ? "GODMODE ON" : "GODMODE OFF";
    }
  else if(is("TAKI")) {
    pl->changeHitpoints(pl->attribute(ATR_HITPOINTSMAX));
    pl->changeAttribute(ATR_MANA,pl->attribute(ATR_MANAMAX));
    text = "FULL HEALTH";
    }
  else if(is("CLOCK")) {
    g.setClock(!g.doClock());
    text = "CLOCK";
    }
  else if(is("SOUTHPARK")) {
    game->setTimeMultiplyer(2.f);
    text = "SOUTHPARK";
    }
  else if(is("CLERKS")) {
    game->setTimeMultiplyer(0.5f);
    text = "CLERKS";
    }
  else if(is("GARRETT")) {
    const size_t id = w->script().findSymbolIndex(g.sagaPart()==1 ? "ITMINUGGET" : "ITMI_GOLD");
    if(id!=size_t(-1))
      pl->addItem(id,1000);
    text = "GARRETT";
    }
  else if(is("GARFIELD")) {
    each(1,1,1,5);
    text = "GARFIELD";
    }
  else if(is("GODZILLA")) {
    each(3,3,3,0);
    text = "GODZILLA";
    }
  else if(is("KINGKONG")) {
    each(0.3f,0.3f,0.3f,0);
    text = "KINGKONG";
    }
  else if(is("GROMMIT")) {
    each(1,1,1,-1);
    text = "GROMMIT";
    }
  else if(is("SHRIKE")) {
    each(1,1,1,-2);
    text = "SHRIKE";
    }
  else if(is("42")) {
    g.setGodMode(false);
    game->setTimeMultiplyer(1.f);
    each(1,1,1,0);
    cheatText.clear();
    }
  if(text.empty())
    return;
  cheatText.clear();
  g.onPrintScreen(text,2,4,1,Resources::font(scale));
  }

void MenuRoot::keyDownEvent(KeyEvent &e) {
  const float scale = Gothic::interfaceScale(this);
  size_t sz = std::extent_v<decltype(cheatCode)>;
  for(size_t i=1; i<sz; ++i)
    cheatCode[i-1] = cheatCode[i];
  cheatCode[sz-1] = e.key;
  if(isStatus) {
    if(Event::K_A<=e.key && e.key<=Event::K_Z)
      cheatText.push_back(char('A'+(e.key-Event::K_A)));
    if(Event::K_0<=e.key && e.key<=Event::K_9)
      cheatText.push_back(char('0'+(e.key-Event::K_0)));
    if(cheatText.size()>32)
      cheatText.erase(0,16);
    statusCheats(scale);
    }
  if(cheatCode[0]==Event::K_M &&
     cheatCode[1]==Event::K_A &&
     cheatCode[2]==Event::K_R &&
     cheatCode[3]==Event::K_V &&
     cheatCode[4]==Event::K_I &&
     cheatCode[5]==Event::K_N) {
    Gothic::inst().setMarvinEnabled(true);
    auto& fnt = Resources::font(scale);
    if(Gothic::inst().isMarvinEnabled())
      Gothic::inst().onPrintScreen("MARVIN-MODE",2,4, 1,fnt);
    }

  if(cheatCode[sz-2]==Event::K_4 &&
     cheatCode[sz-1]==Event::K_2) {
    Gothic::inst().setMarvinEnabled(false);
    auto& fnt = Resources::font(scale);
    Gothic::inst().onPrintScreen("WHAT WAS THE QUESTION?",2,4, 1,fnt);
    }

  if(current!=nullptr) {
    if(e.key==Event::K_W || e.key==Event::K_Up)
      current->onKeyboard(KeyCodec::Forward);
    else if(e.key==Event::K_S || e.key==Event::K_Down)
      current->onKeyboard(KeyCodec::Back);
    else if(e.key==Event::K_A || e.key==Event::K_Left)
      current->onKeyboard(KeyCodec::Left);
    else if(e.key==Event::K_D || e.key==Event::K_Right)
      current->onKeyboard(KeyCodec::Right);
    else if(e.key==Event::K_Return)
      current->onKeyboard(KeyCodec::ActionGeneric);
    else if(e.key==Event::K_Delete)
      current->onKeyboard(KeyCodec::K_Del);
    else if(e.key==Event::K_ESCAPE || keyCodec.tr(e)==current->keyClose())
      popMenu();
    }
  }
