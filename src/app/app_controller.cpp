#include "app/app_controller.h"
#include "platform/kokoro_download.h"
#include "platform/paths.h"

#include <algorithm>
#include <mutex>
#include <utility>

#include <windows.h>

#include "app/tutor_prompt.h"
#include "core/caption.h"
#include "core/log.h"
#include "core/placement.h"
#include "core/text.h"
#include "core/url.h"
#include "providers/anthropic.h"
#include "providers/elevenlabs.h"
#include "providers/openai_compat.h"
#include "platform/capture_target.h"
#include "platform/screen_capture.h"

namespace buddy {

using json = nlohmann::json;

// Reply text produced by the worker and not yet forwarded to the UI. Tokens arrive far faster
// than the UI needs them, so they are collected here and sent in one message per UI-thread turn.
struct AppController::DeltaBuffer {
    std::mutex mutex;
    std::string pending;
    bool flush_scheduled = false;
};

AppController::AppController(Deps deps) : deps_(std::move(deps)) {
    if (deps_.speech_bundle.empty()) deps_.speech_bundle = paths::exe_dir() / "kokoro";
    const auto library = deps_.settings_path.parent_path() / "kokoro-v1";
    for (const auto& voice : kokoro::voices) {
        if (kokoro::installed(voice, deps_.speech_bundle, library)) installed_voices_.emplace_back(voice.id);
    }
    std::error_code exists_error;
    first_run_ = !std::filesystem::exists(deps_.settings_path, exists_error);
    if (deps_.hotkeys) hotkey_ = std::make_unique<hotkey::Manager>(*deps_.hotkeys);

    std::vector<std::string> warnings;
    settings_ = settings::load(deps_.settings_path, &warnings);
    for (const std::string& w : warnings) log::warn("settings: " + w);

    themes_ = theme::load_themes(deps_.theme_folders);
    for (const theme::LoadIssue& issue : themes_.issues) {
        log::warn("theme file skipped: " + issue.file + " (" + issue.problem + ")");
    }
    // Keep the stored choice valid if the theme it names has gone.
    settings_.theme = theme::pick_theme(themes_, settings_.theme).id;
}

AppController::~AppController() { shutdown(); }

void AppController::shutdown() {
    release_hotkey();
    alive_->store(false);
    if (cloud_catalog_worker_.joinable()) { cloud_catalog_worker_.request_stop(); cloud_catalog_worker_.join(); }
    if (lesson_playing_ && deps_.stop_speech) deps_.stop_speech();
    lesson_playing_ = false;
    if (voice_download_.joinable()) { voice_download_.request_stop(); voice_download_.join(); }
    if (capture_worker_.joinable()) {
        capture_worker_.request_stop();
        capture_worker_.join();
    }
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    busy_ = false;
}

const theme::Theme& AppController::active_theme() const { return theme::pick_theme(themes_, settings_.theme); }

static std::string key_name(std::string_view provider_id, const url::BaseUrl& endpoint) {
    return "apikey/" + std::string(provider_id) + "/" + endpoint.origin();
}

std::optional<std::string> AppController::editable_key_name(std::string_view provider_id, std::string_view displayed_url) {
    if (provider_id == "elevenlabs" && displayed_url == elevenlabs::origin) return elevenlabs::credential;
    const auto* provider = settings_.find(provider_id);
    if (!provider) {
        send(protocol::host_error("unknown_provider", "That provider is not available."));
        return std::nullopt;
    }
    const auto displayed = url::parse_base_url(displayed_url);
    const auto saved = url::parse_base_url(provider->base_url);
    if (!displayed.ok() || !saved.ok() || displayed.url->origin() != saved.url->origin()) {
        send(protocol::host_error("endpoint_changed", "Save the displayed provider endpoint before editing its API key."));
        return std::nullopt;
    }
    return key_name(provider_id, *saved.url);
}

void AppController::send(const std::string& json_text) const {
    if (deps_.send_to_ui) deps_.send_to_ui(json_text);
}

void AppController::send_to_view(ViewId view, const std::string& json_text) const {
    if (deps_.send_to_view) deps_.send_to_view(view, json_text);
    else send(json_text);
}

void AppController::send_state() const {
    json themes = json::array();
    for (const theme::Theme& t : themes_.themes) themes.push_back(theme::to_json(t));

    json providers = json::array();
    for (const settings::ProviderConfig& p : settings_.providers) {
        const auto endpoint = url::parse_base_url(p.base_url);
        const bool has_key = deps_.credentials && endpoint.ok() &&
                             deps_.credentials->get(key_name(p.id, *endpoint.url)).has_value();
        providers.push_back({{"id", p.id},
                             {"label", p.label},
                             {"base_url", p.base_url},
                             {"model", p.model},
                             {"default_base_url", p.default_base_url},
                             {"default_model", p.default_model},
                             {"has_key", has_key}});   // only the fact, never the key itself
    }

    json voices = json::array();
    for (const auto& voice : kokoro::voices) {
        const bool installed = std::find(installed_voices_.begin(), installed_voices_.end(), voice.id) != installed_voices_.end();
        voices.push_back({{"id", voice.id}, {"installed", installed}});
    }
    send(protocol::app_state({{"app_version", deps_.app_version},
                              {"themes", std::move(themes)},
                              {"theme", settings_.theme},
                              {"provider", settings_.provider},
                              {"providers", std::move(providers)},
                              {"busy", busy_},
                              {"hotkey",
                               {{"requested", hotkey_ ? hotkey_->requested() : settings_.hotkey},
                                {"active", hotkey_active()},
                                {"status", hotkey::to_code(hotkey_status())},
                                {"message", hotkey_message()}}},
                              {"panel",
                               {{"hide_on_click_away", settings_.hide_on_click_away},
                                {"pinned", settings_.panel_pinned},
                                {"captions_first", settings_.captions_first}}},
                              {"capture",
                               {{"exclusions", settings_.capture_exclusions},
                                {"send_preview", settings_.capture_send_preview}}},
                              {"muted", settings_.muted},
                              {"voice",
                               {{"base_url", settings_.voice_base_url},
                                {"model", settings_.voice_model}}},
                              {"speech",
                               {{"voice", settings_.speech_voice}, {"rate", settings_.speech_rate},
                                {"provider", settings_.speech_provider}, {"eleven_voice", settings_.eleven_voice},
                                {"has_eleven_key", deps_.credentials && deps_.credentials->get(elevenlabs::credential).has_value()},
                                {"voices", std::move(voices)}, {"downloading", downloading_voice_}}},
                              {"overlay",
                               {{"ring", settings_.overlay_ring_color},
                                {"dot", settings_.overlay_dot_color},
                                {"caption", settings_.overlay_caption_color}}}}));
}

void AppController::save_settings() const {
    if (!settings::save(deps_.settings_path, settings_)) log::error("could not save settings");
}

void AppController::handle_ui_message(std::string_view json_text, ViewId source) {
    current_source_ = source;
    protocol::ParseResult parsed = protocol::parse_ui_message(json_text);
    if (!parsed.ok()) {
        log::warn("rejected UI message: " + parsed.error_code + " (" + parsed.error_detail + ")");
        send(protocol::host_error(parsed.error_code, parsed.error_detail));
        return;
    }
    std::visit([this](const auto& message) { on_message(message); }, *parsed.message);
}

void AppController::on_message(const protocol::AppReady&) {
    clear_capture(current_source_);  // A reloaded page has a new composer.
    send_state();
    if (current_source_ == ViewId::Main) send_history();
    if (!lesson_steps_.empty()) send_to_view(current_source_, lesson_state());
    if (!last_playback_.empty()) send_to_view(current_source_, protocol::speech_playback(last_playback_));
}

void AppController::report_playback(std::string status) {
    last_playback_ = std::move(status);
    send(protocol::speech_playback(last_playback_));
}

void AppController::on_message(const protocol::VoiceCancel&) {
    pause_lesson();
    if (deps_.cancel_voice) deps_.cancel_voice();
}

void AppController::on_message(const protocol::CaptureRequest& request) {
    if (!deps_.run_on_ui || capturing_view_) {
        send_to_view(current_source_, protocol::host_error("capture_busy", "Capture is busy. Try again in a moment."));
        return;
    }
    const settings::ProviderConfig* provider = settings_.find(settings_.provider);
    if (!provider) {
        send(protocol::host_error("capture_failed", "The active provider is not configured."));
        return;
    }
    const url::BaseUrlResult endpoint = url::parse_base_url(provider->base_url);
    if (!endpoint.ok()) {
        send(protocol::host_error("capture_failed", endpoint.error));
        return;
    }
    if (capture::requires_preview(url::is_loopback_host(endpoint.url->host),
                                  settings_.capture_send_preview) &&
        !request.preview) {
        send(protocol::host_error("capture_preview_required",
                                  "Preview is required before sending a capture to a remote endpoint."));
        return;
    }

    const HWND foreground = deps_.capture_foreground_window ? deps_.capture_foreground_window(current_source_)
                                                            : GetForegroundWindow();
    const capture::TargetResult target = capture::resolve_target(foreground, request.target == "monitor");
    if (!target.ok()) {
        send(protocol::host_error("capture_failed", target.error));
        return;
    }
    HWND identity_window = target.window ? target.window : GetAncestor(foreground, GA_ROOT);
    if (!identity_window) identity_window = foreground;
    const capture::WindowIdentityResult identity = capture::identify_window(identity_window);
    if (!identity.ok()) {
        send(protocol::host_error("capture_failed", identity.error));
        return;
    }
    if (capture::is_excluded(*identity.identity, settings_.capture_exclusions)) {
        send(protocol::host_error("capture_excluded", "The selected window is excluded from capture."));
        return;
    }

    const std::string destination = provider->label + " / " + provider->model + " (" + endpoint.url->to_string() + ")";
    capturing_view_ = current_source_;
    capture_worker_ = std::jthread([this, alive = alive_, capture_frame = deps_.capture_frame, post = deps_.run_on_ui,
                                    view = current_source_, target, destination,
                                    remote = !url::is_loopback_host(endpoint.url->host)](std::stop_token stop) {
        auto frame = capture_frame(target, 1024, stop);
        capture::EncodedFrameResult encoded;
        if (!stop.stop_requested()) {
            if (frame.ok()) encoded = capture::encode_png(frame.frame);
            else encoded.error = std::move(frame.error);
        }
        post([this, alive, stop, view, destination, remote, width = frame.frame.width, height = frame.frame.height,
              encoded = std::move(encoded)]() mutable {
            if (!alive->load()) return;
            capturing_view_.reset();
            if (stop.stop_requested()) return;
            if (!encoded.ok()) {
                send_to_view(view, protocol::host_error("capture_failed", encoded.error));
                return;
            }
            clear_capture(view);
            const std::string id = "cap_" + std::to_string(next_capture_id_++);
            auto& draft = draft_captures_[static_cast<size_t>(view)];
            draft = CaptureConsent{id, ImageInput{"image/png", std::move(encoded.base64)}};
            send_to_view(view, protocol::capture_preview(id, destination, remote, "image/png",
                                                         draft->image.base64, width, height));
        });
    });
}

void AppController::clear_capture(ViewId view) {
    if (capturing_view_ == view) capture_worker_.request_stop();
    auto& capture = draft_captures_[static_cast<size_t>(view)];
    if (capture) {
        send_to_view(view, protocol::capture_cleared(capture->id));
        capture.reset();
    }
}

void AppController::on_message(const protocol::CaptureResolve& decision) {
    auto& capture = draft_captures_[static_cast<size_t>(current_source_)];
    if (!capture || capture->id != decision.capture_id) {
        send_to_view(current_source_, protocol::host_error("capture_stale", "That screenshot is no longer available."));
    } else if (decision.action == "discard") {
        clear_capture(current_source_);
    } else {
        capture->approved = true;
        send_to_view(current_source_, protocol::capture_ready(capture->id));
    }
}

void AppController::on_message(const protocol::GuidanceStart& m) {
    log::info("guidance: start requested, goal=" + m.goal);
}

void AppController::on_message(const protocol::GuidanceNext&) {
    log::info("guidance: next requested");
}

void AppController::on_message(const protocol::GuidanceStop&) {
    log::info("guidance: stop requested");
}

void AppController::send_history() const {
    json messages = json::array();
    for (const ChatMessage& m : conversation_) {
        messages.push_back({{"role", m.role == Role::Assistant ? "assistant" : "user"}, {"text", m.text}});
    }
    // While a reply is streaming, the newest user message is the one being answered and
    // `partial` is the reply text received so far.
    send_to_view(ViewId::Main, protocol::chat_history(std::move(messages), busy_ ? active_request_ : std::string(), active_model_,
                                busy_ ? reply_so_far_ : std::string()));
}

hotkey::Status AppController::apply_stored_hotkey() {
    if (!hotkey_) return hotkey::Status::None;
    const hotkey::Status status = hotkey_->apply(settings_.hotkey);
    if (status != hotkey::Status::Active) log::warn("hotkey not registered: " + hotkey_->message());
    return status;
}

void AppController::release_hotkey() {
    if (hotkey_) hotkey_->release();
}

int AppController::hotkey_id() const { return hotkey_ ? hotkey_->active_id() : 0; }

hotkey::Status AppController::hotkey_status() const { return hotkey_ ? hotkey_->status() : hotkey::Status::None; }

std::string AppController::hotkey_message() const { return hotkey_ ? hotkey_->message() : std::string(); }

std::string AppController::hotkey_active() const { return hotkey_ ? hotkey_->active() : std::string(); }

std::optional<hotkey::Binding> AppController::hotkey_binding() const {
    return hotkey_ ? hotkey_->active_binding() : std::nullopt;
}

void AppController::set_panel_size(int width_dip, int height_dip) {
    const placement::Size clamped = placement::clamp_panel_size({width_dip, height_dip});
    if (clamped.width == settings_.panel_width && clamped.height == settings_.panel_height) return;
    settings_.panel_width = clamped.width;
    settings_.panel_height = clamped.height;
    save_settings();
}

void AppController::set_panel_pinned(bool pinned) {
    if (settings_.panel_pinned == pinned) return;
    settings_.panel_pinned = pinned;
    save_settings();
    send_state();
}

void AppController::set_muted(bool muted) {
    if (settings_.muted == muted) return;
    if (muted) pause_lesson();
    settings_.muted = muted;
    save_settings();
    send_state();
}

void AppController::submit_voice_text(std::string_view spoken) {
    const std::string text = text::truncate_utf8(text::trim_ascii(spoken), protocol::kMaxChatTextBytes);
    if (text.empty()) return;
    const std::string request_id = "voice_" + std::to_string(next_voice_request_++);
    if (const auto refusal = begin_chat(request_id, text, ViewId::Main, true)) {
        // No window sent this request, so none of them would show a chat.error for it. Every
        // window shows the voice state, so the reason goes there.
        send(protocol::voice_state("error", refusal->message + " Your spoken question was not sent."));
    }
}

void AppController::on_message(const protocol::SetHotkey& m) {
    if (!hotkey_) {
        send(protocol::host_error("hotkey_unavailable", "Global hotkeys are not available."));
        return;
    }
    const hotkey::Status status = hotkey_->apply(m.hotkey);
    if (status == hotkey::Status::Active) {
        settings_.hotkey = hotkey_->active();
        save_settings();
        log::info("hotkey set to " + settings_.hotkey);
    } else {
        // The previous hotkey, if there was one, is still registered and still saved.
        send(protocol::host_error(std::string("hotkey_") + hotkey::to_code(status), hotkey_->message()));
    }
    send_state();
}

void AppController::on_message(const protocol::SetPanel& m) {
    settings_.hide_on_click_away = m.hide_on_click_away;
    settings_.panel_pinned = m.pinned;
    settings_.captions_first = m.captions_first;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::SetCapturePolicy& m) {
    clear_capture(ViewId::Main);
    clear_capture(ViewId::Panel);
    settings_.capture_exclusions = m.exclusions;
    settings_.capture_send_preview = m.send_preview;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::OverlayDebug& m) {
    if (m.action != "indicator") dismiss_lesson();
    log::info("overlay.debug received action=" + m.action);
    if (m.action == "caption" && !settings_.muted && deps_.speak && !m.caption.empty()) {
        deps_.speak(caption::for_speech(m.caption));
    }
    if (!deps_.overlay_debug) {
        log::warn("overlay.debug ignored: overlay callback is not installed");
        return;
    }
    deps_.overlay_debug(m);
}

void AppController::on_message(const protocol::WindowHide&) {
    if (deps_.hide_window) deps_.hide_window(current_source_);
}

void AppController::on_message(const protocol::OpenMain& m) {
    if (deps_.open_main) deps_.open_main(m.settings);
}

void AppController::on_message(const protocol::OpenPanel&) {
    if (deps_.open_panel) deps_.open_panel();
}

void AppController::on_message(const protocol::LocalTestModel& m) {
    if (busy_) {
        send(protocol::host_error("busy", "Stop the current reply before testing a local model."));
        return;
    }
    if (!deps_.transport || !deps_.run_on_ui) {
        send(protocol::host_error("local_test_failed", "The app is not fully initialised."));
        return;
    }
    if (worker_.joinable()) worker_.join();
    worker_ = std::jthread([this, alive = alive_, transport = deps_.transport, run_on_ui = deps_.run_on_ui,
                            endpoint = m.endpoint, model = m.model](std::stop_token stop) {
        LocalEndpointConnector connector(*transport);
        ChatResult result = connector.test_model(endpoint, model, stop);
        run_on_ui([this, alive, model, result = std::move(result)] {
            if (!alive->load()) return;
            const bool vision = result.status == ChatStatus::Ok;
            const std::string message = vision
                                            ? "The model accepted an image and replied. Vision input works."
                                            : (result.message.empty() ? "The model did not accept the test image."
                                                                       : result.message);
            send(protocol::local_test_result(model, vision, message));
        });
    });
}

void AppController::on_message(const protocol::UiLog& m) {
    const std::string line = "ui: " + m.message;
    if (m.level == "error") {
        log::error(line);
    } else if (m.level == "warn") {
        log::warn(line);
    } else {
        log::info(line);
    }
}

void AppController::on_message(const protocol::SetTheme& m) {
    const theme::Theme& chosen = theme::pick_theme(themes_, m.theme);
    if (chosen.id != m.theme) {
        send(protocol::host_error("unknown_theme", "That theme is not installed."));
        return;
    }

    settings_.theme = chosen.id;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::SetOverlayPalette& m) {
    settings_.overlay_ring_color = m.ring;
    settings_.overlay_dot_color = m.dot;
    settings_.overlay_caption_color = m.caption;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::SetProvider& m) {
    settings::ProviderConfig* provider = settings_.find(m.provider);
    if (!provider) {
        send(protocol::host_error("unknown_provider", "That provider is not available."));
        return;
    }

    const url::BaseUrlResult parsed = url::parse_base_url(m.base_url);
    if (!parsed.ok()) {
        send(protocol::host_error("invalid_base_url", parsed.error));
        return;
    }
    if (settings_.provider != provider->id || provider->base_url != parsed.url->to_string() ||
        provider->model != m.model) {
        clear_capture(ViewId::Main);
        clear_capture(ViewId::Panel);
    }
    provider->base_url = parsed.url->to_string();
    provider->model = m.model;
    settings_.provider = provider->id;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::SetVoice& m) {
    const url::BaseUrlResult parsed = url::parse_base_url(m.base_url);
    if (!parsed.ok()) {
        send(protocol::host_error("invalid_voice_endpoint", parsed.error));
        return;
    }
    // Recorded speech never leaves this PC.
    if (!url::is_loopback_host(parsed.url->host)) {
        send(protocol::host_error("invalid_voice_endpoint",
                                  "The transcription server must be on this PC (a localhost URL)."));
        return;
    }
    settings_.voice_base_url = parsed.url->to_string();
    settings_.voice_model = m.model;
    save_settings();
    send_state();
}

void AppController::on_message(const protocol::SetSpeech& m) {
    if (!downloading_voice_.empty()) return;
    const auto* voice = kokoro::find(m.voice);
    if (!voice) return;
    const auto library = deps_.settings_path.parent_path() / "kokoro-v1";
    auto select = [this, m] {
        if (std::find(installed_voices_.begin(), installed_voices_.end(), m.voice) == installed_voices_.end())
            installed_voices_.push_back(m.voice);
        if (settings_.speech_provider != "kokoro" || settings_.speech_voice != m.voice || settings_.speech_rate != m.rate) {
            pause_lesson();
            if (deps_.stop_speech) deps_.stop_speech();
        }
        settings_.speech_provider = "kokoro";
        settings_.speech_voice = m.voice;
        settings_.speech_rate = m.rate;
        save_settings();
        send_state();
    };
    if (kokoro::installed(*voice, deps_.speech_bundle, library)) { select(); return; }
    std::erase(installed_voices_, m.voice);
    if (!deps_.transport || !deps_.run_on_ui) return;
    downloading_voice_ = m.voice;
    send_state();
    voice_download_ = std::jthread([this, voice, library, select, alive = alive_](std::stop_token stop) {
        auto error = kokoro::download(*voice, library, *deps_.transport, stop);
        if (stop.stop_requested()) return;
        deps_.run_on_ui([this, alive, error = std::move(error), select] {
            if (!alive->load()) return;
            downloading_voice_.clear();
            if (error.empty()) select();
            else {
                send_state();
                send(protocol::host_error("voice_download_failed", error));
            }
        });
    });
}

void AppController::on_message(const protocol::SetElevenVoice& m) {
    if (!downloading_voice_.empty()) {
        send(protocol::host_error("voice_busy", "Wait for the current voice download to finish."));
        return;
    }
    if (!deps_.credentials || !deps_.credentials->get(elevenlabs::credential)) {
        send(protocol::host_error("missing_key", "Save an ElevenLabs API key first."));
        return;
    }
    pause_lesson();
    if (deps_.stop_speech) deps_.stop_speech();
    settings_.speech_provider = "elevenlabs";
    settings_.eleven_voice = m.voice;
    save_settings();
    send_state();
}

void AppController::invalidate_cloud_account() {
    ++cloud_account_generation_;
    if (cloud_catalog_worker_.joinable()) cloud_catalog_worker_.request_stop();
    if (settings_.speech_provider == "elevenlabs") pause_lesson();
    if (deps_.clear_cloud_audio) deps_.clear_cloud_audio();
    send(protocol::make_message("speech.cloud_voices", {{"voices", json::array()}, {"loading", false}, {"error", ""}}));
}

void AppController::on_message(const protocol::ListElevenVoices&) {
    auto key = deps_.credentials ? deps_.credentials->get(elevenlabs::credential) : std::nullopt;
    if (!key || !deps_.transport || !deps_.run_on_ui) {
        send(protocol::host_error("missing_key", "Save an ElevenLabs API key to load its voices."));
        return;
    }
    const auto generation = ++cloud_account_generation_;
    if (cloud_catalog_worker_.joinable()) cloud_catalog_worker_.request_stop();
    send(protocol::make_message("speech.cloud_voices", {{"voices", json::array()}, {"loading", true}, {"error", ""}}));
    cloud_catalog_worker_ = std::jthread([this, alive = alive_, generation, key = std::move(*key)](std::stop_token stop) {
        auto result = elevenlabs::list_voices(*deps_.transport, key, stop);
        if (stop.stop_requested()) return;
        deps_.run_on_ui([this, alive, generation, result = std::move(result)] {
            if (!alive->load() || cloud_account_generation_ != generation) return;
            json voices = json::array();
            for (const auto& v : result.voices) voices.push_back({{"id", v.id}, {"name", v.name}});
            send(protocol::make_message("speech.cloud_voices", {{"voices", std::move(voices)}, {"loading", false}, {"error", result.error}}));
        });
    });
}

void AppController::on_message(const protocol::SetApiKey& m) {
    const auto name = editable_key_name(m.provider, m.base_url);
    if (!name) return;
    if (!deps_.credentials || !deps_.credentials->set(*name, m.key)) {
        send(protocol::host_error("key_not_saved", "Windows Credential Manager refused to store the key."));
        return;
    }
    log::info("stored an API key for " + m.provider);
    if (m.provider == "elevenlabs") invalidate_cloud_account();
    send_state();
    if (m.provider == "elevenlabs") on_message(protocol::ListElevenVoices{});
}

void AppController::on_message(const protocol::ClearApiKey& m) {
    const auto name = editable_key_name(m.provider, m.base_url);
    if (!name) return;
    if (!deps_.credentials || !deps_.credentials->erase(*name)) {
        send(protocol::host_error("key_not_removed", "The key could not be removed from Windows Credential Manager."));
        return;
    }
    log::info("removed the API key for " + m.provider);
    if (m.provider == "elevenlabs") {
        invalidate_cloud_account();
        settings_.speech_provider = "kokoro";
        settings_.eleven_voice.clear();
        save_settings();
    }
    send_state();
}

std::string AppController::lesson_state() const {
    const bool active = !lesson_steps_.empty();
    json focus = nullptr;
    if (active && lesson_steps_[lesson_index_].memory) {
        const auto& memory = *lesson_steps_[lesson_index_].memory;
        for (const auto& cell : memory.cells) {
            if (cell.name == memory.target) {
                focus = {{"pointer", memory.pointer}, {"target", cell.name}, {"value", cell.value}};
                break;
            }
        }
    }
    return protocol::make_message("lesson.state", {{"step", active ? lesson_index_ + 1 : 0},
        {"count", lesson_steps_.size()}, {"playing", lesson_playing_},
        {"caption", active ? lesson_steps_[lesson_index_].caption : ""}, {"focus", focus},
        {"rotatable", active && lesson_steps_[lesson_index_].rotatable}});
}

void AppController::pause_lesson() {
    ++lesson_generation_; // Invalidate completions already posted from the audio worker.
    if (!lesson_playing_) return;
    lesson_playing_ = false;
    if (deps_.stop_speech) deps_.stop_speech();
    send(lesson_state());
}

void AppController::dismiss_lesson() {
    pending_lesson_.clear();
    allow_model_example_ = false;
    if (lesson_steps_.empty()) return;
    pause_lesson();
    lesson_steps_.clear();
    if (deps_.draw_lesson) deps_.draw_lesson({}, {});
    if (deps_.show_caption) deps_.show_caption({});
    send(lesson_state());
}

void AppController::show_lesson_step() {
    pause_lesson();
    const auto& step = lesson_steps_[lesson_index_];
    if (deps_.draw_lesson) deps_.draw_lesson(step.drawing, step.frames);
    if (deps_.show_caption) deps_.show_caption(step.caption);
    lesson_playing_ = !settings_.muted && static_cast<bool>(deps_.narrate_lesson);
    send(lesson_state());
    if (!lesson_playing_) return;
    const auto next = lesson_index_ + 1;
    deps_.narrate_lesson(step.caption, next < lesson_steps_.size() ? lesson_steps_[next].caption : "",
                         [this, alive = alive_, post = deps_.run_on_ui,
                                       generation = lesson_generation_](bool played) {
        post([this, alive, generation, played] {
            if (!alive->load() || generation != lesson_generation_ || !lesson_playing_) return;
            lesson_playing_ = false;
            if (played && lesson_index_ + 1 < lesson_steps_.size()) {
                ++lesson_index_;
                show_lesson_step();
            } else send(lesson_state());
        });
    });
}

void AppController::on_message(const protocol::LessonControl& m) {
    if (m.action == "dismiss") { dismiss_lesson(); return; }
    if (lesson_steps_.empty() || busy_) return;
    if (m.action == "rotate_left" || m.action == "rotate_right") {
        auto& step = lesson_steps_[lesson_index_];
        if (lesson::rotate(step, m.action == "rotate_left" ? -15 : 15) && deps_.draw_lesson)
            deps_.draw_lesson(step.drawing, {});
        return;
    }
    if (m.action == "pause") { pause_lesson(); return; }
    if (m.action == "next") {
        if (lesson_index_ + 1 == lesson_steps_.size()) return;
        ++lesson_index_;
    } else if (m.action == "previous") {
        if (!lesson_index_) return;
        --lesson_index_;
    }
    show_lesson_step();
}

void AppController::on_message(const protocol::ChatClear&) {
    if (busy_) {
        send(protocol::host_error("busy", "Stop the current reply before clearing the conversation."));
        return;
    }
    clear_capture(ViewId::Main);
    clear_capture(ViewId::Panel);
    dismiss_lesson();
    conversation_.clear();
    send_to_view(ViewId::Main, protocol::chat_cleared());
}

void AppController::on_message(const protocol::ChatCancel& m) {
    if (busy_ && m.request_id == active_request_) worker_.request_stop();
}

void AppController::on_message(const protocol::ChatSend& m) {
    if (const auto refusal = begin_chat(m.request_id, m.text, current_source_, false, m.capture_id)) {
        send_to_view(ViewId::Main, protocol::chat_error(m.request_id, refusal->code, refusal->message));
    }
}

// Starts a reply to `text`. Returns why not when the request cannot be started; nothing has been
// sent to the UI in that case, so the caller decides where the reason is shown.
std::optional<AppController::ChatRefusal> AppController::begin_chat(const std::string& request_id,
                                                                    const std::string& text, ViewId source,
                                                                    bool voice_request, std::string_view capture_id) {
    if (busy_) return ChatRefusal{"busy", "A reply is already in progress."};
    const settings::ProviderConfig provider = settings_.active();
    if (provider.model.empty()) {
        return ChatRefusal{"not_configured", "No model is selected for " + provider.label + ". Choose one in Settings."};
    }
    const url::BaseUrlResult endpoint = url::parse_base_url(provider.base_url);
    if (!endpoint.ok()) return ChatRefusal{"not_configured", endpoint.error};
    std::string api_key;
    if (deps_.credentials) {
        if (auto stored = deps_.credentials->get(key_name(provider.id, *endpoint.url))) api_key = std::move(*stored);
    }
    // A server on this PC may need no key. Anything else does.
    if (api_key.empty() && !url::is_loopback_host(endpoint.url->host)) {
        return ChatRefusal{"not_configured", "Add an API key for " + provider.label + " in Settings."};
    }
    if (!deps_.transport || !deps_.run_on_ui) {
        return ChatRefusal{"bad_response", "The app is not fully initialised."};
    }

    auto& capture = draft_captures_[static_cast<size_t>(source)];
    if (!capture_id.empty() && (!capture || !capture->approved || capture->id != capture_id)) {
        return ChatRefusal{"capture_stale", "Review the screenshot for this message again."};
    }
    pause_lesson();
    if (!settings_.muted && settings_.speech_provider == "kokoro" && deps_.prepare_local_speech)
        deps_.prepare_local_speech();
    const auto* current = lesson_steps_.empty() ? nullptr : &lesson_steps_[lesson_index_];
    const auto* memory = current && current->memory ? &*current->memory : nullptr;
    pending_lesson_ = capture_id.empty() && !lesson::text_only(text)
        ? lesson::prepare_pointer(text, memory)
        : lesson::Steps{};
    allow_model_example_ = capture_id.empty() && pending_lesson_.empty() && !lesson::text_only(text) &&
        lesson::may_illustrate_answer(text);
    conversation_.push_back({Role::User, text});
    busy_ = true;
    active_voice_request_ = voice_request;
    active_request_ = request_id;
    reply_so_far_.clear();
    active_model_ = provider.model;
    send_to_view(ViewId::Main, protocol::chat_started(request_id, provider.id, provider.model, text));

    // Everything the worker needs is copied in, so it shares no mutable state with this thread.
    std::vector<ChatMessage> messages;
    messages.reserve(conversation_.size() + 1);
    const bool allow_drawing = pending_lesson_.empty() && !lesson::text_only(text);
    const bool request_drawing = allow_drawing && lesson::asks_to_draw(text,current && current->source.is_object());
    const bool plan_only = request_drawing && !allow_model_example_;
    std::string instruction = plan_only ? kCanvasPlanFormat : kTutorSystemPrompt;
    if (allow_drawing) {
        if (!plan_only) instruction += kCanvasChatFormat;
        instruction += kCanvasPrompt;
    }
    if (!pending_lesson_.empty()) {
        instruction += "\nBuddy will draw and narrate this pointer example. Use these same variables and values in your answer.\n";
        for (const auto& var : pending_lesson_.front().memory.cells)
            instruction += var.name + " = " + std::to_string(var.value) + "; ";
        for (const auto& step : pending_lesson_) instruction += "\n" + step.caption;
    } else if (allow_model_example_) {
        instruction += "\nIf an integer pointer diagram answers this question, give one fenced cpp snippet with "
            "up to four initialized int variables and one int* initialized to the address of a variable. "
            "You may reassign the pointer or write an integer through it. Use straight-line statements, without a "
            "main wrapper. Buddy will draw and narrate that example. If it does not fit, answer normally.";
    }
    messages.push_back({Role::System, std::move(instruction)});
    messages.insert(messages.end(), conversation_.begin(), conversation_.end());
    if (allow_drawing && current && current->source.is_object() && messages.size() >= 3) {
        auto& previous = messages[messages.size()-2];
        if (previous.role == Role::Assistant)
            previous.text += "\nCurrently displayed canvas step: " + current->source.dump();
    }

    ChatOptions options;
    options.model = provider.model;
    options.max_output_tokens = provider.max_output_tokens;
    if (plan_only && provider.id == "local") {
        options.response_schema = lesson::drawing_schema(text);
        constexpr int drawing_token_limit = 2048;
        options.max_output_tokens = options.max_output_tokens > 0
            ? std::min(options.max_output_tokens, drawing_token_limit) : drawing_token_limit;
    }
    std::vector<ImageInput> images;
    if (!capture_id.empty()) {
        images.push_back(std::move(capture->image));
        send_to_view(source, protocol::capture_used(capture->id));
        capture.reset();
    }

    if (worker_.joinable()) worker_.join();   // the previous worker has finished; reclaim it
    worker_ = std::jthread(
        [this, alive = alive_, transport = deps_.transport, run_on_ui = deps_.run_on_ui,
         provider_id = provider.id, base_url = endpoint.url->to_string(), api_key = std::move(api_key), messages = std::move(messages),
         images = std::move(images), displayed = allow_drawing && current ? current->source : nlohmann::json(nullptr),
         options, request_id, question = text, allow_drawing, request_drawing, plan_only, pointer_example = allow_model_example_](std::stop_token stop) {
            auto buffer = std::make_shared<DeltaBuffer>();

            auto publish = [&](std::string_view piece) {
                if (piece.empty()) return;
                bool schedule = false;
                {
                    std::lock_guard lock(buffer->mutex);
                    buffer->pending.append(piece);
                    schedule = !buffer->flush_scheduled;
                    buffer->flush_scheduled = true;
                }
                if (schedule) {
                    run_on_ui([this, alive, buffer, request_id] {
                        if (alive->load()) flush_deltas(request_id, *buffer);
                    });
                }
            };
            lesson::DrawingStream stream;
            std::string answer_excerpt;
            std::string raw_plan;
            auto collect_plan = [](std::string& into,std::string_view part) {
                if (into.size() <= lesson::max_plan_bytes)
                    into.append(part.substr(0,lesson::max_plan_bytes+1-into.size()));
            };
            ChatSink sink;
            sink.on_text = [&](std::string_view piece) {
                if (plan_only) { collect_plan(raw_plan,piece); return; }
                auto visible = stream.feed(piece);
                answer_excerpt.append(visible,0,2500-answer_excerpt.size());
                publish(visible);
            };

            std::unique_ptr<IChatProvider> provider_client;
            if (provider_id == "anthropic") {
                provider_client = std::make_unique<AnthropicProvider>(
                    *transport, AnthropicConfig{base_url, api_key, "2023-06-01"});
            } else {
                provider_client = std::make_unique<OpenAiCompatProvider>(
                    *transport, OpenAiCompatConfig{base_url, api_key});
            }
            ChatResult result = provider_client->chat(messages, images, {}, options, sink, stop);
            publish(stream.finish());
            lesson::Walkthrough drawing;
            bool failed = false;
            const auto format_error = text::to_lower_ascii(result.message);
            const bool rejected_format = options.response_schema &&
                (result.http_status == 400 || result.http_status == 422 || result.status == ChatStatus::ServerError) &&
                (format_error.find("json schema") != format_error.npos || format_error.find("json_schema") != format_error.npos ||
                 format_error.find("response_format") != format_error.npos || format_error.find("reasoning_budget_tokens") != format_error.npos);
            if (allow_drawing && (result.status == ChatStatus::Ok || rejected_format) && !stop.stop_requested()) {
                std::string validation_error;
                const std::string_view first_plan = plan_only ? std::string_view(raw_plan) : stream.plan();
                if (!rejected_format && result.stop_reason != "length" && result.stop_reason != "max_tokens")
                    drawing = lesson::parse_drawing(first_plan, question, &validation_error, displayed);
                const bool has_pointer = pointer_example && !lesson::pointer_example_in_answer(answer_excerpt).empty();
                failed = drawing.empty() && !has_pointer && (request_drawing || stream.started());
                // Repair once using this turn's text. A reviewed screenshot is sent only once.
                if (failed && (images.empty() || !answer_excerpt.empty())) {
                    auto repair = messages;
                    repair.back().text += "\nProvide the missing or corrected drawing now. Return only the complete "
                        "JSON object with a steps array. Use a single step if possible. Your explanation so far:\n" +
                        text::truncate_utf8(answer_excerpt,2496);
                    if (!validation_error.empty()) {
                        repair.back().text += "\nGeometric issue in previous drawing: " + validation_error;
                        if (!first_plan.empty()) {
                            repair.back().text += "\nPrevious JSON:\n" + text::truncate_utf8(first_plan, 2048);
                        }
                    }
                    std::string retry;
                    ChatSink collect{[&](std::string_view part) { collect_plan(retry,part); }};
                    auto repair_options = options;
                    if (provider_id == "local" && !rejected_format) repair_options.response_schema = lesson::drawing_schema(question);
                    else repair_options.response_schema.reset();
                    const auto corrected = provider_client->chat(repair, {}, {}, repair_options, collect, stop);
                    if (corrected.status == ChatStatus::Ok && corrected.stop_reason != "length" && corrected.stop_reason != "max_tokens")
                        drawing = lesson::parse_drawing(retry, question, nullptr, displayed);
                    if (rejected_format) { result.status = corrected.status; result.stop_reason = corrected.stop_reason; result.message = corrected.message; }
                    failed = drawing.empty();
                    if (result.input_tokens && corrected.input_tokens) *result.input_tokens += *corrected.input_tokens;
                    else result.input_tokens.reset();
                    if (result.output_tokens && corrected.output_tokens) *result.output_tokens += *corrected.output_tokens;
                    else result.output_tokens.reset();
                }
            }
            if (stop.stop_requested()) { result.status = ChatStatus::Cancelled; result.stop_reason = "cancelled"; drawing.clear(); failed = false; }
            if (text::trim_ascii(answer_excerpt).empty() && result.status == ChatStatus::Ok) {
                if (failed) publish("Buddy could not make a drawing for this request.");
                for (size_t i=0;i<drawing.size();++i) {
                    if (i) publish("\n\n");
                    publish(drawing[i].caption);
                }
            }
            run_on_ui([this, alive, buffer, request_id, result = std::move(result), drawing = std::move(drawing), failed]() mutable {
                if (!alive->load()) return;
                flush_deltas(request_id, *buffer);
                finish_chat(request_id, result, std::move(drawing), failed);
            });
        });
    return std::nullopt;
}

void AppController::flush_deltas(const std::string& request_id, DeltaBuffer& buffer) {
    std::string text;
    {
        std::lock_guard lock(buffer.mutex);
        text.swap(buffer.pending);
        buffer.flush_scheduled = false;
    }
    if (text.empty() || request_id != active_request_) return;
    reply_so_far_ += text;
    send_to_view(ViewId::Main, protocol::chat_delta(request_id, text));
}

void AppController::finish_chat(const std::string& request_id, const ChatResult& result,
                                lesson::Walkthrough drawing, bool drawing_failed) {
    if (request_id != active_request_) return;
    busy_ = false;
    active_request_.clear();

    // Keep the turn in the history when there is something to keep. A request that produced no
    // text is dropped again, so the next attempt does not send the same user message twice.
    const std::string spoken_reply = reply_so_far_;
    if (!reply_so_far_.empty()) {
        conversation_.push_back({Role::Assistant, reply_so_far_});
    } else if (!conversation_.empty() && conversation_.back().role == Role::User) {
        conversation_.pop_back();
    }
    reply_so_far_.clear();

    if (drawing.empty() && allow_model_example_ && result.status == ChatStatus::Ok && result.stop_reason != "length" &&
        result.stop_reason != "max_tokens") {
        const auto* previous = lesson_steps_.empty() ? nullptr : &lesson_steps_[lesson_index_];
        pending_lesson_ = lesson::pointer_example_in_answer(spoken_reply,
            previous && previous->memory ? &*previous->memory : nullptr);
    }
    allow_model_example_ = false;
    if (result.status == ChatStatus::Ok || result.status == ChatStatus::Cancelled) {
        if (!pending_lesson_.empty()) drawing = lesson::illustrate_pointer(std::exchange(pending_lesson_,{}));
        if (drawing.empty() || result.status == ChatStatus::Cancelled) dismiss_lesson();
        if (result.status == ChatStatus::Ok && !drawing.empty()) {
            lesson_steps_ = std::move(drawing);
            lesson_index_ = 0;
            show_lesson_step();
            if (deps_.reveal_drawing) deps_.reveal_drawing();
        } else if (result.status == ChatStatus::Ok && !spoken_reply.empty()) {
            if (drawing_failed)
                send_to_view(ViewId::Main, protocol::host_error("drawing_failed",
                    "Buddy could not draw this explanation. Try asking for a simpler diagram."));
            const std::string overlay = caption::for_overlay(spoken_reply);
            if (!overlay.empty() && (settings_.captions_first || active_voice_request_) && deps_.show_caption)
                deps_.show_caption(overlay);
            if (!settings_.muted && deps_.speak) {
                const std::string spoken = caption::for_speech(spoken_reply);
                if (!spoken.empty()) deps_.speak(spoken);
            }
        }
        send_to_view(ViewId::Main, protocol::chat_done(request_id, result.stop_reason, result.input_tokens, result.output_tokens));
    } else {
        dismiss_lesson();
        log::warn(std::string("chat failed: ") + to_code(result.status) + ", HTTP " +
                  std::to_string(result.http_status));
        send_to_view(ViewId::Main, protocol::chat_error(request_id, to_code(result.status), result.message));
    }
}

}  // namespace buddy
