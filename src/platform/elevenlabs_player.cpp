#include "platform/elevenlabs_player.h"

#include <algorithm>
#include <chrono>
#include "platform/pcm_output.h"
#include "core/caption.h"
#include "core/text.h"

namespace buddy::elevenlabs {
void Player::stop() {
    if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
}
void Player::clear() {
    stop();
    lesson_clips_.clear();
}
void Player::speak(std::string key, std::string voice, std::string words, std::function<void(bool)> finished) {
    stop();
    worker_ = std::jthread([this, key = std::move(key), voice = std::move(voice),
                            words = text::truncate_utf8(words, caption::kMaxSpeechBytes),
                            finished = std::move(finished)](std::stop_token stop) {
        const auto start = std::chrono::steady_clock::now();
        PcmOutput output(sample_rate, 8, stop, [&] {
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
            report_("ElevenLabs (" + voice + "). Playback started in " + std::to_string(ms.count()) + " ms.");
        });
        std::string error;
        auto clip = std::find_if(lesson_clips_.begin(), lesson_clips_.end(), [&](const Clip& item) {
            return item.voice == voice && item.text == words;
        });
        std::string pcm;
        bool cacheable = static_cast<bool>(finished);
        if (key.empty()) error = "Save your ElevenLabs API key in Speech output.";
        else if (clip != lesson_clips_.end()) {
            if (!output.write(clip->pcm)) error = "Could not play the saved lesson audio.";
        } else {
            error = stream(http_, key, voice, words, [&](std::string_view chunk) {
                if (cacheable && pcm.size() + chunk.size() > 1024 * 1024) {
                    cacheable = false;
                    pcm.clear();
                }
                if (cacheable) pcm.append(chunk);
                return output.write(chunk);
            }, stop);
        }
        if (error.empty() && !output.finish()) error = "Could not finish playing the ElevenLabs audio.";
        if (stop.stop_requested()) return;
        if (!error.empty()) report_(error);
        else if (!pcm.empty()) {
            if (lesson_clips_.size() == 16) lesson_clips_.pop_front();
            lesson_clips_.push_back({voice, words, std::move(pcm)});
        }
        if (finished) finished(error.empty());
    });
}
}
