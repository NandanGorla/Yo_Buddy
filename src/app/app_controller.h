#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <windows.h>

#include "core/credentials.h"
#include "core/hotkey.h"
#include "core/protocol.h"
#include "core/drawing_lesson.h"
#include "core/settings.h"
#include "core/theme.h"
#include "providers/http.h"
#include "providers/local_endpoint.h"
#include "providers/provider.h"
#include "platform/screen_capture.h"

namespace buddy {

// The brain behind the UI bridge: it receives validated messages from the web UI, owns the
// settings, themes and the conversation, and runs chat requests on a worker thread.
//
// Threading: every public method runs on the UI thread. The worker never touches controller
// state directly; it hands work back through `run_on_ui`.
//
// There is no window code here, so tests can drive the controller with a fake transport.
// Which of Buddy's windows a UI message came from.
enum class ViewId { Main, Panel };

class AppController {
public:
    struct Deps {
        IHttpTransport* transport = nullptr;
        ICredentialStore* credentials = nullptr;
        std::filesystem::path settings_path;
        std::vector<std::filesystem::path> theme_folders;
        std::string app_version;
        std::filesystem::path speech_bundle;
        // Delivers one protocol message (JSON text) to the web UI. Called on the UI thread only.
        std::function<void(const std::string& json)> send_to_ui;
        std::function<void(ViewId, const std::string& json)> send_to_view;
        // Queues a task to run on the UI thread. Called from the worker thread.
        std::function<void(std::function<void()>)> run_on_ui;

        // Companion shell (M1.5). All optional: without them the related messages do nothing.
        hotkey::IRegistrar* hotkeys = nullptr;                // registers the global hotkey
        std::function<void(ViewId)> hide_window;              // hide the window a message came from
        std::function<void(bool show_settings)> open_main;    // bring up the main window
        std::function<void()> open_panel;
        std::function<void()> reveal_drawing;
        std::function<void(const protocol::OverlayDebug&)> overlay_debug;
        std::function<HWND(ViewId)> capture_foreground_window;
        std::function<bool(HWND, const RECT&, POINT, std::string)> point_companion;
        std::function<bool(HWND, HWND, const RECT&, POINT, std::string)> point_taskbar;
        std::function<void()> stop_pointing;
        std::function<void(ViewId, HWND)> leave_for_pointing;
        std::function<capture::FrameResult(const capture::TargetResult&, int, std::stop_token)> capture_frame = capture::capture_one;

        // Voice (M3). Optional as well.
        std::function<void(const overlay::Drawing&, const std::vector<overlay::Drawing>&)> draw_lesson;
        // The next caption lets the local narrator synthesize one step ahead.
        std::function<void(std::string, std::string, std::function<void(bool)>)> narrate_lesson;
        std::function<void()> prepare_local_speech;
        std::function<void()> stop_speech;
        std::function<void()> clear_cloud_audio;
        std::function<void(std::string text)> speak;          // read a finished reply aloud
        std::function<void(std::string text)> show_caption;   // short overlay caption; empty hides nothing
        std::function<void()> cancel_voice;                   // stop recording, transcription and speech
    };

    explicit AppController(Deps deps);
    ~AppController();

    AppController(const AppController&) = delete;
    AppController& operator=(const AppController&) = delete;

    // Both views share lesson state. Conversation messages go to the main window.
    void handle_ui_message(std::string_view json_text, ViewId source = ViewId::Main);

    // --- companion shell ---
    // Registers the hotkey stored in the settings. Call once the host window exists.
    hotkey::Status apply_stored_hotkey();
    void release_hotkey();
    int hotkey_id() const;                  // the id WM_HOTKEY carries, 0 when no hotkey is live
    hotkey::Status hotkey_status() const;
    std::string hotkey_message() const;     // user-facing text when the hotkey is not active
    std::string hotkey_active() const;      // the live binding, "" when none
    std::optional<hotkey::Binding> hotkey_binding() const;

    const settings::Settings& settings() const { return settings_; }
    bool first_run() const { return first_run_; }   // no settings file existed at start-up
    void set_panel_size(int width_dip, int height_dip);
    void set_panel_pinned(bool pinned);
    void set_muted(bool muted);
    void set_managed_whisper(bool enabled);
    void report_playback(std::string status);
    void pause_lesson();
    void cancel_voice();
    // Explicit pointing commands use the foreground captured by push-to-talk, never chat focus.
    // Other speech goes to normal chat.
    void submit_voice_text(std::string_view spoken, HWND voice_window = nullptr);

    // Stops a running chat and waits for its worker. Call before the UI goes away.
    void shutdown();

    const theme::Theme& active_theme() const;
    bool chat_in_progress() const { return busy_; }

private:
    struct DeltaBuffer;

    void send(const std::string& json) const;
    void send_to_view(ViewId view, const std::string& json) const;
    void send_state();
    void start_request(const std::string& request_id, bool spoken, bool pointing);
    void resume_after_request();

