#include "barrier.h"

#include <Tempest/Log>
#include <algorithm>
#include <cmath>
#include <random>

#include <zenkit/Mesh.hh>

#include "game/fabula.h"
#include "game/gamescript.h"
#include "game/gamesession.h"
#include "game/pastatexts.h"
#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "world/waypoint.h"
#include "commandline.h"
#include "gothic.h"

using namespace Tempest;

static float rnd(float a, float b) {
  static std::mt19937 gen{std::random_device{}()};
  return std::uniform_real_distribution<float>(a,b)(gen);
  }

Barrier& Barrier::inst() {
  static Barrier b;
  return b;
  }

bool Barrier::isStanding(const GameSession& game) {
  auto* w = const_cast<GameSession&>(game).world();
  if(w==nullptr)
    return false;
  if(Gothic::inst().sagaPart()==2)
    return w->name()=="oldworld.zen" && game.script()->story().isBarrier();
  return Gothic::inst().version().game==1 && w->name()=="world.zen" && game.sagaChapters()[0]<7;
  }

void Barrier::release() {
  vbo     = {};
  ibo     = {};
  ring.clear();
  loaded  = false;
  visible = false;
  }

void Barrier::load() {
  loaded = true;
  const auto* entry = Resources::vdfsIndex().find("MAGICFRONTIER_OUT.MSH");
  if(entry==nullptr) {
    Log::e("[barrier] no mesh");
    return;
    }
  zenkit::Mesh mesh;
  try {
    auto reader = entry->open_read();
    mesh.load(reader.get(),false);
    }
  catch(const std::exception& e) {
    Log::e("[barrier] mesh: ",e.what());
    return;
    }

  std::vector<Resources::Vertex> v(mesh.vertices.size());
  std::vector<Vec3>              n(mesh.vertices.size());
  std::vector<uint32_t>          id;
  const Vec3 mid = {-4000,-9000,-6000};
  for(size_t i=0; i<v.size(); ++i) {
    v[i] = {};
    v[i].pos[0] = mesh.vertices[i].x;
    v[i].pos[1] = mesh.vertices[i].y;
    v[i].pos[2] = mesh.vertices[i].z;
    v[i].color  = 0xFFFFFFFF;
    }
  std::vector<uint32_t> src;
  for(auto& i:mesh.geometry)
    for(size_t b=2; b<i.index_count; ++b) {
      src.push_back(mesh.polygon_vertex_indices[i.index_offset]);
      src.push_back(mesh.polygon_vertex_indices[i.index_offset+b-1]);
      src.push_back(mesh.polygon_vertex_indices[i.index_offset+b]);
      }
  for(size_t i=0; i+2<src.size(); i+=3) {
    const uint32_t t[3] = {src[i],src[i+1],src[i+2]};
    if(t[0]>=v.size() || t[1]>=v.size() || t[2]>=v.size())
      continue;
    Vec3 p[3];
    for(int r=0; r<3; ++r)
      p[r] = {v[t[r]].pos[0],v[t[r]].pos[1],v[t[r]].pos[2]};
    auto nr = Vec3::crossProduct(p[1]-p[0],p[2]-p[0]);
    if(Vec3::dotProduct(nr,p[0]-mid)<0)
      nr = nr*-1.f;
    for(int r=0; r<3; ++r) {
      n[t[r]] += nr;
      id.push_back(t[r]);
      }
    }
  if(id.empty())
    return;
  for(size_t i=0; i<v.size(); ++i) {
    const auto l = n[i].length()>0 ? Vec3::normalize(n[i]) : Vec3(0,1,0);
    v[i].norm[0] = l.x;
    v[i].norm[1] = l.y;
    v[i].norm[2] = l.z;
    }

  // wall at the ground
  std::vector<std::pair<float,Vec2>> r;
  for(auto& i:v)
    if(i.pos[1]<2500)
      r.push_back({std::atan2(i.pos[2]-mid.z,i.pos[0]-mid.x),Vec2(i.pos[0],i.pos[2])});
  std::sort(r.begin(),r.end(),[](auto& a, auto& b){ return a.first<b.first; });
  // the farthest point of each sector, rings of the mesh are not at the same distance
  const int Sectors = 48;
  std::vector<float> far(Sectors,0.f);
  std::vector<Vec2>  pt(Sectors);
  for(auto& i:r) {
    const int   s = std::clamp(int((i.first+float(M_PI))/float(2*M_PI)*float(Sectors)),0,Sectors-1);
    const float l = (i.second-Vec2(mid.x,mid.z)).length();
    if(l>far[size_t(s)]) {
      far[size_t(s)] = l;
      pt [size_t(s)] = i.second;
      }
    }
  for(size_t i=0; i<pt.size(); ++i)
    if(far[i]>0)
      ring.push_back(pt[i]);

  if(CommandLine::inst().isSagaTest()) {
    // no place of the game may be behind the wall
    if(auto* w = Gothic::inst().world())
      w->findWayPoint(Vec3(),[this](const WayPoint& p) {
        const float d = depthOutside(p.pos);
        if(d>-1500)
          Log::i("[barrier] close point ",p.name," ",int(d)," at ",int(p.pos.x)," ",int(p.pos.y)," ",int(p.pos.z));
        return false;
        });
    }

  vbo = Resources::vbo(v.data(),v.size());
  ibo = Resources::ibo(id.data(),id.size());
  Log::i("[barrier] mesh ",v.size()," points, wall ",ring.size());
  }

