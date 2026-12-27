#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Small tcp transport: one background thread, whole messages in and out. Knows nothing about the game.
class NetLink final {
  public:
    enum class Type : uint8_t { Opened, Data, Closed };
    struct Event final {
      Type                 type = Type::Closed;
      uint32_t             peer = 0;
      std::vector<uint8_t> data;
      std::string          text; // reason of closing
      };

    NetLink();
    ~NetLink();

    bool host(uint16_t port, std::string& err);
    void connect(std::string address, uint16_t port); // result comes as an event of peer 1
    void close();

    void send(uint32_t peer, const std::vector<uint8_t>& msg);
    void kick(uint32_t peer);              // after everything, that is already queued
    void trust(uint32_t peer);             // accept long messages
    auto poll() -> std::vector<Event>;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
  };
