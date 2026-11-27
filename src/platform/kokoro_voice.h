#pragma once
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>
#include "core/kokoro_catalog.h"

namespace buddy::kokoro {
// Start the packaged narrator and collect a complete WAV. A stop request terminates synthesis.
std::vector<std::uint8_t> synthesize(const std::filesystem::path& bundle, const std::filesystem::path& pack,
                                     const Voice& voice, int rate, const std::string& text, std::stop_token stop);
class Narrator {
public:
    Narrator(std::filesystem::path bundle, std::filesystem::path library, std::function<void(std::string)> report);
    void configure(std::string voice, int rate);
    void set_muted(bool muted);
    void speak(std::string text);
    void stop();
private:
    std::filesystem::path bundle_, library_;
    std::function<void(std::string)> report_;
    std::string voice_{default_voice};
    int rate_ = 0;
    bool muted_ = false;
    std::jthread worker_;
};
}  // namespace buddy::kokoro
