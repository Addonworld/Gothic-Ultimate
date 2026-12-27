#include "gfxmenu.h"

#include <Tempest/Painter>
#include <algorithm>
#include <cstdio>

#include "graphics/shaders.h"
#include "game/pastatexts.h"
#include "utils/gthfont.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

GfxMenu::GfxMenu() {
  setSizePolicy(Preferred);

  const bool rt  = Resources::device().properties().raytracing.rayQuery;
  const bool ms  = Resources::device().properties().meshlets.meshShader;
  const auto off = std::string_view("Wyłączone"), on = std::string_view("Włączone");

  add("Rozdzielczość obrazu","INTERNAL","vidResIndex",false,{{0,"Pełna"},{1,"75%"},{2,"50%"}},
      "Niższa rozdzielczość daje więcej klatek i mniej ostry obraz.");
  add("Wygładzanie krawędzi (CMAA2)",Section,"aa",false,{{0,off},{1,"Średnie"},{2,"Najlepsze"}},
      "Działa tylko przy pełnej rozdzielczości.");
  if(Shaders::isVsmSupported())
    add("Cienie słońca",Section,"cienie",false,{{0,"Zwykłe + promienie"},{1,"Wirtualne mapy (VSM)"}},
        "Mapy wirtualne są ostrzejsze z daleka, ale kosztują więcej.");
  if(rt && Shaders::isGi1Supported())
    add("Światło odbite (GI)",Section,"gi",false,{{0,off},{1,"Sondy (RT)"},{2,"Surfele (RT)"}},
        "Śledzenie promieni: światło odbija się od ścian i ziemi. Najbardziej obciąża kartę.");
  add("Cienie w zakamarkach (SSAO)","ENGINE","zCloudShadowScale",false,{{0,off},{1,on}},
      "Potrzebne także dla światła odbitego.");
  add("Smugi światła i mgła","RENDERER_D3D","zFogRadial",false,{{0,"Proste"},{1,"Dokładne"}},
      "Promienie słońca widoczne we mgle i między drzewami.");
  add("Odbicia w wodzie","ENGINE","zEnvMappingEnabled",false,{{0,off},{1,on}},"");
  add("Ruch drzew i trawy na wietrze","ENGINE","zWindEnabled",false,{{0,off},{1,on}},"");
  add("Synchronizacja pionowa",Section,"vsync",false,{{0,off},{1,on}},
      "Wyłączona daje więcej klatek i szybszą reakcję, włączona równy obraz.");
  add("Limit klatek","ENGINE","zMaxFps",false,{{0,"Bez limitu"},{30,"30"},{60,"60"},{90,"90"},{120,"120"},{144,"144"}},"");
  add("Podpowiedzi klawiszy","SAGA","ukryjPodpowiedzi",false,{{0,"Pokazane"},{1,"Ukryte"}},
      "Krótka ściąga na dole ekranu.");
  if(rt)
    add("Śledzenie promieni (DXR)",Section,"rayTracing",true,{{0,off},{1,on}},
        "Cienie słońca i lamp liczone promieniami. Potrzebne dla światła odbitego.");
  if(ms)
    add("Mesh shadery",Section,"meshShading",true,{{0,off},{1,on}},
        "Szybsze rysowanie świata na nowych kartach.");
  }

void GfxMenu::add(std::string_view name, std::string_view sec, std::string_view key, bool restart,
                  const std::vector<std::pair<int,std::string_view>>& val, std::string_view hint) {
  Row r;
  r.name    = PastaTexts::toCp1250(name);
  r.hint    = PastaTexts::toCp1250(hint);
  r.section = sec;
  r.key     = key;
  if(restart)
    r.started = Gothic::settingsGetI(sec,key);
  for(auto& i:val)
    r.values.push_back({i.first,PastaTexts::toCp1250(i.second)});
  rows.push_back(std::move(r));
  }

void GfxMenu::open() {
  if(active)
    return;
  active = true;
  Gothic::inst().pushPause();
  update();
  }

void GfxMenu::close() {
  if(!active)
    return;
  active = false;
  Gothic::inst().popPause();
  Gothic::flushSettings();
  update();
  }

size_t GfxMenu::current(const Row& r) const {
  const int v = Gothic::settingsGetI(r.section,r.key);
  for(size_t i=0; i<r.values.size(); ++i)
    if(r.values[i].v==v)
      return i;
  return 0;
  }

void GfxMenu::change(int dir) {
  auto&     r = rows[cursor];
  const int n = int(r.values.size());
  const int i = (int(current(r))+dir+n)%n;
  Gothic::settingsSetI(r.section,r.key,r.values[size_t(i)].v);
  }

void GfxMenu::keyDownEvent(KeyEvent& e) {
  e.accept();
  switch(e.key) {
    case Event::K_F1:
    case Event::K_ESCAPE:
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
    case Event::K_Return:
    case Event::K_Space:
      change(1);
      break;
    default:
      break;
    }
  update();
  }

void GfxMenu::paintEvent(PaintEvent& e) {
  if(!active)
    return;
  update(); // fps

  Painter     p(e);
  const float scale = Gothic::interfaceScale(this)*std::clamp(float(h())/900.f,1.f,2.f);
  auto&       fnt   = Resources::font(scale);
  auto&       sel   = Resources::font(Resources::FontType::Hi,scale);
  auto&       yel   = Resources::font(Resources::FontType::Yellow,scale);
  const int   line  = fnt.pixelSize()+int(6*scale);
  const int   pad   = int(20*scale);
  const int   dw    = std::min(w(),int(760*scale));
  const int   dh    = line*(int(rows.size())+6)+2*pad;
  const int   x     = std::min(pad,std::max(0,w()-dw));
  const int   y     = std::max(0,(h()-dh)/2);

  p.setBrush(Color(0,0,0,0.78f));
  p.drawRect(x,y,dw,dh);

  char buf[64] = {};
  std::snprintf(buf,sizeof(buf),"%.0f fps",fps);
  int ty = y+pad+fnt.pixelSize();
  static const std::string title = PastaTexts::toCp1250("Ustawienia grafiki (DirectX 12)");
  yel.drawText(p,x+pad,ty,title);
  fnt.drawText(p,x+dw-pad-fnt.textSize(buf).w,ty,buf);
  ty += line*2;

  bool restart = false;
  for(size_t i=0; i<rows.size(); ++i) {
    auto&       r = rows[i];
    auto&       f = i==cursor ? sel : fnt;
    std::string v = r.values[current(r)].text;
    if(i==cursor)
      v = "<  "+v+"  >";
    if(r.started>=0 && Gothic::settingsGetI(r.section,r.key)!=r.started) {
      v      += " *";
      restart = true;
      }
    f.drawText(p,x+pad,ty,r.name);
    f.drawText(p,x+dw-pad-f.textSize(v).w,ty,v);
    ty += line;
    }

  ty += line/2;
  fnt.drawText(p,x+pad,ty,dw-2*pad,2*line,rows[cursor].hint,AlignLeft);
  ty += 2*line;
  static const std::string keys = PastaTexts::toCp1250("Strzałki - wybór i zmiana   F1 lub Esc - powrót do gry");
  static const std::string rst  = PastaTexts::toCp1250("* zadziała po ponownym uruchomieniu gry");
  fnt.drawText(p,x+pad,ty,keys);
  if(restart)
    yel.drawText(p,x+pad,ty+line,rst);
  }
