#include <atomic>
#include <chrono>
#include <thread>
#include <catch2/catch_test_macros.hpp>
#include "fake_transport.h"
#include "platform/elevenlabs_player.h"

using namespace buddy;
using namespace std::chrono_literals;

TEST_CASE("ElevenLabs streams PCM for the selected voice and rejects error bodies", "[elevenlabs]") {
    test::FakeTransport http;
    http.content_type = "audio/pcm";
    http.chunks = {"ab", "c", "def"};
    std::vector<std::string> pieces;
    auto request = [&](std::string voice) {
        return elevenlabs::stream(http, "private-test-key", voice, "Read this.", [&](std::string_view part) {
            pieces.emplace_back(part);
            return true;
        }, {});
    };
    REQUIRE(request("Voice_123").empty());
    CHECK(pieces == http.chunks);
    CHECK(http.last_request.url == "https://api.elevenlabs.io/v1/text-to-speech/Voice_123/stream?output_format=pcm_24000");
    CHECK_FALSE(http.last_request.public_asset);
    CHECK(http.last_request.headers.front() == std::pair<std::string, std::string>{"xi-api-key", "private-test-key"});
    CHECK(nlohmann::json::parse(http.last_request.body) ==
          nlohmann::json{{"model_id", "eleven_flash_v2_5"}, {"text", "Read this."}});
    CHECK_FALSE(request("../other").empty());
    CHECK(http.calls == 1);
    pieces.clear();
    http.content_type = "application/json";
    http.chunks = {"private server detail"};
    for (int status : {200, 401, 403, 404, 429, 500}) {
        http.status = status;
        auto error = request("Voice_123");
        CHECK_FALSE(error.empty());
        CHECK(error.find("private") == std::string::npos);
        CHECK(pieces.empty());
    }
    http.status = 200;
    http.content_type = "application/octet-stream";
    http.chunks = {"abc"};
    CHECK_FALSE(request("Voice_123").empty());
}

TEST_CASE("ElevenLabs account voices follow an encoded pagination token", "[elevenlabs]") {
    struct Pages : IHttpTransport {
        std::vector<std::string> urls;
        HttpResponse send(const HttpRequest& request, const HttpHandlers& handlers, std::stop_token) override {
            urls.push_back(request.url);
            REQUIRE(request.method == "GET");
            REQUIRE(request.headers.front().first == "xi-api-key");
            handlers.on_chunk(urls.size() == 1 ?
                R"({"voices":[{"name":"First","voice_id":"Ab1"}],"has_more":true,"next_page_token":"a/+&"})" :
                R"({"voices":[{"name":"Second","voice_id":"Cd2"},{"name":"Bad","voice_id":"../x"}],"has_more":false})");
            return {HttpOutcome::Completed, 200, {}};
        }
    } http;
    auto catalog = elevenlabs::list_voices(http, "key", {});
    REQUIRE(catalog.error.empty());
    REQUIRE(catalog.voices.size() == 2);
    CHECK(catalog.voices[1].id == "Cd2");
    CHECK(http.urls.back() == "https://api.elevenlabs.io/v2/voices?page_size=100&next_page_token=a%2F%2B%26");
}

TEST_CASE("ElevenLabs starts the Windows audio device before HTTP ends and cancels or replays locally", "[.eleven-device]") {
    test::FakeTransport http;
    http.content_type = "application/octet-stream";
    http.chunks = {std::string(1001, '\0'), std::string(3799, '\0')};
    http.block_after_first_chunk = true;
    std::atomic<bool> started{false};
    std::atomic<int> completed{0};
    elevenlabs::Player player(http, [&](std::string status) {
        if (status.find("Playback started") != std::string::npos) started = true;
    });
    auto wait = [](auto ready) {
        auto until = std::chrono::steady_clock::now() + 5s;
        while (!ready() && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(5ms);
        return ready();
    };
    auto say = [&] { player.speak("test-key", "MyVoice", "Replay this.", [&](bool ok) { completed = ok ? 1 : -1; }); };
    say();
    REQUIRE(wait([&] { return started.load(); }));
    CHECK(completed == 0);
    player.stop();
    CHECK(completed == 0);
    http.block_after_first_chunk = false;
    say();
    REQUIRE(wait([&] { return completed.load() != 0; }));
    REQUIRE(completed == 1);
    player.stop();
    REQUIRE(http.calls == 2);
    completed = 0;
    say();
    REQUIRE(wait([&] { return completed.load() != 0; }));
    player.stop();
    CHECK(completed == 1);
    CHECK(http.calls == 2);
    player.clear();
    completed = 0;
    say();
    REQUIRE(wait([&] { return completed.load() != 0; }));
    player.stop();
    CHECK(http.calls == 3);
}
