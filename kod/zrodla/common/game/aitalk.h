#pragma once

#include <Tempest/Event>
#include <Tempest/Painter>
#include <Tempest/SoundDevice>
#include <Tempest/SoundEffect>

#include <deque>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "aibridge.h"

class Npc;
class World;

// Gothic Saga: free conversation with npc's(keyboard or microphone) and actions, that npc decide to do
class AiTalk final {
  public:
    AiTalk();
    ~AiTalk();

    void onNewGame();
    void onLoadGame(std::string_view slot);
    void onSaveGame(std::string_view slot);
    void onWorldLoaded();
    void onSessionClosed();

    bool isTyping() const { return typing; }
    bool isOn() const { return bridge.isStarted(); }
    bool isActive() const { return typing || micOn || npc!=nullptr; }

    // return true, if event is consumed
    bool keyDown  (const Tempest::KeyEvent& e, Npc* focus, bool uiFree);
    bool keyRepeat(const Tempest::KeyEvent& e);
    bool keyUp    (const Tempest::KeyEvent& e);

    void tick (uint64_t dt, bool inDialog);
    void paint(Tempest::Painter& p, const Tempest::Rect& area, float scale, Npc* focus);

    void ask  (Npc& to, std::string_view text);
    // window of trade, set by MainWindow
    std::function<bool(Npc& pl, Npc& trader)> onTrade;
    std::function<bool()>                     isTrading;

    // command: FOLLOW, LEAD, HELP, ATTACK, STOP, TRADE, SWAP, PAY, BEAT, HUNT, WAIT, GO, CARRY, FETCH, DISTRACT, PEACE, HEAL. target: "WP:<point>" or a name
    bool execute(Npc& who, std::string_view command, std::string_view target, std::string_view label);
    bool hasMode(const Npc& who) const;
    bool hasAnswer() const { return answers>0; }
    int  barkCount() const { return barksSaid; }
    // tells companion, what hero did; 'talk' - somebody may comment it
    auto listeners(float dist) const -> std::string;
    void deed(std::string_view tag, std::string_view detail, bool talk, const Npc* who = nullptr);
    void tickStory(bool first);

  private:
    // starting from Wait: tasks, that npc does alone
    enum class Mode : uint8_t { Follow, Lead, Wait, Beat, Go, Carry, Fetch, Distract };
    struct Order {
      std::string inst;
      Mode        mode = Mode::Follow;
      std::string point, label;  // point: waypoint or instance of a person
      std::string home;          // where to bring a person to
      uint64_t    offState = 0;
      uint64_t    lost     = 0;
      uint64_t    age      = 0;
      uint64_t    walkNext = 0;
      int         phase    = 0;
      int         tries    = 0;
      };
    struct Phrase {
      std::string    txt;
      std::u16string file;
      };
    // short remark of a person nearby, outside of conversation
    struct Bark {
      std::string    inst, txt;
      std::u16string file;
      };
    struct Watch {
      bool        valid     = false;
      bool        weapon    = false;
      bool        wounded   = false;
      bool        down      = false;
      bool        inAir     = false;
      int         level     = 0;
      int         chapter   = 0;
      uint32_t    guild     = 0;
      size_t      armor     = 0;
      uint32_t    items     = 0;
      const void* mob       = nullptr;
      std::string room, winner;
      const Npc*  winnerNpc = nullptr;
      std::vector<std::pair<size_t,uint8_t>> quests; // entries and status, already told to companion
      int         jumps     = 0;
      uint64_t    jumpsFrom = 0;
      std::unordered_map<const Npc*,uint8_t> people;
      };
    struct Action {
      std::string command, target, label;
      };

    void        start(Npc& to);
    void        cancel(bool notify);
    void        finish();
    void        process(const std::vector<std::string>& msg);
    void        give(Npc& from, std::string_view item, size_t count);
    void        tickSpeech();
    void        hold(Npc& who, std::string_view anim);
    void        unhold();
    void        tickHold();
    void        tickOrders(uint64_t dt);
    void        tickWorld(uint64_t dt);
    void        tickBarks(bool allowed);
    static bool isFemale(Npc& who);
    enum class Task : uint8_t { Active, Done };
    Task        tickTask(Order& o, Npc& who);
    bool        startTask(Npc& who, Mode m, std::string_view target, std::string_view label);
    void        walkTo(Order& o, Npc& who, const Tempest::Vec3& to, Npc* person);
    void        face(Npc& who, Npc& to);
    Npc*        findPerson(Npc& who, std::string_view name) const;
    bool        swap(Npc& who, std::string_view get, std::string_view put);
    void        note(const Npc& who, const std::string& cp1250);
    void        tickTrade();
    static bool isCalm(const Npc& who);
    static auto modeName(Mode m) -> const char*;
    bool        applyOrder(Npc& who, const Order& o);
    void        release(Npc& who);
    Npc*        findEnemy(Npc& who) const;
    std::string context(Npc& to) const;
    void        status(std::string_view text, uint64_t time);

    static auto instanceName(const Npc& who) -> std::string;

    AiBridge              bridge;
    Tempest::SoundDevice  device;
    Tempest::SoundEffect  voice;

    Npc*                  npc    = nullptr;
    bool                  typing = false;
    bool                  micOn  = false;
    bool                  ready  = false;
    bool                  held   = false;
    int                   helloPart = 0;
    bool                  ended  = false;
    int                   answers = 0;
    std::string           input;                // cp1250
    std::string           subtitle, heroText;   // cp1250
    std::string           statusText;
    uint64_t              statusEnd = 0, phraseEnd = 0, heroEnd = 0, micStart = 0, holdNext = 0, ordersNext = 0, idleEnd = 0;
    std::deque<Phrase>    phrases;
    std::vector<Action>   actions;
    std::vector<Order>    orders;
    std::vector<uint32_t> downKeys;
    std::string           tradeInst;

    Watch                 watch;
    std::unordered_map<std::string,int> progressSaid;
    std::string           talkInst;               // last partner of a story dialog
    uint64_t              talkEnd  = 0;
    bool                  wasTalk  = false;
    std::deque<Bark>      barks;
    Tempest::SoundEffect  barkVoice;
    std::string           barkName, barkText;   // cp1250
    std::string           barkInst;
    uint64_t              barkEnd = 0, barkNext = 0, idleNext = 0, watchNext = 0;
    std::unordered_map<std::string,uint64_t> tagNext;
    int                   barksSaid = 0;
    std::mt19937          rnd{std::random_device{}()};

    std::string           pendingSlot;
    bool                  pendingNew = false;
  };
