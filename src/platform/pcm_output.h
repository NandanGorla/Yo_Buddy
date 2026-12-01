#pragma once
#include <algorithm>
#include <chrono>
#include <functional>
#include <list>
#include <string>
#include <string_view>
#include <thread>
#include <windows.h>
#include <mmsystem.h>

namespace buddy {
// Headers and sample buffers must retain their addresses until Windows returns them.
class PcmOutput {
    struct Block { std::string bytes; WAVEHDR header{}; };
    DWORD sample_rate_;
    std::size_t queued_blocks_;
    HWAVEOUT device_ = nullptr;
    std::list<Block> blocks_;
    std::string pending_;
    std::stop_token stop_;
    std::function<void()> started_;

    bool wait_for_space(std::size_t limit) {
        while (blocks_.size() >= limit && !stop_.stop_requested()) {
            const auto result = waveOutUnprepareHeader(device_, &blocks_.front().header, sizeof(WAVEHDR));
            if (result == MMSYSERR_NOERROR) blocks_.pop_front();
            else if (result == WAVERR_STILLPLAYING) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            else return false;
        }
        return !stop_.stop_requested();
    }
    bool submit() {
        if (!wait_for_space(queued_blocks_)) return false;
        if (!device_) {
            WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, sample_rate_, sample_rate_ * 2, 2, 16, 0};
            if (waveOutOpen(&device_, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return false;
        }
        auto& block = blocks_.emplace_back();
        block.bytes.swap(pending_);
        block.header.lpData = block.bytes.data();
        block.header.dwBufferLength = static_cast<DWORD>(block.bytes.size());
        if (waveOutPrepareHeader(device_, &block.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
            blocks_.pop_back();
            return false;
        }
        if (waveOutWrite(device_, &block.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) return false;
        if (started_) { started_(); started_ = {}; }
        return true;
    }
public:
    PcmOutput(DWORD sample_rate, std::size_t queued_blocks, std::stop_token stop, std::function<void()> started)
        : sample_rate_(sample_rate), queued_blocks_(queued_blocks), stop_(stop), started_(std::move(started)) {}
    PcmOutput(const PcmOutput&) = delete;
    PcmOutput& operator=(const PcmOutput&) = delete;
    ~PcmOutput() {
        if (!device_) return;
        waveOutReset(device_);
        for (auto& block : blocks_) waveOutUnprepareHeader(device_, &block.header, sizeof(WAVEHDR));
        waveOutClose(device_);
    }
    bool write(std::string_view bytes) {
        // 20 ms buffers also assemble samples split across HTTP chunks.
        const std::size_t block_size = sample_rate_ * 2 / 50;
        while (!bytes.empty() && !stop_.stop_requested()) {
            auto count = (std::min)(bytes.size(), block_size - pending_.size());
            pending_.append(bytes.substr(0, count));
            bytes.remove_prefix(count);
            if (pending_.size() == block_size && !submit()) return false;
        }
        return !stop_.stop_requested();
    }
    bool flush() { return pending_.empty() || submit(); }
    bool finish() { return flush() && wait_for_space(1); }
};
}  // namespace buddy
