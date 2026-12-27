#pragma once

#include <Tempest/Device>
#include <cstdint>

namespace GpuInfo {
  // Gothic Saga: how much graphics the computer can take; for default settings
  enum class Tier : uint8_t {
    Low,    // integrated
    Medium, // no ray tracing, or little memory
    High,
    Max     // ray tracing, mesh shaders and 12 GB+
    };

  uint64_t videoMemory(const char* name); // bytes, 0 if unknown
  Tier     tier(const Tempest::Device::Props& gpu);
  }
