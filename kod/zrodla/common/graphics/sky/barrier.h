#pragma once

#include <Tempest/VertexBuffer>
#include <Tempest/IndexBuffer>
#include <Tempest/Encoder>
#include <Tempest/Vec>

#include <cstdint>
#include <vector>

#include "resources.h"

class SceneGlobals;
class GameSession;
class Npc;

// Gothic Saga: magic barrier over the colony. Shape comes from the mesh of the original game, look is made by shader
class Barrier final {
  public:
    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals& scene);

    // hero, who goes through the barrier, gets a shock. Every frame, only when game is not paused
    void tick(uint64_t dt);

    // before the graphics device is closed
    void release();

    static Barrier& inst();
    // -1 - no barrier in this world
    static bool     isStanding(const GameSession& game);

  private:
    struct Bolt {
      Tempest::Vec3 a, b;
      float         seed  = 0;
      uint64_t      start = 0, len = 0;
      };

    void  load();
    float depthOutside(const Tempest::Vec3& pos) const; // distance behind the wall, negative inside
    void  shot(uint64_t now, bool sound);

    Tempest::VertexBuffer<Resources::Vertex> vbo;
    Tempest::IndexBuffer<uint32_t>           ibo;
    std::vector<Tempest::Vec2>               ring;
    bool                                     loaded = false;

    const void* session  = nullptr;
    float       power    = 0;    // 0..1
    float       fall     = 0;
    bool        stood    = false;
    bool        visible  = false;
    uint64_t    time     = 0;
    uint64_t    nextShot = 0, nextSound = 0, nextHit = 0, nextWarn = 0;
    size_t      boltId   = 0;
    Bolt        bolt[2];
  };
