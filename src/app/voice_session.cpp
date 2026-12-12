#include "app/voice_session.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "core/log.h"
#include <utility>

#include "core/wav.h"

namespace buddy {
namespace {

// Reject near-silent recordings. Each 20 ms window is measured without its DC offset;
// a single click cannot meet the required three windows of audible signal.
bool has_audible_signal(const std::vector<std::int16_t>& samples, int rate) {
    const auto block = static_cast<std::size_t>(std::max(1, rate / 50));
    int audible = 0;
    for (std::size_t start = 0; start + block <= samples.size(); start += block) {
        std::int64_t sum = 0, energy = 0;
        for (std::size_t i = start; i < start + block; ++i) {
            const std::int64_t value = samples[i];
            sum += value;
            energy += value * value;
        }
        const auto n = static_cast<std::int64_t>(block);
        if (energy * n - sum * sum > 30 * 30 * n * n && ++audible >= 3) return true;
    }
    return false;
}

}  // namespace

VoiceSession::VoiceSession(IAudioRecorder& recorder, ISpeechToText& transcriber, Callbacks callbacks)
    : recorder_(recorder), transcriber_(transcriber), callbacks_(std::move(callbacks)) {}

VoiceSession::~VoiceSession() {
    cancel();
    join_worker();
}

void VoiceSession::set_state(State state, const std::string& error) {
    {
        std::lock_guard lock(mutex_);
        state_ = state;
    }
    // Outside the lock, so a callback may ask for the state.
    if (callbacks_.on_state) callbacks_.on_state(state, error);
}

void VoiceSession::join_worker() {
    if (worker_.joinable()) worker_.join();
}

bool VoiceSession::start() {
    const State now = state();
    if (now == State::Listening || now == State::Transcribing) return false;
    // Idle or Error: an earlier worker has reported its result and is at most returning.
    join_worker();

    if (!recorder_.start()) {
        const std::string error = recorder_.error();
        set_state(State::Error, error.empty() ? "The microphone could not be started." : error);
        return false;
    }
    set_state(State::Listening);
    return true;
}

void VoiceSession::stop() {
    if (state() != State::Listening) return;

    std::vector<std::int16_t> samples = recorder_.stop();
    const int sample_rate = recorder_.sample_rate();
    // The microphone is opened on the recorder's own thread, so a device problem only shows now.
    if (const std::string error = recorder_.error(); !error.empty()) {
        set_state(State::Error, error);
        return;
    }
    if (samples.empty()) {
        set_state(State::Error, "No sound came from the microphone.");
        return;
    }
    const auto min_samples = static_cast<std::size_t>(sample_rate) * kMinRecordingMs / 1000;
    if (samples.size() < min_samples) {
        set_state(State::Error, "That recording was too short to transcribe.");
        return;
    }

    const bool audible = has_audible_signal(samples, sample_rate);
    log::info("voice capture: " + std::to_string(samples.size() * 1000 / sample_rate) +
              " ms at " + std::to_string(sample_rate) + " Hz; " + (audible ? "signal present" : "too quiet"));
    if (!audible) {
        set_state(State::Error, "The microphone recording was too quiet. Check your input in Windows Sound settings.");
        return;
    }

    join_worker();
    stop_source_ = std::stop_source();
    set_state(State::Transcribing);
    worker_ = std::thread([this, samples = std::move(samples), sample_rate, stop = stop_source_.get_token()] {
        transcribe(samples, sample_rate, stop);
    });
}

void VoiceSession::cancel() {
    switch (state()) {
        case State::Listening:
            recorder_.stop();   // the recording is discarded
            set_state(State::Idle);
            break;
        case State::Transcribing:
            stop_source_.request_stop();
            join_worker();      // the worker reports Idle on its way out
            break;
        case State::Idle:
        case State::Error:
            break;
    }
}

VoiceSession::State VoiceSession::state() const {
    std::lock_guard lock(mutex_);
    return state_;
}

bool VoiceSession::capturing() const {
    return recorder_.recording();
}

void VoiceSession::transcribe(const std::vector<std::int16_t>& samples, int sample_rate, std::stop_token stop) {
    const wav::Result wav = wav::encode_pcm16(samples, sample_rate, 1);
    if (!wav.ok()) {
        set_state(State::Error, "The recording could not be prepared for transcription.");
        return;
    }
    const TranscriptionResult result = transcriber_.transcribe(wav.bytes, stop);
    if (stop.stop_requested() || result.transport_outcome == HttpOutcome::Cancelled) {
        set_state(State::Idle);
        return;
    }
    if (!result.ok) {
        set_state(State::Error, result.error.empty() ? "Voice transcription failed." : result.error);
        return;
    }
    if (callbacks_.on_text) callbacks_.on_text(result.text);
    set_state(State::Idle);
}

}  // namespace buddy
