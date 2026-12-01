#pragma once
#include "providers/elevenlabs.h"
#include <deque>
#include <thread>

namespace buddy::elevenlabs {
class Player {
public:
    Player(IHttpTransport& http, std::function<void(std::string)> report)
        : http_(http), report_(std::move(report)) {}
    void speak(std::string key, std::string voice, std::string text, std::function<void(bool)> finished = {});
    void stop();
    void clear();
private:
    struct Clip { std::string voice, text, pcm; };
    IHttpTransport& http_;
    std::function<void(std::string)> report_;
    std::deque<Clip> lesson_clips_;
    std::jthread worker_; // joined before the cache and callbacks are destroyed
};
}
