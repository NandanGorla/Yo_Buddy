// Tests for the controller behind the UI bridge: a UI message goes in as JSON text, and the
// messages the controller sends back to the UI are captured and checked. The model backend is
// the scripted FakeTransport.
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <wil/resource.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <iostream>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/app_controller.h"
#include "app/overlay_window.h"
#include "app/win_util.h"
#include "core/text.h"
#include "platform/managed_whisper.h"
#include "fake_transport.h"
#include "platform/kokoro_download.h"
#include "platform/kokoro_voice.h"
#include "platform/paths.h"
#include "platform/winhttp_transport.h"
#include "core/wav.h"

using namespace buddy;
using namespace buddy::test;
using json = nlohmann::json;

namespace {

class FakeCredentials final : public ICredentialStore {
public:
    std::map<std::string, std::string> entries;

    bool set(std::string_view name, std::string_view secret) override {
        entries[std::string(name)] = std::string(secret);
        return true;
    }
    std::optional<std::string> get(std::string_view name) override {
        const auto it = entries.find(std::string(name));
        if (it == entries.end()) return std::nullopt;
        return it->second;
    }
    bool erase(std::string_view name) override {
        entries.erase(std::string(name));
        return true;
    }
};

// Stands in for the window: it collects what the controller sends to the UI, and plays the role
// of the UI thread's task queue (the test thread runs the queued tasks in pump()).
struct Harness {
    FakeTransport transport;
    FakeCredentials credentials;
    std::vector<json> sent;
    std::filesystem::path dir;
    std::unique_ptr<AppController> controller;

    std::mutex mutex;
    std::deque<std::function<void()>> tasks;

    // Companion shell: a fake hotkey registrar and records of what the controller asked the windows to do.
    struct Registrar final : hotkey::IRegistrar {
        std::vector<hotkey::Binding> taken_elsewhere;
        std::map<int, hotkey::Binding> ours;
        hotkey::RegisterOutcome register_hotkey(int id, const hotkey::Binding& binding) override {
            for (const auto& other : taken_elsewhere) {
                if (other == binding) return hotkey::RegisterOutcome::AlreadyTaken;
            }
            ours[id] = binding;
            return hotkey::RegisterOutcome::Ok;
        }
        void unregister_hotkey(int id) override { ours.erase(id); }
    } registrar;
    std::vector<ViewId> hidden;
    std::vector<bool> opened_main;
    std::vector<std::string> spoken;     // what the controller asked to have read aloud
    std::vector<std::string> captions;   // overlay captions from finished replies
    int voice_cancels = 0;

    explicit Harness(const std::string& name) {
        dir = std::filesystem::temp_directory_path() / ("buddy-test-controller-" + name);
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        make_controller();
    }
    ~Harness() {
        controller.reset();
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    void make_controller(std::function<void(AppController::Deps&)> configure = {}) {
        controller.reset();
        AppController::Deps deps;
        deps.transport = &transport;
        deps.credentials = &credentials;
        deps.settings_path = dir / "settings.json";
        deps.theme_folders = {std::filesystem::path(BUDDY_SOURCE_DIR) / "themes"};
        deps.app_version = "9.9.9";
        deps.send_to_ui = [this](const std::string& text) { sent.push_back(json::parse(text)); };
        deps.run_on_ui = [this](std::function<void()> task) {
            std::lock_guard lock(mutex);
            tasks.push_back(std::move(task));
        };
        deps.hotkeys = &registrar;
        deps.hide_window = [this](ViewId view) { hidden.push_back(view); };
        deps.open_main = [this](bool settings) { opened_main.push_back(settings); };
        deps.speak = [this](std::string text) { spoken.push_back(std::move(text)); };
        deps.show_caption = [this](std::string text) { captions.push_back(std::move(text)); };
        deps.cancel_voice = [this] { ++voice_cancels; };
        if (configure) configure(deps);
        controller = std::make_unique<AppController>(std::move(deps));
    }

    void ui(const std::string& type, const json& payload = json::object(), ViewId from = ViewId::Main) {
        controller->handle_ui_message(json{{"v", 1}, {"type", type}, {"payload", payload}}.dump(), from);
    }

    void pump() {
        std::deque<std::function<void()>> batch;
        {
            std::lock_guard lock(mutex);
            batch.swap(tasks);
        }
        for (auto& task : batch) task();
    }

    // Runs queued tasks until `done` is true or five seconds pass.
    bool pump_until(const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            pump();
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    }

    std::vector<json> of_type(const std::string& type) const {
        std::vector<json> out;
        for (const json& m : sent) {
            if (m["type"] == type) out.push_back(m["payload"]);
        }
        return out;
    }
    bool has(const std::string& type) const { return !of_type(type).empty(); }

    bool wait_for_reply() {
        return pump_until([&] { return has("chat.done") || has("chat.error"); });
    }

    std::string all_text_sent() const {
        std::string all;
        for (const json& m : sent) all += m.dump();
        return all;
    }

    json last_request_body() const { return json::parse(transport.last_request.body); }
};

void script_reply(FakeTransport& transport, const std::vector<std::string>& pieces) {
    transport.chunks.clear();
    transport.chunks.push_back(sse(R"({"type":"message_start","message":{"usage":{"input_tokens":20}}})"));
    for (const std::string& piece : pieces) {
        transport.chunks.push_back(sse(
            R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":)" +
            json(piece).dump() + R"(}})"));
    }

    transport.chunks.push_back(
        sse(R"({"type":"message_delta","delta":{"stop_reason":"end_turn"},"usage":{"output_tokens":5}})"));
    transport.chunks.push_back(sse(R"({"type":"message_stop"})"));
}

void script_openai_reply(FakeTransport& transport, const std::vector<std::string>& pieces) {
    transport.chunks.clear();
    for (const std::string& piece : pieces) transport.chunks.push_back(text_chunk_raw(piece));
    transport.chunks.push_back(finish_chunk("stop"));
    transport.chunks.push_back(usage_chunk(20, 5));
    transport.chunks.push_back(done_marker());
}

}  // namespace

TEST_CASE("controller: app.ready is answered with the full state", "[controller]") {
    Harness h("ready");
    h.ui("app.ready");

    const auto states = h.of_type("app.state");
    REQUIRE(states.size() == 1);
    const json& state = states[0];
    CHECK(state["app_version"] == "9.9.9");
    CHECK(state["theme"] == "dark");
    CHECK(state["provider"] == "anthropic");
    CHECK(state["busy"] == false);

    std::vector<std::string> theme_ids;
    for (const json& t : state["themes"]) theme_ids.push_back(t["id"]);
    CHECK(theme_ids == std::vector<std::string>{"dark", "high-contrast", "light", "plum", "tidepool"});
    CHECK(state["themes"][0]["tokens"].contains("accent"));

    REQUIRE(state["providers"].size() == 3);
    CHECK(state["providers"][0]["id"] == "anthropic");
    CHECK(state["providers"][0]["base_url"] == "https://api.anthropic.com/v1");
    CHECK(state["providers"][0]["has_key"] == false);
}

TEST_CASE("controller: a malformed UI message gets host.error and changes nothing", "[controller]") {
    Harness h("malformed");
    h.controller->handle_ui_message("{ not json");
    h.controller->handle_ui_message(R"({"v":1,"type":"chat.send","payload":{"request_id":"r1"}})");
    h.controller->handle_ui_message(R"({"v":2,"type":"app.ready","payload":{}})");

    const auto errors = h.of_type("host.error");
    REQUIRE(errors.size() == 3);
    CHECK(errors[0]["code"] == "invalid_json");
    CHECK(errors[1]["code"] == "invalid_payload");
    CHECK(errors[2]["code"] == "unsupported_version");
    CHECK(h.transport.calls == 0);
    CHECK_FALSE(h.controller->chat_in_progress());
}

TEST_CASE("controller: chatting without an API key is refused before any request", "[controller]") {
    Harness h("nokey");
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "hello"}});

    const auto errors = h.of_type("chat.error");
    REQUIRE(errors.size() == 1);
    CHECK(errors[0]["request_id"] == "r1");
    CHECK(errors[0]["code"] == "not_configured");
    CHECK(h.transport.calls == 0);
}

TEST_CASE("pointing enforces provider configuration and capture exclusions", "[controller][pointing]") {
    SECTION("cloud provider without an API key is refused before observing") {
        Harness h("point-nokey");
        HWND desktop = GetShellWindow();
        unsigned capture_calls = 0;
        h.make_controller([&](AppController::Deps& deps) {
            deps.capture_foreground_window = [&](ViewId) { ++capture_calls; return desktop; };
            deps.point_companion = [&](HWND, const RECT&, POINT, std::string) { return true; };
        });
        h.ui("chat.send", {{"request_id", "point-1"}, {"text", "/point Display settings"}});
        const auto errors = h.of_type("chat.error");
        REQUIRE(errors.size() == 1);
        CHECK(errors[0]["code"] == "not_configured");
        CHECK(capture_calls == 0);
        CHECK(h.transport.calls == 0);
        CHECK_FALSE(h.controller->chat_in_progress());
    }
    SECTION("excluded windows are refused even with a configured cloud provider") {
        Harness h("point-excluded-cloud");
        h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
        const HWND foreground = GetForegroundWindow();
        if (foreground) {
            const auto id = capture::identify_window(foreground);
            if (id.ok() && !id.identity->title.empty()) {
                h.make_controller([&](AppController::Deps& deps) {
                    deps.capture_foreground_window = [&](ViewId) { return foreground; };
                    deps.point_companion = [&](HWND, const RECT&, POINT, std::string) { return true; };
                });
                h.ui("settings.set_capture", {{"exclusions", {id.identity->title}}, {"send_preview", false}});
                h.ui("chat.send", {{"request_id", "point-2"}, {"text", "Point to Display."}});
                const auto errors = h.of_type("chat.error");
                REQUIRE(errors.size() == 1);
                CHECK(errors[0]["code"] == "point_window");
                CHECK(h.transport.calls == 0);
            }
        }
    }
}

TEST_CASE("pointer chat draws and narrates each verified step, including spoken follow-ups and local replay", "[controller][lesson]") {
    std::vector<std::function<void(bool)>> endings;
    std::vector<std::vector<overlay::Command>> drawings;
    Harness h("pointer-lesson");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    int reveals = 0;
    h.make_controller([&](auto& deps) {
        deps.reveal_drawing = [&] { ++reveals; };
        deps.draw_lesson = [&](auto commands, const auto&){ drawings.push_back(std::move(commands)); };
        deps.narrate_lesson = [&](auto sentence, auto, auto done) {
            h.spoken.push_back(std::move(sentence));
            endings.push_back(std::move(done));
        };
        deps.stop_speech = [] {};
    });
    script_reply(h.transport, {"The pointer stores an address."});
    h.ui("chat.send", {{"request_id","ptr1"},{"text","Explain this: int apples=3, pears=5; int* p=&apples;"}});
    REQUIRE(h.wait_for_reply());
    CHECK(reveals == 1);
    REQUIRE(drawings.size() == 1);
    REQUIRE(endings.size() == 1);
    CHECK(h.captions.back() == "Step 1 of 1");
    CHECK(h.last_request_body().dump().find("pears = 5") != std::string::npos);
    h.sent.clear();
    h.controller->submit_voice_text("p=&pears; *p=8;");
    REQUIRE(h.wait_for_reply());
    REQUIRE(endings.size() == 2);
    REQUIRE(h.of_type("lesson.state").back()["step"] == 1);
    CHECK(h.of_type("lesson.state").back()["focus"] == json{{"pointer","p"},{"target","pears"},{"value",5}});
    CHECK(h.spoken.back().find("pears, whose value is 5") != std::string::npos);
    endings.front()(true); // Stale completion from the previous turn.
    h.pump();
    CHECK(endings.size() == 2);
    h.ui("lesson.control", {{"action","pause"}});
    endings[1](true);
    h.pump();
    CHECK_FALSE(h.of_type("lesson.state").back()["playing"].get<bool>());
    h.ui("lesson.control", {{"action","replay"}});
    REQUIRE(endings.size() == 3);
    endings[2](true);
    h.pump();
    REQUIRE(endings.size() == 4);
    CHECK(h.of_type("lesson.state").back()["step"] == 2);
    CHECK(h.of_type("lesson.state").back()["focus"]["value"] == 8);
    CHECK(h.spoken.back().find("sets pears to 8") != std::string::npos);
    h.controller->set_muted(true);
    h.ui("lesson.control", {{"action","previous"}});
    CHECK(h.of_type("lesson.state").back()["step"] == 1);
    CHECK(endings.size() == 4);
    h.ui("lesson.control", {{"action","next"}});
    CHECK(h.of_type("lesson.state").back()["step"] == 2);
    CHECK(h.transport.calls == 2);
    h.ui("app.ready");
    CHECK(h.of_type("lesson.state").back()["count"] == 2);
    CHECK(h.of_type("lesson.state").back()["prepared"] == false);
    h.ui("lesson.control", {{"action","dismiss"}});
    CHECK(drawings.back().empty());
    CHECK(h.of_type("lesson.state").back()["count"] == 0);
    CHECK(h.of_type("lesson.state").back()["focus"].is_null());
    endings[3](true);
    h.pump();
    CHECK(endings.size() == 4);
}

