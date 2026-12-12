#include "core/guidance_loop.h"

#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "core/log.h"

namespace buddy::guidance {

// ---- system prompt snippet for guidance ------------------------------------

static constexpr std::string_view kGuidancePrompt = R"(
You are a step-by-step guide. The user wants to accomplish this goal:

{{GOAL}}

You are shown a screenshot with numbered element boxes. Each box has an ID shown in the top-left corner.

Respond with ONLY a JSON object (no markdown, no explanation outside the JSON). The JSON must have exactly these keys:
  "element_id"  : integer — the ID of the element to interact with (0 if no specific element)
  "instruction" : string  — a clear, concise action for the user (what to click/type/do)
  "highlight"   : string  — one of: "circle", "arrow", "highlight", or "" (none)
  "expect"      : string  — what the screen should look like after the user does this step
  "why"         : string  — a brief one-line explanation of why this step is needed

If the goal is already complete (you can see it in the screenshot), respond with:
  {"element_id": 0, "instruction": "DONE", "highlight": "", "expect": "", "why": "Goal is already achieved."}

Stay on a single step. Wait for the user to say "next" before continuing.
)";

// ---- GuidanceLoop ----------------------------------------------------------

GuidanceLoop::GuidanceLoop(Deps deps) : deps_(std::move(deps)) {}

GuidanceLoop::~GuidanceLoop() {
    stop();
}

bool GuidanceLoop::running() const {
    return state_ != State::Idle && state_ != State::Done;
}

void GuidanceLoop::start(std::string goal, void* hwnd) {
    stop();  // cancel any previous run

    goal_         = std::move(goal);
    hwnd_         = hwnd;
    step_number_  = 0;
    state_        = State::Observing;
    launch_observation();
}

void GuidanceLoop::next() {
    if (state_ != State::Showing) return;
    state_ = State::Observing;
    launch_observation();
}

void GuidanceLoop::launch_observation() {
    alive_->store(false);
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    alive_ = std::make_shared<std::atomic<bool>>(true);
    if (!deps_.run_on_ui) {
        state_ = State::Done;
        if (deps_.callbacks) deps_.callbacks->on_error("no_dispatcher", "Guidance could not reach the UI.");
        return;
    }
    worker_ = std::jthread([this](std::stop_token stop) {
        work_observe_and_plan(stop);
    });
}

void GuidanceLoop::stop() {
    alive_->store(false);
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    state_ = State::Done;
}

void GuidanceLoop::post_error(std::string code, std::string detail) {
    auto alive = alive_;
    deps_.run_on_ui([this, alive, code = std::move(code), detail = std::move(detail)]() mutable {
        if (!alive->load()) return;
        state_ = State::Done;
        if (deps_.callbacks) deps_.callbacks->on_error(code, detail);
    });
}

// Runs on the worker thread.
void GuidanceLoop::work_observe_and_plan(std::stop_token stop) {
    if (stop.stop_requested() || !alive_->load()) return;

    // --- Step 1: capture and ground the target window. ----------------------
    if (!deps_.capture_and_ground) {
        post_error("no_grounder", "No capture+ground function provided");
        return;
    }

    grounding::GroundingResult gr;
    try {
        gr = deps_.capture_and_ground(hwnd_, stop);
    } catch (const std::exception&) {
        if (!stop.stop_requested()) post_error("grounding_failed", "Could not inspect the target window.");
        return;
    }

    if (!gr.ok()) {
        post_error("grounding_failed", "Could not ground elements: " + gr.error);
        return;
    }

    if (stop.stop_requested() || !alive_->load()) return;

    // --- Step 2: build the prompt and send to the model. --------------------
    std::string goal_prompt = std::string(kGuidancePrompt);
    // Replace {{GOAL}} placeholder.
    auto pos = goal_prompt.find("{{GOAL}}");
    if (pos != std::string::npos) goal_prompt.replace(pos, 8, goal_);

    std::string model_reply;
    try {
        if (!deps_.send_to_model) {
            post_error("no_model", "No model function provided");
            return;
        }
        model_reply = deps_.send_to_model(goal_prompt, gr.annotated_png_b64, stop);
    } catch (const std::exception& ex) {
        post_error("model_error", ex.what());
        return;
    }

    if (stop.stop_requested() || !alive_->load()) return;

    // --- Step 3: parse the model's JSON response. ---------------------------
    GuidanceStep step;
    try {
        // The model may wrap JSON in a markdown code block — strip it.
        std::string trimmed = model_reply;
        auto fence = trimmed.find("```");
        if (fence != std::string::npos) {
            auto end_fence = trimmed.rfind("```");
            if (end_fence != fence) {
                // Extract content between fences.
                auto start = trimmed.find('\n', fence);
                if (start != std::string::npos && start < end_fence) {
                    trimmed = trimmed.substr(start + 1, end_fence - start - 1);
                }
            }
        }
        step = parse_step(trimmed);
    } catch (const std::invalid_argument& ex) {
        post_error("bad_step", ex.what());
        return;
    }

    if (stop.stop_requested() || !alive_->load()) return;

    // Check for the "DONE" sentinel.
    if (step.element_id == 0 && step.instruction == "DONE") {
        auto alive = alive_;
        deps_.run_on_ui([this, alive]() {
            if (!alive->load()) return;
            state_ = State::Done;
            if (deps_.callbacks) deps_.callbacks->on_done("goal_achieved");
        });
        return;
    }

    // --- Step 4: find the target element bounds and post to the UI. ---------
    int ex = 0, ey = 0, ew = 0, eh = 0;
    if (step.element_id > 0) {
        for (const auto& el : gr.elements) {
            if (el.id == step.element_id) {
                ex = el.x; ey = el.y; ew = el.width; eh = el.height;
                break;
            }
        }
        if (ew <= 0 || eh <= 0) {
            post_error("unknown_element", "The step refers to a control that is not in the current observation.");
            return;
        }
    }

    int sn = ++step_number_;
    std::string ann = gr.annotated_png_b64;

    auto alive = alive_;
    deps_.run_on_ui([this, alive, step = std::move(step), sn, ann = std::move(ann),
                     ex, ey, ew, eh]() mutable {
        if (!alive->load()) return;
        state_ = State::Showing;

        StepEvent ev;
        ev.step              = std::move(step);
        ev.step_number       = sn;
        ev.element_x         = ex;
        ev.element_y         = ey;
        ev.element_w         = ew;
        ev.element_h         = eh;
        ev.annotated_png_b64 = std::move(ann);

        if (deps_.callbacks) deps_.callbacks->on_step(ev);
    });
}

}  // namespace buddy::guidance
