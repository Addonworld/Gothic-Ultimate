#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "game/gamescript.h"

class Fabula;

// Gothic Saga: what the castle does with the delivered ore: swords and armours from one smith,
// then patrols in the cleaned valley and trips to Khorinis. fabula/v<N>/zamek.txt: who and where
class Kuznia final {
  public:
    Kuznia(GameScript& owner, Fabula& story);

    void    tick(bool valley);
    void    save(Serialize& fout) const;
    void    load(Serialize& fin);
    // save of the time, when whole garrison had better equipment at once
    void    setLegacy();
    // size of a crate was changed in settings
    void    scaleOre(int32_t mul, int32_t div) { used = int32_t(int64_t(used)*mul/div); }

    int32_t swords()  const { return made[Sword];  }
    int32_t armours() const { return made[Armour]; }
    int32_t traded()  const { return made[Trade];  }
    // nuggets, that are left for the smith
    int32_t pool()    const;
    int32_t besiegers() const { return orcs; }
    bool    isClean() const { return clean>=0; }
    bool    isAway()  const;
    // what character knows about himself, for talks with ai
    auto    about(const Npc& npc) const -> std::string;
    // names in the file, that game doesn't know
    int32_t verify() const;

  private:
    enum Job  : int32_t { None, Sword, Armour, Trade, JobCount };
    enum Gear : int32_t { G_Sword=1, G_Armour=2, G_OldBoost=4, G_NewSword=8, G_NewArmour=16 };

    struct Config {
      int32_t share       = 10; // every n-th crate is for the smith
      int32_t swordOre    = 25;
      int32_t armourOre   = 50;
      int32_t swordTime   = 60;
      int32_t armourTime  = 120;
      int32_t from        = 8;
      int32_t to          = 20;
      int32_t protection  = 20;
      int32_t tradeLimit  = 2;
      int32_t tradeDays   = 3;
      int32_t orcs        = 10;
      int32_t leg         = 60;
      int32_t tripEvery   = 5;
      int32_t tripStay    = 2;
      };
    struct Patrol {
      std::vector<std::string> who;
      std::vector<std::string> route;
      std::string              home;
      int32_t                  at = -1; // not in a save: has to be applied again
      };

    void    loadFile();
    int64_t minutes() const;
    int64_t workTime(int64_t from, int64_t to) const;
    void    work(int64_t from, int64_t to);
    Job     pick();
    bool    finish(Job j);
    auto    next(int32_t gear, const std::vector<std::string>& list) const -> std::string;
    void    tickGear();
    void    equip(Npc& npc, int32_t& gear);
    void    tickSiege();
    void    tickPatrols();
    void    tickTrip(bool valley, bool enter);
    Npc*    find(std::string_view name) const;
    bool    isTrip(std::string_view name) const;
    bool    isFar(const Npc& npc, float dist) const;
    bool    isBusy(const Npc& npc) const;
    void    sheathe(Npc& npc);
    auto    nameOf(const Npc& npc) const -> std::string;

    GameScript&                               owner;
    Fabula&                                   story;
    Config                                    cfg;
    std::string                               smith, trader, home, city;
    std::vector<std::string>                  swordFor, armourFor, trip;
    std::vector<Patrol>                       patrols;
    size_t                                    sword1h = size_t(-1), sword2h = size_t(-1);

    std::map<std::string,int32_t,std::less<>> gear;   // Gear flags
    std::set<std::string,std::less<>>         fallen; // of the trip
    int32_t                                   made[JobCount] = {};
    int32_t                                   used    = 0;  // nuggets
    int32_t                                   job     = None;
    int32_t                                   done    = 0;  // minutes of current job
    int32_t                                   last    = -1; // time of last update, in minutes
    int32_t                                   tradeAt = -1;
    int32_t                                   clean   = -1; // since when valley is free

    int32_t                                   orcs     = -1;
    uint64_t                                  nextTick = 0, nextSiege = 0;
    std::string                               lastWorld;
  };