TEST_CASE("illustrated chat uses a model scene, updates it from voice and rotates it locally", "[controller][drawing]") {
    Harness h("model-drawing");
    std::vector<overlay::Command> scene;
    int reveals = 0;
    h.make_controller([&](auto& deps) {
        deps.draw_lesson = [&](auto commands, const auto&) { scene = std::move(commands); };
        deps.reveal_drawing = [&] { ++reveals; };
        deps.narrate_lesson = [&](auto caption, auto, auto) { h.spoken.push_back(caption); };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "test";
    script_reply(h.transport, {"Sunlight warms the sea.\n<bud","dy_canvas>",
        R"({"steps":[{"say":"Follow evaporation.","draw":[["text",20,20,"Sea"],["arrow",70,40,170,40],["text",180,20,"Cloud"]]}]})",
        "</buddy_canvas>"});
    h.ui("chat.send", {{"request_id","water"},{"text","How does a cloud form?"}});
    REQUIRE(h.wait_for_reply());
    CHECK(reveals == 1);
    REQUIRE(scene.size() == 3);
    CHECK(h.spoken.back() == "Follow evaporation.");
    const auto system_prompt = h.last_request_body()["system"].get<std::string>();
    CHECK(system_prompt.find(R"(["sequence",)") != std::string::npos);
    CHECK(system_prompt.find(R"(["arrow",)") != std::string::npos);
    CHECK(json(h.of_type("chat.delta")).dump().find("buddy_canvas") == std::string::npos);
    h.sent.clear();
    script_reply(h.transport, {"Try rotating it.<buddy_canvas>",
        R"({"steps":[{"say":"Turn the box.","draw":[["cube",288,176,60,30,15,true]]}]})","</buddy_canvas>"});
    h.controller->submit_voice_text("Now draw a box around the cloud in three dimensions.");
    REQUIRE(h.wait_for_reply());
    CHECK(h.last_request_body().dump().find("Currently displayed canvas step") != std::string::npos);
    CHECK(h.of_type("lesson.state").back()["rotatable"] == true);
    REQUIRE(scene.size()==18);
    const auto x = std::get<overlay::Line>(scene.front()).x1;
    h.ui("lesson.control",{{"action","rotate_right"}},ViewId::Panel);
    CHECK(std::get<overlay::Line>(scene.front()).x1 != x);
    CHECK(h.transport.calls == 2);
    CHECK(h.spoken.size() == 2);
}

TEST_CASE("panel examples share lesson playback and rotate locally before the first chat", "[controller][drawing][lesson]") {
    Harness h("prepared-examples");
    overlay::Drawing scene;
    std::vector<std::function<void(bool)>> endings;
    h.make_controller([&](auto& deps) {
        deps.draw_lesson = [&](const auto& drawing, const auto&) { scene = drawing; };
        deps.narrate_lesson = [&](std::string sentence, auto, auto done) {
            h.spoken.push_back(std::move(sentence));
            endings.push_back(std::move(done));
        };
    });
    const auto control = [&](auto action) { h.ui("lesson.control", {{"action",action}}, ViewId::Panel); };
    control("example_vector_projection");
    REQUIRE(h.has("lesson.state"));
    CHECK(h.of_type("lesson.state").back()["prepared"] == true);
    CHECK(h.of_type("lesson.state").back()["count"] == 2);
    CHECK_FALSE(h.of_type("lesson.state").back()["rotatable"].get<bool>());
    control("next");
    REQUIRE(endings.size() == 2);
    CHECK(h.spoken.back() == h.of_type("lesson.state").back()["caption"].get<std::string>());
    control("example_local_world_cube");
    REQUIRE(h.of_type("lesson.state").back()["rotatable"] == true);
    REQUIRE_FALSE(scene.empty());
    const auto edge = std::get<overlay::Line>(scene.front());
    control("rotate_right");
    const auto turned = std::get<overlay::Line>(scene.front());
    CHECK(turned.x1 != edge.x1);
    endings.front()(true); // A superseded vector narration must not advance the cube.
    h.pump();
    REQUIRE(h.spoken.size() == 3);
    control("replay");
    CHECK(std::get<overlay::Line>(scene.front()).x1 == turned.x1);
    CHECK(h.spoken.size() == 4);
    CHECK(h.transport.calls == 0);

    SECTION("dismiss clears the local scene") {
        h.ui("lesson.axis_select", {{"axis","local_x"}}, ViewId::Panel);
        CHECK(h.of_type("lesson.state").back()["selected_axis"] == "local_x");
        control("dismiss");
        CHECK(scene.empty());
        CHECK(h.of_type("lesson.state").back()["count"] == 0);
        CHECK(h.of_type("lesson.state").back()["prepared"] == false);
        CHECK(h.of_type("lesson.state").back()["selected_axis"] == "");
        CHECK(h.transport.calls == 0);
    }
    SECTION("the first question can refer to the displayed pose") {
        h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
        script_reply(h.transport, {"The cube turned around Y."});
        h.ui("chat.send", {{"request_id","axes"},{"text","Explain the cube's local axes."}});
        REQUIRE(h.wait_for_reply());
        const auto body = h.last_request_body()["messages"].dump();
        CHECK(body.find("Currently displayed canvas step") != std::string::npos);
        CHECK(body.find("-20") != std::string::npos); // Starting yaw -35 plus the local turn.
    }
}

TEST_CASE("selected prepared-cube axes stay local and scope chat and voice follow-ups", "[controller][drawing][lesson][voice]") {
    Harness h("prepared-axis-followup");
    overlay::Drawing scene;
    std::vector<std::function<void(bool)>> endings;
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    h.make_controller([&](auto& deps) {
        deps.draw_lesson = [&](const auto& drawing, const auto&) { scene = drawing; };
        deps.narrate_lesson = [&](std::string sentence, auto, auto done) {
            h.spoken.push_back(std::move(sentence));
            endings.push_back(std::move(done));
        };
    });
    h.ui("lesson.control", {{"action","example_local_world_cube"}}, ViewId::Panel);
    h.ui("lesson.control", {{"action","rotate_right"}}, ViewId::Panel);
    REQUIRE_FALSE(scene.empty());
    const auto rotated_edge = std::get<overlay::Line>(scene.front());
    const auto spoken_before_select = h.spoken.size();
    const auto endings_before_select = endings.size();

    h.ui("lesson.axis_select", {{"axis","world_y"}}, ViewId::Panel);
    REQUIRE(h.of_type("lesson.state").back()["selected_axis"] == "world_y");
    CHECK(h.of_type("lesson.state").back()["axis_selectable"] == true);
    CHECK(h.spoken.size() == spoken_before_select);
    CHECK(endings.size() == endings_before_select);
    CHECK(h.transport.calls == 0);

    script_reply(h.transport, {"The selected world Y axis stays fixed as the cube turns."});
    h.ui("chat.send", {{"request_id","axis-chat"},{"text","Why did that one move?"}});
    CHECK(h.of_type("lesson.state").back()["axis_locked"] == true);
    h.ui("lesson.axis_select", {{"axis","local_z"}}, ViewId::Panel);
    CHECK(h.of_type("lesson.state").back()["selected_axis"] == "world_y");
    REQUIRE(h.wait_for_reply());
    CHECK(h.of_type("lesson.state").back()["axis_locked"] == false);
    const auto chat_body = h.last_request_body();
    CHECK(chat_body["messages"].dump().find("world_y") == std::string::npos);
    const auto prompt = chat_body["system"].get<std::string>();
    CHECK(prompt.find("Selected axis: world_y") != std::string::npos);
    CHECK(prompt.find(R"(["cube",396,184,64,-20)") != std::string::npos);
    REQUIRE_FALSE(scene.empty());
    CHECK(std::get<overlay::Line>(scene.front()).x1 == rotated_edge.x1);
    CHECK(h.of_type("lesson.state").back()["selected_axis"] == "world_y");
    CHECK(endings.size() == endings_before_select);

    h.ui("lesson.control", {{"action","replay"}}, ViewId::Panel);
    CHECK(h.of_type("lesson.state").back()["selected_axis"] == "world_y");
    CHECK(endings.size() == endings_before_select + 1);
    h.ui("lesson.axis_select", {{"axis","local_x"}}, ViewId::Panel);
    // "Can you" first goes through the normal text-only intent check.
    h.transport.on_request = [&](int call) {
        script_reply(h.transport, {call == 2 ? R"({"intent":"chat"})" : "The local X axis turns with the cube."});
    };
    h.controller->submit_voice_text("Can you explain why that one started to rotate?");
    CHECK(h.of_type("lesson.state").back()["axis_locked"] == true);
    h.ui("lesson.axis_select", {{"axis",""}}, ViewId::Panel);
    REQUIRE(h.pump_until([&] { return h.of_type("chat.done").size() >= 2; }));
    h.transport.on_request = {};
    const auto voice_body = h.last_request_body()["system"].get<std::string>();
    CHECK(voice_body.find("Selected axis: local_x") != std::string::npos);
    CHECK(voice_body.find("world_y") == std::string::npos);
    REQUIRE_FALSE(scene.empty());
    CHECK(std::get<overlay::Line>(scene.front()).x1 == rotated_edge.x1);
    CHECK(h.of_type("lesson.state").back()["selected_axis"] == "local_x");
    CHECK(h.of_type("lesson.state").back()["axis_locked"] == false);

    script_reply(h.transport, {"The pointer p stores the address of apples."});
    h.ui("chat.send", {{"request_id","axis-pointer"},{"text","Explain this: int apples=3, pears=5; int* p=&apples;"}});
    REQUIRE(h.pump_until([&] { return h.of_type("chat.done").size() >= 3; }));
    const auto pointer_body = h.last_request_body().dump();
    CHECK(pointer_body.find("Selected axis:") == std::string::npos);
    CHECK(pointer_body.find("Current cube pose:") == std::string::npos);
    const auto pointer_state = h.of_type("lesson.state").back();
    CHECK(pointer_state["focus"]["pointer"] == "p");
    CHECK(pointer_state["focus"]["target"] == "apples");
    CHECK(pointer_state["focus"]["value"] == 3);
    CHECK(pointer_state["selected_axis"] == "");

    h.ui("lesson.control", {{"action","example_vector_projection"}}, ViewId::Panel);
    CHECK(h.of_type("lesson.state").back()["axis_selectable"] == false);
    CHECK(h.of_type("lesson.state").back()["selected_axis"] == "");
    h.ui("lesson.axis_select", {{"axis","world_x"}}, ViewId::Panel);
    REQUIRE(h.has("host.error"));
    CHECK(h.of_type("host.error").back()["code"] == "lesson_axis_unavailable");
    CHECK(h.transport.calls == 4);
}

TEST_CASE("selected cube context belongs only to the related turn", "[controller][drawing][lesson]") {
    Harness h("cube-topic");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.ui("lesson.control", {{"action","example_local_world_cube"}}, ViewId::Panel);
    h.ui("lesson.axis_select", {{"axis","local_x"}}, ViewId::Panel);
    SECTION("referring to the drawing takes one ordinary answer and retains the selection") {
        script_reply(h.transport, {"It moves with the cube."});
        h.ui("chat.send", {{"request_id","motion"},{"text","Why did that one move in the drawing?"}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 1);
        CHECK(h.last_request_body().dump().find("Selected axis: local_x") != std::string::npos);
        CHECK(h.of_type("lesson.state").back()["selected_axis"] == "local_x");
        CHECK(h.spoken.back() == "It moves with the cube.");
    }
    SECTION("ordinary questions and text-only requests have no leftover scene") {
        const auto text = GENERATE("Text only: what is two plus two?", "What is two plus two?");
        script_reply(h.transport, {"Four."});
        h.ui("chat.send", {{"request_id","new-topic"},{"text",text}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 1);
        CHECK(h.last_request_body().dump().find("Current cube pose:") == std::string::npos);
        CHECK(h.of_type("lesson.state").back()["count"] == 0);
        CHECK(h.of_type("lesson.state").back()["axis_locked"] == false);
    }
    SECTION("an intent failure releases the lock without answering") {
        script_reply(h.transport, {"bad intent"});
        const auto spoken = h.spoken.size();
        h.controller->submit_voice_text("Can you explain that axis?");
        h.controller->set_muted(true);
        REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
        CHECK(h.has("voice.state"));
        CHECK(h.spoken.size() == spoken);
        CHECK_FALSE(h.has("chat.started"));
        CHECK(h.of_type("app.state").back()["busy"] == false);
        CHECK(h.of_type("lesson.state").back()["axis_locked"] == false);
        h.ui("lesson.axis_select", {{"axis","world_y"}}, ViewId::Panel);
        CHECK(h.of_type("lesson.state").back()["selected_axis"] == "world_y");
    }
    SECTION("a cancelled or failed voice explanation keeps the cube ready for a retry") {
        const bool cancel = GENERATE(false, true);
        if (cancel) script_reply(h.transport, {"This answer should not play."});
        else h.transport.outcome = HttpOutcome::ConnectFailed;
        const auto spoken = h.spoken.size();
        h.controller->submit_voice_text("Why did that one move?");
        if (cancel) h.ui("voice.cancel");
        REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
        CHECK(h.spoken.size() == spoken);
        CHECK(h.of_type("lesson.state").back()["axis_locked"] == false);
        CHECK(h.of_type("lesson.state").back()["selected_axis"] == "local_x");
        CHECK(h.of_type("lesson.state").back()["prepared"] == true);
    }
}

TEST_CASE("illustrated voice replies do not leave longer explanations in chat", "[controller][drawing][voice]") {
    Harness h("illustrated-voice-first");
    int reveals = 0;
    std::vector<std::function<void(bool)>> endings;
    h.make_controller([&](auto& deps) {
        deps.reveal_drawing = [&] { ++reveals; };
        deps.narrate_lesson = [&](std::string narration, std::string, std::function<void(bool)> done) {
            h.spoken.push_back(std::move(narration));
            endings.push_back(std::move(done));
        };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "test";
    SECTION("a model that returned only a sketch caption still reads the complete explanation") {
        script_reply(h.transport, {
            "Two worker threads split the calculation. They can run in parallel on different cores. "
            "The main thread waits for them to finish and then combines the partial results. "
            "Use a mutex before two workers update the same data.",
            R"(<buddy_canvas>{"steps":[{"say":"These boxes are the workers.","draw":[["flow",["Main","Workers","Join"]]]}]}</buddy_canvas>)"});
        h.controller->submit_voice_text("How does multithreaded computation work?");
        REQUIRE(h.wait_for_reply());
        REQUIRE(h.spoken.size() == 1);
        CHECK(h.spoken.front().find("different cores") != std::string::npos);
        CHECK(h.spoken.front().find("mutex") != std::string::npos);
        CHECK(h.captions.back() == "Step 1 of 1");
    }
    SECTION("narration plays once per drawing step, and includes what chat omits") {
        script_reply(h.transport, {"Here's the overview.",
            R"(<buddy_canvas>{"steps":[{"say":"Main divides the work so each worker has its own input.","draw":[["flow",["Main","Split"]]]},{"say":"The workers can calculate simultaneously on separate cores, then main joins them.","draw":[["flow",["Workers","Join"]]]}]}</buddy_canvas>)"});
        h.controller->submit_voice_text("How does multithreaded computation work?");
        REQUIRE(h.wait_for_reply());
        REQUIRE(h.spoken.size() == 1);
        CHECK(h.captions.back() == "Step 1 of 2");
        REQUIRE(endings.size() == 1);
        auto advance = endings.front();
        advance(true);
        h.pump();
        REQUIRE(h.spoken.size() == 2);
        CHECK(h.spoken[1].find("separate cores") != std::string::npos);
        CHECK(h.captions.back() == "Step 2 of 2");
    }
    CHECK(reveals == 1);
    CHECK(h.opened_main.empty());
    CHECK(h.last_request_body()["system"].get<std::string>().find("chat is optional") != std::string::npos);
}

TEST_CASE("drawing failures, cancellation and text-only requests leave model data off the canvas", "[controller][drawing]") {
    Harness h("model-drawing-failure");
    int reveals = 0;
    h.make_controller([&](auto& deps) { deps.reveal_drawing = [&] { ++reveals; }; });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "test";
    SECTION("invalid geometry gets one repair and a useful failure message") {
        script_reply(h.transport, {"A wheel turns.<buddy_canvas>{\"steps\": []}</buddy_canvas>"});
        h.ui("chat.send",{{"request_id","wheel"},{"text","Draw a wheel."}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 2);
        REQUIRE(h.has("host.error"));
        CHECK(h.of_type("host.error").back()["code"] == "drawing_failed");
    }
    SECTION("an explicit prose request wins if the model still emits a drawing") {
        script_reply(h.transport, {"A wheel turns.<buddy_canvas>",
            R"({"steps":[{"say":"A wheel.","draw":[["circle",240,100,80]]}]})","</buddy_canvas>"});
        h.ui("chat.send",{{"request_id","wheel"},{"text","Text only: explain a wheel."}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 1);
        CHECK(h.of_type("host.error").empty());
    }
    SECTION("a cancelled incomplete drawing is never repaired or revealed") {
        h.transport.chunks = {sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"Turning.<buddy_canvas>{"}})")};
        h.transport.block_after_first_chunk = true;
        h.ui("chat.send",{{"request_id","wheel"},{"text","Draw a wheel."}});
        REQUIRE(h.has("chat.started"));
        h.ui("chat.cancel",{{"request_id","wheel"}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 1);
    }
    CHECK(reveals == 0);
    h.ui("app.ready");
    CHECK(h.of_type("chat.history").back().dump().find("buddy_canvas") == std::string::npos);
}

TEST_CASE("local drawing requests negotiate once and leave ordinary chat settings alone", "[controller][drawing]") {
    Harness h("local-drawing-negotiation");
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},
                                   {"model","google/GEMMA-4-12B-it"}});
    const std::string square = R"({"steps":[{"say":"A square.","draw":[["box",20,20,80,80]]}]})";
    std::string prompt = "Draw a square.";
    bool plain = false;
    bool retry = false;
    auto fail = [&](int status, const std::string& error) {
        h.transport.status = status;
        h.transport.content_type = "application/json";
        h.transport.chunks = {json{{"error", {{"message", error}}}}.dump()};
    };
    SECTION("ordinary chat") {
        plain = true;
        prompt = "Hello";
        script_openai_reply(h.transport, {"Hello"});
    }
    SECTION("valid structured scene") {
        script_openai_reply(h.transport, {square});
    }
    SECTION("an unsupported schema is retried once without the extension fields") {
        retry = true;
        fail(500, "JSON schema error: schema must be an object");
        h.transport.on_request = [&](int call) {
            if (call == 2) {
                h.transport.status = 200;
                h.transport.content_type = "text/event-stream";
                script_openai_reply(h.transport, {"```json\n" + square + "\n```"});
            }
        };
    }
    SECTION("a busy server is not retried") { fail(500, "backend busy"); }
    SECTION("a missing model is not retried") { fail(404, "model not found"); }
    h.ui("chat.send", {{"request_id","r1"},{"text",prompt}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(h.transport.calls == (retry ? 2 : 1));
    const auto body = h.last_request_body();
    CHECK(body.contains("response_format") == (!retry && !plain));
    CHECK(body.contains("reasoning_budget_tokens") == (!retry && !plain));
    if (plain) CHECK_FALSE(body.contains("max_completion_tokens"));
    else CHECK(body.at("max_completion_tokens") == 2048);
    if (!plain && !retry) CHECK(body.at("reasoning_budget_tokens") == 1024);
    CHECK(h.has("chat.error") == (h.transport.status >= 400));
    if (!plain && h.transport.status == 200) {
        REQUIRE(h.has("lesson.state"));
        CHECK(h.of_type("lesson.state").back()["caption"] == "A square.");
    }
}

TEST_CASE("an unsuccessful or cancelled drawing clears the previous model scene", "[controller][drawing]") {
    Harness h("drawing-clear-old");
    std::vector<overlay::Command> visible;
    h.make_controller([&](auto& deps) { deps.draw_lesson = [&](auto shapes, const auto&) { visible = std::move(shapes); }; });
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    script_openai_reply(h.transport, {R"({"steps":[{"say":"Start here.","draw":[["circle",40,40,15]]}]})"});
    h.ui("chat.send", {{"request_id","first"},{"text","Draw a circle."}});
    REQUIRE(h.wait_for_reply());
    REQUIRE_FALSE(visible.empty());
    h.sent.clear();
    SECTION("invalid replacement") {
        script_openai_reply(h.transport, {"{}"});
        h.ui("chat.send", {{"request_id","next"},{"text","Draw a different diagram."}});
    }
    SECTION("cancelled replacement") {
        h.transport.block_after_first_chunk = true;
        h.ui("chat.send", {{"request_id","next"},{"text","Draw a different diagram."}});
        h.ui("chat.cancel", {{"request_id","next"}});
    }
    SECTION("disconnected server") {
        h.transport.outcome = HttpOutcome::ConnectFailed;
        h.ui("chat.send", {{"request_id","next"},{"text","Draw a different diagram."}});
    }
    REQUIRE(h.wait_for_reply());
    CHECK(visible.empty());
}

TEST_CASE("a disconnected clock is repaired before the panel shows any geometry", "[controller][drawing]") {
    Harness h("dial-repair");
    std::vector<overlay::Drawing> revealed;
    h.make_controller([&](auto& deps) {
        deps.draw_lesson = [&](const auto& shapes, const auto&) {
            if (!shapes.empty()) revealed.push_back(shapes);
        };
    });
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    const std::string detached = R"({"steps":[{"say":"Face.","draw":[["circle",200,160,100]]},{"say":"Hands.","draw":[["line",200,160,140,160],["line",200,160,200,75]]}]})";
    const std::string together = R"({"steps":[{"say":"The short hand points to nine.","draw":[["dial",12,9,0]]}]})";
    h.transport.on_request = [&](int call) { script_openai_reply(h.transport, {call == 1 ? detached : together}); };
    h.ui("chat.send", {{"request_id","dial"},{"text","Draw an analog clock at nine and explain its hands."}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(h.transport.calls == 2);
    REQUIRE(revealed.size() == 1);
    const auto& face = std::get<overlay::Circle>(revealed.front().front());
    int hands = 0;
    for (const auto& shape : revealed.front()) {
        if (const auto* hand = std::get_if<overlay::Line>(&shape)) {
            CHECK(hand->x1 == face.x);
            CHECK(hand->y1 == face.y);
            ++hands;
        }
    }
    CHECK(hands == 2);
}

TEST_CASE("a hand-placed range uses one bounded sequence repair", "[controller][drawing]") {
    std::ifstream file(std::filesystem::path(BUDDY_SOURCE_DIR) / "docs/verification/m2.1/dec05-retest/results.json");
    REQUIRE(file.is_open());
    const auto cases = json::parse(file).at("cases");
    const auto saved = std::find_if(cases.begin(), cases.end(), [](const json& entry) {
        return entry.at("id") == "search";
    });
    REQUIRE(saved != cases.end());
    const auto original = json{{"steps",saved->at("steps")}}.dump();
    const auto question = saved->at("prompt").get<std::string>();
    const std::string row = R"({"steps":[{"say":"Keep the final three values.","draw":[["sequence",["2","4","6","8","10","12","14"],3,"Midpoint",4,6,"Remaining"]]}]})";
    const std::string square = R"({"steps":[{"say":"A square.","draw":[["box",20,20,20,20]]}]})";

    Harness h("ordered-range-repair");
    std::vector<overlay::Command> visible;
    h.make_controller([&](auto& deps) { deps.draw_lesson = [&](auto shapes, const auto&) { visible = std::move(shapes); }; });
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    std::string repair;
    SECTION("an inclusive range renders") { repair = row; }
    SECTION("a backend ignoring the repair schema cannot display a replacement shape") { repair = square; }
    h.transport.on_request = [&](int call) { script_openai_reply(h.transport, {call == 1 ? original : repair}); };
    h.ui("chat.send", {{"request_id","range"},{"text",question}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(h.transport.calls == 2);
    const auto schema = h.last_request_body().at("response_format").at("json_schema").at("schema");
    const auto& draw = schema.at("properties").at("steps").at("items").at("properties").at("draw");
    REQUIRE(draw.at("items").at("prefixItems").at(0).at("const") == "sequence");
    CHECK(draw.at("maxItems") == 1);
    CHECK(visible.empty() == (repair == square));
    CHECK(h.has("host.error") == (repair == square));
}

TEST_CASE("controller: an overlap relation failure triggers bounded repair and only renders valid shared geometry", "[controller][drawing]") {
    const std::string touching_bad = R"({"steps":[{"say":"The 'X' represents the intersection of sets A and B, common to both.","draw":[["circle",200,176,90],["circle",380,176,90],["text",120,250,"A"],["text",430,250,"B"],["text",280,160,"X"]]}]})";
    const std::string overlapping_good = R"({"steps":[{"say":"X is inside the shared coverage area of both A and B.","draw":[["circle",240,176,90],["circle",336,176,90],["text",170,167,"A"],["text",390,167,"B"],["text",283,167,"X"]]}]})";

    SECTION("repair succeeds with diagnostic feedback") {
        Harness h("overlap-repaired");
        std::vector<overlay::Command> visible;
        h.make_controller([&](auto& deps) { deps.draw_lesson = [&](auto shapes, const auto&) { visible = std::move(shapes); }; });
        h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
        h.transport.on_request = [&](int call) {
            script_openai_reply(h.transport, {call == 1 ? touching_bad : overlapping_good});
        };
        h.ui("chat.send", {{"request_id","cov"},{"text","Draw two overlapping coverage areas A and B and put X inside both."}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 2);
        CHECK(h.last_request_body().dump().find("180 units apart") != std::string::npos);
        CHECK(h.of_type("host.error").empty());
        REQUIRE(visible.size() == 5);
    }

    SECTION("exhausted repair keeps contradictory geometry off the canvas") {
        Harness h("overlap-failed");
        std::vector<overlay::Command> visible;
        h.make_controller([&](auto& deps) { deps.draw_lesson = [&](auto shapes, const auto&) { visible = std::move(shapes); }; });
        h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
        h.transport.on_request = [&](int) {
            script_openai_reply(h.transport, {touching_bad});
        };
        h.ui("chat.send", {{"request_id","cov-fail"},{"text","Draw two overlapping coverage areas A and B and put X inside both."}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 2);
        CHECK(visible.empty());
        REQUIRE(h.has("host.error"));
        CHECK(h.of_type("host.error").back()["code"] == "drawing_failed");
    }

    SECTION("intentional touching circles succeed without repair") {
        Harness h("touching-preserved");
        std::vector<overlay::Command> visible;
        h.make_controller([&](auto& deps) { deps.draw_lesson = [&](auto shapes, const auto&) { visible = std::move(shapes); }; });
        h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
        script_openai_reply(h.transport, {R"({"steps":[{"say":"Two circles touching at a single point.","draw":[["circle",200,176,90],["circle",380,176,90]]}]})"});
        h.ui("chat.send", {{"request_id","touch"},{"text","Draw two circles that touch at one point without overlapping."}});
        REQUIRE(h.wait_for_reply());
        CHECK(h.transport.calls == 1);
        CHECK(h.of_type("host.error").empty());
        REQUIRE(visible.size() == 2);
    }
}

TEST_CASE("a chat example advances its desktop drawing after real Kokoro playback", "[.lesson-desktop]") {
    std::atomic<int> played{0};
    std::atomic<bool> used_prepared{false};
    kokoro::Narrator narrator(paths::exe_dir() / "kokoro", {}, [&](std::string status) {
        if (status.starts_with("Kokoro (af_heart). Playback started in ")) ++played;
        if (status.ends_with("(prepared step).")) used_prepared.store(true);
    });
    OverlayWindow window(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(window.create());
    Harness h("pointer-desktop");
    h.make_controller([&](auto& deps) {
        deps.draw_lesson = [&](auto drawing, const auto&) {
            window.set_commands(std::move(drawing));
            UpdateWindow(window.hwnd());
        };
        deps.prepare_local_speech = [&] { narrator.prepare(); };
        deps.narrate_lesson = [&](auto sentence, auto next, auto done) {
            narrator.speak(std::move(sentence), std::move(done), std::move(next));
        };
        deps.stop_speech = [&] { narrator.stop(); };
    });
    h.ui("settings.set_provider", {{"provider", "local"}, {"base_url", "http://127.0.0.1:9931/v1"}, {"model", "test"}});
    script_openai_reply(h.transport, {"Here is an example.\n~~~cpp\nint score=2; int *p=&score; *p=4;\n~~~"});
    h.ui("chat.send", {{"request_id","desktop-example"}, {"text","Can you illustrate an integer pointer in C++?"}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(IsWindowVisible(window.hwnd()));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (std::chrono::steady_clock::now() < deadline) {
        h.pump();
        auto states = h.of_type("lesson.state");
        if (!states.empty() && states.back()["step"] == 2 && states.back()["playing"] == false) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    CHECK(played == 2);
    CHECK(used_prepared.load());
    CHECK(h.of_type("lesson.state").back()["step"] == 2);
    CHECK(h.of_type("lesson.state").back()["playing"] == false);
    CHECK(h.captions.back().starts_with("Step "));
    CHECK(h.transport.calls == 1);
    h.ui("lesson.control", {{"action","dismiss"}});
    CHECK_FALSE(IsWindowVisible(window.hwnd()));
}

TEST_CASE("controller: a chat streams started, deltas and done", "[controller]") {
    Harness h("stream");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    script_reply(h.transport, {"Hello", " ", "world"});

    h.ui("chat.send", {{"request_id", "r1"}, {"text", "say hello"}});
    CHECK(h.controller->chat_in_progress());
    REQUIRE(h.wait_for_reply());
    CHECK_FALSE(h.controller->chat_in_progress());

    const auto started = h.of_type("chat.started");
    REQUIRE(started.size() == 1);
    CHECK(started[0] == json{{"request_id", "r1"}, {"provider", "anthropic"}, {"model", "claude-opus-5-5"}, {"text", "say hello"}});

    std::string text;
    for (const json& delta : h.of_type("chat.delta")) {
        CHECK(delta["request_id"] == "r1");
        text += delta["text"].get<std::string>();
    }
    CHECK(text == "Hello world");

    const auto done = h.of_type("chat.done");
    REQUIRE(done.size() == 1);
    CHECK(done[0]["stop_reason"] == "end_turn");
    CHECK(done[0]["input_tokens"] == 20);
    CHECK(done[0]["output_tokens"] == 5);
    CHECK_FALSE(h.has("chat.error"));

    // The request went to the configured endpoint with the stored key and the tutor prompt.
    CHECK(h.transport.last_request.url == "https://api.anthropic.com/v1/messages");
    bool has_auth = false;
    for (const auto& [name, value] : h.transport.last_request.headers) {
        if (name == "Authorization") has_auth = value == "Bearer sk-ant-test";
    }
    CHECK_FALSE(has_auth);
    const json body = h.last_request_body();
    CHECK(body["model"] == "claude-opus-5-5");
    CHECK(body["system"].is_string());
    REQUIRE(body["messages"].size() == 1);
    CHECK(body["messages"][0] == json{{"role", "user"}, {"content", "say hello"}});
}

TEST_CASE("controller: the conversation history is sent on the next turn", "[controller]") {
    Harness h("history");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    script_reply(h.transport, {"first answer"});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "first question"}});
    REQUIRE(h.wait_for_reply());

    h.sent.clear();
    script_reply(h.transport, {"second answer"});
    h.ui("chat.send", {{"request_id", "r2"}, {"text", "second question"}});
    REQUIRE(h.wait_for_reply());

    const json body = h.last_request_body();
    REQUIRE(body["messages"].size() == 3);
    CHECK(body["messages"][0]["content"] == "first question");
    CHECK(body["messages"][1] == json{{"role", "assistant"}, {"content", "first answer"}});
    CHECK(body["messages"][2]["content"] == "second question");

    SECTION("chat.clear forgets it") {
        h.ui("chat.clear");
        CHECK(h.has("chat.cleared"));
        script_reply(h.transport, {"fresh"});
        h.ui("chat.send", {{"request_id", "r3"}, {"text", "new topic"}});
        REQUIRE(h.pump_until([&] { return h.of_type("chat.done").size() == 2; }));
        CHECK(h.last_request_body()["messages"].size() == 1);
    }
}

TEST_CASE("controller: a failed request reports the error and is not kept in the history", "[controller]") {
    Harness h("failure");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "wrong";
    h.transport.status = 401;
    h.transport.content_type = "application/json";
    h.transport.chunks = {R"({"error":{"message":"invalid x-api-key"}})"};

    h.ui("chat.send", {{"request_id", "r1"}, {"text", "question"}});
    REQUIRE(h.wait_for_reply());
    const auto errors = h.of_type("chat.error");
    REQUIRE(errors.size() == 1);
    CHECK(errors[0]["code"] == "auth_failed");
    CHECK(errors[0]["message"] == "invalid x-api-key");
    CHECK_FALSE(h.controller->chat_in_progress());

    // Trying again must not send the failed question twice.
    h.sent.clear();
    h.transport.status = 200;
    h.transport.content_type = "text/event-stream";
    script_reply(h.transport, {"ok"});
    h.ui("chat.send", {{"request_id", "r2"}, {"text", "question"}});
    REQUIRE(h.wait_for_reply());
    CHECK(h.last_request_body()["messages"].size() == 1);
}

TEST_CASE("controller: cancel stops a running reply", "[controller]") {
    Harness h("cancel");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.transport.chunks = {
        sse(R"({"type":"message_start","message":{"usage":{"input_tokens":1}}})") +
            sse(R"({"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}})") +
            sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"partial"}})"),
        sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"never"}})")};
    h.transport.block_after_first_chunk = true;

    h.ui("chat.send", {{"request_id", "r1"}, {"text", "long question"}});
    REQUIRE(h.pump_until([&] { return h.has("chat.delta"); }));

    SECTION("a second send while busy is refused") {
        h.ui("chat.send", {{"request_id", "r2"}, {"text", "impatient"}});
        const auto errors = h.of_type("chat.error");
        REQUIRE(errors.size() == 1);
        CHECK(errors[0]["request_id"] == "r2");
        CHECK(errors[0]["code"] == "busy");
    }
    SECTION("cancelling a different request id does nothing") {
        h.ui("chat.cancel", {{"request_id", "other"}});
        h.pump();
        CHECK(h.controller->chat_in_progress());
    }

    h.ui("chat.cancel", {{"request_id", "r1"}});
    REQUIRE(h.pump_until([&] { return h.has("chat.done"); }));
    const auto done = h.of_type("chat.done");
    CHECK(done[0]["request_id"] == "r1");
    CHECK(done[0]["stop_reason"] == "cancelled");
    CHECK_FALSE(h.controller->chat_in_progress());
}

TEST_CASE("controller: destroying the controller mid-reply does not hang or crash", "[controller]") {
    Harness h("teardown");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.transport.chunks = {
        sse(R"({"type":"message_start","message":{"usage":{"input_tokens":1}}})") +
            sse(R"({"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}})") +
            sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"partial"}})")};
    h.transport.block_after_first_chunk = true;
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "question"}});
    REQUIRE(h.pump_until([&] { return h.has("chat.delta"); }));

    h.controller.reset();   // like closing the window while a reply is streaming
    h.pump();               // tasks queued by the dying worker must be harmless
    SUCCEED();
}