    void on_message(const protocol::AppReady&);
    void on_message(const protocol::ChatSend&);
    void on_message(const protocol::ChatCancel&);
    void on_message(const protocol::ChatClear&);
    void on_message(const protocol::LessonControl&);
    void on_message(const protocol::LessonAxisSelect&);
    void on_message(const protocol::VoiceCancel&);
    void on_message(const protocol::SetTheme&);
    void on_message(const protocol::SetOverlayPalette&);
    void on_message(const protocol::SetProvider&);
    void on_message(const protocol::SetVoice&);
    void on_message(const protocol::SetSpeech&);
    void on_message(const protocol::SetElevenVoice&);
    void on_message(const protocol::ListElevenVoices&);
    void invalidate_cloud_account();
    void on_message(const protocol::SetApiKey&);
    void on_message(const protocol::ClearApiKey&);
    void on_message(const protocol::UiLog&);
    void on_message(const protocol::SetHotkey&);
    void on_message(const protocol::SetPanel&);
    void on_message(const protocol::SetCapturePolicy&);
    void on_message(const protocol::OverlayDebug&);
    void on_message(const protocol::WindowHide&);
    void on_message(const protocol::OpenMain&);
    void on_message(const protocol::OpenPanel&);
    void on_message(const protocol::LocalTestModel&);
    void on_message(const protocol::CaptureRequest&);
    void on_message(const protocol::CaptureResolve&);
    void on_message(const protocol::GuidanceStart&);
    void on_message(const protocol::GuidanceNext&);
    void on_message(const protocol::GuidanceStop&);

    void send_history() const;
    void show_lesson_step();
    void dismiss_lesson();
    std::string lesson_state() const;

    struct ChatRefusal {
        std::string code;      // a chat.error code
        std::string message;   // written for the user
    };
    std::optional<ChatRefusal> begin_intent_routing(const std::string& request_id, std::string utterance,
                                                    std::string display_prompt, ViewId source,
                                                    std::optional<HWND> voice_window = std::nullopt);
    std::optional<ChatRefusal> begin_pointing(const std::string& request_id, std::string utterance,
                                              std::string display_prompt, ViewId source,
                                              std::optional<HWND> voice_window = std::nullopt,
                                              bool already_started = false);
    void begin_named_guide_step(const std::string& request_id, std::string label, HWND anchor);
    void invalidate_pointing();
    void start_named_guidance(std::string_view labels, HWND anchor);
    void advance_named_guidance(HWND anchor);
    void stop_named_guidance(std::string_view reason);
    void run_named_guidance_step();
    void report_voice_point_failure(std::string_view cue, std::string_view detail) const;
    std::optional<ChatRefusal> begin_chat(const std::string& request_id, const std::string& text,
                                          ViewId source, bool voice_request, std::string_view capture_id = {},
                                          bool already_started = false);

    void clear_capture(ViewId view);
    std::optional<std::string> editable_key_name(std::string_view provider_id, std::string_view displayed_url);

    void flush_deltas(const std::string& request_id, DeltaBuffer& buffer);
    void finish_chat(const std::string& request_id, const ChatResult& result, lesson::Walkthrough drawing,
                     bool drawing_failed);
    void save_settings() const;

    Deps deps_;
    settings::Settings settings_;
    theme::ThemeSet themes_;

    std::vector<ChatMessage> conversation_;   // user and assistant turns, oldest first
    lesson::Walkthrough lesson_steps_;
    bool prepared_lesson_ = false;
    std::string selected_lesson_axis_;
    bool keep_cube_for_reply_ = false;
    lesson::Steps pending_lesson_;
    bool allow_model_example_ = false;
    std::size_t lesson_index_ = 0;
    std::uint64_t lesson_generation_ = 0;
    bool lesson_playing_ = false;
    std::string active_request_;
    std::string reply_so_far_;
    std::string active_model_;
    std::string last_playback_;
    std::vector<std::string> installed_voices_;
    std::string downloading_voice_;
    std::jthread voice_download_;
    std::jthread cloud_catalog_worker_;
    std::uint64_t cloud_account_generation_ = 0;
    struct CaptureConsent {
        std::string id;
        ImageInput image;
        bool approved = false;
    };
    // Each WebView has its own composer. A capture stays with that composer until sent or cleared.
    std::array<std::optional<CaptureConsent>, 2> draft_captures_;
    std::optional<ViewId> capturing_view_;
    std::jthread capture_worker_;
    std::uint64_t next_capture_id_ = 1;
    struct NamedGuide {
        HWND anchor = nullptr;
        DWORD process = 0;
        std::vector<std::string> labels;
        std::size_t index = 0;
        bool shown = false;
    };
    std::optional<NamedGuide> named_guide_;
    bool active_voice_request_ = false;
    bool active_pointing_ = false;
    bool busy_ = false;
    bool published_busy_ = false;
    struct VoiceQuestion {
        std::string text;
        HWND window;
    };
    std::deque<VoiceQuestion> waiting_questions_;
    std::uint64_t pointing_generation_ = 0;
    std::uint64_t next_voice_request_ = 1;   // numbers the request ids of spoken questions
    bool first_run_ = false;
    ViewId current_source_ = ViewId::Main;   // the window whose message is being handled
    std::unique_ptr<hotkey::Manager> hotkey_;

    // Tasks queued for the UI thread capture this flag and do nothing once it is false, so a
    // late task can never touch a destroyed controller.
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::jthread worker_;
};

}  // namespace buddy
