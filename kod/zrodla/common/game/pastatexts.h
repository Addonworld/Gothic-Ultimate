#pragma once

#include <atomic>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Gothic Saga: replacement lines of dialogs, from <part>/pasty/kwestie/*.txt and <story>/kwestie/*.txt
class PastaTexts final {
  public:
    PastaTexts();

    bool     has(std::string_view id) const;
    auto     find(std::string_view id) const -> const std::string*;
    bool     loadVoice(std::string_view id, std::vector<uint8_t>& bytes) const;
    size_t   size() const { return lines.size(); }

    // lines with several versions (ID, ID#2, ...) are drawn from a shuffled deck, small talk from one deck per voice
    auto     variant(std::string_view id) const -> std::string;
    void     spoken (std::string_view id) const;

    // chapter 0 of Khorinis: barrier stands, people have other lines, from <part>/pasty_rozdzial0
    static void     setChapterZero(bool z) { chapterZero = z; }

    static uint32_t readTime(std::string_view text);
    // game fonts are cp1250
    static auto     toCp1250(std::string_view utf8) -> std::string;
    static auto     toUtf8  (std::string_view cp1250) -> std::string;

  private:
    struct Deck {
      std::vector<std::string> ids;
      size_t                   at = 0;
      };

    // separate file or part of the pack
    struct Voice {
      std::u16string path;
      uint32_t       offset = 0;
      uint32_t       size   = 0;
      };

    using Lines  = std::unordered_map<std::string, std::string>;
    using Voices = std::unordered_map<std::string, Voice>;

    void     loadSet (const std::u16string& root);
    void     loadPack(const std::u16string& path);
    void     loadFile(const std::u16string& path);
    void     loadStories(const std::u16string& path);
    void     makeDecks();
    auto     findVoice(std::string_view id) const -> const Voice*;
    bool     hasVoice(std::string_view key) const;
    auto     findDeck(std::string_view id) const -> Deck*;

    Lines                                        lines,  lines0;
    Voices                                       voices, voices0;
    static std::atomic_bool                      chapterZero;
    mutable std::unordered_map<std::string,Deck> decks;
    mutable std::mt19937                         rnd{std::random_device{}()};
    };
