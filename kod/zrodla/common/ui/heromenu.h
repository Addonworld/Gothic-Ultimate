#pragma once

#include <Tempest/Widget>
#include <Tempest/Event>

#include <string>
#include <vector>

#include "game/herolook.h"

class Npc;

// Gothic Saga: F6 - walk and poses of the hero; in the network game also his look
class HeroMenu : public Tempest::Widget {
  public:
    HeroMenu();

    bool isActive() const { return page!=Closed; }
    void open();
    void openLook();
    void close();
    void tick(bool uiFree); // each frame, also when game is paused

    void keyDownEvent(Tempest::KeyEvent& e) override;

  protected:
    void paintEvent(Tempest::PaintEvent& e) override;

  private:
    enum Page : uint8_t { Closed, Main, Look, Trade };
    enum Kind : uint8_t { Walk, ToLook, Pose, Sex, Skin, Face, Head, Body, Fat, Height, Random, Done, ToTrade, Ally, Ready, Thing };
    struct Row {
      Kind        kind = Pose;
      std::string name;
      size_t      pose = 0;
      std::string thing;          // Thing: symbol in scripts
      uint32_t    have = 0;
      };

    Npc*        hero() const;
    HeroLook&   look() const;
    void        setup(Page p);
    void        change(int dir);
    void        offer(Row& r, int64_t count);
    uint32_t    offered(const Row& r) const;
    void        paintOffer(Tempest::Painter& p, int x, int y, int dw, float scale);
    void        activate();
    void        leaveLook(bool keep);
    std::string valueOf(const Row& r) const;
    void        refresh();

    Page             page   = Closed;
    size_t           cursor = 0;
    float            turn   = 0;
    bool             first  = false; // opened by the game, not by the player
    std::vector<Row> rows;
    uint32_t         other  = 0;     // player, who stands next to the hero

    HeroLook         before;
    struct {
      std::string body, head;
      int32_t     vHead = 0, vTeeth = 0, vColor = 0, bdColor = 0;
      float       fat = 0;
      Tempest::Vec3 scale;
      }              orig;           // of the hero, whose look was never changed

    uint64_t         worldId = 0;
    const Npc*       dressed = nullptr;
  };