TEST_CASE("controller: switching theme is saved and survives a restart", "[controller]") {
    Harness h("theme");
    h.ui("settings.set_theme", {{"theme", "light"}});
    REQUIRE(h.of_type("app.state").size() == 1);
    CHECK(h.of_type("app.state")[0]["theme"] == "light");
    CHECK(h.controller->active_theme().id == "light");

    h.ui("settings.set_theme", {{"theme", "no-such-theme"}});
    REQUIRE(h.of_type("host.error").size() == 1);
    CHECK(h.of_type("host.error")[0]["code"] == "unknown_theme");
    CHECK(h.controller->active_theme().id == "light");

    h.sent.clear();
    h.make_controller();   // a new controller reads the settings file written by the old one
    h.ui("app.ready");
    CHECK(h.of_type("app.state")[0]["theme"] == "light");
}

TEST_CASE("controller: provider settings are validated", "[controller]") {
    Harness h("provider");

    h.ui("settings.set_provider",
         {{"provider", "openai"}, {"base_url", "http://example.com/v1"}, {"model", "some-model"}});
    REQUIRE(h.of_type("host.error").size() == 1);
    CHECK(h.of_type("host.error")[0]["code"] == "invalid_base_url");
    CHECK_FALSE(h.has("app.state"));

    h.ui("settings.set_provider", {{"provider", "made-up"}, {"base_url", "https://x.example/v1"}, {"model", "m"}});
    CHECK(h.of_type("host.error")[1]["code"] == "unknown_provider");

    h.ui("settings.set_provider",
         {{"provider", "openai"}, {"base_url", "https://api.openai.com/v1/"}, {"model", "some-model"}});
    REQUIRE(h.of_type("app.state").size() == 1);
    const json state = h.of_type("app.state")[0];
    CHECK(state["provider"] == "openai");
    CHECK(state["providers"][1]["base_url"] == "https://api.openai.com/v1");   // normalised
    CHECK(state["providers"][1]["model"] == "some-model");
}

