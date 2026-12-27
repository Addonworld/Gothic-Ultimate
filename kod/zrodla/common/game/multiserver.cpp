#include "multiserver.h"
#include "multi.h"

#include <Tempest/Log>

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>

using namespace Tempest;

static const size_t MaxMonsters = 100000;

void writeRobbery(MultiWriter& w, const MultiRobbery& r) {
  w.u64(r.id);
  w.u64(uint64_t(r.time));
  w.i32(r.part | (r.trade ? MultiRobbery::Trade : 0));
  w.u64(r.victim);
  w.u64(r.robber);
  w.str(r.victimNick);
  w.str(r.robberNick);
  w.u16(uint16_t(std::min<size_t>(r.items.size(),0xFFFF)));
  for(size_t i=0; i<r.items.size() && i<0xFFFF; ++i) {
    w.str(r.items[i].first);
    w.u32(r.items[i].second);
    }
  }

MultiRobbery readRobbery(MultiReader& r) {
  MultiRobbery ret;
  ret.id         = r.u64();
  ret.time       = int64_t(r.u64());
  ret.part       = r.i32();
  ret.trade      = (ret.part&MultiRobbery::Trade)!=0;
  ret.part      &= ~MultiRobbery::Trade;
  ret.victim     = r.u64();
  ret.robber     = r.u64();
  ret.victimNick = r.str();
  ret.robberNick = r.str();
  const size_t count = r.u16();
  for(size_t i=0; i<count && r.ok; ++i) {
    MultiRobbery::Item it;
    it.first  = r.str();
    it.second = r.u32();
    ret.items.push_back(std::move(it));
    }
  if(!r.ok || ret.victim==0 || ret.robber==0 || ret.victim==ret.robber)
    ret.id = 0;
  return ret;
  }

static std::string cleanNick(std::string s) {
  std::string ret;
  for(char c:s)
    if(c>=' ' && c<='~' && ret.size()<20)
      ret += c;
  while(!ret.empty() && ret.back()==' ')
    ret.pop_back();
  return ret.empty() ? "Gracz" : ret;
  }

MultiServer::MultiServer(std::string password, int64_t respawnSec, std::string file, MultiLoot& loot, Send send, Kick kick, Kick trust)
  :password(std::move(password)), file(std::move(file)), loot(loot), respawn(respawnSec), send(std::move(send)), kick(std::move(kick)), trust(std::move(trust)) {
  load();
  }

MultiServer::~MultiServer() {
  if(dirty)
    store();
  }

void MultiServer::load() {
  std::ifstream in(file);
  uint64_t      key = 0, world = 0;
  int64_t       dead = 0;
  size_t        cnt = 0;
  while(mon.size()<MaxMonsters && in >> std::hex >> key >> world >> std::dec >> dead) {
    auto& m = mon[key];
    m.world = world;
    m.dead  = dead;
    cnt    += dead!=0;
    }
  Log::i("[multi] world of the server: ",mon.size()," monsters, dead ",cnt,", respawn after ",respawn," s");
  }

void MultiServer::store() {
  const std::string tmp = file+".tmp";
  {
  std::ofstream out(tmp,std::ios::trunc);
  for(auto& [key,m]:mon)
    out << std::hex << key << ' ' << m.world << ' ' << std::dec << m.dead << '\n';
  if(!out.good()) {
    Log::e("[multi] unable to write ",file);
    return;
    }
  }
  std::error_code err;
  std::filesystem::rename(tmp,file,err);
  if(err)
    Log::e("[multi] unable to replace ",file);
  dirty = false;
  }

void MultiServer::opened(uint32_t peer) {
  peers[peer] = Peer();
  }

void MultiServer::closed(uint32_t peer) {
  auto it = peers.find(peer);
  if(it==peers.end())
    return;
  const bool in = it->second.in;
  leave(peer);
  peers.erase(peer);
  if(!in)
    return;
  MultiWriter w(MultiMsg::Left);
  w.u32(peer);
  for(auto& [id,p]:peers)
    if(p.in)
      send(id,w.d);
  }

void MultiServer::leave(uint32_t peer) {
  for(auto& [key,m]:mon)
    if(m.owner==peer)
      release(key,m);
  peers[peer].world = 0;
  }

void MultiServer::release(uint64_t key, Mon& m) {
  if(m.owner==0)
    return;
  m.owner = 0;
  for(auto& [id,p]:peers)
    if(p.in && p.world==m.world)
      sendOwner(id,key,m);
  }

void MultiServer::sendOwner(uint32_t peer, uint64_t key, const Mon& m) {
  MultiWriter w(MultiMsg::Owner);
  w.u64(key);
  w.u32(m.owner);
  w.blob(m.state.data(),m.state.size());
  send(peer,w.d);
  }

void MultiServer::toWorld(uint64_t world, uint32_t except, const std::vector<uint8_t>& msg) {
  for(auto& [id,p]:peers)
    if(p.in && p.world==world && id!=except)
      send(id,msg);
  }

