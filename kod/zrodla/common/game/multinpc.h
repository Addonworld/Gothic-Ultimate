#pragma once

#include <Tempest/Vec>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// skill of a player in fight: his blow is counted by the computer of the other one
struct MultiSkill final {
  int32_t                str = 0, dex = 0;
  std::array<int32_t,4>  hit = {}, val = {}; // one hand, two hands, bow, crossbow
  };

// what network knows about a character; Npc::multi() is null for everyone, who is not shared
struct MultiNpc final {
  enum Kind : uint8_t {
    Local,  // this computer moves it
    Avatar, // other player
    Puppet, // monster, moved by computer of other player
    };
  struct Layer final {
    std::string name;
    uint32_t    age = 0;
    int32_t     bs  = 0;
    uint8_t     comb = 0;
    };

  Kind               kind   = Local;
  uint64_t           key    = 0;  // shared monster, 0 - not a monster
  uint32_t           player = 0;  // Avatar: who
  bool               dead   = false;
  bool               aimed  = false; // Avatar: last shot was aimed at the hero of this computer
  bool               credit = false; // hero of this computer has wounded it
  bool               hasPos = false;
  Tempest::Vec3      pos    = {};
  float              rot    = 0;
  uint8_t            ws     = 0;
  bool               fresh  = false;
  uint16_t           combo  = 0;
  std::string        holdSlot; // Avatar: bone with a thing
  bool               pet    = false;      // Avatar: creature, summoned by that player
  size_t             spell  = size_t(-1); // Avatar: rune in the hand
  uint8_t            invest = 0;          // Avatar: how much mana is in the spell
  bool               spellNew = false;
  int32_t            castId    = -1;      // last spell, it was casting: scripts ask for it, when the spell hits
  int32_t            castLevel = 0;
  std::vector<Layer> layers;
  };