TEST_CASE("controller: a server on this PC needs no key", "[controller]") {
    Harness h("loopback");
    h.ui("settings.set_provider",
         {{"provider", "openai"}, {"base_url", "http://127.0.0.1:9931/v1"}, {"model", "local-model"}});
    script_openai_reply(h.transport, {"local reply"});

    h.ui("chat.send", {{"request_id", "r1"}, {"text", "hi"}});
    REQUIRE(h.wait_for_reply());
    CHECK(h.has("chat.done"));
    CHECK(h.transport.last_request.url == "http://127.0.0.1:9931/v1/chat/completions");
    for (const auto& [name, value] : h.transport.last_request.headers) CHECK(name != "Authorization");
}

TEST_CASE("controller: a provider without a model cannot chat", "[controller]") {
    Harness h("nomodel");
    h.credentials.entries["apikey/openai/https://api.openai.com"] = "k";
    h.ui("settings.set_provider", {{"provider", "openai"}, {"base_url", "https://api.openai.com/v1"}, {"model", ""}});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "hi"}});
    REQUIRE(h.of_type("chat.error").size() == 1);
    CHECK(h.of_type("chat.error")[0]["code"] == "not_configured");
    CHECK(h.transport.calls == 0);
}

TEST_CASE("controller: an API key is stored in the credential store and never sent back", "[controller]") {
    Harness h("key");
    h.ui("settings.set_api_key", {{"provider", "anthropic"}, {"base_url", "https://api.anthropic.com/v1"}, {"key", "sk-ant-very-secret-123"}});

    CHECK(h.credentials.entries.at("apikey/anthropic/https://api.anthropic.com") == "sk-ant-very-secret-123");
    REQUIRE(h.of_type("app.state").size() == 1);
    CHECK(h.of_type("app.state")[0]["providers"][0]["has_key"] == true);
    CHECK(h.of_type("app.state")[0]["providers"][1]["has_key"] == false);
    CHECK(h.all_text_sent().find("very-secret") == std::string::npos);

    // The key is not in the settings file either.
    h.ui("settings.set_theme", {{"theme", "light"}});   // forces a save
    std::ifstream file(h.dir / "settings.json");
    const std::string saved((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CHECK_FALSE(saved.empty());
    CHECK(saved.find("very-secret") == std::string::npos);

    h.ui("settings.clear_api_key", {{"provider", "anthropic"}, {"base_url", "https://api.anthropic.com/v1"}});
    CHECK(h.credentials.entries.count("apikey/anthropic/https://api.anthropic.com") == 0);
    CHECK(h.of_type("app.state").back()["providers"][0]["has_key"] == false);

    h.ui("settings.set_api_key", {{"provider", "made-up"}, {"base_url", "https://api.anthropic.com/v1"}, {"key", "k"}});
    CHECK(h.of_type("host.error").back()["code"] == "unknown_provider");
}

TEST_CASE("controller: credentials follow the saved origin across edits and restarts", "[controller]") {
    Harness h("key-origins");
    h.credentials.entries["apikey/openai"] = "legacy-key";
    auto select_endpoint = [&](const std::string& base_url) {
        h.ui("settings.set_provider", {{"provider", "openai"}, {"base_url", base_url}, {"model", "m"}});
    };
    const std::string original = "https://api.openai.com/v1";
    select_endpoint(original);
    REQUIRE_FALSE(h.of_type("app.state").back()["providers"][1]["has_key"].get<bool>());
    h.ui("chat.send", {{"request_id", "legacy"}, {"text", "hello"}});
    CHECK(h.transport.calls == 0);
    h.ui("settings.set_api_key", {{"provider", "openai"}, {"base_url", original}, {"key", "origin-key"}});

    select_endpoint("https://api.openai.com:8443/v1");
    CHECK_FALSE(h.of_type("app.state").back()["providers"][1]["has_key"].get<bool>());
    h.ui("settings.set_api_key", {{"provider", "openai"}, {"base_url", original}, {"key", "stale-form-key"}});
    CHECK(h.of_type("host.error").back()["code"] == "endpoint_changed");
    h.ui("chat.send", {{"request_id", "other_port"}, {"text", "hello"}});
    CHECK(h.transport.calls == 0);

    select_endpoint("http://127.0.0.1:8765/v1");
    script_openai_reply(h.transport, {"hello"});
    h.sent.clear();
    h.ui("chat.send", {{"request_id", "other_host"}, {"text", "hello"}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(h.has("chat.done"));
    for (const auto& [name, value] : h.transport.last_request.headers) CHECK(name != "Authorization");

    select_endpoint("https://API.OPENAI.COM:443/another-path");
    h.make_controller();
    h.sent.clear();
    h.ui("chat.send", {{"request_id", "back"}, {"text", "hello"}});
    REQUIRE(h.wait_for_reply());
    REQUIRE(h.has("chat.done"));
    const auto& headers = h.transport.last_request.headers;
    CHECK(std::find(headers.begin(), headers.end(), std::pair<std::string, std::string>{
        "Authorization", "Bearer origin-key"}) != headers.end());
}

TEST_CASE("controller: reviewed pixels belong to one typed draft", "[controller][capture]") {
    auto window = CreateWindowExW(0, L"STATIC", L"Buddy capture fixture", WS_POPUP, 0, 0, 16, 16,
                                  nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(window != nullptr);
    const auto cleanup = wil::scope_exit([&] { DestroyWindow(window); });
    const auto ui_thread = std::this_thread::get_id();
    std::atomic<bool> captured_off_ui = false;
    bool completion_delivered = false;
    Harness h("draft-attachment");
    h.make_controller([&](AppController::Deps& deps) {
        deps.run_on_ui = [&, post = deps.run_on_ui](std::function<void()> task) {
            post([&, task = std::move(task)] {
                task();
                completion_delivered = true;
            });
        };
        deps.capture_foreground_window = [window](ViewId) { return window; };
        deps.capture_frame = [&](const capture::TargetResult&, int, std::stop_token) {
            captured_off_ui = std::this_thread::get_id() != ui_thread;
            return capture::FrameResult{capture::Frame{1, 1, 4, {0, 64, 128, 255}}, {}};
        };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "test";
    script_reply(h.transport, {"reply"});
    h.ui("capture.request", {{"target", "window"}, {"preview", true}}, ViewId::Panel);

    SECTION("a changed destination invalidates even a preview still being encoded") {
        h.ui("settings.set_provider", {{"provider", "anthropic"}, {"base_url", "https://other.example/v1"}, {"model", "m"}});
        REQUIRE(h.pump_until([&] { return completion_delivered; }));
        REQUIRE_FALSE(h.has("capture.preview"));
        h.ui("capture.request", {{"target", "window"}, {"preview", true}}, ViewId::Panel);
        REQUIRE(h.pump_until([&] { return h.has("capture.preview"); }));
        const auto previews = h.of_type("capture.preview");
        REQUIRE(previews.size() == 1);
        CHECK(previews[0]["destination"].get<std::string>().find("other.example") != std::string::npos);
    }

    SECTION("a voice turn and the other composer cannot use the draft attachment") {
        REQUIRE(h.pump_until([&] { return h.has("capture.preview"); }));
        CHECK(captured_off_ui.load());
        const json preview = h.of_type("capture.preview").back();
        const json id = preview["capture_id"];
        const json draft{{"request_id", "draft"}, {"text", "Explain this"}, {"capture_id", id}};
        h.ui("chat.send", draft, ViewId::Panel);
        CHECK(h.of_type("chat.error").back()["code"] == "capture_stale");
        h.ui("capture.resolve", {{"capture_id", id}, {"action", "approve"}}, ViewId::Panel);
        h.ui("chat.send", draft, ViewId::Main);
        CHECK(h.of_type("chat.error").back()["code"] == "capture_stale");
        CHECK(h.transport.calls == 0);

        h.sent.clear();
        h.controller->submit_voice_text("An unrelated question");
        REQUIRE(h.wait_for_reply());
        REQUIRE(h.has("chat.done"));
        CHECK(h.last_request_body()["messages"].back()["content"].is_string());
        CHECK_FALSE(h.has("capture.used"));
        h.sent.clear();
        h.ui("chat.send", draft, ViewId::Panel);
        REQUIRE(h.wait_for_reply());
        REQUIRE(h.has("chat.done"));
        CHECK(h.last_request_body()["messages"].back()["content"][1]["source"]["data"] == preview["base64"]);
        h.ui("chat.send", draft, ViewId::Panel);
        CHECK(h.of_type("chat.error").back()["code"] == "capture_stale");
        CHECK(h.transport.calls == 2);
    }
}

TEST_CASE("controller: UI log lines are accepted quietly", "[controller]") {
    Harness h("uilog");
    h.ui("ui.log", {{"level", "warn"}, {"message", "CSP blocked connect-src: https://example.com"}});
    CHECK(h.sent.empty());
}

// ---- companion shell (M1.5) ----

TEST_CASE("controller: only the main window receives conversation history", "[controller][shell]") {
    Harness h("history-sync");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    script_reply(h.transport, {"the answer"});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "the question"}});
    REQUIRE(h.wait_for_reply());

    h.sent.clear();
    h.ui("app.ready", json::object(), ViewId::Panel);
    CHECK_FALSE(h.has("chat.history"));
    h.sent.clear();
    h.ui("app.ready");
    REQUIRE(h.sent.size() == 2);
    CHECK(h.sent[0]["type"] == "app.state");
    CHECK(h.sent[1]["type"] == "chat.history");
    const json history = h.sent[1]["payload"];
    REQUIRE(history["messages"].size() == 2);
    CHECK(history["messages"][0] == json{{"role", "user"}, {"text", "the question"}});
    CHECK(history["messages"][1] == json{{"role", "assistant"}, {"text", "the answer"}});
    CHECK(history["active_request"].is_null());
}

TEST_CASE("controller: history sent mid-reply carries the partial text", "[controller][shell]") {
    Harness h("history-partial");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.transport.chunks = {
        sse(R"({"type":"message_start","message":{"usage":{"input_tokens":1}}})") +
            sse(R"({"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}})") +
            sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"so far"}})"),
        sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"never"}})")};
    h.transport.block_after_first_chunk = true;
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "long one"}});
    REQUIRE(h.pump_until([&] { return h.has("chat.delta"); }));

    h.ui("app.ready");
    const json history = h.of_type("chat.history").back();
    CHECK(history["active_request"] == "r1");
    CHECK(history["active_model"] == "claude-opus-5-5");
    CHECK(history["partial"] == "so far");
    REQUIRE(history["messages"].size() == 1);
    CHECK(history["messages"][0]["text"] == "long one");

    h.ui("chat.cancel", {{"request_id", "r1"}});
    REQUIRE(h.pump_until([&] { return h.has("chat.done"); }));
}

TEST_CASE("controller: first run is detected from the missing settings file", "[controller][shell]") {
    Harness h("first-run");
    CHECK(h.controller->first_run());
    h.ui("settings.set_theme", {{"theme", "light"}});   // writes the settings file
    h.make_controller();
    CHECK_FALSE(h.controller->first_run());
}

TEST_CASE("controller: the stored hotkey is registered and reported in the state", "[controller][shell]") {
    Harness h("hotkey-ok");
    CHECK(h.controller->hotkey_id() == 0);
    CHECK(h.controller->apply_stored_hotkey() == hotkey::Status::Active);
    CHECK(h.controller->hotkey_id() != 0);
    CHECK(h.registrar.ours.size() == 1);

    h.ui("app.ready");
    const json state = h.of_type("app.state")[0];
    CHECK(state["hotkey"] == json{{"requested", "Alt+Shift+Space"}, {"active", "Alt+Shift+Space"}, {"status", "active"}, {"message", ""}});
    CHECK(state["panel"] == json{{"hide_on_click_away", true}, {"pinned", false}, {"captions_first", true}});
    CHECK(state["muted"] == false);
}

TEST_CASE("controller: a hotkey taken at start-up is reported, with no live hotkey", "[controller][shell]") {
    Harness h("hotkey-taken-start");
    h.registrar.taken_elsewhere = {*hotkey::parse("Alt+Shift+Space").binding};
    CHECK(h.controller->apply_stored_hotkey() == hotkey::Status::Taken);
    CHECK(h.controller->hotkey_id() == 0);
    CHECK(h.controller->hotkey_active().empty());
    CHECK(h.controller->hotkey_message().find("already used by another app") != std::string::npos);

    h.ui("app.ready");
    const json hotkey = h.of_type("app.state")[0]["hotkey"];
    CHECK(hotkey["status"] == "taken");
    CHECK(hotkey["active"] == "");
    CHECK(hotkey["requested"] == "Alt+Shift+Space");
}

