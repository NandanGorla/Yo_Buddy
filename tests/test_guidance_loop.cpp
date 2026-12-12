#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <chrono>
#include <latch>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/element_grounding.h"
#include "core/guidance_loop.h"
#include "core/guidance_step.h"
#include "core/protocol.h"

using namespace buddy::guidance;
using namespace buddy::grounding;
using namespace std::chrono_literals;

// ---- test helpers ----------------------------------------------------------

struct EventSink : IGuidanceCallbacks {
    std::vector<StepEvent>  steps;
    std::vector<std::string> done_reasons;
    std::vector<std::pair<std::string,std::string>> errors;

    void on_step (const StepEvent& ev) override { steps.push_back(ev); }
    void on_done (std::string_view reason) override { done_reasons.emplace_back(reason); }
    void on_error(std::string_view code, std::string_view detail) override {
        errors.emplace_back(code, detail);
    }
};

// A grounder that always returns two dummy elements + a fake annotated PNG.
static GroundingResult make_ground_result() {
    GroundingResult r;
    GroundedElement e1; e1.id=1; e1.label="Run"; e1.x=10; e1.y=20; e1.width=80; e1.height=24; e1.source="uia";
    GroundedElement e2; e2.id=2; e2.label="Stop"; e2.x=100; e2.y=20; e2.width=80; e2.height=24; e2.source="uia";
    r.elements = {e1, e2};
    r.annotated_png_b64 = "FAKEBASE64";
    return r;
}

// ---- GuidanceLoop tests ----------------------------------------------------

TEST_CASE("GuidanceLoop: starts idle, running() = false", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks  = &sink;
    deps.run_on_ui  = [](std::function<void()> f){ f(); };
    GuidanceLoop loop(deps);
    REQUIRE_FALSE(loop.running());
}

TEST_CASE("GuidanceLoop: stop() on idle loop is safe", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [](std::function<void()> f){ f(); };
    GuidanceLoop loop(deps);
    REQUIRE_NOTHROW(loop.stop());
    REQUIRE_FALSE(loop.running());
}

TEST_CASE("GuidanceLoop: error when no model function provided", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;

    // run_on_ui posts synchronously
    deps.run_on_ui = [](std::function<void()> f){ f(); };

    // provide capture_and_ground but no send_to_model
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    deps.send_to_model = nullptr;  // missing!

    GuidanceLoop loop(deps);
    loop.start("open the file", nullptr);

    // Give the worker a moment to run and post the error.
    std::this_thread::sleep_for(200ms);

    REQUIRE_FALSE(sink.errors.empty());
    REQUIRE(sink.errors[0].first == "no_model");
}

TEST_CASE("GuidanceLoop: error when grounding fails", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [](std::function<void()> f){ f(); };
    deps.capture_and_ground = [](void*, std::stop_token) {
        GroundingResult r;
        r.error = "UIA failed";
        return r;
    };
    deps.send_to_model = [](std::string, std::string, std::stop_token) -> std::string { return "{}"; };

    GuidanceLoop loop(deps);
    loop.start("do something", nullptr);

    std::this_thread::sleep_for(200ms);

    REQUIRE_FALSE(sink.errors.empty());
    REQUIRE(sink.errors[0].first == "grounding_failed");
}

TEST_CASE("GuidanceLoop: bad JSON from model triggers error", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [](std::function<void()> f){ f(); };
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    // Model returns garbage
    deps.send_to_model = [](std::string, std::string, std::stop_token) -> std::string {
        return "not json at all !!!";
    };

    GuidanceLoop loop(deps);
    loop.start("do something", nullptr);
    std::this_thread::sleep_for(200ms);

    REQUIRE_FALSE(sink.errors.empty());
    REQUIRE(sink.errors[0].first == "bad_step");
}

TEST_CASE("GuidanceLoop: DONE sentinel triggers on_done", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [](std::function<void()> f){ f(); };
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    deps.send_to_model = [](std::string, std::string, std::stop_token) -> std::string {
        return R"({"element_id":0,"instruction":"DONE","highlight":"","expect":"","why":"Already done."})";
    };

    GuidanceLoop loop(deps);
    loop.start("do something", nullptr);
    std::this_thread::sleep_for(200ms);

    REQUIRE(sink.errors.empty());
    REQUIRE_FALSE(sink.done_reasons.empty());
    REQUIRE(sink.done_reasons[0] == "goal_achieved");
}

