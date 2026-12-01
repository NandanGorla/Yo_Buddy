#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>
#include "core/kokoro_catalog.h"

namespace buddy::kokoro {
class Session;
// Start the packaged narrator and collect a complete WAV. A stop request terminates synthesis.
std::vector<std::uint8_t> synthesize(const std::filesystem::path& bundle, const std::filesystem::path& pack,
                                     const Voice& voice, int rate, const std::string& text, std::stop_token stop);
class Narrator {
public:
    Narrator(std::filesystem::path bundle, std::filesystem::path library, std::function<void(std::string)> report);
    ~Narrator();
    void configure(std::string voice, int rate);
    void set_muted(bool muted);
    // Load the local engine while the chat model is answering. Never plays audio.
    void prepare();
    // Completion runs on the worker after playback, or with false on failure. Stop suppresses it.
    void speak(std::string text, std::function<void(bool)> finished = {}, std::string next = {});
    void stop();
private:
    bool ensure_session();
    std::filesystem::path bundle_, library_;
    std::function<void(std::string)> report_;
    std::string voice_{default_voice};
    int rate_ = 0;
    bool muted_ = false;
    std::unique_ptr<Session> session_;
    std::string prepared_text_, prepared_pcm_;
    std::jthread worker_;
};
}  // namespace buddy::kokoro