TEST_CASE("controller: changing the hotkey from settings", "[controller][shell]") {
    Harness h("hotkey-change");
    h.registrar.taken_elsewhere = {*hotkey::parse("Ctrl+Alt+K").binding};
    REQUIRE(h.controller->apply_stored_hotkey() == hotkey::Status::Active);

    SECTION("to a free binding: it becomes active and is saved") {
        h.ui("settings.set_hotkey", {{"hotkey", "ctrl+alt+b"}});
        CHECK_FALSE(h.has("host.error"));
        CHECK(h.of_type("app.state").back()["hotkey"]["active"] == "Ctrl+Alt+B");
        CHECK(h.controller->settings().hotkey == "Ctrl+Alt+B");
        CHECK(h.registrar.ours.size() == 1);

        h.make_controller();   // restart: the saved hotkey is the one that gets registered
        CHECK(h.controller->settings().hotkey == "Ctrl+Alt+B");
    }
    SECTION("to a binding another app owns: an error, and the old hotkey keeps working") {
        h.ui("settings.set_hotkey", {{"hotkey", "Ctrl+Alt+K"}});
        REQUIRE(h.of_type("host.error").size() == 1);
        CHECK(h.of_type("host.error")[0]["code"] == "hotkey_taken");
        CHECK(h.of_type("host.error")[0]["message"].get<std::string>().find("Ctrl+Alt+K is already used") != std::string::npos);
        const json hotkey = h.of_type("app.state").back()["hotkey"];
        CHECK(hotkey["status"] == "taken");
        CHECK(hotkey["requested"] == "Ctrl+Alt+K");
        CHECK(hotkey["active"] == "Alt+Shift+Space");
        CHECK(h.controller->settings().hotkey == "Alt+Shift+Space");   // not saved
        CHECK(h.controller->hotkey_id() != 0);
    }
    SECTION("to something that is not a usable shortcut") {
        h.ui("settings.set_hotkey", {{"hotkey", "Win+Q"}});
        CHECK(h.of_type("host.error")[0]["code"] == "hotkey_invalid");
        CHECK(h.controller->hotkey_active() == "Alt+Shift+Space");
    }
}

TEST_CASE("controller: shutdown releases the hotkey", "[controller][shell]") {
    Harness h("hotkey-release");
    REQUIRE(h.controller->apply_stored_hotkey() == hotkey::Status::Active);
    h.controller->shutdown();
    CHECK(h.registrar.ours.empty());
}

TEST_CASE("controller: panel options, pin, mute and size are saved", "[controller][shell]") {
    Harness h("panel-options");
    h.ui("settings.set_panel", {{"hide_on_click_away", false}, {"pinned", true}, {"captions_first", false}}, ViewId::Panel);
    CHECK(h.of_type("app.state").back()["panel"] ==
          json{{"hide_on_click_away", false}, {"pinned", true}, {"captions_first", false}});

    h.controller->set_muted(true);
    CHECK(h.of_type("app.state").back()["muted"] == true);
    h.controller->set_panel_pinned(false);
    CHECK(h.of_type("app.state").back()["panel"]["pinned"] == false);
    h.controller->set_panel_size(700, 5);   // the height is below the minimum

    h.make_controller();
    const auto& s = h.controller->settings();
    CHECK_FALSE(s.hide_on_click_away);
    CHECK_FALSE(s.panel_pinned);
    CHECK_FALSE(s.captions_first);
    CHECK(s.muted);
    CHECK(s.panel_width == 700);
    CHECK(s.panel_height == 240);
}

TEST_CASE("controller: window requests name the window they came from", "[controller][shell]") {
    Harness h("window-requests");
    h.ui("window.hide", json::object(), ViewId::Panel);
    h.ui("window.hide", json::object(), ViewId::Main);
    REQUIRE(h.hidden.size() == 2);
    CHECK(h.hidden[0] == ViewId::Panel);
    CHECK(h.hidden[1] == ViewId::Main);

    h.ui("window.open_main", {{"settings", true}}, ViewId::Panel);
    h.ui("window.open_main", {{"settings", false}}, ViewId::Panel);
    CHECK(h.opened_main == std::vector<bool>{true, false});
    CHECK(h.sent.empty());   // these only act on windows; nothing is sent back
}

// ---- voice (M3) ----

TEST_CASE("controller: the state carries the voice and speech settings", "[controller][voice]") {
    Harness h("voice-state");
    h.ui("app.ready");
    const json state = h.of_type("app.state").back();
    CHECK(state["voice"] == json{{"base_url", "http://127.0.0.1:8000/v1"}, {"model", "whisper-1"}, {"mode", ""}});
    CHECK(state["speech"]["voice"] == "af_heart");
    CHECK(state["speech"]["rate"] == 0);
    CHECK(state["speech"]["voices"].size() == 28);
}

TEST_CASE("managed Whisper is opt-in and preserves the custom transcription address", "[controller][voice]") {
    Harness h("whisper-mode");
    CHECK(h.controller->settings().voice_mode.empty());
    h.controller->set_managed_whisper(true);
    REQUIRE(h.of_type("app.state").back()["voice"]["mode"] == "managed");
    h.make_controller();
    CHECK(h.controller->settings().voice_mode == "managed");
    CHECK(h.controller->settings().voice_base_url == "http://127.0.0.1:8000/v1");
    h.ui("settings.set_voice", {{"base_url", "http://localhost:9000/v1"}, {"model", "small.en"}});
    CHECK(h.controller->settings().voice_mode == "external");
    h.controller->set_managed_whisper(false);
    h.make_controller();
    CHECK(h.controller->settings().voice_mode == "off");
    CHECK(h.controller->settings().voice_base_url == "http://localhost:9000/v1");
}

TEST_CASE("controller: the transcription server must be on this PC", "[controller][voice]") {
    Harness h("voice-settings");
    h.ui("settings.set_voice", {{"base_url", "https://example.com/v1"}, {"model", "whisper-1"}});
    REQUIRE(h.has("host.error"));
    CHECK(h.of_type("host.error").back()["code"] == "invalid_voice_endpoint");
    CHECK(h.controller->settings().voice_base_url == "http://127.0.0.1:8000/v1");

    h.ui("settings.set_voice", {{"base_url", "not a url"}, {"model", "whisper-1"}});
    CHECK(h.of_type("host.error").size() == 2);
    CHECK(h.controller->settings().voice_base_url == "http://127.0.0.1:8000/v1");

    h.sent.clear();
    h.ui("settings.set_voice", {{"base_url", "http://localhost:9000/v1"}, {"model", "small.en"}});
    CHECK_FALSE(h.has("host.error"));
    CHECK(h.of_type("app.state").back()["voice"] == json{{"base_url", "http://localhost:9000/v1"}, {"model", "small.en"}, {"mode", "external"}});

    h.make_controller();   // a restart: the choice was saved
    CHECK(h.controller->settings().voice_base_url == "http://localhost:9000/v1");
    CHECK(h.controller->settings().voice_model == "small.en");
}

TEST_CASE("ElevenLabs saves a scoped key, lists voices and persists narration independently of chat", "[controller][elevenlabs]") {
    Harness h("eleven-settings");
    const json key_fields = {{"provider", "elevenlabs"}, {"base_url", "https://api.elevenlabs.io"}};
    auto key = key_fields;
    key["key"] = "private-test-voice-credential";
    h.ui("settings.set_eleven_voice", {{"voice", "VoiceID"}});
    REQUIRE(h.controller->settings().speech_provider == "kokoro");
    auto wrong_server = key;
    wrong_server["base_url"] = "https://example.com";
    h.ui("settings.set_api_key", wrong_server);
    REQUIRE(h.credentials.entries.empty());
    h.transport.chunks = {R"({"voices":[{"voice_id":"VoiceID","name":"My voice"}],"has_more":false})"};
    h.ui("settings.set_api_key", key);
    REQUIRE(h.pump_until([&] {
        auto lists = h.of_type("speech.cloud_voices");
        return !lists.empty() && !lists.back()["voices"].empty();
    }));
    CHECK(h.controller->settings().speech_provider == "kokoro");
    const auto chat_model = h.controller->settings().active().model;
    h.ui("settings.set_eleven_voice", {{"voice", "VoiceID"}});
    CHECK(h.all_text_sent().find("private-test-voice-credential") == std::string::npos);
    CHECK(settings::to_json(h.controller->settings()).find("private-test-voice-credential") == std::string::npos);
    h.make_controller();
    REQUIRE(h.controller->settings().speech_provider == "elevenlabs");
    CHECK(h.controller->settings().eleven_voice == "VoiceID");
    CHECK(h.controller->settings().active().model == chat_model);
    h.ui("settings.set_eleven_voice", {{"voice", "../other"}});
    CHECK(h.controller->settings().eleven_voice == "VoiceID");
    h.ui("settings.set_speech", {{"voice", "af_heart"}, {"rate", 0}});
    CHECK(h.controller->settings().speech_provider == "kokoro");
    h.ui("settings.set_eleven_voice", {{"voice", "VoiceID"}});
    h.ui("settings.clear_api_key", key_fields);
    CHECK(h.credentials.entries.empty());
    CHECK(h.controller->settings().speech_provider == "kokoro");
}

