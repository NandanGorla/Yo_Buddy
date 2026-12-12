#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "core/element_grounding.h"
#include "core/guidance_step.h"

// GuidanceLoop — the state machine that drives one guided task from start to finish.
//
// States:
//
//   Idle       → start() called               → Observing
//   Observing  → capture + ground complete    → Planning
//   Planning   → model returns a step         → Showing
//   Showing    → user presses Next / detects done → Detecting
//   Detecting  → completion detected          → Observing (loop) | Done
//   Done       → stop() or task complete
//
// All transitions happen on the UI thread (run_on_ui delivers callbacks to it).
// The heavy work (capture, grounding, model call) runs on a background thread.
//
// The loop does NOT auto-click. It shows the step on the overlay and waits.
//
// Callbacks (`IGuidanceCallbacks`):
//   on_step  — a new step is ready; host should update the overlay + UI
//   on_done  — task is complete or was stopped
//   on_error — something went wrong; loop stops

namespace buddy::guidance {

struct StepEvent {
    GuidanceStep step;
    int          step_number = 0;   // 1-based counter
    int          element_x   = 0;   // screen coords of the targeted element (0 if element_id==0)
    int          element_y   = 0;
    int          element_w   = 0;
    int          element_h   = 0;
    std::string  annotated_png_b64; // the annotated screenshot that was sent to the model
};

struct IGuidanceCallbacks {
    virtual ~IGuidanceCallbacks() = default;
    virtual void on_step (const StepEvent& ev) = 0;
    virtual void on_done (std::string_view reason) = 0;
    virtual void on_error(std::string_view code, std::string_view detail) = 0;
};

class GuidanceLoop {
public:
    // `grounder`   — which grounding layer to use; the loop does NOT take ownership
    // `callbacks`  — event sink; must outlive the loop
    // `run_on_ui`  — posts a lambda to the UI thread (same as AppController::Deps::run_on_ui)
    // `send_to_model` — sends a prompt + base64 image to the active provider and returns the
    //                   raw model reply as a string; called on the worker thread
    struct Deps {
        grounding::IElementGrounder*             grounder      = nullptr;
        IGuidanceCallbacks*                      callbacks     = nullptr;
        std::function<void(std::function<void()>)> run_on_ui;
        // (prompt, image_b64) → model reply text
        std::function<std::string(std::string /*prompt*/, std::string /*image_b64*/, std::stop_token)> send_to_model;
        // Captures one frame from the target window; returns BGRA8 frame or empty on error.
        // Called on the worker thread.
        std::function<grounding::GroundingResult(void* /*hwnd*/, std::stop_token)> capture_and_ground;
    };

    explicit GuidanceLoop(Deps deps);
    ~GuidanceLoop();

    GuidanceLoop(const GuidanceLoop&) = delete;
    GuidanceLoop& operator=(const GuidanceLoop&) = delete;

    // Start a new guidance task. `goal` is a human description of what the user wants to do.
    // `hwnd` is the target window (void* = HWND).  Call on the UI thread.
    void start(std::string goal, void* hwnd);

    // User indicated the shown step is done; advance to the next one. Call on the UI thread.
    void next();

    // Abort the loop.  Call on the UI thread. Safe to call when already stopped.
    void stop();

    bool running() const;

private:
    enum class State { Idle, Observing, Planning, Showing, Detecting, Done };

    void launch_observation();
    void work_observe_and_plan(std::stop_token stop); // runs on the worker thread
    void post_error(std::string code, std::string detail);

    Deps  deps_;
    State state_ = State::Idle;
    void* hwnd_  = nullptr;
    std::string goal_;
    int   step_number_  = 0;
    // A retired observation's queued UI callbacks must stay retired after restart.
    std::shared_ptr<std::atomic<bool>> alive_ =
        std::make_shared<std::atomic<bool>>(false);
    std::jthread worker_;
};

}  // namespace buddy::guidance