float Barrier::depthOutside(const Vec3& pos) const {
  const Vec2 p = {pos.x,pos.z};
  bool  in   = false;
  float dist = 1e10f;
  for(size_t i=0, j=ring.size()-1; i<ring.size(); j=i++) {
    const auto a = ring[i], b = ring[j];
    if((a.y>p.y)!=(b.y>p.y) && p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x)
      in = !in;
    const auto  ab = b-a;
    const float k  = std::clamp(Vec2::dotProduct(p-a,ab)/std::max(1.f,Vec2::dotProduct(ab,ab)),0.f,1.f);
    dist = std::min(dist,(p-(a+ab*k)).length());
    }
  return in ? -dist : dist;
  }

void Barrier::shot(uint64_t now, bool sound) {
  // from the upper part of the dome along its side
  auto dir = [](float a, float h) {
    const float c = std::sqrt(std::max(0.f,1.f-h*h));
    return Vec3(std::cos(a)*c,h,std::sin(a)*c);
    };
  // most of them where the player looks
  float a = rnd(-3.14f,3.14f);
  if(auto* pl = Gothic::inst().player())
    if(rnd(0,1)<0.65f)
      a = (pl->rotation()+90.f)*float(M_PI)/180.f+rnd(-0.7f,0.7f);
  auto& b = bolt[boltId%2];
  boltId++;
  b.a     = dir(a,rnd(0.55f,0.85f));
  b.b     = dir(a+rnd(0.25f,0.8f)*(rnd(0,1)<0.5f ? -1.f : 1.f),rnd(0.22f,0.5f));
  b.seed  = rnd(0,200);
  b.start = now;
  b.len   = uint64_t(rnd(450,1100));
  if(sound)
    Gothic::inst().emitGlobalSoundWav("MFX_BARRIERE_AMBIENT.WAV");
  }

void Barrier::tick(uint64_t dt) {
  auto* game = Gothic::inst().gameSession();
  if(game==nullptr) {
    visible = false;
    return;
    }
  auto* w = Gothic::inst().world();
  if(w==nullptr || (w->name()!="world.zen" && w->name()!="oldworld.zen")) {
    visible = false;
    return;
    }
  time += dt;
  const bool st = isStanding(*game);
  if(session!=w) {
    // other world or other save: no effect of falling
    session  = w;
    stood    = st;
    power    = st ? 1.f : 0.f;
    fall     = st ? 0.f : 1.f;
    bolt[0]  = Bolt();
    bolt[1]  = Bolt();
    nextShot = time+uint64_t(rnd(1500,5000));
    nextSound= time+15000;
    nextWarn = nextHit = 0;
    }
  if(st) {
    stood = true;
    power = 1;
    fall  = 0;
    }
  else if(stood) {
    if(fall<=0)
      Gothic::inst().emitGlobalSoundWav("MFX_BARRIERE_SHOOT.WAV");
    fall += float(dt)/9000.f;
    if(fall>=1) {
      stood = false;
      power = 0;
      }
    }
  visible = power>0;
  if(!visible)
    return;
  if(!loaded)
    load();

  if(time>=nextShot) {
    const bool snd = time>=nextSound;
    shot(time,snd);
    if(snd)
      nextSound = time+uint64_t(rnd(45000,110000));
    if(fall>0)
      nextShot = time+uint64_t(rnd(150,500)); else
      nextShot = time+uint64_t(rnd(0,1)<0.3f ? rnd(120,400) : rnd(3500,12000));
    }

  auto* pl = Gothic::inst().player();
  if(pl==nullptr || pl->isDead() || ring.empty() || fall>0 || Gothic::inst().sagaPart()==2)
    return;
  const auto p = pl->position();
  // tunnel to Khorinis goes under the barrier
  if(std::abs(p.x-7000)<4500 && p.z>36000)
    return;
  const float d = depthOutside(p);
  if(d>-1500 && time>=nextWarn) {
    nextWarn = time+20000;
    Gothic::inst().emitGlobalSoundWav("MFX_BARRIERE_WARNING.WAV");
    Gothic::inst().onPrint(PastaTexts::toCp1250("Bariera trzeszczy tuż przed tobą. Lepiej zawróć"));
    }
  if(d>0 && time>=nextHit) {
    nextHit = time+1500;
    Gothic::inst().emitGlobalSoundWav("MFX_BARRIERE_SHOOT.WAV");
    shot(time,false);
    pl->changeAttribute(ATR_HITPOINTS,-std::max(10,pl->attribute(ATR_HITPOINTSMAX)/5));
    }
  }

void Barrier::draw(Encoder<CommandBuffer>& cmd, const SceneGlobals& scene) {
  if(!visible || ibo.size()==0)
    return;
  struct Push {
    Vec4  a[2];
    Vec4  b[2];
    float time     = 0;
    float strength = 0;
    float fall     = 0;
    float padd     = 0;
    } push;
  for(int i=0; i<2; ++i) {
    auto& s = bolt[i];
    float k = 0;
    if(s.len>0 && time>=s.start && time<s.start+s.len) {
      const float t = float(time-s.start)/float(s.len);
      // a few flashes, one after another
      k = (1.f-t)*(0.55f+0.45f*std::sin(t*31.f+s.seed));
      if(t<0.08f)
        k = t/0.08f;
      }
    push.a[i] = Vec4(s.a.x,s.a.y,s.a.z,std::max(k,0.f));
    push.b[i] = Vec4(s.b.x,s.b.y,s.b.z,s.seed);
    }
  push.time     = float(time%36000000)/1000.f;
  push.strength = power;
  push.fall     = fall;

  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setPushData(push);
  cmd.setPipeline(Shaders::inst().barrier);
  cmd.draw(vbo,ibo);
  }
