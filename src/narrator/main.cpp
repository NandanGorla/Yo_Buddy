#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <vector>
#include "core/caption.h"
#include "core/wav.h"
#include "sherpa-onnx/c-api/c-api.h"

// One isolated CPU synthesis. Buddy sends UTF-8 over stdin and receives a WAV on stdout.
// The working directory is the packaged runtime. Only voice paths and rate appear in argv.
int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 1;
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    std::array<char, buddy::caption::kMaxSpeechBytes + 1> input{};
    const size_t length = std::fread(input.data(), 1, input.size(), stdin);
    if (length == 0 || length == input.size() || std::ferror(stdin)) return 1;
    const auto voice = std::filesystem::path(argv[1]).u8string();
    SherpaOnnxOfflineTtsConfig config{};
    config.model.provider = "cpu";
    config.model.num_threads = 2;
    config.model.kokoro.model = "model.int8.onnx";
    config.model.kokoro.voices = reinterpret_cast<const char*>(voice.c_str());
    config.model.kokoro.tokens = "tokens.txt";
    config.model.kokoro.data_dir = "espeak-ng-data";
    config.model.kokoro.lexicon = std::wstring_view(argv[2]) == L"gb" ? "lexicon-gb-en.txt" : "lexicon-us-en.txt";
    config.max_num_sentences = 1;
    const auto* engine = SherpaOnnxCreateOfflineTts(&config);
    if (!engine) return 2;
    const float speed = 1.0f + 0.05f * std::clamp(_wtoi(argv[3]), -10, 10);
    const auto* audio = SherpaOnnxOfflineTtsGenerate(engine, input.data(), 0, speed);
    if (!audio || audio->n <= 0 || audio->n > 16*1024*1024) return 3;
    std::vector<std::int16_t> samples(audio->n);
    std::transform(audio->samples, audio->samples + audio->n, samples.begin(), [](float value) {
        return static_cast<std::int16_t>(std::lround(std::clamp(value, -1.f, 1.f) * 32767.f));
    });
    auto wav = buddy::wav::encode_pcm16(samples, audio->sample_rate, 1);
    SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    SherpaOnnxDestroyOfflineTts(engine);
    return wav.ok() && std::fwrite(wav.bytes.data(), 1, wav.bytes.size(), stdout) == wav.bytes.size() &&
           std::fflush(stdout) == 0 ? 0 : 4;
}