TEST_CASE("GuidanceLoop: valid step triggers on_step with correct data", "[guidance_loop]") {
    EventSink sink;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [](std::function<void()> f){ f(); };
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    deps.send_to_model = [](std::string, std::string, std::stop_token) -> std::string {
        return R"({"element_id":1,"instruction":"Click Run","highlight":"circle","expect":"Build starts","why":"Runs the code"})";
    };

    GuidanceLoop loop(deps);
    loop.start("run the program", nullptr);
    std::this_thread::sleep_for(300ms);

    REQUIRE(sink.errors.empty());
    REQUIRE(sink.steps.size() == 1);
    REQUIRE(sink.steps[0].step.instruction == "Click Run");
    REQUIRE(sink.steps[0].step.element_id  == 1);
    REQUIRE(sink.steps[0].step_number      == 1);
    // element_x/y/w/h should match element 1 from make_ground_result()
    REQUIRE(sink.steps[0].element_x == 10);
    REQUIRE(sink.steps[0].element_y == 20);
}

TEST_CASE("GuidanceLoop: a step cannot point to an unknown ID", "[guidance_loop]") {
    EventSink sink;
    std::latch result(1);
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [&](std::function<void()> f){ f(); result.count_down(); };
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    deps.send_to_model = [](std::string, std::string, std::stop_token) {
        return R"({"element_id":999,"instruction":"Click Run","highlight":"circle","expect":"","why":""})";
    };
    GuidanceLoop loop(deps);
    loop.start("find Run", nullptr);
    result.wait();
    CHECK(sink.steps.empty());
    REQUIRE(sink.errors.size() == 1);
    CHECK(sink.errors[0].first == "unknown_element");
}

TEST_CASE("GuidanceLoop: cancelled observation cannot reappear after starting again", "[guidance_loop]") {
    EventSink sink;
    std::latch first(1), second(1);
    std::mutex mutex;
    std::vector<std::function<void()>> queued;
    GuidanceLoop::Deps deps;
    deps.callbacks = &sink;
    deps.run_on_ui = [&](std::function<void()> f) {
        std::lock_guard lock(mutex);
        queued.push_back(std::move(f));
        (queued.size() == 1 ? first : second).count_down();
    };
    deps.capture_and_ground = [](void*, std::stop_token) { return make_ground_result(); };
    deps.send_to_model = [](std::string prompt, std::string, std::stop_token) {
        return prompt.find("old goal") != std::string::npos
            ? R"({"element_id":1,"instruction":"Old step","highlight":"circle","expect":"","why":""})"
            : R"({"element_id":2,"instruction":"New step","highlight":"circle","expect":"","why":""})";
    };
    GuidanceLoop loop(deps);
    loop.start("old goal", nullptr);
    first.wait();
    loop.start("new goal", nullptr);
    second.wait();
    std::vector<std::function<void()>> ready;
    {
        std::lock_guard lock(mutex);
        ready.swap(queued);
    }
    for (auto& callback : ready) callback();
    REQUIRE(sink.steps.size() == 1);
    CHECK(sink.steps[0].step.instruction == "New step");
    CHECK(sink.steps[0].step_number == 1);
}

TEST_CASE("GuidanceLoop: protocol new message types parse correctly", "[guidance_loop]") {
    // guidance.start
    {
        auto r = buddy::protocol::parse_ui_message(
            R"({"v":1,"type":"guidance.start","payload":{"goal":"open file","target_hwnd":0}})");
        REQUIRE(r.ok());
        REQUIRE(std::holds_alternative<buddy::protocol::GuidanceStart>(*r.message));
        auto& gs = std::get<buddy::protocol::GuidanceStart>(*r.message);
        REQUIRE(gs.goal == "open file");
    }
    // guidance.next
    {
        auto r = buddy::protocol::parse_ui_message(
            R"({"v":1,"type":"guidance.next","payload":{}})");
        REQUIRE(r.ok());
        REQUIRE(std::holds_alternative<buddy::protocol::GuidanceNext>(*r.message));
    }
    // guidance.stop
    {
        auto r = buddy::protocol::parse_ui_message(
            R"({"v":1,"type":"guidance.stop","payload":{}})");
        REQUIRE(r.ok());
        REQUIRE(std::holds_alternative<buddy::protocol::GuidanceStop>(*r.message));
    }
}

TEST_CASE("GuidanceLoop: guidance.start with empty goal rejected", "[guidance_loop]") {
    auto r = buddy::protocol::parse_ui_message(
        R"({"v":1,"type":"guidance.start","payload":{"goal":"","target_hwnd":0}})");
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error_code == "invalid_payload");
}