void MultiServer::census(uint32_t peer, MultiReader& r) {
  const uint64_t world = peers[peer].world;
  if(world==0)
    return;
  MultiWriter dead(MultiMsg::MonsterDead), alive(MultiMsg::MonsterAlive);
  dead.u8(1); // silent
  while(!r.end()) {
    const uint64_t key    = r.u64();
    const bool     isDead = r.u8()!=0;
    if(!r.ok)
      break;
    auto it = mon.find(key);
    if(it==mon.end()) {
      if(mon.size()>=MaxMonsters)
        break;
      auto& m = mon[key];
      m.world = world;
      m.dead  = isDead ? int64_t(std::time(nullptr)) : 0;
      dirty   = true;
      continue;
      }
    auto& m = it->second;
    if(m.world!=world)
      continue;
    if(m.dead!=0 && !isDead)
      dead.u64(key);
    if(m.dead==0 && isDead)
      alive.u64(key);
    if(m.dead==0 && m.owner!=0)
      sendOwner(peer,key,m);
    }
  if(dead.d.size()>2)
    send(peer,dead.d);
  if(alive.d.size()>1)
    send(peer,alive.d);
  }

void MultiServer::message(uint32_t peer, const uint8_t* d, size_t size) {
  auto ip = peers.find(peer);
  if(ip==peers.end() || size==0)
    return;
  Peer&       p = ip->second;
  MultiReader r(d+1,size-1);
  const auto  cmd = MultiMsg(d[0]);

  if(!p.in) {
    const uint32_t proto = r.u32();
    const auto     nick  = r.str();
    const auto     pass  = r.str();
    std::string    err;
    size_t         count = 0;
    for(auto& i:peers)
      count += i.second.in;
    if(cmd!=MultiMsg::Hello || !r.ok || proto!=Multi::Protocol)
      err = "Host ma inną wersję gry";
    else if(pass!=password)
      err = "Złe hasło";
    else if(count>=Multi::MaxPlayers)
      err = "Brak wolnych miejsc";
    if(!err.empty()) {
      MultiWriter w(MultiMsg::Refuse);
      w.str(err);
      send(peer,w.d);
      kick(peer);
      return;
      }
    p.in   = true;
    p.nick = cleanNick(nick);
    trust(peer);
    MultiWriter w(MultiMsg::Welcome);
    w.u32(peer);
    w.i32(int32_t(respawn));
    send(peer,w.d);
    MultiWriter j(MultiMsg::Joined);
    j.u32(peer);
    j.str(p.nick);
    for(auto& [id,o]:peers) {
      if(!o.in || id==peer)
        continue;
      send(id,j.d);
      MultiWriter k(MultiMsg::Joined);
      k.u32(id);
      k.str(o.nick);
      send(peer,k.d);
      }
    Log::i("[multi] server: ",p.nick," is player ",peer);
    return;
    }

  switch(cmd) {
    case MultiMsg::EnterWorld: {
      leave(peer);
      const uint64_t world = r.u64();
      p.world = r.ok ? world : 0;
      // others have to know, that he is gone
      MultiWriter w(MultiMsg::Player);
      w.u32(peer);
      w.u64(p.world);
      w.blob(nullptr,0);
      for(auto& [id,o]:peers)
        if(o.in && id!=peer)
          send(id,w.d);
      census(peer,r);
      break;
      }
    case MultiMsg::Census:
      census(peer,r);
      break;
    case MultiMsg::Me: {
      if(p.world==0 || size>2048)
        break;
      MultiWriter w(MultiMsg::Player);
      w.u32(peer);
      w.u64(p.world);
      w.blob(d+1,size-1);
      toWorld(p.world,peer,w.d);
      break;
      }
    case MultiMsg::Monsters: {
      MultiWriter w(MultiMsg::MonsterState);
      while(!r.end()) {
        const uint64_t key = r.u64();
        const uint8_t* s   = nullptr;
        size_t         n   = 0;
        if(!r.blob(s,n) || n>1024)
          break;
        auto it = mon.find(key);
        if(it==mon.end() || it->second.owner!=peer || it->second.dead!=0)
          continue;
        it->second.state.assign(s,s+n);
        w.u64(key);
        w.blob(s,n);
        }
      if(w.d.size()>1)
        toWorld(p.world,peer,w.d);
      break;
      }
    case MultiMsg::Claim:
      while(!r.end()) {
        const uint64_t key = r.u64();
        auto           it  = mon.find(key);
        if(!r.ok || it==mon.end() || it->second.world!=p.world || p.world==0 || it->second.dead!=0)
          continue;
        auto& m = it->second;
        if(m.owner==0) {
          m.owner = peer;
          for(auto& [id,o]:peers)
            if(o.in && o.world==m.world)
              sendOwner(id,key,m);
          } else {
          sendOwner(peer,key,m);
          }
        }
      break;
    case MultiMsg::Release:
      while(!r.end()) {
        const uint64_t key = r.u64();
        auto           it  = mon.find(key);
        if(r.ok && it!=mon.end() && it->second.owner==peer)
          release(key,it->second);
        }
      break;
    case MultiMsg::Dead: {
      const uint64_t key = r.u64();
      auto           it  = mon.find(key);
      if(!r.ok || it==mon.end() || it->second.world!=p.world || p.world==0 || it->second.dead!=0)
        break;
      auto& m = it->second;
      if(m.owner!=0 && m.owner!=peer)
        break;
      m.owner = 0;
      m.dead  = int64_t(std::time(nullptr));
      m.state.clear();
      dirty   = true;
      MultiWriter w(MultiMsg::MonsterDead);
      w.u8(0);
      w.u64(key);
      toWorld(p.world,peer,w.d);
      break;
      }
    case MultiMsg::Hurt: {
      const uint64_t key   = r.u64();
      const int32_t  value = r.i32();
      auto           it    = mon.find(key);
      if(!r.ok || value<=0 || it==mon.end() || it->second.world!=p.world || it->second.owner==0 || it->second.dead!=0)
        break;
      MultiWriter w(MultiMsg::MonsterHurt);
      w.u32(peer);
      w.u64(key);
      w.i32(std::min(value,100000));
      send(it->second.owner,w.d);
      break;
      }
    case MultiMsg::HurtPlayer: {
      const uint32_t whom = r.u32();
      const uint64_t key  = r.u64();
      auto           it   = mon.find(key);
      auto           pl   = peers.find(whom);
      // key 0: it was the player himself
      const bool     own  = key==0 ? whom!=peer && p.world!=0 : it!=mon.end() && it->second.owner==peer;
      if(!r.ok || !own || pl==peers.end() || !pl->second.in || pl->second.world!=p.world)
        break;
      MultiWriter w(MultiMsg::YouHurt);
      w.u32(peer);
      w.u64(key);
      send(whom,w.d);
      break;
      }
    case MultiMsg::Shot: {
      if(p.world==0 || size>1024)
        break;
      // shooter: monster of this peer or the peer himself
      const uint64_t key = r.u64();
      if(key!=0) {
        auto it = mon.find(key);
        if(it==mon.end() || it->second.owner!=peer)
          break;
        }
      MultiWriter w(MultiMsg::ShotBy);
      w.u32(peer);
      w.d.insert(w.d.end(),d+1,d+size);
      toWorld(p.world,peer,w.d);
      break;
      }
    case MultiMsg::Pets: {
      if(p.world==0 || size>8192)
        break;
      MultiWriter w(MultiMsg::PetsBy);
      w.u32(peer);
      w.d.insert(w.d.end(),d+1,d+size);
      toWorld(p.world,peer,w.d);
      break;
      }
    case MultiMsg::ToPlayer: {
      const uint32_t whom = r.u32();
      auto           pl   = peers.find(whom);
      if(!r.ok || size>8192 || whom==peer || pl==peers.end() || !pl->second.in)
        break;
      MultiWriter w(MultiMsg::FromPlayer);
      w.u32(peer);
      w.d.insert(w.d.end(),d+5,d+size);
      send(whom,w.d);
      break;
      }
    case MultiMsg::Hero: {
      const uint64_t hero = r.u64();
      p.hero = r.ok ? hero : 0;
      for(auto& i:loot.all())
        if(p.hero!=0 && (i.victim==p.hero || i.robber==p.hero)) {
          MultiWriter w(MultiMsg::LootNews);
          w.u8(0);
          writeRobbery(w,i);
          send(peer,w.d);
          }
      break;
      }
    case MultiMsg::Loot: {
      const auto rob = readRobbery(r);
      if(rob.id==0 || p.hero==0 || (rob.victim!=p.hero && rob.robber!=p.hero))
        break;
      const bool  isNew = loot.add(rob);
      MultiWriter w(MultiMsg::LootNews);
      w.u8(isNew ? 1 : 0);
      writeRobbery(w,rob);
      for(auto& [id,o]:peers)
        if(o.in && id!=peer && (o.hero==rob.victim || o.hero==rob.robber))
          send(id,w.d);
      break;
      }
    default:
      break;
    }
  }

void MultiServer::tick() {
  const int64_t now = int64_t(std::time(nullptr));
  if(now==checked)
    return;
  checked = now;
  std::unordered_map<uint64_t,std::vector<uint64_t>> back;
  for(auto& [key,m]:mon)
    if(m.dead!=0 && (now-m.dead>=respawn || m.dead>now+60 /* clock was moved */)) {
      m.dead = 0;
      m.state.clear();
      back[m.world].push_back(key);
      dirty = true;
      }
  for(auto& [world,keys]:back) {
    MultiWriter w(MultiMsg::MonsterAlive);
    for(auto k:keys)
      w.u64(k);
    toWorld(world,0,w.d);
    Log::i("[multi] server: ",keys.size()," monsters are back");
    }
  if(dirty && now-stored>=10) {
    stored = now;
    store();
    }
  }
