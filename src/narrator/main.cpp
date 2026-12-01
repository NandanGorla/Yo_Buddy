#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <thread>
#include <vector>
#include "core/caption.h"
#include "core/kokoro_stream.h"
#include "core/wav.h"
#include "sherpa-onnx/c-api/c-api.h"

namespace {
struct Output {
    std::uint32_t bytes = 0;
    bool failed = false;
};

std::int16_t pcm16(float value) {
    return static_cast<std::int16_t>(std::lround(std::clamp(value, -1.f, 1.f) * 32767.f));
}

// Retain the one-shot WAV contract for an older Buddy still running during an update.
int write_wav(const SherpaOnnxOfflineTts* engine, float speed) {
    std::array<char, buddy::caption::kMaxSpeechBytes + 1> text{};
    const auto length = std::fread(text.data(), 1, text.size(), stdin);
    if (!length || length == text.size() || std::ferror(stdin)) return 1;
    const auto* audio = SherpaOnnxOfflineTtsGenerate(engine, text.data(), 0, speed);
    if (!audio) return 3;
    std::vector<std::int16_t> pcm;
    if (audio->n > 0 && static_cast<unsigned>(audio->n) <= buddy::kokoro::max_audio_bytes / 2) {
        pcm.resize(audio->n);
        std::transform(audio->samples, audio->samples + audio->n, pcm.begin(), pcm16);
    }
    SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    if (pcm.empty()) return 3;
    auto wav = buddy::wav::encode_pcm16(pcm, buddy::kokoro::sample_rate, 1);
    return wav.ok() && std::fwrite(wav.bytes.data(), 1, wav.bytes.size(), stdout) == wav.bytes.size() ? 0 : 4;
}

int32_t emit_pcm(const float* samples, int32_t count, void* context) {
    auto& output = *static_cast<Output*>(context);
    if (count == 0) return 1;
    if (count < 0 || !samples || static_cast<std::uint32_t>(count) >
        (buddy::kokoro::max_audio_bytes - output.bytes) / sizeof(std::int16_t)) {
        output.failed = true;
        return 0;
    }
    std::vector<std::int16_t> pcm(count);
    std::transform(samples, samples + count, pcm.begin(), pcm16);
    const auto bytes = static_cast<std::uint32_t>(pcm.size() * sizeof(std::int16_t));
    output.failed = std::fwrite(&bytes, sizeof(bytes), 1, stdout) != 1 ||
                    std::fwrite(pcm.data(), 1, bytes, stdout) != bytes || std::fflush(stdout) != 0;
    output.bytes += bytes;
    return output.failed ? 0 : 1;
}
}

// Each child owns one verified voice pack and rate. EOF releases the warm engine.
int wmain(int argc, wchar_t** argv) {
    const bool stream = argc == 5 && std::wstring_view(argv[4]) == L"--stream";
    if (argc != 4 && !stream) return 1;
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    const auto voice = std::filesystem::path(argv[1]).u8string();
    SherpaOnnxOfflineTtsConfig config{};
    config.model.provider = "cpu";
    config.model.num_threads = static_cast<int>(std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u));
    config.model.kokoro.model = "model.int8.onnx";
    config.model.kokoro.voices = reinterpret_cast<const char*>(voice.c_str());
    config.model.kokoro.tokens = "tokens.txt";
    config.model.kokoro.data_dir = "espeak-ng-data";
    config.model.kokoro.lexicon = std::wstring_view(argv[2]) == L"gb" ? "lexicon-gb-en.txt" : "lexicon-us-en.txt";
    config.max_num_sentences = 1;
    const auto* engine = SherpaOnnxCreateOfflineTts(&config);
    if (!engine) return 2;
    if (SherpaOnnxOfflineTtsSampleRate(engine) != buddy::kokoro::sample_rate) {
        SherpaOnnxDestroyOfflineTts(engine);
        return 2;
    }
    const float speed = 1.0f + 0.05f * std::clamp(_wtoi(argv[3]), -10, 10);
    if (!stream) {
        const int result = write_wav(engine, speed);
        SherpaOnnxDestroyOfflineTts(engine);
        return result;
    }
    std::uint32_t length = 0;
    int result = 0;
    while (std::fread(&length, sizeof(length), 1, stdin) == 1) {
        if (length == 0 || length > buddy::caption::kMaxSpeechBytes) { result = 1; break; }
        std::string input(length, '\0');
        if (std::fread(input.data(), 1, length, stdin) != length) { result = 1; break; }
        Output output;
        const auto* audio = SherpaOnnxOfflineTtsGenerateWithCallbackWithArg(
            engine, input.c_str(), 0, speed, emit_pcm, &output);
        const bool generated = audio != nullptr;
        if (generated) SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
        const std::uint32_t end = 0;
        if (output.failed || !output.bytes || !generated ||
            std::fwrite(&end, sizeof(end), 1, stdout) != 1 || std::fflush(stdout) != 0) {
            result = 3;
            break;
        }
    }
    SherpaOnnxDestroyOfflineTts(engine);
    return result;
}