TEST_CASE("Settings downloads a real Kokoro voice and reuses it offline after restart", "[.kokoro-network]") {
    WinHttpTransport network(L"Buddy voice acceptance");
    Harness h("kokoro-live");
    h.make_controller([&](auto& deps){ deps.transport = &network; });
    h.ui("settings.set_speech", {{"voice", "af_bella"}, {"rate", 0}});
    CHECK(h.of_type("app.state").back()["speech"]["downloading"] == "af_bella");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(75);
    while (h.controller->settings().speech_voice != "af_bella" && !h.has("host.error") &&
           std::chrono::steady_clock::now() < deadline) {
        h.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    INFO((h.has("host.error") ? h.of_type("host.error").back().dump() : "no error"));
    REQUIRE(h.controller->settings().speech_voice == "af_bella");
    h.make_controller();  // Offline fake transport after restart.
    h.ui("settings.set_speech", {{"voice", "af_bella"}, {"rate", 1}});
    REQUIRE(h.transport.calls == 0);
    REQUIRE(h.controller->settings().speech_rate == 1);
    const auto& voice = *kokoro::find("af_bella");
    const auto bundle = paths::exe_dir() / "kokoro";
    const auto audio = kokoro::synthesize(bundle, kokoro::pack_path(voice, bundle, h.dir / "kokoro-v1"),
                                          voice, 1, "Watch the arrow.", {});
    REQUIRE(wav::duration_ms(audio).value_or(0) > 200);
}

TEST_CASE("controller: the last playback report is available to a newly opened view", "[controller][voice]") {
    Harness h("last-playback");
    h.controller->report_playback("Kokoro (af_heart).");
    REQUIRE(h.of_type("speech.playback").back()["status"] == "Kokoro (af_heart).");
    h.sent.clear();
    h.ui("app.ready", json::object(), ViewId::Panel);
    REQUIRE(h.of_type("speech.playback").back()["status"] == "Kokoro (af_heart).");
}

TEST_CASE("controller: Kokoro saves installed voices and preserves the selection on a failed download", "[controller][voice]") {
    Harness h("speech-settings");
    h.ui("settings.set_speech", {{"voice", "af_heart"}, {"rate", 2}});
    CHECK(h.controller->settings().speech_rate == 2);
    h.make_controller();
    CHECK(h.controller->settings().speech_rate == 2);
    h.transport.status = 503;
    h.ui("settings.set_speech", {{"voice", "af_bella"}, {"rate", -3}});
    REQUIRE(h.pump_until([&]{ return h.has("host.error"); }));
    CHECK(h.of_type("app.state").back()["speech"]["downloading"] == "");
    CHECK(h.controller->settings().speech_voice == "af_heart");
    CHECK(h.controller->settings().speech_rate == 2);
}

TEST_CASE("spoken pointing never opens chat or falls through to a cloud model", "[controller][voice][pointing]") {
    Harness h("point-voice-local-only");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    h.controller->submit_voice_text("Buddy, point to Display.");
    REQUIRE(h.has("voice.state"));
    CHECK(h.of_type("voice.state").back()["state"] == "error");
    CHECK(h.captions == std::vector<std::string>{"Keep the target app open"});
    CHECK_FALSE(h.has("chat.started"));
    CHECK(h.transport.calls == 0);
    CHECK(h.opened_main.empty());
    CHECK(h.hidden.empty());
}

TEST_CASE("spoken pointing refuses to fall back to a stale chat window", "[controller][voice][pointing]") {
    Harness h("point-voice-window");
    unsigned capture_calls = 0, leave_calls = 0, point_calls = 0;
    h.make_controller([&](AppController::Deps& deps) {
        deps.capture_foreground_window = [&](ViewId) { ++capture_calls; return GetDesktopWindow(); };
        deps.leave_for_pointing = [&](ViewId, HWND) { ++leave_calls; };
        deps.point_companion = [&](HWND, const RECT&, POINT, std::string) { ++point_calls; return true; };
    });
    h.ui("settings.set_provider",
         {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    SECTION("foreground changed during recording or transcription") {
        h.controller->submit_voice_text("Point at Display.");
    }
    SECTION("remembered window isn't the foreground") {
        h.controller->submit_voice_text("Please point to Display!", GetDesktopWindow());
    }
    CHECK(h.captions == std::vector<std::string>{"Keep the target app open"});
    CHECK(h.transport.calls == 0);
    CHECK(capture_calls == 0);
    CHECK(leave_calls == 0);
    CHECK(point_calls == 0);
    CHECK_FALSE(h.has("chat.started"));
}

TEST_CASE("pointing rechecks title exclusions after focus handoff", "[.pointing-desktop]") {
    const HWND original_foreground = GetForegroundWindow();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    constexpr wchar_t class_name[] = L"BuddyPointingExcludedTitleTestWindow";
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    REQUIRE(RegisterClassW(&wc));
    const HWND window = CreateWindowExW(WS_EX_TOPMOST, class_name, L"Public notes",
        WS_OVERLAPPEDWINDOW, 100, 100, 400, 250, nullptr, nullptr, instance, nullptr);
    REQUIRE(window);
    struct Fixture {
        HWND window;
        HINSTANCE instance;
        ~Fixture() {
            if (window) DestroyWindow(window);
            UnregisterClassW(L"BuddyPointingExcludedTitleTestWindow", instance);
        }
    } fixture{window, instance};
    struct RestoreForeground {
        HWND window;
        ~RestoreForeground() { if (window && IsWindow(window)) win::bring_to_foreground(window); }
    } restore{original_foreground};
    ShowWindow(window, SW_SHOWNORMAL);
    REQUIRE(win::bring_to_foreground(window));
    REQUIRE(GetForegroundWindow() == window);

    Harness h("point-excluded-after-handoff");
    int point_calls = 0;
    h.make_controller([&](AppController::Deps& deps) {
        deps.capture_foreground_window = [window](ViewId) { return window; };
        deps.leave_for_pointing = [window](ViewId, HWND) { SetWindowTextW(window, L"Private notes"); };
        deps.point_companion = [&](HWND, const RECT&, POINT, std::string) { ++point_calls; return true; };
    });
    h.ui("settings.set_provider",
         {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    h.ui("settings.set_capture", {{"exclusions", {"Private notes"}}, {"send_preview", false}});
    h.ui("chat.send", {{"request_id","excluded-point"},{"text","/point Display"}});
    REQUIRE(h.controller->chat_in_progress());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline && h.controller->chat_in_progress()) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        h.pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    REQUIRE_FALSE(h.controller->chat_in_progress());
    CHECK(h.transport.calls == 0);
    CHECK(point_calls == 0);
}

// Opt-in: this needs the foreground and briefly shows a synthetic desktop window.
TEST_CASE("spoken pointing selects a native control while the same app keeps focus", "[.pointing-desktop]") {
    // Match the real app's physical-pixel coordinate mode before starting any worker.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HWND original_foreground = GetForegroundWindow();
    struct Fixture {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        static constexpr const wchar_t* class_name() { return L"BuddyPointingHintTestWindow"; }
        HWND window = nullptr;
        Fixture() {
            WNDCLASSW wc{};
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = instance;
            wc.lpszClassName = class_name();
            if (RegisterClassW(&wc)) {
                window = CreateWindowExW(WS_EX_TOPMOST, class_name(), L"Buddy pointing test",
                    WS_OVERLAPPEDWINDOW, 100, 100, 400, 250, nullptr, nullptr, instance, nullptr);
            }
        }
        ~Fixture() {
            if (window) DestroyWindow(window);
            UnregisterClassW(class_name(), instance);
        }
    } fixture;
    REQUIRE(fixture.window);
    struct Restore {
        HWND window;
        ~Restore() { if (window && IsWindow(window)) win::bring_to_foreground(window); }
    } restore{original_foreground};
    const auto button = CreateWindowExW(0, L"BUTTON", L"Display", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        50, 70, 130, 35, fixture.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(button);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    REQUIRE(GetMonitorInfoW(MonitorFromWindow(original_foreground, MONITOR_DEFAULTTOPRIMARY), &monitor));
    const auto area = monitor.rcWork;
    ShowWindow(fixture.window, SW_SHOWNORMAL);
    REQUIRE(win::bring_to_foreground(fixture.window));
    SetFocus(button);
    bool exposed = false;
    for (auto pos : {POINT{area.left+40,area.top+40}, POINT{area.right-440,area.bottom-290},
                     POINT{area.left+40,area.bottom-290}, POINT{area.right-440,area.top+40}}) {
        REQUIRE(SetWindowPos(fixture.window, HWND_TOPMOST, pos.x, pos.y, 0, 0,
                             SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW));
        UpdateWindow(fixture.window);
        RECT label{};
        REQUIRE(GetWindowRect(button, &label));
        const POINT center{(label.left+label.right)/2, (label.top+label.bottom)/2};
        if (GetAncestor(WindowFromPoint(center), GA_ROOT) == fixture.window) { exposed = true; break; }
    }
    INFO("the test target must be visible, not covered by another desktop window");
    REQUIRE(exposed);
    REQUIRE(GetForegroundWindow() == fixture.window);
    REQUIRE(GetFocus() == button);

    Harness h("point-voice-desktop");
    unsigned leave_calls = 0;
    HWND pointed_window = nullptr;
    POINT pointed_at{};
    std::string pointed_label;
    h.make_controller([&](AppController::Deps& deps) {
        deps.leave_for_pointing = [&](ViewId, HWND) { ++leave_calls; };
        deps.point_companion = [&](HWND window, const RECT&, POINT center, std::string label) {
            pointed_window = window;
            pointed_at = center;
            pointed_label = std::move(label);
            return true;
        };
    });
    const auto pump_desktop = [&] {
        return h.pump_until([&] {
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            return !h.controller->chat_in_progress();
        });
    };

    h.ui("settings.set_provider",
         {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    script_openai_reply(h.transport, {R"({"action":"point","element_id":1,"cue":"Select Display"})"});
    h.controller->submit_voice_text("Point me to Display.", fixture.window);
    REQUIRE(h.controller->chat_in_progress());
    REQUIRE(pump_desktop());
    RECT button_bounds{};
    REQUIRE(GetWindowRect(button, &button_bounds));
    CHECK(pointed_window == fixture.window);
    CHECK(pointed_label == "Display");
    CHECK(PtInRect(&button_bounds, pointed_at));
    CHECK(GetForegroundWindow() == fixture.window);
    CHECK(leave_calls == 0);
    CHECK(h.opened_main.empty());
    CHECK_FALSE(h.has("chat.started"));
    CHECK(h.transport.calls == 1);
    CHECK(h.spoken == std::vector<std::string>{"Select Display"});

    // A clarification response prompts the user without moving the ring.
    pointed_window = nullptr;
    pointed_label.clear();
    script_openai_reply(h.transport, {R"({"action":"clarify","message":"Did you mean Display?"})"});
    h.controller->submit_voice_text("Point to Dispaly.", fixture.window);
    REQUIRE(pump_desktop());
    REQUIRE_FALSE(h.captions.empty());
    CHECK(h.captions.back() == "Clarify");
    CHECK(pointed_window == nullptr);
    CHECK(pointed_label.empty());
    CHECK(h.transport.calls == 2);
    CHECK(h.spoken.back() == "Did you mean Display?");
    CHECK(GetForegroundWindow() == fixture.window);
    CHECK_FALSE(h.has("chat.started"));

    // Invalid element IDs are rejected without placing a ring.
    pointed_window = nullptr;
    pointed_label.clear();
    script_openai_reply(h.transport, {R"({"action":"point","element_id":999})"});
    h.controller->submit_voice_text("Point at Display.", fixture.window);
    REQUIRE(pump_desktop());
    CHECK(pointed_window == nullptr);
    CHECK(h.spoken.back() == "The model didn't return a usable target.");

    // Any configured active provider (e.g. Anthropic) works for voice-first pointing.
    pointed_window = nullptr;
    pointed_label.clear();
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    h.ui("settings.set_provider",
         {{"provider","anthropic"},{"base_url","https://api.anthropic.com"},{"model","claude-sonnet-4-6"}});
    script_reply(h.transport, {R"({"action":"point","element_id":1,"cue":"Display is right here"})"});
    h.controller->submit_voice_text("I want to open Display.", fixture.window);
    REQUIRE(pump_desktop());
    CHECK(pointed_window == fixture.window);
    CHECK(pointed_label == "Display");
    CHECK(h.spoken.back() == "Display is right here");
    CHECK(h.transport.calls == 4);

    // Typed natural utterance shares the same AI-directed selection path.
    pointed_window = nullptr;
    pointed_label.clear();
    h.make_controller([&](AppController::Deps& deps) {
        deps.capture_foreground_window = [&](ViewId) { return fixture.window; };
        deps.leave_for_pointing = [&](ViewId, HWND) { ++leave_calls; };
        deps.point_companion = [&](HWND window, const RECT&, POINT center, std::string label) {
            pointed_window = window;
            pointed_at = center;
            pointed_label = std::move(label);
            return true;
        };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    h.ui("settings.set_provider",
         {{"provider","anthropic"},{"base_url","https://api.anthropic.com"},{"model","claude-sonnet-4-6"}});
    h.transport.on_request = [&](int call) {
        script_reply(h.transport, {call == 5 ? R"({"intent":"pointing"})"
                                              : R"({"action":"point","element_id":1,"cue":"Click Display"})"});
    };
    h.ui("chat.send", {{"request_id","typed-natural"},{"text","Where is Display?"}});
    REQUIRE(pump_desktop());
    CHECK(pointed_window == fixture.window);
    CHECK(pointed_label == "Display");
    CHECK(h.has("chat.done"));
}

TEST_CASE("pointing rejects obscured targets and mid-flight policy changes", "[.pointing-desktop]") {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HWND original_foreground = GetForegroundWindow();
    struct Fixture {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        static constexpr const wchar_t* class_name() { return L"BuddyPointingGuardTestWindow"; }
        HWND window = nullptr;
        Fixture() {
            WNDCLASSW wc{};
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = instance;
            wc.lpszClassName = class_name();
            if (RegisterClassW(&wc)) {
                window = CreateWindowExW(WS_EX_TOPMOST, class_name(), L"Buddy guard test",
                    WS_OVERLAPPEDWINDOW, 120, 120, 400, 250, nullptr, nullptr, instance, nullptr);
            }
        }
        ~Fixture() {
            if (window) DestroyWindow(window);
            UnregisterClassW(class_name(), instance);
        }
    } fixture;
    REQUIRE(fixture.window);
    struct Restore {
        HWND window;
        ~Restore() { if (window && IsWindow(window)) win::bring_to_foreground(window); }
    } restore{original_foreground};
    const auto button = CreateWindowExW(0, L"BUTTON", L"Display", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        50, 70, 130, 35, fixture.window, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(button);
    ShowWindow(fixture.window, SW_SHOWNORMAL);
    REQUIRE(win::bring_to_foreground(fixture.window));
    REQUIRE(GetForegroundWindow() == fixture.window);

    Harness h("point-policy-invalidation");
    int point_calls = 0;
    h.make_controller([&](AppController::Deps& deps) {
        deps.point_companion = [&](HWND, const RECT&, POINT, std::string) { ++point_calls; return true; };
    });
    h.ui("settings.set_provider",
         {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    h.transport.block_after_first_chunk = true;
    script_openai_reply(h.transport, {R"({"action":"point","element_id":1})"});
    h.controller->submit_voice_text("Point at Display.", fixture.window);
    const auto pump_desktop_until = [&](const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            h.pump();
            if (done()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    REQUIRE(pump_desktop_until([&] { return h.transport.calls == 1; }));
    // Changing capture exclusions mid-flight invalidates and cancels the observation.
    h.ui("settings.set_capture", {{"exclusions", {"Buddy guard test"}}, {"send_preview", false}});
    REQUIRE(pump_desktop_until([&] { return !h.controller->chat_in_progress(); }));
    CHECK(point_calls == 0);
}

TEST_CASE("named guidance shows one verified target per spoken next", "[.guidance-desktop]") {
    struct DpiScope {
        DPI_AWARENESS_CONTEXT previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        ~DpiScope() { if (previous) SetThreadDpiAwarenessContext(previous); }
    } dpi;
    REQUIRE(dpi.previous);
    struct Fixture {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        static constexpr const wchar_t* class_name() { return L"BuddyNamedGuideTestWindow"; }
        HWND window = nullptr;
        Fixture() {
            WNDCLASSW wc{};
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = instance;
            wc.lpszClassName = class_name();
            if (RegisterClassW(&wc)) {
                window = CreateWindowExW(WS_EX_TOPMOST, class_name(), L"Buddy guidance fixture",
                    WS_OVERLAPPEDWINDOW, 180, 140, 650, 280, nullptr, nullptr, instance, nullptr);
            }
        }
        ~Fixture() {
            if (window) DestroyWindow(window);
            UnregisterClassW(class_name(), instance);
        }
    } fixture;
    REQUIRE(fixture.window);
    const HWND display = CreateWindowExW(0,L"BUTTON",L"Display",WS_CHILD|WS_VISIBLE|WS_TABSTOP,40,40,140,36,
        fixture.window,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(display);
    const HWND scale = CreateWindowExW(0,L"BUTTON",L"Scale",WS_CHILD|WS_VISIBLE|WS_TABSTOP,385,140,140,36,
        fixture.window,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(scale);
    const HWND original = GetForegroundWindow();
    struct Restore { HWND hwnd; ~Restore() { if (hwnd && IsWindow(hwnd)) win::bring_to_foreground(hwnd); } } restore{original};
    ShowWindow(fixture.window,SW_SHOWNORMAL);
    REQUIRE(win::bring_to_foreground(fixture.window));
    REQUIRE(GetForegroundWindow()==fixture.window);
    OverlayWindow overlay(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(overlay.create());

    Harness h("guide-desktop");
    std::vector<std::string> labels;
    h.make_controller([&](auto& deps) {
        deps.point_companion = [&](HWND window, const RECT& bounds, POINT center, std::string label) {
            if (window!=fixture.window || !overlay.point_at(window,bounds,center,std::wstring(label.begin(),label.end()))) return false;
            UpdateWindow(overlay.hwnd());
            labels.push_back(std::move(label));
            return true;
        };
        deps.stop_pointing = [&]{ overlay.return_to_cursor(); };
    });
    const auto wait = [&]{
        return h.pump_until([&]{
            MSG msg{};
            while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg); DispatchMessageW(&msg);}
            return !h.controller->chat_in_progress();
        });
    };
    REQUIRE(win::bring_to_foreground(fixture.window));
    REQUIRE(SetWindowPos(fixture.window, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
    SetFocus(display);
    REQUIRE(GetFocus() == display);
    POINT pointer_at_start{};
    REQUIRE(GetCursorPos(&pointer_at_start));
    for (HWND button : {display, scale}) {
        RECT bounds{};
        REQUIRE(GetWindowRect(button, &bounds));
        const POINT center{(bounds.left+ bounds.right)/2, (bounds.top+bounds.bottom)/2};
        const HWND owner = GetAncestor(WindowFromPoint(center), GA_ROOT);
        char class_name[128]{};
        GetClassNameA(owner, class_name, static_cast<int>(std::size(class_name)));
        INFO("fixture control center " << center.x << "," << center.y << "; hit class=" << class_name);
        REQUIRE(owner == fixture.window);
    }
    h.controller->submit_voice_text("Guide me through Display, then Scale.", fixture.window);
    REQUIRE(wait());
    INFO(h.all_text_sent());
    REQUIRE(labels == std::vector<std::string>{"Display"});
    REQUIRE(h.of_type("guidance.step").size() == 1);
    h.controller->submit_voice_text("Next step.", fixture.window);
    REQUIRE(wait());
    INFO(h.all_text_sent());
    REQUIRE(labels == std::vector<std::string>{"Display","Scale"});
    REQUIRE(h.of_type("guidance.step").size() == 2);
    h.controller->submit_voice_text("Next step.", fixture.window);
    REQUIRE(h.has("guidance.done"));
    CHECK(h.of_type("guidance.done").back()["reason"] == "steps_finished");
    CHECK(h.transport.calls == 0);
    CHECK_FALSE(h.has("chat.started"));
    CHECK(GetForegroundWindow()==fixture.window);
    CHECK(GetFocus()==display);
    POINT pointer_at_end{};
    REQUIRE(GetCursorPos(&pointer_at_end));
    CHECK(pointer_at_start.x == pointer_at_end.x);
    CHECK(pointer_at_start.y == pointer_at_end.y);
}

TEST_CASE("point me to is treated as pointing, even without a foreground anchor", "[controller][voice][pointing]") {
    Harness h("point-me-to");
    h.controller->submit_voice_text("Point me to Obsidian.");
    CHECK(h.captions == std::vector<std::string>{"Keep the target app open"});
    CHECK_FALSE(h.has("chat.started"));
    CHECK(h.transport.calls == 0);
}

TEST_CASE("a repeated locator opening never falls back to chat", "[controller][voice][pointing]") {
    Harness h("repeated-locator");
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    script_openai_reply(h.transport, {R"({"intent":"pointing"})"});
    h.controller->submit_voice_text("Where, where is Obsidian?");
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
    CHECK(h.captions.back() == "Keep the target app open");
    CHECK_FALSE(h.has("chat.started"));
    CHECK(h.transport.calls == 1);
}

TEST_CASE("explicit taskbar speech does not fall back to normal chat after losing focus", "[controller][voice][pointing]") {
    Harness h("point-taskbar-focus");
    h.controller->submit_voice_text("Point at Obsidian on the taskbar.");
    CHECK(h.captions == std::vector<std::string>{"Keep the target app open"});
    CHECK_FALSE(h.has("chat.started"));
    CHECK(h.transport.calls == 0);
}

TEST_CASE("taskbar pointing resolves a visible app without changing desktop focus", "[.pointing-taskbar]") {
    char argv[100]{};
    const DWORD count = GetEnvironmentVariableA("BUDDY_TASKBAR_TEST_TARGET", argv, sizeof(argv));
    REQUIRE(count > 0);
    REQUIRE(count < sizeof(argv));
    const std::string label(argv, count);
    const HWND foreground = GetForegroundWindow();
    REQUIRE(foreground);
    HWND pointed_bar = nullptr;
    POINT pointed_at{};
    std::string pointed_label;
    bool candidate_missing = false;
    OverlayWindow overlay(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(overlay.create());
    overlay.set_palette("#ff0000", "#ffffff", "#ffffff");
    Harness h("point-taskbar-live");
    h.make_controller([&](AppController::Deps& deps) {
        deps.point_taskbar = [&](HWND expected, HWND bar, const RECT& bounds, POINT center, std::string name) {
            CHECK(expected == foreground);
            pointed_bar = bar;
            pointed_at = center;
            pointed_label = std::move(name);
            return overlay.point_at(bar, bounds, center, L"", 1000, expected);
        };
    });
    h.ui("settings.set_provider",
         {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    h.transport.on_request = [&](int) {
        int matched_id = 0;
        const auto req = json::parse(h.transport.last_request.body, nullptr, false);
        if (req.is_object() && req.contains("messages") && req["messages"].is_array() && req["messages"].size() >= 2) {
            const auto user_payload = json::parse(req["messages"].back().value("content", ""), nullptr, false);
            if (user_payload.is_object() && user_payload.contains("controls") && user_payload["controls"].is_array()) {
                for (const auto& ctrl : user_payload["controls"]) {
                    if (ctrl.value("where", "") == "taskbar" &&
                        buddy::text::to_lower_ascii(ctrl.value("label", "")) == buddy::text::to_lower_ascii(label)) {
                        matched_id = ctrl.value("id", 0);
                        break;
                    }
                }
            }
        }
        if (matched_id <= 0) {
            candidate_missing = true;
            script_openai_reply(h.transport, {R"({"action":"none","message":"No matching taskbar control was exposed."})"});
            return;
        }
        script_openai_reply(h.transport, {json{{"action","point"},{"element_id",matched_id},{"cue","Open " + label}}.dump()});
    };
    h.controller->submit_voice_text("Point at " + label + " on the taskbar.", foreground);
    REQUIRE(h.controller->chat_in_progress());
    REQUIRE(h.pump_until([&] {return !h.controller->chat_in_progress();}));
    CHECK_FALSE(candidate_missing);
    INFO(h.all_text_sent());
    REQUIRE(pointed_bar);
    CHECK(IsWindowVisible(overlay.hwnd()));
    CHECK((GetWindowLongPtrW(overlay.hwnd(), GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0);
    CHECK(pointed_label == label);
    CHECK(GetAncestor(WindowFromPoint(pointed_at), GA_ROOT) == pointed_bar);
    RECT overlay_bounds{};
    REQUIRE(GetWindowRect(overlay.hwnd(), &overlay_bounds));
    CHECK(PtInRect(&overlay_bounds, pointed_at));
    UpdateWindow(overlay.hwnd());
    const POINT ring_center{pointed_at.x - overlay_bounds.left, pointed_at.y - overlay_bounds.top};
    bool ring_at_icon = false;
    HDC overlay_dc = GetDC(overlay.hwnd());
    REQUIRE(overlay_dc);
    for (int dx = 6; dx <= 11; ++dx) {
        const COLORREF pixel = GetPixel(overlay_dc, ring_center.x + dx, ring_center.y);
        if (GetRValue(pixel) > 160 && GetGValue(pixel) < 80 && GetBValue(pixel) < 80) ring_at_icon = true;
    }
    ReleaseDC(overlay.hwnd(), overlay_dc);
    CHECK(ring_at_icon);
    CHECK(GetForegroundWindow() == foreground);
    CHECK(h.transport.calls == 1);
    CHECK(h.opened_main.empty());
    CHECK_FALSE(h.has("chat.started"));
}

TEST_CASE("controller: a spoken question is sent like a typed one", "[controller][voice]") {
    Harness h("voice-submit");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    script_reply(h.transport, {"Hi"});

    h.controller->submit_voice_text("  what is a mutex \n");
    REQUIRE(h.wait_for_reply());
    const auto started = h.of_type("chat.started");
    REQUIRE(started.size() == 1);
    CHECK(started[0]["request_id"] == "voice_1");
    CHECK(started[0]["text"] == "what is a mutex");
    CHECK(h.last_request_body()["messages"][0] == json{{"role", "user"}, {"content", "what is a mutex"}});
    CHECK(h.has("chat.done"));
    CHECK_FALSE(h.has("voice.state"));

    // Each spoken question gets its own request id.
    h.sent.clear();
    script_reply(h.transport, {"Again"});
    h.controller->submit_voice_text("and a semaphore");
    REQUIRE(h.wait_for_reply());
    CHECK(h.of_type("chat.started")[0]["request_id"] == "voice_2");

    // Silence transcribed as blank text is not a question.
    h.sent.clear();
    h.controller->submit_voice_text(" \n ");
    CHECK(h.sent.empty());
}

TEST_CASE("voice makes one model request even if its drawing is invalid", "[controller][voice][drawing]") {
    Harness h("voice-one-model-request");
    int reveals = 0;
    h.make_controller([&](auto& deps) { deps.reveal_drawing = [&] { ++reveals; }; });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "test";
    script_reply(h.transport, {"A wheel turns.<buddy_canvas>{\"steps\":[]}</buddy_canvas>"});
    h.controller->submit_voice_text("Explain how a wheel turns.");
    REQUIRE(h.wait_for_reply());
    CHECK(h.transport.calls == 1);
    CHECK(h.of_type("chat.started").size() == 1);
    CHECK(h.of_type("chat.done").size() == 1);
    CHECK(h.spoken == std::vector<std::string>{"A wheel turns."});
    CHECK(reveals == 0);
}

TEST_CASE("spoken locator variants do not ask the lesson model", "[controller][voice][pointing]") {
    for (const auto* wording : {"Find me to Obsidian.", "Point to Obsidian on the taskbar.",
                                "Where do I click to open settings?"}) {
        Harness h("voice-locator-variant");
        h.controller->submit_voice_text(wording);
        CHECK(h.captions == std::vector<std::string>{"Keep the target app open"});
        CHECK_FALSE(h.has("chat.started"));
        CHECK(h.transport.calls == 0);
    }
}

TEST_CASE("indirect requests use text-only intent routing for chat and voice", "[controller][pointing]") {
    struct ProviderCase {
        std::string id;
        std::string url;
        std::string model;
        bool cloud;
    };
    const std::array providers{
        ProviderCase{"local", "http://127.0.0.1:9931/v1", "fixture", false},
        ProviderCase{"anthropic", "https://api.anthropic.com", "claude-sonnet-4-6", true},
    };
    const std::array utterances{
        std::pair{"I'd like to get back to my notes in Obsidian.", true},
        std::pair{"Could you return me to my notes in Obsidian?", true},
        std::pair{"I'd like to know what Obsidian is used for.", false},
        std::pair{"Where is Paris?", false},
        std::pair{"How do I find the mean?", false},
        std::pair{"Where can I find Obsidian?", true},
        std::pair{"Show me where to find Obsidian on the taskbar.", true},
    };

    for (const auto& provider : providers) {
        for (const auto& [utterance, expects_pointing] : utterances) {
            for (const bool spoken : {false, true}) {
                const std::string name = provider.id + (spoken ? "-voice-intent" : "-typed-intent");
                Harness h(name);
                if (provider.cloud)
                    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
                unsigned capture_calls = 0;
                h.make_controller([&](AppController::Deps& deps) {
                    deps.capture_foreground_window = [&](ViewId) {
                        ++capture_calls;
                        return static_cast<HWND>(nullptr);
                    };
                    deps.point_companion = [](HWND, const RECT&, POINT, std::string) { return true; };
                });
                h.ui("settings.set_provider",
                     {{"provider", provider.id}, {"base_url", provider.url}, {"model", provider.model}});

                std::vector<std::string> request_bodies;
                h.transport.on_request = [&](int call) {
                    request_bodies.push_back(h.transport.last_request.body);
                    const std::string output = call == 1
                        ? (expects_pointing ? R"({"intent":"pointing"})" : R"({"intent":"chat"})")
                        : "A normal chat reply.";
                    if (provider.cloud) {
                        script_reply(h.transport, {output});
                    } else {
                        script_openai_reply(h.transport, {output});
                    }
                };

                if (spoken) {
                    h.controller->submit_voice_text(utterance);
                } else {
                    h.ui("chat.send", {{"request_id", "indirect-point"}, {"text", utterance}});
                }
                REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
                REQUIRE_FALSE(request_bodies.empty());
                CHECK(request_bodies[0].find(utterance) != std::string::npos);
                CHECK(request_bodies[0].find("\"controls\"") == std::string::npos);

                if (expects_pointing) {
                    CHECK(h.transport.calls == 1);
                    CHECK(capture_calls == (spoken ? 0u : 1u));
                    CHECK_FALSE(h.has("chat.done"));
                    CHECK(h.of_type("chat.started").size() == (spoken ? 0u : 1u));
                    if (spoken) {
                        const auto states = h.of_type("voice.state");
                        REQUIRE_FALSE(states.empty());
                        CHECK(states.back()["state"] == "error");
                    } else {
                        const auto errors = h.of_type("chat.error");
                        REQUIRE(errors.size() == 1);
                        CHECK(errors[0]["code"] == "point_window");
                    }
                } else {
                    CHECK(h.transport.calls == 2);
                    CHECK(capture_calls == 0);
                    const auto starts = h.of_type("chat.started");
                    const auto deltas = h.of_type("chat.delta");
                    const auto done = h.of_type("chat.done");
                    REQUIRE(starts.size() == 1);
                    REQUIRE_FALSE(deltas.empty());
                    REQUIRE(done.size() == 1);
                    CHECK(h.of_type("chat.error").empty());
                    std::size_t started_at = h.sent.size();
                    std::size_t delta_at = h.sent.size();
                    std::size_t done_at = h.sent.size();
                    for (std::size_t i = 0; i < h.sent.size(); ++i) {
                        const std::string type = h.sent[i]["type"];
                        if (type == "chat.started") started_at = i;
                        if (type == "chat.delta" && delta_at == h.sent.size()) delta_at = i;
                        if (type == "chat.done") done_at = i;
                    }
                    CHECK(started_at < delta_at);
                    CHECK(delta_at < done_at);
                    REQUIRE(request_bodies.size() == 2);
                    CHECK(request_bodies[1].find(utterance) != std::string::npos);
                }
            }
        }
    }
}

TEST_CASE("indirect intent errors are surfaced and cancellation stops before control discovery", "[controller][pointing]") {
    SECTION("malformed intent is not silently treated as chat") {
        Harness h("intent-malformed");
        unsigned capture_calls = 0;
        h.make_controller([&](AppController::Deps& deps) {
            deps.capture_foreground_window = [&](ViewId) {
                ++capture_calls;
                return static_cast<HWND>(nullptr);
            };
            deps.point_companion = [](HWND, const RECT&, POINT, std::string) { return true; };
        });
        h.ui("settings.set_provider",
             {{"provider", "local"}, {"base_url", "http://127.0.0.1:9931/v1"}, {"model", "fixture"}});
        script_openai_reply(h.transport, {"not JSON"});
        h.ui("chat.send", {{"request_id", "intent-invalid"}, {"text", "I'd like to return to my notes."}});
        REQUIRE(h.wait_for_reply());
        const auto errors = h.of_type("chat.error");
        REQUIRE(errors.size() == 1);
        CHECK(errors[0]["code"] == "point_intent");
        CHECK(capture_calls == 0);
        CHECK(h.transport.calls == 1);
        CHECK_FALSE(h.has("chat.done"));
    }

    SECTION("cancelling the text-only preflight never starts control discovery") {
        Harness h("intent-cancel");
        unsigned capture_calls = 0;
        h.make_controller([&](AppController::Deps& deps) {
            deps.capture_foreground_window = [&](ViewId) {
                ++capture_calls;
                return static_cast<HWND>(nullptr);
            };
            deps.point_companion = [](HWND, const RECT&, POINT, std::string) { return true; };
        });
        h.ui("settings.set_provider",
             {{"provider", "local"}, {"base_url", "http://127.0.0.1:9931/v1"}, {"model", "fixture"}});
        script_openai_reply(h.transport, {R"({"intent":"pointing"})"});
        h.transport.block_after_first_chunk = true;
        h.ui("chat.send", {{"request_id", "intent-cancel"}, {"text", "I'd like to return to my notes."}});
        REQUIRE(h.pump_until([&] { return h.transport.calls == 1; }));
        h.ui("chat.cancel", {{"request_id", "intent-cancel"}});
        REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
        const auto done = h.of_type("chat.done");
        REQUIRE(done.size() == 1);
        CHECK(done[0]["stop_reason"] == "cancelled");
        CHECK(capture_calls == 0);
    }
}

TEST_CASE("controller: a spoken question that cannot be sent says why", "[controller][voice]") {
    SECTION("no API key") {
        Harness h("voice-refused");
        h.controller->submit_voice_text("hello");
        // No window sent this request, so the reason must not go out as a chat.error that every
        // window would ignore.
        CHECK_FALSE(h.has("chat.started"));
        CHECK_FALSE(h.has("chat.error"));
        const auto states = h.of_type("voice.state");
        REQUIRE(states.size() == 1);
        CHECK(states[0]["state"] == "error");
        CHECK(states[0]["error"].get<std::string>().find("API key") != std::string::npos);
        CHECK(h.transport.calls == 0);
    }
    SECTION("cancel voice drops a waiting question without cancelling the typed reply") {
        Harness h("voice-busy");
        h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
        h.transport.chunks = {
            sse(R"({"type":"message_start","message":{"usage":{"input_tokens":1}}})") +
                sse(R"({"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}})") +
                sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"partial"}})"),
            sse(R"({"type":"content_block_delta","index":0,"delta":{"type":"text_delta","text":"never"}})")};
        h.transport.block_after_first_chunk = true;
        h.ui("chat.send", {{"request_id", "r1"}, {"text", "long question"}});
        REQUIRE(h.pump_until([&] { return h.has("chat.delta"); }));

        h.controller->submit_voice_text("impatient");
        CHECK_FALSE(h.has("voice.state"));
        CHECK(h.captions.back() == "Question queued");
        h.ui("voice.cancel");
        CHECK(h.controller->chat_in_progress());
        CHECK(h.of_type("chat.started").size() == 1);   // only the typed one

        h.ui("chat.cancel", {{"request_id", "r1"}});
        REQUIRE(h.pump_until([&] { return h.has("chat.done"); }));
        CHECK_FALSE(h.controller->chat_in_progress());
        CHECK(h.transport.calls == 1);
    }
}

TEST_CASE("a new voice question lets generation finish but replaces older speech", "[controller][voice]") {
    Harness h("voice-wait");
    int stops = 0;
    h.make_controller([&](auto& deps) { deps.stop_speech = [&] { ++stops; }; });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.transport.on_request = [&](int call) {
        script_reply(h.transport, {call == 1 ? "Earlier answer." : "New answer."});
    };
    h.ui("chat.send", {{"request_id","first"},{"text","First question"}});
    h.controller->submit_voice_text("Next question");
    CHECK(h.of_type("chat.started").size() == 1);
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
    CHECK(h.transport.calls == 2);
    CHECK(h.of_type("chat.done").size() == 2);
    const auto body = h.last_request_body().dump();
    CHECK(body.find("Earlier answer.") != std::string::npos);
    CHECK(body.find("Next question") != std::string::npos);
    CHECK(h.spoken == std::vector<std::string>{"New answer."});
    const auto before = stops;
    h.ui("chat.send", {{"request_id","third"},{"text","Another question"}});
    CHECK(stops > before);
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
}

TEST_CASE("queued spoken questions are answered in order and only the final lesson narrates", "[controller][voice][drawing]") {
    Harness h("queued-lessons");
    std::vector<std::string> narration;
    h.make_controller([&](auto& deps) {
        deps.narrate_lesson = [&](std::string text, auto, auto) { narration.push_back(std::move(text)); };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.transport.on_request = [&](int call) {
        if (call == 1) script_reply(h.transport, {"Initial answer."});
        else if (call == 2) script_reply(h.transport, {R"({"steps":[{"say":"First circle.","draw":[["circle",80,80,25]]}]})"});
        else script_reply(h.transport, {R"({"steps":[{"say":"Second circle.","draw":[["circle",120,80,30]]}]})"});
    };
    h.controller->submit_voice_text("Initial question");
    h.controller->submit_voice_text("Draw a circle.");
    h.controller->submit_voice_text("Draw a second circle.");
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
    REQUIRE(h.transport.calls == 3);
    CHECK(h.last_request_body()["messages"].back()["content"].dump().find("second circle") != std::string::npos);
    CHECK(h.spoken.empty());
    CHECK(narration == std::vector<std::string>{"Second circle."});
}

TEST_CASE("queued transcripts cannot follow a provider change", "[controller][voice]") {
    Harness h("voice-provider-switch");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    script_reply(h.transport, {"Old reply."});
    h.ui("chat.send", {{"request_id","original"},{"text","First question"}});
    h.controller->submit_voice_text("Keep this with the chosen provider");
    h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},{"model","fixture"}});
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
    CHECK(h.transport.calls == 1);
    REQUIRE(h.has("voice.state"));
    CHECK(h.of_type("voice.state").back()["state"] == "error");
}

TEST_CASE("cancel voice stops pending routing and completed but undelivered speech", "[controller][voice]") {
    Harness h("voice-routing-cancel");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    SECTION("cancel during the intent check") {
        script_reply(h.transport, {R"({"intent":"chat"})"});
        h.controller->submit_voice_text("Where is Paris?");
    }
    SECTION("cancel after the provider has returned its answer") {
        script_reply(h.transport, {"Four."});
        h.controller->submit_voice_text("What is two plus two?");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (std::chrono::steady_clock::now() < deadline) {
            { std::lock_guard lock(h.mutex); if (h.tasks.size() >= 2) break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        { std::lock_guard lock(h.mutex); REQUIRE(h.tasks.size() >= 2); }
    }
    REQUIRE(h.controller->chat_in_progress());
    h.ui("voice.cancel");
    REQUIRE(h.pump_until([&] { return !h.controller->chat_in_progress(); }));
    CHECK(h.voice_cancels == 1);
    CHECK(h.transport.calls == 1);
    CHECK(h.spoken.empty());
    if (h.has("chat.done")) CHECK(h.of_type("chat.done").back()["stop_reason"] == "cancelled");
}

TEST_CASE("controller: a finished reply is read aloud, unless muted", "[controller][voice]") {
    Harness h("speak");
    int preparations = 0, reveals = 0;
    h.make_controller([&](auto& deps) {
        deps.prepare_local_speech = [&] { ++preparations; };
        deps.reveal_drawing = [&] { ++reveals; };
    });
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";

    script_reply(h.transport, {"Hello", " ", "world"});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "say hello"}});
    REQUIRE(h.wait_for_reply());
    CHECK(preparations == 1);
    CHECK(reveals == 0);
    CHECK(h.spoken == std::vector<std::string>{"Hello world"});
    CHECK(h.captions == std::vector<std::string>{"Speaking"});

    h.controller->set_muted(true);
    h.sent.clear();
    script_reply(h.transport, {"Quiet"});
    h.ui("chat.send", {{"request_id", "r2"}, {"text", "again"}});
    REQUIRE(h.wait_for_reply());
    CHECK(preparations == 1);
    CHECK(reveals == 0);
    CHECK(h.spoken.size() == 1);   // nothing new
    CHECK(h.captions == std::vector<std::string>{"Speaking", "Reply ready"});
}

TEST_CASE("controller: markdown replies are spoken as plain text", "[controller][voice]") {
    Harness h("speak-markdown");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    script_reply(h.transport, {"Click **File**, then New."});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "where"}});
    REQUIRE(h.wait_for_reply());
    CHECK(h.spoken == std::vector<std::string>{"Click File, then New."});
    CHECK(h.captions == std::vector<std::string>{"Speaking"});
}

TEST_CASE("controller: a code reply never puts its content in the cursor capsule", "[controller][voice]") {
    Harness h("speak-code");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "sk-ant-test";
    script_reply(h.transport, {"Sure.\n```cpp\nint x = 1;\n```\n"});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "code"}});
    REQUIRE(h.wait_for_reply());
    CHECK(h.spoken == std::vector<std::string>{"Sure."});
    CHECK(h.captions == std::vector<std::string>{"Speaking"});
}

TEST_CASE("controller: brief reply status leaves the drawing canvas alone",
          "[controller][m4]") {
    SECTION("short plain text still shows only a status cue") {
        Harness h("captions-first-short");
        h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
        script_reply(h.transport, {"Click File, then New."});
        h.ui("chat.send", {{"request_id", "r1"}, {"text", "how do I start?"}}, ViewId::Panel);
        REQUIRE(h.wait_for_reply());
        CHECK(h.captions == std::vector<std::string>{"Speaking"});
        CHECK(h.hidden.empty());
        CHECK(h.of_type("chat.done").back()["expand_available"] == false);
    }

    SECTION("code stays in the main conversation") {
        Harness h("captions-first-code");
        h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
        script_reply(h.transport, {"```cpp\nint answer = 42;\n```"});
        h.ui("chat.send", {{"request_id", "r1"}, {"text", "show code"}}, ViewId::Panel);
        REQUIRE(h.wait_for_reply());
        CHECK(h.captions == std::vector<std::string>{"Speaking"});
        CHECK(h.hidden.empty());
        CHECK(h.of_type("chat.done").back()["expand_available"] == false);
    }
}

TEST_CASE("controller: turning off short typed captions leaves the drawing canvas alone", "[controller][m4]") {
    Harness h("always-panel");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "k";
    h.ui("settings.set_panel", {{"hide_on_click_away", true}, {"pinned", false}, {"captions_first", false}});
    script_reply(h.transport, {"A short answer."});
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "question"}}, ViewId::Panel);
    REQUIRE(h.wait_for_reply());
    CHECK(h.captions.empty());
    CHECK(h.hidden.empty());
    CHECK(h.of_type("chat.done").back()["expand_available"] == false);
}

TEST_CASE("controller: overlay debug captions are read aloud unless muted", "[controller][voice]") {
    Harness h("debug-caption");
    h.ui("overlay.debug", {{"action", "caption"}, {"caption", "Look here"}});
    CHECK(h.spoken == std::vector<std::string>{"Look here"});

    h.controller->set_muted(true);
    h.ui("overlay.debug", {{"action", "caption"}, {"caption", "Silent"}});
    CHECK(h.spoken.size() == 1);
}

TEST_CASE("controller: a failed reply is not read aloud", "[controller][voice]") {
    Harness h("speak-failure");
    h.credentials.entries["apikey/anthropic/https://api.anthropic.com"] = "wrong";
    h.transport.status = 401;
    h.transport.content_type = "application/json";
    h.transport.chunks = {R"({"error":{"message":"invalid x-api-key"}})"};
    h.ui("chat.send", {{"request_id", "r1"}, {"text", "question"}});
    REQUIRE(h.wait_for_reply());
    CHECK(h.spoken.empty());
}

TEST_CASE("controller: voice.cancel reaches the shell", "[controller][voice]") {
    Harness h("voice-cancel");
    h.ui("voice.cancel", json::object(), ViewId::Panel);
    CHECK(h.voice_cancels == 1);
    CHECK(h.sent.empty());
}

TEST_CASE("natural pointing Windows audit", "[.natural-point-audit]") {
    using Clock = std::chrono::steady_clock;
    const auto audit = std::filesystem::temp_directory_path() / "BuddyPointingAudit";
    const bool after = std::filesystem::exists(audit / "after");
    struct Window {
        HWND hwnd = CreateWindowExW(0, L"Static", L"Buddy QA target", WS_OVERLAPPEDWINDOW,
            90, 90, 420, 230, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        ~Window() { if (hwnd) DestroyWindow(hwnd); }
    } w;
    REQUIRE(w.hwnd);
    const HWND new_chat = CreateWindowExW(0, L"BUTTON", L"New Chat", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        55, 65, 125, 40, w.hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(new_chat);
    const HWND original = GetForegroundWindow();
    ShowWindow(w.hwnd, SW_SHOWNORMAL);
    REQUIRE(win::bring_to_foreground(w.hwnd));
    SetFocus(new_chat);
    REQUIRE(GetFocus() == new_chat);
    struct Restore { HWND hwnd; ~Restore() { if (hwnd && IsWindow(hwnd)) win::bring_to_foreground(hwnd); } } restore{original};
    OverlayWindow overlay(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(overlay.create());
    auto tick = [&] {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    };
    WinHttpTransport network(L"Buddy natural-point audit");
    wchar_t local[32768]{};
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", local, static_cast<DWORD>(std::size(local)));
    REQUIRE(size > 0);
    REQUIRE(size < std::size(local));
    ManagedWhisper whisper(network, std::filesystem::path(local) / L"Buddy" / L"whisper");
    whisper.configure({}, true);
    REQUIRE(whisper.prepare());
    struct TraceTransport : IHttpTransport {
        WinHttpTransport& net;
        explicit TraceTransport(WinHttpTransport& n) : net(n) {}
        int calls = 0, chunks = 0, status = 0;
        std::string model, first_body;
        HttpResponse send(const HttpRequest& r, const HttpHandlers& cb, std::stop_token stop) override {
            ++calls;
            model = json::parse(r.body).value("model", "");
            auto req = r;
            req.idle_timeout_ms = 6000;
            const auto response = net.send(req, {
                [&](int s, std::string_view ct){status=s;if(cb.on_head)cb.on_head(s,ct);},
                [&](std::string_view piece){++chunks;if(first_body.size()<2048)first_body.append(piece);
                    if(cb.on_chunk)cb.on_chunk(piece);}
            }, stop);
            return response;
        }
    };
    const std::vector<std::string> requests{"Where is the new chat?", "Point to Obsidian", "Point to clock on screen",
        "Point to nonexistent violet lighthouse"};
    for (std::size_t n = 0; n < (after ? 4u : 3u); ++n) {
        for (bool spoken : {false,true}) {
            tick();
            INFO(requests[n] << " voice=" << spoken);
            REQUIRE(GetForegroundWindow() == w.hwnd);
            TraceTransport connection(network);
            Harness h("natural-audit-" + std::to_string(n) + (spoken ? "-voice" : "-typed"));
            auto started = Clock::now();
            long long first = -1, terminal = -1, transcription = 0, first_chat_text = -1;
            std::string seen, route;
            bool mouse_stable_during_overlay = true;
            auto elapsed = [&] {return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-started).count();};
            auto feedback = [&](const std::string& label, bool end) {
                if (first < 0) first = elapsed();
                if (end) { terminal = elapsed(); seen = label; }
            };
            auto checked_overlay = [&](const auto& draw) {
                POINT before{}, after_paint{};
                REQUIRE(GetPhysicalCursorPos(&before));
                const bool ok = draw();
                UpdateWindow(overlay.hwnd());
                REQUIRE(GetPhysicalCursorPos(&after_paint));
                mouse_stable_during_overlay = mouse_stable_during_overlay &&
                    before.x == after_paint.x && before.y == after_paint.y;
                return ok;
            };
            h.make_controller([&](AppController::Deps& deps) {
                deps.transport = &connection;
                deps.capture_foreground_window = [&](ViewId){return w.hwnd;};
                deps.leave_for_pointing = [&](ViewId, HWND) {};
                deps.stop_pointing = [&]{overlay.return_to_cursor();};
                deps.show_caption = [&](std::string note) {
                    if (note.empty()) return;
                    checked_overlay([&] { overlay.set_caption(std::wstring(note.begin(), note.end())); return true; });
                    feedback(note, note != "Looking…" && note != "Looking..." && note != "Looking");
                };
                deps.point_companion = [&](HWND hwnd,const RECT& r,POINT pt,std::string label) {
                    if (!checked_overlay([&] {return overlay.point_at(hwnd,r,pt,std::wstring(label.begin(),label.end()));})) return false;
                    feedback(label,true); route="active-control"; return true;
                };
                deps.point_taskbar = [&](HWND fg,HWND bar,const RECT& r,POINT pt,std::string label) {
                    if (!checked_overlay([&] {return overlay.point_at(bar,r,pt,std::wstring(label.begin(),label.end()),5000,fg);})) return false;
                    feedback(label,true); route="taskbar"; return true;
                };
            });
            h.ui("settings.set_provider", {{"provider","local"},{"base_url","http://127.0.0.1:9931/v1"},
                {"model","google/gemma-4-12B-it-qat-q4_0-gguf:Q4_0"}});
            h.sent.clear();
            // Sample only after the operator's most recent keyboard or pointer activity.
            if (after) {
                const auto until = Clock::now() + std::chrono::seconds(10);
                LASTINPUTINFO idle{sizeof(idle)};
                while (Clock::now() < until && GetLastInputInfo(&idle) && GetTickCount() - idle.dwTime < 1200) {
                    tick();
                    Sleep(20);
                }
            }
            POINT cursor_before{}, cursor_after{};
            REQUIRE(GetPhysicalCursorPos(&cursor_before));
            const HWND keyboard_before = GetFocus();
            REQUIRE(keyboard_before == new_chat);
            std::string input = requests[n];
            started = Clock::now();
            if (spoken) {
                std::ifstream audio(audit / (std::to_string(n)+".wav"), std::ios::binary);
                const std::vector<std::uint8_t> wav{std::istreambuf_iterator<char>(audio), {}};
                REQUIRE_FALSE(wav.empty());
                const auto words = whisper.transcribe(wav, {});
                REQUIRE(words.ok);
                transcription = elapsed();
                input = words.text;
                h.controller->submit_voice_text(input, w.hwnd);
            } else {
                h.ui("chat.send", {{"request_id","typed-audit"},{"text",input}});
            }
            bool saw_chat = false;
            const auto observe = [&] {
                tick();
                if (!saw_chat && h.has("chat.started")) { saw_chat = true; if (!spoken && first < 0) first = elapsed(); }
                if (first_chat_text < 0 && h.has("chat.delta")) first_chat_text = elapsed();
                return !h.controller->chat_in_progress();
            };
            const bool finished = h.pump_until(observe);
            if (!finished) {
                const std::string id = spoken ? "voice_1" : "typed-audit";
                h.ui("chat.cancel", {{"request_id",id}});
                REQUIRE(h.pump_until(observe));
            }
            tick();
            REQUIRE(GetPhysicalCursorPos(&cursor_after));
            const bool same_cursor = cursor_before.x == cursor_after.x && cursor_before.y == cursor_after.y;
            const bool same_focus = GetForegroundWindow() == w.hwnd && GetFocus() == keyboard_before;
            std::cout << "AUDIT " << json{{"input",input},{"requested",requests[n]},{"spoken",spoken},
                {"transcription_ms",transcription},{"first_visible_ms",first},{"chat_text_ms",first_chat_text},{"result_ms",terminal},
                {"model",connection.model},{"model_reported",connection.first_body.find(connection.model)!=std::string::npos && !connection.model.empty()},
                {"calls",connection.calls},{"http",connection.status},{"chunks",connection.chunks},
                {"finished_before_5s",finished},{"seen",seen},{"same_focus",same_focus},{"same_mouse",same_cursor},
                {"mouse_stable_during_overlay",mouse_stable_during_overlay},
                {"cursor_from",{cursor_before.x,cursor_before.y}},{"cursor_to",{cursor_after.x,cursor_after.y}},
                {"route",route.empty()?(after?"no-match":(saw_chat?"chat":"pointing")):route}}.dump() << std::endl;
            if (after) {
                CHECK(connection.calls == 0);
                CHECK(same_focus);
                CHECK(mouse_stable_during_overlay);
                CHECK(terminal >= transcription);
                CHECK(terminal-transcription < 2000);
                CHECK(seen == std::vector<std::string>{"New Chat","Obsidian","Clock","Can't find it"}[n]);
                if (n == 3) CHECK(h.spoken == std::vector<std::string>{"I can't find it on screen."});
            }
            overlay.return_to_cursor();
        }
    }
}
