#pragma once

#include <array>
#include "game/multiloot.h"
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class Npc;
class GameSession;

// Gothic Saga: hero data, that travels between part 1 and part 2.
// Item symbols/instances of the two games have nothing in common, so only plain values are stored here.
class SagaHero final {
  public:
    struct Itm {
      std::string sym;           // script instance, upper case
      std::string colony;        // same item in part 1; only for hero of part 2
      std::string name;          // display name
      int32_t     count    = 1;
      int32_t     mainFlag = 0;
      int32_t     flags    = 0;
      int32_t     value    = 0;
      int32_t     damage   = 0;
      int32_t     prot     = 0;
      bool        equipped = false;
      uint8_t     slot     = 255;
      };

    struct Quest {
      std::string name, last;
      uint8_t     status  = 1;
      bool        mission = true;
      };

    // NOTE: takes off equipment of the hero, to get attributes without item-bonuses
    static SagaHero capture(GameSession& game);
    // Merge: Khorinis was visited before, and has own things of the hero
    enum class Mode : uint8_t { Finale, Pass, MergeFinale, MergePass };
    void            apply  (GameSession& game, Mode mode = Mode::Finale) const;
    // part 1: hero comes back to the colony
    void            applyColony(GameSession& game) const;

    int32_t                 level=0, exp=0, expNext=0, lp=0;
    std::array<int32_t,8>   atr={};
    std::array<int32_t,12>  talent={};
    std::array<bool,8>      trophy={}; // same order as in sagaTrophy
    std::vector<Itm>        items;
    std::vector<Quest>      quests;
    std::array<int32_t,4>   hitChance={};
    std::vector<std::string> travels;  // items of the other part, that have a counterpart in this one; sorted
    int64_t                 hour=8, minute=0;
    std::array<int32_t,2>   chapters={}; // colony, Khorinis
    MultiHero               multi;
    int32_t                 camp=0;      // 1 - old camp, 2 - new camp, 3 - brotherhood; only for hero of part 1
    std::vector<std::string> fallen;     // see GameSession::fallenPeople

    // variables of scripts: things and crafts of one part have a copy with own variables in the other one
    std::unordered_map<std::string,std::vector<int32_t>> vars;
    void                    applyVars(GameSession& game) const;
    // Khorinis learns, whom hero has seen dead and where he belonged
    void                    applyPast(GameSession& game) const;
  };

namespace Saga {
  // part(1 or 2) of a save file; 0 if file is not readable
  int savePart(std::string_view file);
  // part of most recent save; 1 if there are no saves
  int lastPlayedPart();

  // person of the colony, who lives in part 2 too; empty for others
  std::string_view personOf(std::string_view instance);

  // things, that are the same in both games, but have a copy of their own: (name in part 1, name in part 2). Scripts count them together
  const std::vector<std::pair<std::string_view,std::string_view>>& sharedItems();

  // The pass: way out of the colony, at same place as in part 2
  enum class Pass : uint8_t { Away, Near, Leave };
  Pass passState(const Npc& hero);
  // in part 1 there is no path to the tunnel, only bare rock: hero gets a rune, once per game
  void hideRune(GameSession& game);  // rune of the pass waits in a chest of the stone fortress
  void testRunes(GameSession& game); // both runes for the one, who has file testy.txt next to the game
  // hidden chapter: Sleeper is defeated, barrier has fallen. No title on the screen
  enum { ChapterFallen = 7 };
  void closeChapter(GameSession& game);
  void arriveByPass(GameSession& game, bool first);

  // whole game of one part, in format of a save file: the other part carries it, while hero can go back and forth
  using Snapshot = std::shared_ptr<const std::vector<uint8_t>>;
  Snapshot snapshot(GameSession& game);
  std::unique_ptr<GameSession> restore(const Snapshot& s);
  // game of part 2, that was started before the barrier has fallen
  bool     isColonyOpen(const GameSession& game);
  // for saves without snapshot: last save, that was made at the exit of the colony
  Snapshot findColony();
  std::string_view passSaveName();

  auto toKhorinis(const SagaHero& hero, const Snapshot& colony, const Snapshot& khorinis, bool byPass, const std::string& world) -> std::unique_ptr<GameSession>;
  auto toColony  (const SagaHero& hero, const Snapshot& colony, const Snapshot& khorinis) -> std::unique_ptr<GameSession>;
  }
