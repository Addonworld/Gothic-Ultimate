#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/Painter>
#include <Tempest/Vec>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "game/multiloot.h"
#include "game/multinpc.h"
#include "utils/netlink.h"

class Npc;
class World;
class MultiServer;
struct MultiReader;


class Multi final {
  public:
    static Multi& inst();

    static constexpr uint16_t DefaultPort  = 47512;
    static constexpr uint32_t Protocol     = 4;
    static constexpr size_t   MaxPlayers   = 8;

    void setup();                // reads command line
    void shutdown();
    bool isActive() const { return mode!=Off; }

    void tick(bool gameRuns);    // each frame, also while loading
    void paint(Tempest::Painter& p, const Tempest::Matrix4x4& vp, int w, int h, float scale);

    // called by Npc
    void onPuppetHurt(Npc& npc, Npc* by, int32_t value);
    void onAvatarHurt(Npc& avatar, Npc& by);
    void onBeaten(Npc& by); // hero of this computer has lost
    void onShot(Npc& by, const Npc* target, size_t item, bool spell, int level);
    void onCast(Npc& by, const Npc* target, size_t item); // light, healing, rain of fire...
    Npc* avatar(uint32_t id);

    void onCredit(Npc& monster);  // hero has wounded it: allies get experience too

    // alliance: both have to want it
    enum class Ally : uint8_t { None, Asked, Invited, Both };
    Ally        ally(uint32_t id) const;
    bool        isAlly(const Npc& avatar) const;
    void        setAlly(uint32_t id, bool yes);

    // trade: both offers are visible for both; things change the owner, when both agree
    struct Goods final {
      std::string name;           // symbol in scripts
      std::string title;          // cp1250
      uint32_t    count = 0;
      };
    struct Trade final {
      uint32_t           peer = 0;
      bool               here = false, there = false;
      uint32_t           rev  = 0, revThere = 0;
      bool               ready = false, readyThere = false;
      std::vector<Goods> mine, theirs;
      };
    uint32_t     playerNear() const; // 0 - nobody
    std::string  nickOf(uint32_t id) const;
    const Trade& trade() const { return deal; }
    auto         goods() -> std::vector<Goods>; // what can be given away
    void         tradeStart(uint32_t id);
    void         tradeOffer(const Goods& g);
    void         tradeReady(bool yes);
    void         tradeCancel();

    std::string describe();      // for tests
    Npc*        nearestShared(); // for tests
    Npc*        nearestPlayer(); // for tests

  private:
    enum Mode : uint8_t { Off, Host, Join };

    struct Player final {
      std::string nick;
      uint64_t    world = 0;
      Npc*        npc   = nullptr;
      uint64_t    hero  = 0;
      int32_t     hp = 1, hpMax = 1;
      std::string wear[4];
      std::string hold, holdSlot;
      std::string form;            // beast, that he has turned into
      std::string spell;
      uint8_t     invest = 0;
      size_t      cast   = size_t(-1); // last spell, that is not a missile
      uint64_t    castAt = 0;
      std::unordered_map<uint32_t,Npc*> pets;
      HeroLook    look;
      bool        ally = false;    // he wants to be an ally of this hero
      };

    enum class Talk : uint8_t { Ally=1, Credit, TradeAsk, TradeOffer, TradeReady, TradeCancel, TradeDone };
    void talk(uint32_t whom, Talk t, const std::vector<uint8_t>& body={});
    void onTalk(uint32_t who, MultiReader& r);
    void tickAllies();
    void storeAllies();
    void tickTrade(World& w);
    void commitTrade(World& w);

    struct Mon final {
      Npc*        npc    = nullptr;
      size_t      inst   = 0;
      std::string wp;
      uint32_t    owner  = 0;      // 0 - nobody
      bool        dead   = false;
      bool        respawn = false; // waits, until hero goes away
      uint64_t    claimed = 0;
      uint64_t    sent    = 0;
      uint64_t    sum     = 0;
      };

    void send(const std::vector<uint8_t>& msg);
    void onMessage(const std::vector<uint8_t>& msg);
    void onOffline(const std::string& why);
    void notify(std::string_view utf8);

    void tickHero(World& w);
    void robHero(World& w);
    void applyLoot(World& w, const MultiRobbery& r);
    uint32_t takeItem(World& w, const std::string& name, uint32_t count);

    void enterWorld(World& w);
    void leaveWorld();
    void scan(World& w);
    bool isShared(Npc& npc);
    void findStory();

    void sendPlayer(World& w);
    void sendMonsters(World& w);
    void sendReleases();

    void applyPlayer(uint32_t id, uint64_t world, const uint8_t* d, size_t size);
    void applyMonster(Mon& m, const uint8_t* d, size_t size);
    void applyDeath(Mon& m, bool silent);
    void applyRespawn(World& w, Mon& m, bool force);
    void dropAvatar(Player& p);
    void sendPets(World& w);
    void applyPets(uint32_t id, MultiReader& r);
    void dropPets(Player& p);
    Npc* addAvatar(World& w, uint32_t id, size_t inst, const Tempest::Vec3& pos, bool pet);
    void sendShot(Npc& by, const Npc* target, size_t item, uint8_t kind, int level);
    static auto packBody(Npc& n) -> std::vector<uint8_t>;

    Mode                                 mode = Off;
    NetLink                              net;
    std::vector<std::vector<uint8_t>>    inbox;
    std::vector<std::string>             notices;
    std::unique_ptr<MultiServer>         server;
    std::string                          nick, address, password;
    uint16_t                             port = DefaultPort;

    uint32_t                             myId     = 0;
    bool                                 online   = false;
    bool                                 refused  = false;
    bool                                 linkUp   = false;
    uint64_t                             retry    = 0;
    uint64_t                             started  = 0;

    uint64_t                             worldSerial = 0;
    uint64_t                             worldKey    = 0;
    std::unordered_map<uint32_t,Player>  players;
    std::unordered_map<uint64_t,Mon>     monsters;
    std::unordered_map<const Npc*,bool>  seen;      // Npc never leaves memory, before world does
    std::unordered_map<size_t,bool>      story;     // symbols, that scripts ask about
    int                                  storyPart = 0;
    size_t                               excluded  = 0;
    std::map<std::string,size_t>         excludedNames;

    MultiLoot                            loot;
    std::set<uint64_t>                   fresh;             // robberies and trades, that happen right now
    std::set<std::pair<uint64_t,uint64_t>> allies;          // my hero, hero of the ally
    uint64_t                             nextAllies = 0;
    Trade                                deal;
    uint32_t                             askedBy  = 0, askedRev = 0;
    std::string                          saveTitle;
    uint64_t                             heroSent  = 0;     // hero, that server knows about
    uint32_t                             beatenBy  = 0;
    bool                                 needSave  = false;
    uint64_t                             nextHero  = 0, debtSaid = 0;

    std::unordered_map<const Npc*,uint32_t> myPets;
    uint32_t                             petId   = 0;
    bool                                 petsOut = false;   // others know about some
    uint64_t                             nextPets = 0;

    uint64_t                             nextPlayer = 0, nextMonsters = 0, nextScan = 0;
  };
