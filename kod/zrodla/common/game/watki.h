#pragma once

#include <Tempest/Vec>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/gamescript.h"

class Fabula;

// Gothic Saga: small stories. opowiesci/watki.txt: conditions and effects, opowiesci/<version>/watki.txt: words
class Watki final {
  public:
    Watki(GameScript& owner, Fabula& story);

    void    tick();
    void    save(Serialize& fout) const;
    void    load(Serialize& fin);

    void    addChoices(Npc& npc, Npc& player, std::vector<GameScript::DlgChoice>& out);
    bool    exec      (const GameScript::DlgChoice& dlg, Npc& player, Npc& npc);

    int32_t flag   (std::string_view name) const;
    void    setFlag(std::string_view name, int32_t v);
    size_t  size() const { return blocks.size(); }
    // names of fulfilled "typ=postep" blocks: people around are talking about them
    auto    progress() const -> std::vector<std::string>;
    // names of fulfilled "typ=stan" blocks without S_: texts of the companion depend on them
    auto    states() const -> std::vector<std::string>;
    // names of everything in the file, that game doesn't know
    int32_t verify() const;
    // script function of dialog option, for tests
    uint32_t choiceId(std::string_view id) const;

    static void parse(const std::u16string& path, const std::function<void(std::string_view id, std::string_view key, std::string_view val)>& fn);
    static auto logicPath() -> std::u16string;
    static auto lineId(std::string_view block, bool hero, std::string_view voice, size_t nr) -> std::string;

    // beast, that some thread waits for
    bool    isWatched(const Npc& npc) const;

  private:
    enum : uint32_t { F_Base = 0x71000000 };

    struct Line {
      bool        hero = false;
      std::string id;
      };
    struct Block {
      std::string              id;
      std::vector<size_t>      npc;
      std::string              option;
      std::string              voice = "00";
      std::vector<Line>        lines;
      std::vector<std::string> cond;
      std::vector<std::string> effect;
      std::vector<std::string> choice;
      std::vector<std::string> keep;
      std::vector<std::string> hide;           // filter: only these options
      std::string              topic, entry, print;
      bool                     always = false; // may be repeated
      bool                     sub    = false; // only as a choice of other block
      bool                     tick   = false; // without a dialog
      bool                     filter = false; // hides original options of npc
      bool                     topicOfTalk = false; // progress of the story, see progress()
      bool                     state  = false; // state of the world, see states()
      bool                     finish = false; // closes the topic
      int32_t                  sort   = 30;
      };
    struct Order {
      std::string cmd;
      int32_t     visit = 0;
      };
    struct Watch {
      std::string world;
      std::string name;
      };

    void    loadFile();
    bool    check (const Block& b) const;
    bool    check (std::string_view cond) const;
    int32_t value (std::string_view name) const;
    void    apply (const Block& b);
    void    effect(std::string_view cmd);
    bool    perform(const Order& o);
    void    settle(Npc& npc, std::string_view point, std::string_view state);
    Npc*    findAlive(size_t instance) const;
    bool    isDead(size_t instance) const;
    bool    isNamed(const Npc& npc, std::string_view id) const;
    int32_t countByName(std::string_view id) const;
    bool    isDone(const Block& b) const;
    auto    find(std::string_view id) const -> const Block*;
    auto    worldName() const -> std::string;

    GameScript&                              owner;
    Fabula&                                  story;
    std::vector<Block>                       blocks;
    zenkit::IInfo                            menu;

    std::map<std::string,int32_t,std::less<>> flags;
    std::vector<Order>                       orders;
    std::vector<Watch>                       watch;
    std::string                              lastWorld;
    int32_t                                  visit    = 0;
    uint64_t                                 nextTick = 0;
  };
