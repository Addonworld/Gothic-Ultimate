#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

// Gothic Saga: connection to local AI companion(ai/SagaMost.exe). Lines of tab-separated utf-8 fields
class AiBridge final {
  public:
    AiBridge();
    ~AiBridge();

    // starts the companion, if it's installed
    bool start();
    bool isStarted() const { return worker.joinable(); }

    void send(const std::vector<std::string>& fields);
    auto receive() -> std::vector<std::vector<std::string>>;

    // first line of each connection
    void setHello(std::vector<std::string> fields);

  private:
    void run();
    bool runCompanion();
    bool flush(uintptr_t sock);

    std::u16string                        exe;
    std::thread                           worker;
    std::atomic_bool                      exitFlg{false};

    std::mutex                            sync;
    std::string                           hello, outBuf;
    std::vector<std::vector<std::string>> in;
    void*                                 process = nullptr;
  };
