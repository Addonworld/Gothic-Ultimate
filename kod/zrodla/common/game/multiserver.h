#pragma once

#include "game/multiloot.h"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// Message kinds; first byte of every message
enum class MultiMsg : uint8_t {
  // to server
  Hello = 1, EnterWorld, Census, Me, Monsters, Claim, Release, Dead, Hurt, HurtPlayer, Shot, Hero, Loot, Pets, ToPlayer,
  // from server
  Welcome = 64, Refuse, Joined, Left, Player, Owner, MonsterState, MonsterDead, MonsterAlive, MonsterHurt, YouHurt, ShotBy, LootNews, PetsBy, FromPlayer,
  };

struct MultiWriter final {
  std::vector<uint8_t> d;
  explicit MultiWriter(MultiMsg m) { d.push_back(uint8_t(m)); }
  template<class T>
  void raw(const T& t) { auto* p = reinterpret_cast<const uint8_t*>(&t); d.insert(d.end(),p,p+sizeof(T)); }
  void u8 (uint8_t  v) { raw(v); }
  void u16(uint16_t v) { raw(v); }
  void u32(uint32_t v) { raw(v); }
  void i32(int32_t  v) { raw(v); }
  void u64(uint64_t v) { raw(v); }
  void f32(float    v) { raw(v); }
  void str(std::string_view s) { s = s.substr(0,120); u8(uint8_t(s.size())); d.insert(d.end(),s.begin(),s.end()); }
  void blob(const uint8_t* p, size_t n) { u16(uint16_t(n)); d.insert(d.end(),p,p+n); }
  };

// never reads out of the message; after a bad read everything is zero and ok==false
struct MultiReader final {
  const uint8_t* p;
  const uint8_t* e;
  bool           ok = true;
  MultiReader(const uint8_t* d, size_t n):p(d),e(d+n) {}
  template<class T>
  T raw() {
    T t = {};
    if(!ok || size_t(e-p)<sizeof(T)) { ok = false; return T(); }
    std::copy(p,p+sizeof(T),reinterpret_cast<uint8_t*>(&t));
    p += sizeof(T);
    return t;
    }
  uint8_t  u8 () { return raw<uint8_t>();  }
  uint16_t u16() { return raw<uint16_t>(); }
  uint32_t u32() { return raw<uint32_t>(); }
  int32_t  i32() { return raw<int32_t>();  }
  uint64_t u64() { return raw<uint64_t>(); }
  float    f32() {
    const float v = raw<float>();
    if(!(v>-1e7f && v<1e7f)) { ok = false; return 0; } // also NaN
    return v;
    }
  std::string str() {
    const size_t n = u8();
    if(!ok || size_t(e-p)<n) { ok = false; return ""; }
    std::string s(reinterpret_cast<const char*>(p),n);
    p += n;
    return s;
    }
  bool blob(const uint8_t*& d, size_t& n) {
    n = u16();
    if(!ok || size_t(e-p)<n) { ok = false; n = 0; return false; }
    d  = p;
    p += n;
    return true;
    }
  bool end() const { return p==e || !ok; }
  };

// robbery as a message
void         writeRobbery(MultiWriter& w, const MultiRobbery& r);
MultiRobbery readRobbery (MultiReader& r); // id is 0, if it is damaged

// Shared state of the monsters: who moves them, who is dead and since when. Lives on the computer of the host.
class MultiServer final {
  public:
    using Send = std::function<void(uint32_t peer, const std::vector<uint8_t>& msg)>;
    using Kick = std::function<void(uint32_t peer)>;

    MultiServer(std::string password, int64_t respawnSec, std::string file, MultiLoot& loot, Send send, Kick kick, Kick trust);
    ~MultiServer();

    void opened (uint32_t peer);
    void closed (uint32_t peer);
    void message(uint32_t peer, const uint8_t* d, size_t size);
    void tick();

  private:
    struct Peer final {
      bool        in    = false;
      std::string nick;
      uint64_t    world = 0;
      uint64_t    hero  = 0;
      };
    struct Mon final {
      uint64_t             world = 0;
      int64_t              dead  = 0; // unix time, 0 - alive
      uint32_t             owner = 0;
      std::vector<uint8_t> state;
      };

    void census(uint32_t peer, MultiReader& r);
    void release(uint64_t key, Mon& m);
    void sendOwner(uint32_t peer, uint64_t key, const Mon& m);
    void toWorld(uint64_t world, uint32_t except, const std::vector<uint8_t>& msg);
    void leave(uint32_t peer);
    void load();
    void store();

    std::string                       password, file;
    MultiLoot&                        loot;
    int64_t                           respawn = 3*60*60;
    Send                              send;
    Kick                              kick, trust;
    std::unordered_map<uint32_t,Peer> peers;
    std::unordered_map<uint64_t,Mon>  mon;
    bool                              dirty = false;
    int64_t                           stored = 0, checked = 0;
  };
