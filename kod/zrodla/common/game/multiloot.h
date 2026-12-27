#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/herolook.h"

class Serialize;

// part of a save: who is this hero in the network game, and what is already settled with him
struct MultiHero final {
  uint64_t                      id = 0;   // 0 - not known yet
  std::set<uint64_t>            applied;  // robberies, that this hero already remembers
  std::map<std::string,uint64_t> debt;    // things, that were taken from the hero later, than they were found in this save
  HeroLook                      look;    // also in the game for one player: walk

  void load(Serialize& fin);
  void save(Serialize& fout) const;
  };

// one hero has beaten the other one and has taken everything
struct MultiRobbery final {
  using Item = std::pair<std::string,uint32_t>;

  uint64_t          id     = 0;
  int64_t           time   = 0;
  int32_t           part   = 0; // of the saga
  bool              trade  = false; // nobody was beaten: both have agreed to it
  uint64_t          victim = 0, robber = 0;
  std::string       victimNick, robberNick;

  static constexpr int32_t Trade = 16; // added to the number of the part in files and messages
  std::vector<Item> items;
  };

// List of all robberies, one line of a text file for each; nothing is ever removed from it.
// Save is a photo of the past: whatever is missing there, is done once again after loading.
class MultiLoot final {
  public:
    void load(std::string file);
    bool add(const MultiRobbery& r); // false, if it is already known
    auto all() const -> const std::vector<MultiRobbery>& { return list; }

    static uint64_t random();

  private:
    std::string               file;
    std::vector<MultiRobbery> list;
    std::set<uint64_t>        ids;
  };
