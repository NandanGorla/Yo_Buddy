#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <fstream>
#include "core/wav.h"
#include "fake_transport.h"
#include "platform/kokoro_voice.h"
#include "platform/kokoro_download.h"
#include "platform/paths.h"

using namespace buddy;

TEST_CASE("Kokoro refuses a corrupt voice pack and never sends lesson text", "[speech]") {
    const auto* voice = kokoro::find("af_bella");
    REQUIRE(voice);
    test::FakeTransport transport;
    transport.chunks = {std::string(kokoro::pack_bytes, 'x')};
    const auto library = std::filesystem::temp_directory_path() / "buddy-kokoro-invalid-test";
    CHECK_FALSE(kokoro::download(*voice, library, transport, {}).empty());
    CHECK(transport.last_request.public_asset);
    CHECK(transport.last_request.method == "GET");
    CHECK(transport.last_request.body.empty());
    CHECK(transport.last_request.headers.empty());
    CHECK_FALSE(std::filesystem::exists(library / "af_bella.bin"));
}

TEST_CASE("a missing bundled Heart can be repaired with its verified voice download", "[speech]") {
    const auto& voice = *kokoro::find(kokoro::default_voice);
    const auto bundle = paths::exe_dir() / "kokoro";
    const auto library = std::filesystem::temp_directory_path() / "buddy-test-kokoro-repair";
    std::filesystem::create_directories(library);
    const auto destination = library / "af_heart.bin";
    std::ifstream file(bundle / "af_heart.bin", std::ios::binary);
    test::FakeTransport transport;
    transport.chunks = {std::string(std::istreambuf_iterator<char>(file), {})};
    REQUIRE(kokoro::download(voice, library, transport, {}).empty());
    CHECK(kokoro::pack_path(voice, library / "absent", library) == destination);
    transport.chunks = {"bad pack"};
    CHECK_FALSE(kokoro::download(voice, library, transport, {}).empty());
    CHECK(kokoro::installed(voice, library / "absent", library));
    std::filesystem::remove(destination);
    std::filesystem::remove(library);
}

TEST_CASE("bundled Heart synthesizes a local WAV without a server or audio device", "[speech]") {
    const auto& voice = *kokoro::find(kokoro::default_voice);
    const auto bundle = paths::exe_dir() / "kokoro";
    REQUIRE(kokoro::installed(voice, bundle, {}));
    const auto audio = kokoro::synthesize(bundle, kokoro::pack_path(voice, bundle, {}), voice, 0,
                                          "Watch the arrow.", {});
    auto duration = wav::duration_ms(audio);
    REQUIRE(duration.has_value());
    CHECK(*duration > 200);
    CHECK(std::any_of(audio.begin()+44, audio.end(), [](auto byte) { return byte != 0; }));
}

TEST_CASE("a muted or interrupted Kokoro preview stays silent", "[speech]") {
    std::atomic<int> reports = 0;
    kokoro::Narrator voice(paths::exe_dir() / "kokoro", {}, [&](auto){ ++reports; });
    voice.set_muted(true);
    voice.speak("Muted.");
    voice.set_muted(false);
    voice.speak("A longer explanation that should never finish speaking.");
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    const auto start = std::chrono::steady_clock::now();
    voice.stop();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
    CHECK(reports == 0);
}

TEST_CASE("Kokoro starts real playback and mute interrupts it", "[.speech-device]") {
    std::mutex mutex;
    std::condition_variable ready;
    std::string last;
    kokoro::Narrator narrator(paths::exe_dir() / "kokoro", {}, [&](std::string status) {
        std::lock_guard lock(mutex);
        last = std::move(status);
        ready.notify_one();
    });
    narrator.speak("Watch the arrow. Its tip shows which variable the pointer refers to.");
    {
        std::unique_lock lock(mutex);
        REQUIRE(ready.wait_for(lock, std::chrono::seconds(60), [&]{ return !last.empty(); }));
        CHECK(last.starts_with("Kokoro (af_heart). Playback started in "));
    }
    const auto start = std::chrono::steady_clock::now();
    narrator.set_muted(true);
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
}
