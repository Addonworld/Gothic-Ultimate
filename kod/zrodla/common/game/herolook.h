#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

class Npc;

// Look and walk of the hero, chosen by the player. Goes to the save and to the other players as plain bytes
struct HeroLook final {
  static constexpr size_t Size = 10;

  uint8_t asked  = 0;  // creator was already shown
  uint8_t custom = 0;  // 0 - look of the original hero
  uint8_t female = 0;
  uint8_t skin   = 1;  // pale, normal, latin, dark
  uint8_t face   = 18; // number of the texture in part 2, same one in both parts
  uint8_t head   = 0;
  uint8_t body   = 1;  // men: body, women: dress, that is worn without an armor
  uint8_t fat    = 2;
  uint8_t height = 2;
  uint8_t walk   = 0;

  bool operator == (const HeroLook& l) const = default;

  void clean();        // makes every value a possible one
  void apply(Npc& npc) const;
  void applyWalk(Npc& npc) const;

  static auto faces (bool female, uint8_t skin) -> std::vector<uint8_t>;
  static auto heads (bool female) -> const std::vector<const char*>&;                // names for the menu
  static auto bodies(bool female, uint8_t skin) -> std::vector<const char*>;
  static auto walks () -> const std::vector<const char*>&;
  static bool hasWalk(uint8_t walk); // is there such one in this part

  // women have own cut of some armors
  static std::string_view armorFor(bool female, std::string_view asc);
  };
static_assert(sizeof(HeroLook)==HeroLook::Size);
