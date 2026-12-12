#pragma once

#include <filesystem>
#include <mutex>
#include <windows.h>

#include "providers/transcription.h"

namespace buddy {

// Owns a loopback-only Whisper child. Closing the job also stops it if Buddy crashes.
class ManagedWhisper final : public ISpeechToText {
public:
    ManagedWhisper(IHttpTransport& http, std::filesystem::path folder);
    ~ManagedWhisper() override;
    void configure(TranscriptionConfig external, bool managed);
    bool prepare(); // starts the helper; readiness is waited for on the transcription worker
    bool installed() const;
    TranscriptionResult transcribe(std::span<const std::uint8_t> wav, std::stop_token stop) override;

private:
    bool start_locked();
    void stop_locked();
    IHttpTransport& http_;
    LocalTranscriber external_;
    const std::filesystem::path folder_;
    std::mutex mutex_;
    bool managed_ = false;
    HANDLE job_ = nullptr, process_ = nullptr;
    DWORD pid_ = 0;
    unsigned short port_ = 0;
};

} // namespace buddy
