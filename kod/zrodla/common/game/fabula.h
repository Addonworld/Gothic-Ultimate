#pragma once

#include <zenkit/addon/daedalus.hh>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/gamescript.h"
#include "game/kuznia.h"
#include "game/watki.h"

// Gothic Saga: additional story of part 2 - ore for Garond and the horde behind orcish palisade.
// Compiled scripts are not modified: dialog options are added on top of them.
class Fabula final {
  public:
    explicit Fabula(GameScript& owner);

    void   tick();
    void   save(Serialize& fout) const;
    void   load(Serialize& fin);

    void   addChoices(Npc& npc, Npc& player, std::vector<GameScript::DlgChoice>& out);
    bool   exec      (const GameScript::DlgChoice& dlg, Npc& player, Npc& npc);

    int32_t crates() const;
    int32_t crateSize() const { return cfg.crateSize; }
    // nuggets, that are still missing to the order of the king
    int32_t missing() const;
    int32_t hordeSize() const { return horde; }
    int32_t hordeAlive() const;
    bool    isHorde(const Npc& npc) const;
    bool    findGap(Tempest::Vec3& outside, Tempest::Vec3& inside) const;

    // folder "fabula", next to the executable
    static std::u16string basePath();
    // newest version of the files: fabula/v<number>/, or the one from fabula/numer.txt
    static std::u16string rootPath();
    // chosen kind of the story: opowiesci/czysta or opowiesci/pasty, name is in fabula/wybor.txt
    // switched off in launcher: [SAGA] bezHistorii=1
    static bool           isEnabled();
    static bool           isPastaStory();
    static std::u16string storyPath();
    Watki& stories() { return watki; }
    Kuznia& forge() { return kuznia; }
    // for tests
    void    setOre(int32_t nuggets, int32_t st) { ore = nuggets; stage = st; }

    // hero came to Khorinis, before part 1 is finished: barrier still stands
    bool    isBarrier() const { return barrier==1; }
    void    setBarrier(bool b);
    // does not depend on settings of the story
    bool    isColonyOpen() const { return barrier==1 || (barrier<0 && isEarlyVisit()); }
    // people, who are in the colony, while barrier stands
    auto    barrierPeople() -> const std::vector<uint32_t>&;
    bool    isHiddenInfo(size_t info) const;
    // chapter for the talks: 0 - barrier stands
    int32_t talkChapter() const;
    auto    progress() const -> std::vector<std::string>;

  private:
    friend class Watki;
    friend class Kuznia;

    enum Fn : uint32_t {
      F_Base  = 0x70000000,
      F_Ore,
      F_State,
      F_Horde,
      F_Sell1,
      F_Sell10,
      F_Sell100,
      F_Sell1000,
      F_Crate,
      F_AllCrates,
      F_Back,
      };

    struct Config {
      int32_t price     = 30;
      int32_t giftPrice = 10;
      int32_t giftXp    = 1;
      int32_t crateSize = 50;
      int32_t stage[4]  = {20,50,100,200};
      int32_t orcs      = 100;
      };

    using Args = std::initializer_list<std::pair<char,int32_t>>;

    void        loadConfig();
    std::string text(std::string_view id, Args args = {}) const;
    void        option(std::vector<GameScript::DlgChoice>& out, std::string_view id, Fn fn, int32_t sort);
    void        oreMenu(Npc& player);
    void        say(Npc& from, Npc& to, std::string_view id);
    void        journal(std::string_view topic, std::string_view entry, Args args = {});
    void        giveXp(int32_t xp);
    void        giveGold(Npc& player, int32_t count);
    int32_t     oreCount(const Npc& player) const;
    void        takeOre(Npc& player, int32_t count);
    void        sell(Npc& player, Npc& npc, int32_t count);
    void        pack(Npc& player, Npc& npc, int32_t count);
    void        advance(Npc& player, Npc& npc);
    void        reportHorde(Npc& player, Npc& npc);
    int32_t     giftSize(const Npc& player, bool all) const;
    void        spawnHorde();
    void        tickGap();
    void        tickBarrier();
    void        loadBarrier();
    bool        isEarlyVisit() const;
    auto        hordeNames() const -> std::array<std::string,3>;
    bool        isValley() const;
    int32_t     chapter() const;

    GameScript&   owner;
    Config        cfg;
    zenkit::IInfo menu;
    Watki         watki;
    Kuznia        kuznia;

    size_t        garond = size_t(-1);
    size_t        nugget = size_t(-1);
    size_t        colonyNugget = size_t(-1);

    int32_t       ore      = 0; // nuggets, collected by Garond
    int32_t       stage    = 0;
    int32_t       horde    = 0; // orcs inserted to the world
    int32_t       reported = 0; // 1 - half of the horde, 2 - all
    bool          started  = false;
    bool          spawned  = false;
    bool          gapMarked = false;

    int32_t       barrier  = -1; // -1 - not known yet: new game or old save
    std::vector<uint32_t> hiddenNpc, hiddenInfo;
    uint64_t      barrierTime = 0;
    // people, taken away from the valley: they come, when barrier falls
    struct Absent { uint32_t id = 0; std::string at; };
    std::vector<Absent> absent;
    void          tickAbsent();

    bool          gapUsed   = false; // hero has not moved away yet
    uint64_t      gapTime   = 0;
  };
