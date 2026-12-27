#pragma once

#include <Tempest/Sound>

#include <cstdint>
#include <condition_variable>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "pastatexts.h"

namespace zenkit { class CutsceneLibrary; }

class AsyncSpeech final {
  public:
    explicit AsyncSpeech(const zenkit::CutsceneLibrary& dialogs);
    ~AsyncSpeech();

    void setViewTimePerChar(float v) { viewTimePerChar = v>0.f ? v : 550.f; }
    void tick(uint64_t now);

    auto             messageSound(std::string_view id, bool sync = false) const -> std::shared_ptr<const Tempest::Sound>;
    std::string_view messageByName(std::string_view id) const;
    uint32_t         messageTime(std::string_view id) const;
    uint32_t         messageTimeCached(std::string_view id) const;
    uint32_t         messageTextTime(std::string_view text) const;

    auto             variant(std::string_view id) const { return pasty.variant(id); }
    void             spoken (std::string_view id) const { pasty.spoken(id); }

  private:
    struct Entry {
      std::string                           id;
      std::shared_ptr<const Tempest::Sound> sound;
      uint64_t                              lastUse = 0;
      bool                                  loading = false;
      };

    uint32_t silentTime(std::string_view id) const;
    void run();
    auto load(Entry& entry, std::vector<uint8_t>& bytes) const -> std::shared_ptr<const Tempest::Sound>;

    const zenkit::CutsceneLibrary& dialogs;
    const PastaTexts               pasty;
    uint64_t                       gameTime        = 0;
    float                          viewTimePerChar = 550.f;

    mutable std::mutex                                sync;
    mutable std::condition_variable                   wake;
    mutable std::list<std::shared_ptr<Entry>>         entries;
    mutable std::unordered_map<std::string, uint32_t> durations;
    bool                                              stopped = false;
    std::thread                                       worker;
    };
