#include "app/app_controller.h"
#include "platform/kokoro_download.h"
#include "platform/paths.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <utility>

#include <windows.h>
#include <wil/resource.h>

#include "app/tutor_prompt.h"
#include "core/caption.h"
#include "core/log.h"
#include "core/placement.h"
#include "core/pointing_hint.h"
#include "core/pointing_select.h"
#include "core/text.h"
#include "core/url.h"
#include "providers/anthropic.h"
#include "providers/elevenlabs.h"
#include "providers/openai_compat.h"
#include "platform/capture_target.h"
#include "platform/screen_capture.h"
#include "platform/uia_grounder.h"
#include "platform/win_text.h"
#include <objbase.h>

namespace buddy {

namespace {
std::unique_ptr<IChatProvider> make_chat_provider(std::string_view provider_id, IHttpTransport& transport,
                                                  std::string base_url, std::string api_key) {
    if (provider_id == "anthropic") {
        return std::make_unique<AnthropicProvider>(
            transport, AnthropicConfig{std::move(base_url), std::move(api_key), "2023-06-01"});
    }
    return std::make_unique<OpenAiCompatProvider>(
        transport, OpenAiCompatConfig{std::move(base_url), std::move(api_key)});
}

bool has_window_class(HWND window, std::wstring_view wanted) {
    wchar_t name[64]{};
    const int count = GetClassNameW(window, name, static_cast<int>(std::size(name)));
    return count > 0 && std::wstring_view(name, count) == wanted;
}

bool desktop_or_taskbar(HWND window) {
    const HWND shell = GetShellWindow();
    if (!window || !shell) return false;
    if (window == shell) return true;
    DWORD shell_pid = 0, pid = 0;
    GetWindowThreadProcessId(shell, &shell_pid);
    GetWindowThreadProcessId(window, &pid);
    return shell_pid && shell_pid == pid && (has_window_class(window, L"WorkerW") ||
        has_window_class(window, L"Shell_TrayWnd") || has_window_class(window, L"Shell_SecondaryTrayWnd"));
}

struct TaskbarHit {
    HWND window = nullptr;
    RECT bounds{};
    POINT center{};
    RECT icon{};
    std::string label;
};

struct PointingCandidate {
    int id = 0;
    bool taskbar = false;
    HWND window = nullptr;
    RECT bounds{};
    POINT center{};
    RECT icon{};
    std::string label;
    std::string control;
    std::string location;
};

POINT center_of(const RECT& r) {
    return {r.left + (r.right - r.left) / 2, r.top + (r.bottom - r.top) / 2};
}

bool taskbar_point_visible(HWND window, const RECT& bounds, POINT point) {
    RECT current{};
    return IsWindowVisible(window) && GetWindowRect(window, &current) && EqualRect(&bounds, &current) &&
        PtInRect(&current, point) && GetAncestor(WindowFromPoint(point), GA_ROOT) == window;
}

bool actionable_control(std::string_view control) {
    return control == "Button" || control == "MenuItem" || control == "ListItem" ||
           control == "TabItem" || control == "TreeItem" || control == "Link" ||
           control == "Edit" || control == "CheckBox" || control == "RadioButton" ||
           control == "ComboBox" || control == "Slider";
}

// Native buttons can still expose a bounded label when their UIA proxy is unavailable.
BOOL CALLBACK collect_pointing_buttons(HWND child, LPARAM context) {
    auto& out = *reinterpret_cast<std::vector<grounding::GroundedElement>*>(context);
    if (out.size() >= 64) return FALSE;
    wchar_t cls[96]{};
    const int class_len = GetClassNameW(child, cls, static_cast<int>(std::size(cls)));
    const auto style = GetWindowLongPtrW(child, GWL_STYLE);
    if (!(style & WS_VISIBLE) || (style & WS_DISABLED) || class_len <= 0) return TRUE;
    const std::wstring_view type(cls, static_cast<std::size_t>(class_len));
    if (_wcsicmp(cls, L"Button") != 0 && !type.starts_with(L"WindowsForms10.BUTTON.")) return TRUE;
    RECT rect{};
    wchar_t name[128]{};
    DWORD_PTR copied = 0;
    if (!GetWindowRect(child, &rect) || rect.right <= rect.left || rect.bottom <= rect.top ||
        !SendMessageTimeoutW(child, WM_GETTEXT, std::size(name), reinterpret_cast<LPARAM>(name),
                             SMTO_ABORTIFHUNG | SMTO_BLOCK, 80, &copied) ||
        copied == 0 || copied >= std::size(name)) return TRUE;
    std::string label = win::narrow(std::wstring_view(name, copied));
    std::erase(label, '&');
    label = std::string(text::trim_ascii(label));
    if (label.empty()) return TRUE;
    out.push_back({static_cast<int>(out.size() + 1), std::move(label),
                   static_cast<int>(rect.left), static_cast<int>(rect.top),
                   static_cast<int>(rect.right - rect.left), static_cast<int>(rect.bottom - rect.top),
                   "win32", "Button"});
    return TRUE;
}

std::vector<PointingCandidate> collect_pointing_candidates(grounding::UiaGrounder& uia, HWND foreground,
                                                           const RECT& fg_bounds,
                                                           const std::vector<std::string>& exclusions,
                                                           std::stop_token stop) {
    constexpr std::size_t kActiveLimit = 48;
    constexpr std::size_t kTotalLimit = 64;
    std::vector<PointingCandidate> out;

    if (!desktop_or_taskbar(foreground) && !stop.stop_requested() && GetForegroundWindow() == foreground) {
        const auto dpi = GetDpiForWindow(foreground);
        const auto title_height = GetSystemMetricsForDpi(SM_CYCAPTION, dpi) +
                                  GetSystemMetricsForDpi(SM_CYFRAME, dpi);
        const auto valid_active = [&](const grounding::GroundedElement& el) {
            const POINT center{el.x + el.width / 2, el.y + el.height / 2};
            return actionable_control(el.control) && !el.label.empty() && el.label.size() <= 100 &&
                center.y >= fg_bounds.top + title_height && PtInRect(&fg_bounds, center) &&
                GetAncestor(WindowFromPoint(center), GA_ROOT) == foreground;
        };
        auto append_active = [&](const grounding::GroundedElement& el) {
            const RECT icon{el.x, el.y, el.x + el.width, el.y + el.height};
            const bool duplicate = std::any_of(out.begin(), out.end(), [&](const PointingCandidate& existing) {
                return !existing.taskbar && existing.label == el.label && existing.control == el.control &&
                    EqualRect(&existing.icon, &icon);
            });
            if (!duplicate) {
                out.push_back({0, false, foreground, fg_bounds, center_of(icon), icon,
                               el.label, el.control, "active_window"});
            }
        };

        for (const auto& el : uia.ground(foreground, nullptr, 0, 0, 0).elements) {
            if (out.size() >= kActiveLimit) break;
            if (valid_active(el)) append_active(el);
        }
        if (out.size() < kActiveLimit && !stop.stop_requested() && GetForegroundWindow() == foreground) {
            std::vector<grounding::GroundedElement> native_buttons;
            EnumChildWindows(foreground, collect_pointing_buttons, reinterpret_cast<LPARAM>(&native_buttons));
            for (const auto& button : native_buttons) {
                if (out.size() >= kActiveLimit) break;
                if (valid_active(button)) append_active(button);
            }
        }
    }

    DWORD shell_pid = 0;
    if (GetWindowThreadProcessId(GetShellWindow(), &shell_pid) && shell_pid) {
        std::vector<HWND> bars;
        for (const auto cls : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) {
            HWND after = nullptr;
            while ((after = FindWindowExW(nullptr, after, cls, nullptr)) && bars.size() < 16) {
                DWORD pid = 0;
                if (GetWindowThreadProcessId(after, &pid) && pid == shell_pid && IsWindowVisible(after))
                    bars.push_back(after);
            }
        }

        const HMONITOR preferred = MonitorFromWindow(foreground, MONITOR_DEFAULTTONULL);
        struct BarEntry {
            PointingCandidate candidate;
            std::string dedup_key;
            int priority = 3;
        };
        std::vector<BarEntry> bar_entries;

        for (const HWND bar : bars) {
            if (stop.stop_requested() || GetForegroundWindow() != foreground) return {};
            RECT bar_bounds{};
            const auto identity = capture::identify_window(bar);
            if (!identity.ok() || capture::is_excluded(*identity.identity, exclusions) ||
                !GetWindowRect(bar, &bar_bounds)) {
                continue;
            }
            for (const auto& item : uia.taskbar_controls(bar)) {
                std::string label;
                int priority = 3;
                if (item.source == "taskbar_start") {
                    label = "Start";
                    priority = 0;
                } else if (item.source == "taskbar_search") {
                    label = "Search";
                    priority = 1;
                } else if (item.source == "taskbar_clock") {
                    label = "Clock";
                    priority = 2;
                } else if (item.source == "taskbar_app") {
                    label = pointing::taskbar_app_name(item.label);
                    priority = 3;
                }
                if (label.empty() || label.size() > 100) continue;
                if (capture::is_excluded({"explorer.exe", label}, exclusions)) continue;

                const RECT icon{item.x, item.y, item.x + item.width, item.y + item.height};
                const POINT center = center_of(icon);
                if (!taskbar_point_visible(bar, bar_bounds, center)) continue;

                const std::string key = item.source + ":" + text::to_lower_ascii(label);
                PointingCandidate cand{0, true, bar, bar_bounds, center, icon, label, item.control, "taskbar"};
                const auto existing = std::find_if(bar_entries.begin(), bar_entries.end(),
                                                   [&](const BarEntry& e) { return e.dedup_key == key; });
                if (existing == bar_entries.end()) {
                    bar_entries.push_back({std::move(cand), key, priority});
                } else if (existing->candidate.window != bar && preferred) {
                    const bool existing_pref = MonitorFromPoint(existing->candidate.center, MONITOR_DEFAULTTONULL) == preferred;
                    const bool new_pref = MonitorFromPoint(center, MONITOR_DEFAULTTONULL) == preferred;
                    if (!existing_pref && new_pref) existing->candidate = std::move(cand);
                }
            }
        }

        std::stable_sort(bar_entries.begin(), bar_entries.end(),
                         [](const BarEntry& a, const BarEntry& b) { return a.priority < b.priority; });
        for (auto& entry : bar_entries) {
            if (out.size() >= kTotalLimit) break;
            out.push_back(std::move(entry.candidate));
        }
    }

    for (std::size_t i = 0; i < out.size(); ++i) out[i].id = static_cast<int>(i + 1);
    return out;
}
// A native fallback handles buttons whose accessibility proxy does not expose a name.
struct ActiveMatch {
    std::optional<TaskbarHit> hit;
    bool ambiguous = false;
};

ActiveMatch find_active_control(grounding::UiaGrounder& uia, HWND window, std::string_view goal) {
    RECT bounds{};
    if (!GetWindowRect(window, &bounds)) return {};
    const auto qualified = [&](const grounding::GroundedElement& e) {
        const auto center = POINT{e.x + e.width/2, e.y + e.height/2};
        return PtInRect(&bounds, center) && GetAncestor(WindowFromPoint(center), GA_ROOT) == window &&
            (e.control == "Button" || e.control == "MenuItem" || e.control == "ListItem" ||
             e.control == "TabItem" || e.control == "TreeItem" || e.control == "Link" || e.control == "Edit" ||
             e.control == "CheckBox" || e.control == "RadioButton" || e.control == "ComboBox" || e.control == "Slider");
    };
    auto matches = uia.named_controls(window, goal);
    std::erase_if(matches, [&](const auto& e) { return !qualified(e); });
    if (matches.empty()) {
        std::vector<grounding::GroundedElement> buttons;
        EnumChildWindows(window, collect_pointing_buttons, reinterpret_cast<LPARAM>(&buttons));
        const auto wanted = text::to_lower_ascii(std::string(goal));
        for (auto& e : buttons) {
            auto label = e.label;
            std::erase(label, '&'); // Win32 keyboard accelerator
            if (text::to_lower_ascii(std::string(text::trim_ascii(label))) == wanted && qualified(e)) {
                e.label = std::move(label);
                matches.push_back(std::move(e));
            }
        }
    }
    if (matches.size() != 1) return {{}, matches.size() > 1};
    const auto& e = matches.front();
    const RECT icon{e.x,e.y,e.x+e.width,e.y+e.height};
    return {TaskbarHit{window,bounds,center_of(icon),icon,e.label}, false};
}

}  // namespace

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

void AppController::send_state() {
    published_busy_ = busy_;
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
                                {"model", settings_.voice_model}, {"mode", settings_.voice_mode}}},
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
    cancel_voice();
}

void AppController::cancel_voice() {
    waiting_questions_.clear();
    if (busy_ && active_voice_request_) worker_.request_stop();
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
    const HWND anchor = GetForegroundWindow();
    // A WebView-supplied HWND is never authority to inspect another window.
    if (m.target_hwnd && reinterpret_cast<HWND>(m.target_hwnd) != anchor) {
        send(protocol::guidance_error("wrong_window", "Keep the target window in front."));
        return;
    }
    start_named_guidance(m.goal, anchor);
}

void AppController::on_message(const protocol::GuidanceNext&) {
    advance_named_guidance(GetForegroundWindow());
}

void AppController::on_message(const protocol::GuidanceStop&) {
    stop_named_guidance("stopped");
}

void AppController::start_named_guidance(std::string_view labels, HWND anchor) {
    if (busy_) {
        report_voice_point_failure("Buddy is busy", "Wait for the current request before starting a guide.");
        return;
    }
    NamedGuide guide;
    guide.anchor = anchor;
    if (!anchor || capture::is_buddy_window(anchor) || anchor != GetForegroundWindow() ||
        !GetWindowThreadProcessId(anchor, &guide.process) || !guide.process) {
        report_voice_point_failure("Keep the target app open", "Start guidance with the app you want to use in front.");
        return;
    }
    while (!labels.empty() && guide.labels.size() < 8) {
        const auto separator = text::to_lower_ascii(labels).find(" then ");
        auto label = text::trim_ascii(labels.substr(0, separator));
        while (!label.empty() && (label.ends_with(",") || label.ends_with(".") || label.ends_with("?"))) label.remove_suffix(1);
        label = text::trim_ascii(label);
        if (label.empty() || label.size() > 80) break;
        guide.labels.emplace_back(label);
        if (separator == std::string_view::npos) { labels = {}; break; }
        labels.remove_prefix(separator + 6);
        if (labels.empty()) { guide.labels.clear(); break; }
    }
    if (guide.labels.empty() || !labels.empty()) {
        report_voice_point_failure("Name the steps", "Name up to eight visible controls, separated by 'then'.");
        return;
    }
    named_guide_ = std::move(guide);
    run_named_guidance_step();
}

void AppController::run_named_guidance_step() {
    if (!named_guide_ || busy_) return;
    auto& guide = *named_guide_;
    guide.shown = false;
    begin_named_guide_step("guide_" + std::to_string(next_voice_request_++),
                           guide.labels[guide.index], guide.anchor);
}

void AppController::advance_named_guidance(HWND anchor) {
    if (!named_guide_ || busy_) return;
    auto& guide = *named_guide_;
    DWORD owner = 0;
    if (!anchor || anchor != guide.anchor || GetForegroundWindow() != anchor ||
        !GetWindowThreadProcessId(anchor, &owner) || owner != guide.process) {
        stop_named_guidance("window_changed");
        report_voice_point_failure("Window changed", "Start again with the target window in front.");
        return;
    }
    if (guide.shown && ++guide.index == guide.labels.size()) {
        stop_named_guidance("steps_finished");
        if (deps_.show_caption) deps_.show_caption("Guide finished");
        if (!settings_.muted && deps_.speak) deps_.speak("That was the last step.");
        return;
    }
    run_named_guidance_step();
}

void AppController::stop_named_guidance(std::string_view reason) {
    if (!named_guide_) return;
    named_guide_.reset();
    if (busy_ && active_request_.starts_with("guide_")) worker_.request_stop();
    if (deps_.stop_pointing) deps_.stop_pointing();
    send(protocol::guidance_done(reason));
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

void AppController::report_voice_point_failure(std::string_view cue, std::string_view detail) const {
    if (deps_.show_caption) deps_.show_caption(std::string(cue));
    send(protocol::voice_state("error", std::string(detail)));
}

void AppController::invalidate_pointing() {
    ++pointing_generation_;
    if (busy_ && active_pointing_) worker_.request_stop();
}

void AppController::begin_named_guide_step(const std::string& request_id, std::string label, HWND anchor) {
    if (busy_) {
        report_voice_point_failure("Buddy is busy", "Wait for the current request to finish and try again.");
        return;
    }
    if (label.empty() || label.size() > 100) {
        report_voice_point_failure("Name the steps", "Name up to eight visible controls, separated by 'then'.");
        return;
    }
    const HWND current = GetForegroundWindow();
    const auto target = capture::resolve_target(anchor, false);
    if (!target.ok() || !target.window || current != anchor) {
        report_voice_point_failure("Keep the target app open", "Keep the target app or desktop in front and try again.");
        return;
    }
    if (!deps_.run_on_ui || !deps_.point_companion) {
        report_voice_point_failure("Pointing unavailable", "The pointing overlay is unavailable.");
        return;
    }
    const HWND foreground = target.window;
    const auto identity = capture::identify_window(foreground);
    if (!identity.ok() || capture::is_excluded(*identity.identity, settings_.capture_exclusions)) {
        report_voice_point_failure("Pointing unavailable", "That window is unavailable or excluded.");
        return;
    }
    if (deps_.stop_pointing) deps_.stop_pointing();
    if (worker_.joinable()) worker_.join();
    if (deps_.show_caption) deps_.show_caption("Looking");
    start_request(request_id, true, true);
    const auto generation = pointing_generation_;
    worker_ = std::jthread([this, alive = alive_, post = deps_.run_on_ui, request_id, foreground, generation,
        label = std::move(label)](std::stop_token stop) {
        std::optional<TaskbarHit> hit;
        bool ambiguous = false;
        if (!stop.stop_requested() && GetForegroundWindow() == foreground &&
            SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
            {
                grounding::UiaGrounder uia;
                auto active = find_active_control(uia, foreground, label);
                hit = std::move(active.hit);
                ambiguous = active.ambiguous;
                if (hit && !stop.stop_requested() && GetForegroundWindow() == foreground) {
                    const auto fresh = find_active_control(uia, foreground, label).hit;
                    if (!fresh || fresh->window != hit->window || !EqualRect(&fresh->icon, &hit->icon)) hit.reset();
                }
            }
            CoUninitialize();
        }
        post([this, alive, stop, request_id, foreground, generation, ambiguous, hit = std::move(hit)] {
            if (!alive->load() || active_request_ != request_id) return;
            busy_ = false;
            active_pointing_ = false;
            active_request_.clear();
            auto resume = wil::scope_exit([this] { resume_after_request(); });
            if (stop.stop_requested() || generation != pointing_generation_) {
                if (deps_.show_caption) deps_.show_caption({});
                return;
            }
            const auto anchor_id = capture::identify_window(foreground);
            const auto target_id = hit ? capture::identify_window(hit->window) : capture::WindowIdentityResult{};
            const bool focused = GetForegroundWindow() == foreground;
            bool pointed = false;
            if (focused && hit && anchor_id.ok() && target_id.ok() &&
                !capture::is_excluded(*anchor_id.identity, settings_.capture_exclusions) &&
                !capture::is_excluded(*target_id.identity, settings_.capture_exclusions) &&
                taskbar_point_visible(hit->window, hit->bounds, hit->center) && deps_.point_companion) {
                const auto short_label = text::truncate_utf8(hit->label, 44);
                pointed = deps_.point_companion(hit->window, hit->bounds, hit->center, short_label);
            }
            const std::string outcome = pointed ? "Pointing at " + text::truncate_utf8(hit->label, 44) + "." :
                !focused ? "The active window changed." : ambiguous ? "More than one control matches." : "I can't find it on screen.";
            if (named_guide_ && pointed) {
                auto& guide = *named_guide_;
                guide.shown = true;
                const auto instruction = "Select " + hit->label + ", then say next step.";
                send(protocol::guidance_step(static_cast<int>(guide.index + 1), 1, instruction,
                    "circle", "", "", hit->icon.left, hit->icon.top,
                    hit->icon.right - hit->icon.left, hit->icon.bottom - hit->icon.top));
                if (waiting_questions_.empty() && !settings_.muted && deps_.speak) deps_.speak(instruction);
            }
            if (pointed) {
                log::info("pointing: verified active control label");
            } else {
                log::info(!focused ? "pointing: foreground changed" : ambiguous ? "pointing: ambiguous target" : "pointing: no verified target");
                report_voice_point_failure(!focused ? "Window changed" : ambiguous ? "Several matches" : "Can't find it", outcome);
                if (waiting_questions_.empty() && !settings_.muted && deps_.speak) deps_.speak(outcome);
            }
        });
    });
}

void AppController::start_request(const std::string& request_id, bool spoken, bool pointing) {
    // Keep the axis locked across the handoff from intent to chat or pointing.
    if (lesson_playing_) pause_lesson();
    else if (deps_.stop_speech) deps_.stop_speech();
    busy_ = true;
    active_request_ = request_id;
    active_voice_request_ = spoken;
    active_pointing_ = pointing;
    if (prepared_lesson_) send(lesson_state());
}

void AppController::resume_after_request() {
    // A pending model decision may already have started its next stage.
    if (busy_) return;
    while (!waiting_questions_.empty()) {
        auto question = std::move(waiting_questions_.front());
        waiting_questions_.pop_front();
        submit_voice_text(question.text, question.window);
        if (busy_) return;
    }
    if (prepared_lesson_) send(lesson_state());
    // A settings refresh during a voice-only request may have published busy
    // without any matching chat.done event to reset the composer.
    if (published_busy_) send_state();
}

void AppController::submit_voice_text(std::string_view spoken, HWND voice_window) {
    const std::string text = text::truncate_utf8(text::trim_ascii(spoken), protocol::kMaxChatTextBytes);
    if (text.empty()) return;
    auto guide_command = text::to_lower_ascii(text);
    while (!guide_command.empty() && (guide_command.ends_with(".") || guide_command.ends_with("?") ||
                                      guide_command.ends_with("!"))) guide_command.pop_back();
    constexpr std::string_view guide_prefix = "guide me through ";
    if (guide_command.starts_with(guide_prefix)) {
        start_named_guidance(std::string_view(text).substr(guide_prefix.size(),guide_command.size()-guide_prefix.size()), voice_window);
        return;
    }
    if (named_guide_ && (guide_command == "next step" || guide_command == "next")) {
        advance_named_guidance(voice_window);
        return;
    }
    if (named_guide_ && (guide_command == "stop guide" || guide_command == "stop guidance")) {
        stop_named_guidance("stopped");
        if (deps_.show_caption) deps_.show_caption("Guide stopped");
        return;
    }
    if (busy_) {
        waiting_questions_.push_back({text, voice_window});
        if (deps_.show_caption) deps_.show_caption("Question queued");
        return;
    }
    const std::string request_id = "voice_" + std::to_string(next_voice_request_++);
    if (const auto route = pointing::classify_utterance(text); route.is_pointing) {
        if (!route.has_target) {
            report_voice_point_failure("Say what to point at", "Name a visible control, for example 'Where is Obsidian?'.");
            return;
        }
        log::info("voice dispatch: AI-directed pointing");
        if (const auto refusal = begin_pointing(request_id, route.text, route.text, ViewId::Main, voice_window)) {
            const std::string cue = refusal->code == "point_window" ? "Keep the target app open"
                : refusal->code == "busy" ? "Buddy is busy"
                : refusal->code == "not_configured" ? "Choose a model first"
                : "Pointing unavailable";
            report_voice_point_failure(cue, refusal->message);
        }
        return;
    }
    if (pointing::needs_intent_decision(text)) {
        if (const auto refusal = begin_intent_routing(request_id, text, text, ViewId::Main, voice_window)) {
            report_voice_point_failure("Couldn't route request", refusal->message);
        }
        return;
    }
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
    invalidate_pointing();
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
        if (!waiting_questions_.empty()) {
            waiting_questions_.clear();
            send(protocol::voice_state("error", "Provider changed. Please repeat any queued questions."));
        }
        clear_capture(ViewId::Main);
        clear_capture(ViewId::Panel);
        invalidate_pointing();
    }
    provider->base_url = parsed.url->to_string();
    provider->model = m.model;
    settings_.provider = provider->id;
    save_settings();
    send_state();
}

void AppController::set_managed_whisper(bool enabled) {
    settings_.voice_mode = enabled ? "managed" : "off";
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
    settings_.voice_mode = "external";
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
        {"count", lesson_steps_.size()}, {"playing", lesson_playing_}, {"prepared", prepared_lesson_},
        {"caption", active ? lesson_steps_[lesson_index_].caption : ""}, {"focus", focus},
        {"rotatable", active && lesson_steps_[lesson_index_].rotatable},
        {"axis_selectable", active && prepared_lesson_ && lesson_steps_[lesson_index_].rotatable},
        {"selected_axis", selected_lesson_axis_},
        {"axis_locked", busy_ && active && prepared_lesson_ && lesson_steps_[lesson_index_].rotatable}});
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
    selected_lesson_axis_.clear();
    if (lesson_steps_.empty()) return;
    pause_lesson();
    lesson_steps_.clear();
    prepared_lesson_ = false;
    if (deps_.draw_lesson) deps_.draw_lesson({}, {});
    if (deps_.show_caption) deps_.show_caption({});
    send(lesson_state());
}

void AppController::show_lesson_step() {
    pause_lesson();
    const auto& step = lesson_steps_[lesson_index_];
    lesson_playing_ = waiting_questions_.empty() && !settings_.muted && static_cast<bool>(deps_.narrate_lesson);
    send(lesson_state());
    if (deps_.draw_lesson) deps_.draw_lesson(step.drawing, step.frames);
    if (deps_.show_caption) deps_.show_caption("Step " + std::to_string(lesson_index_ + 1) +
                                               " of " + std::to_string(lesson_steps_.size()));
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

void AppController::on_message(const protocol::LessonAxisSelect& m) {
    if (current_source_ != ViewId::Panel) {
        send_to_view(current_source_, protocol::host_error("lesson_axis_source", "Choose an axis from the drawing canvas."));
        return;
    }
    if (busy_) {
        // Reconcile a selection sent just before the panel received the lock.
        send_to_view(ViewId::Panel, lesson_state());
        return;
    }
    if (!m.axis.empty() &&
        (lesson_steps_.empty() || !prepared_lesson_ || !lesson_steps_[lesson_index_].rotatable)) {
        send_to_view(current_source_, protocol::host_error("lesson_axis_unavailable", "Open the 3D cube example to select an axis."));
        return;
    }
    if (selected_lesson_axis_ == m.axis) return;
    selected_lesson_axis_ = m.axis;
    send(lesson_state());
}

void AppController::on_message(const protocol::LessonControl& m) {
    if (m.action == "dismiss") { dismiss_lesson(); return; }
    if (m.action == "example_vector_projection" || m.action == "example_local_world_cube") {
        if (busy_) {
            send_to_view(current_source_, protocol::host_error("lesson_example_busy", "Wait for the current reply, then choose an example."));
            return;
        }
        auto example = lesson::prepared_example(m.action == "example_vector_projection"
            ? lesson::PreparedExample::VectorProjection : lesson::PreparedExample::LocalWorldCube);
        if (example.empty()) {
            send_to_view(current_source_, protocol::host_error("lesson_example_invalid", "The prepared drawing failed validation."));
            return;
        }
        pending_lesson_.clear();
        allow_model_example_ = false;
        selected_lesson_axis_.clear();
        lesson_steps_ = std::move(example);
        prepared_lesson_ = true;
        lesson_index_ = 0;
        show_lesson_step();
        return;
    }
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
    if (deps_.stop_pointing) deps_.stop_pointing();
}

void AppController::on_message(const protocol::ChatSend& m) {
    if (m.capture_id.empty()) {
        if (const auto route = pointing::classify_utterance(m.text); route.is_pointing) {
            if (!route.has_target) {
                send_to_view(ViewId::Main, protocol::chat_error(
                    m.request_id, "point_goal", "Describe what to find, for example 'Where is Obsidian?'."));
                return;
            }
            if (const auto refusal = begin_pointing(m.request_id, route.text, m.text, current_source_))
                send_to_view(ViewId::Main, protocol::chat_error(m.request_id, refusal->code, refusal->message));
            return;
        }
    }
    if (m.text == "/point" || m.text.starts_with("/point ")) {
        const auto goal = text::trim_ascii(std::string_view(m.text).substr(6));
        if (goal == "stop") {
            if (deps_.stop_pointing) deps_.stop_pointing();
            if (busy_) {
                send_to_view(ViewId::Main, protocol::chat_error(m.request_id, "busy", "Use Stop to cancel the active request."));
                return;
            }
            send_to_view(ViewId::Main, protocol::chat_started(m.request_id, "local", "", m.text));
            send_to_view(ViewId::Main, protocol::chat_delta(m.request_id, "Pointing stopped."));
            send_to_view(ViewId::Main, protocol::chat_done(m.request_id, "stop", {}, {}));
            return;
        }
        if (const auto refusal = begin_pointing(m.request_id, std::string(goal), m.text, current_source_))
            send_to_view(ViewId::Main, protocol::chat_error(m.request_id, refusal->code, refusal->message));
        return;
    }
    if (m.capture_id.empty() && pointing::needs_intent_decision(m.text)) {
        if (const auto refusal = begin_intent_routing(m.request_id, m.text, m.text, current_source_))
            send_to_view(ViewId::Main, protocol::chat_error(m.request_id, refusal->code, refusal->message));
        return;
    }
    if (deps_.stop_pointing) deps_.stop_pointing();
    if (const auto refusal = begin_chat(m.request_id, m.text, current_source_, false, m.capture_id)) {
        send_to_view(ViewId::Main, protocol::chat_error(m.request_id, refusal->code, refusal->message));
    }
}

std::optional<AppController::ChatRefusal> AppController::begin_pointing(
    const std::string& request_id, std::string utterance, std::string display_prompt,
    ViewId source, std::optional<HWND> voice_window, bool already_started) {
    const bool spoken = voice_window.has_value();
    if (busy_) return ChatRefusal{"busy", "A reply is already in progress."};
    if (utterance.empty() || utterance.size() > 300)
        return ChatRefusal{"point_goal", spoken ? "Say a short command such as 'Where is Obsidian?'." :
            "Use /point followed by a short description, for example /point Display settings."};
    const HWND current = GetForegroundWindow();
    if (spoken && (!*voice_window || *voice_window != current))
        return ChatRefusal{"point_window", "Keep the target app or desktop in front and try again."};

    const auto provider = settings_.active();
    if (provider.model.empty())
        return ChatRefusal{"not_configured", "No model is selected for " + provider.label + ". Choose one in Settings."};
    const url::BaseUrlResult endpoint = url::parse_base_url(provider.base_url);
    if (!endpoint.ok()) return ChatRefusal{"not_configured", endpoint.error};
    std::string api_key;
    if (deps_.credentials)
        if (auto stored = deps_.credentials->get(key_name(provider.id, *endpoint.url))) api_key = std::move(*stored);
    if (api_key.empty() && !url::is_loopback_host(endpoint.url->host))
        return ChatRefusal{"not_configured", "Add an API key for " + provider.label + " in Settings."};

    if (!deps_.transport || !deps_.run_on_ui || (!deps_.point_companion && !deps_.point_taskbar) ||
        (!spoken && !deps_.capture_foreground_window))
        return ChatRefusal{"point_unavailable", "The pointing overlay is unavailable."};

    const auto target = capture::resolve_target(spoken ? *voice_window : deps_.capture_foreground_window(source), false);
    if (!target.ok() || !target.window || capture::is_buddy_window(target.window) ||
        (!spoken && current != target.window && !capture::is_buddy_window(current)))
        return ChatRefusal{"point_window", spoken ? "Keep the target app or desktop in front and try again." :
            "Open the target window first, then reopen Buddy and run /point."};
    const HWND window = target.window;
    const auto identity = capture::identify_window(window);
    RECT bounds{};
    DWORD pid = 0;
    if (!identity.ok() || !GetWindowThreadProcessId(window, &pid) || !GetWindowRect(window, &bounds) ||
        capture::is_excluded(*identity.identity, settings_.capture_exclusions))
        return ChatRefusal{"point_window", "That window is unavailable or excluded from observation."};

    if (deps_.stop_pointing) deps_.stop_pointing();
    if (worker_.joinable()) worker_.join();
    auto exclusions = settings_.capture_exclusions;
    start_request(request_id, spoken, true);
    active_model_ = provider.model;
    reply_so_far_.clear();
    const auto generation = pointing_generation_;
    if (!spoken && !already_started) {
        send_to_view(ViewId::Main, protocol::chat_started(request_id, provider.id, provider.model, display_prompt));
        if (current != window && deps_.leave_for_pointing) deps_.leave_for_pointing(source, window);
    } else if (!spoken && current != window && deps_.leave_for_pointing) {
        deps_.leave_for_pointing(source, window);
    }
    if (deps_.show_caption) deps_.show_caption("Looking");

    worker_ = std::jthread([this, alive = alive_, transport = deps_.transport, post = deps_.run_on_ui,
                            window, pid, bounds, request_id, provider, spoken, generation,
                            utterance = std::move(utterance), base_url = endpoint.url->to_string(),
                            api_key = std::move(api_key), exclusions = std::move(exclusions)](std::stop_token stop) {
        std::optional<PointingCandidate> chosen;
        std::string caption_cue = "Couldn't point";
        std::string message = "Buddy couldn't find a verified control to point at.";
        std::string decision_cue;
        bool clarify = false;
        std::optional<std::int64_t> in_tokens, out_tokens;

        auto window_is_current = [&] {
            DWORD current_pid = 0;
            RECT current_rect{};
            return GetForegroundWindow() == window && GetWindowThreadProcessId(window, &current_pid) &&
                current_pid == pid && GetWindowRect(window, &current_rect) && EqualRect(&current_rect, &bounds);
        };
        auto same_window = [&] {
            if (!window_is_current()) return false;
            const auto current_id = capture::identify_window(window);
            return current_id.ok() && !capture::is_excluded(*current_id.identity, exclusions);
        };
        // Hiding Buddy lets Windows return focus; don't activate or click the other app.
        for (int retry = 0; !spoken && retry < 120 && !stop.stop_requested() &&
             !window_is_current(); ++retry) Sleep(25);
        if (!stop.stop_requested() && window_is_current() && same_window()) {
            const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            if (SUCCEEDED(com)) {
                struct ComScope { ~ComScope() { CoUninitialize(); } } com_scope;
                grounding::UiaGrounder grounder;
                auto selectable = collect_pointing_candidates(grounder, window, bounds, exclusions, stop);
                if (!selectable.empty() && !stop.stop_requested() && same_window()) {
                    std::vector<pointing::CandidateItem> items;
                    items.reserve(selectable.size());
                    for (const auto& c : selectable)
                        items.push_back({c.id, c.label, c.control, c.location});
                    const auto prompt_texts = pointing::build_prompt(utterance, items);

                    ChatOptions options;
                    options.model = provider.model;
                    options.max_output_tokens = provider.max_output_tokens > 0
                        ? std::min(provider.max_output_tokens, 256) : 256;
                    if (provider.id == "local" && url::is_loopback_host(url::parse_base_url(base_url).url->host)) {
                        options.response_schema = pointing::selection_schema();
                    }
                    std::vector<ChatMessage> prompt{
                        {Role::System, prompt_texts.system_prompt},
                        {Role::User, prompt_texts.user_json},
                    };
                    auto client = make_chat_provider(provider.id, *transport, base_url, api_key);
                    auto run_call = [&](const ChatOptions& call_options, std::string& response) {
                        response.clear();
                        return client->chat(prompt, {}, {}, call_options, ChatSink{[&](std::string_view chunk) {
                            if (response.size() <= 1024) response.append(chunk.substr(0, 1025 - response.size()));
                        }}, stop);
                    };

                    std::string response;
                    ChatResult result = run_call(options, response);
                    const auto format_error = text::to_lower_ascii(result.message);
                    const bool rejected_format = options.response_schema &&
                        (result.http_status == 400 || result.http_status == 422 || result.status == ChatStatus::ServerError) &&
                        (format_error.find("json schema") != format_error.npos ||
                         format_error.find("json_schema") != format_error.npos ||
                         format_error.find("response_format") != format_error.npos ||
                         format_error.find("reasoning_budget_tokens") != format_error.npos);
                    if (rejected_format && !stop.stop_requested() && same_window()) {
                        options.response_schema.reset();
                        result = run_call(options, response);
                    }
                    in_tokens = result.input_tokens;
                    out_tokens = result.output_tokens;

                    if (result.status == ChatStatus::Ok && result.stop_reason != "length" &&
                        result.stop_reason != "max_tokens" && !stop.stop_requested() && same_window() &&
                        response.size() <= 1024) {
                        const auto decision = pointing::parse_decision(response, static_cast<int>(selectable.size()));
                        if (decision.kind == pointing::DecisionKind::Point) {
                            const auto it = std::find_if(selectable.begin(), selectable.end(),
                                [&](const PointingCandidate& c) { return c.id == decision.element_id; });
                            if (it != selectable.end()) {
                                const auto fresh = collect_pointing_candidates(grounder, window, bounds, exclusions, stop);
                                const auto count = std::count_if(fresh.begin(), fresh.end(), [&](const PointingCandidate& c) {
                                    return c.taskbar == it->taskbar && c.window == it->window &&
                                        c.label == it->label && c.control == it->control &&
                                        EqualRect(&c.icon, &it->icon);
                                });
                                const bool visible_now = it->taskbar
                                    ? taskbar_point_visible(it->window, it->bounds, it->center)
                                    : (GetAncestor(WindowFromPoint(it->center), GA_ROOT) == it->window);
                                if (count == 1 && visible_now && same_window()) {
                                    chosen = *it;
                                    decision_cue = decision.text;
                                } else {
                                    caption_cue = "Try again";
                                    message = "The control changed while Buddy was looking. Try again.";
                                }
                            }
                        } else if (decision.kind == pointing::DecisionKind::Clarify) {
                            clarify = true;
                            caption_cue = "Clarify";
                            message = decision.text;
                        } else if (decision.kind == pointing::DecisionKind::None) {
                            caption_cue = "Can't find it";
                            message = decision.text;
                        } else {
                            caption_cue = "Couldn't point";
                            message = "The model didn't return a usable target.";
                        }
                    } else if (!stop.stop_requested() && same_window()) {
                        caption_cue = "Couldn't point";
                        message = result.status != ChatStatus::Ok && !result.message.empty()
                            ? result.message
                            : "The model didn't return a usable target.";
                    }
                } else if (selectable.empty()) {
                    caption_cue = "Can't find it";
                    message = "Buddy couldn't read any supported controls on screen.";
                }
            }
        } else if (!stop.stop_requested() && !window_is_current()) {
            RECT current_rect{};
            const bool active = GetForegroundWindow() == window;
            const bool unchanged = GetWindowRect(window, &current_rect) && EqualRect(&current_rect, &bounds);
            log::info(std::string("pointing target lost before selection: foreground=") +
                      (active ? "yes" : "no") + ", bounds unchanged=" + (unchanged ? "yes" : "no"));
            caption_cue = "Window changed";
            message = spoken ? "The active window changed." :
                "The target window isn't active or moved. Reopen Buddy from that window and try again.";
        } else if (!stop.stop_requested()) {
            caption_cue = "Pointing unavailable";
            message = "That window is unavailable or excluded from observation.";
        }
        if (spoken && !same_window()) {
            chosen.reset();
            caption_cue = "Window changed";
            message = "The active window changed.";
        }
        post([this, alive, stop, request_id, window, pid, provider_id = provider.id, provider_model = provider.model,
              base_url, exclusions, spoken, generation, clarify, in_tokens, out_tokens,
              chosen = std::move(chosen), caption_cue = std::move(caption_cue),
              message = std::move(message), decision_cue = std::move(decision_cue)]() mutable {
            if (!alive->load() || active_request_ != request_id) return;
            busy_ = false;
            active_pointing_ = false;
            active_request_.clear();
            auto resume = wil::scope_exit([this] { resume_after_request(); });
            if (stop.stop_requested() || generation != pointing_generation_) {
                if (deps_.show_caption) deps_.show_caption({});
                if (!spoken) send_to_view(ViewId::Main, protocol::chat_done(request_id, "cancelled", {}, {}));
                return;
            }
            bool pointed = false;
            if (chosen) {
                DWORD current_pid = 0;
                const auto anchor_id = capture::identify_window(window);
                const auto target_id = capture::identify_window(chosen->window);
                const auto active = settings_.active();
                const auto configured = url::parse_base_url(active.base_url);
                const auto label = text::truncate_utf8(chosen->label, 44);
                const bool same_policy = exclusions == settings_.capture_exclusions;
                const bool same_provider = active.id == provider_id && active.model == provider_model &&
                    configured.ok() && configured.url->to_string() == base_url;
                const bool target_visible = chosen->taskbar
                    ? taskbar_point_visible(chosen->window, chosen->bounds, chosen->center)
                    : (GetAncestor(WindowFromPoint(chosen->center), GA_ROOT) == chosen->window);
                const bool still_allowed = GetWindowThreadProcessId(window, &current_pid) && current_pid == pid &&
                    anchor_id.ok() && !capture::is_excluded(*anchor_id.identity, settings_.capture_exclusions) &&
                    target_id.ok() && !capture::is_excluded(*target_id.identity, settings_.capture_exclusions) &&
                    (!chosen->taskbar || !capture::is_excluded({"explorer.exe", chosen->label}, settings_.capture_exclusions)) &&
                    same_policy && same_provider && target_visible;
                if (still_allowed && GetForegroundWindow() == window) {
                    if (chosen->taskbar && deps_.point_taskbar) {
                        pointed = deps_.point_taskbar(window, chosen->window, chosen->bounds, chosen->center, label);
                    } else if (!chosen->taskbar && deps_.point_companion) {
                        pointed = deps_.point_companion(chosen->window, chosen->bounds, chosen->center, label);
                    }
                }
                if (pointed) {
                    message = decision_cue.empty() ? ("Pointing at " + label + ".") : decision_cue;
                    log::info(chosen->taskbar ? "pointing: verified Windows taskbar target" : "pointing: verified active control");
                } else {
                    if (!still_allowed) log::info("pointing declined: the window, policy, or provider changed");
                    caption_cue = "Try again";
                    message = "The target is no longer visible or allowed. Try again.";
                }
            }
            if (spoken) {
                if (pointed) {
                    if (waiting_questions_.empty() && !decision_cue.empty() && !settings_.muted && deps_.speak) deps_.speak(decision_cue);
                } else {
                    report_voice_point_failure(caption_cue, message);
                    if (waiting_questions_.empty() && !settings_.muted && deps_.speak && !message.empty()) deps_.speak(message);
                }
                return;
            }
            if (!pointed) {
                if (clarify && deps_.show_caption) deps_.show_caption(message);
                else if (deps_.show_caption) deps_.show_caption(caption_cue);
            }
            send_to_view(ViewId::Main, protocol::chat_delta(request_id, message));
            send_to_view(ViewId::Main, protocol::chat_done(request_id, "stop", in_tokens, out_tokens));
        });
    });
    return std::nullopt;
}

std::optional<AppController::ChatRefusal> AppController::begin_intent_routing(
    const std::string& request_id, std::string utterance, std::string display_prompt,
    ViewId source, std::optional<HWND> voice_window) {
    const bool spoken = voice_window.has_value();
    if (busy_) return ChatRefusal{"busy", "A reply is already in progress."};

    const auto provider = settings_.active();
    if (provider.model.empty())
        return ChatRefusal{"not_configured", "No model is selected for " + provider.label + ". Choose one in Settings."};
    const auto endpoint = url::parse_base_url(provider.base_url);
    if (!endpoint.ok()) return ChatRefusal{"not_configured", endpoint.error};
    std::string api_key;
    if (deps_.credentials)
        if (auto stored = deps_.credentials->get(key_name(provider.id, *endpoint.url))) api_key = std::move(*stored);
    if (api_key.empty() && !url::is_loopback_host(endpoint.url->host))
        return ChatRefusal{"not_configured", "Add an API key for " + provider.label + " in Settings."};
    if (!deps_.transport || !deps_.run_on_ui)
        return ChatRefusal{"bad_response", "The app is not fully initialised."};

    if (deps_.stop_pointing) deps_.stop_pointing();
    if (worker_.joinable()) worker_.join();
    start_request(request_id, spoken, true);
    active_model_ = provider.model;
    reply_so_far_.clear();
    const auto generation = pointing_generation_;
    if (spoken) {
        if (deps_.show_caption) deps_.show_caption("Checking request");
    } else {
        send_to_view(ViewId::Main, protocol::chat_started(request_id, provider.id, provider.model, display_prompt));
    }

    const auto prompt_texts = pointing::build_intent_prompt(utterance);
    ChatOptions options;
    options.model = provider.model;
    options.max_output_tokens = provider.max_output_tokens > 0
        ? std::min(provider.max_output_tokens, 64) : 64;
    std::vector<ChatMessage> prompt{
        {Role::System, prompt_texts.system_prompt},
        {Role::User, prompt_texts.user_json},
    };
    worker_ = std::jthread([this, alive = alive_, transport = deps_.transport, post = deps_.run_on_ui,
                            request_id, utterance = std::move(utterance), display_prompt = std::move(display_prompt),
                            source, voice_window, spoken, generation, provider, base_url = endpoint.url->to_string(),
                            api_key = std::move(api_key), prompt = std::move(prompt), options](std::stop_token stop) {
        std::string response;
        const auto started = std::chrono::steady_clock::now();
        auto client = make_chat_provider(provider.id, *transport, base_url, api_key);
        const ChatResult result = client->chat(prompt, {}, {}, options, ChatSink{[&](std::string_view chunk) {
            if (response.size() <= 512) response.append(chunk.substr(0, 513 - response.size()));
        }}, stop);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        log::info("pointing intent request completed: provider=" + provider.id +
                  ", elapsed_ms=" + std::to_string(elapsed));
        const bool complete = result.status == ChatStatus::Ok && result.stop_reason != "length" &&
            result.stop_reason != "max_tokens" && response.size() <= 512 && !stop.stop_requested();
        const auto decision = complete ? pointing::parse_intent_decision(response) : pointing::IntentDecision::Invalid;
        post([this, alive, stop, request_id, utterance = std::move(utterance),
              display_prompt = std::move(display_prompt), source, voice_window, spoken, generation,
              provider_id = provider.id, provider_model = provider.model, base_url, decision,
              failure = result.message.empty() ? std::string("The model did not return a valid intent decision.")
                                               : result.message]() mutable {
            if (!alive->load() || active_request_ != request_id) return;
            busy_ = false;
            active_pointing_ = false;
            active_request_.clear();
            auto resume = wil::scope_exit([this] { resume_after_request(); });
            if (stop.stop_requested() || generation != pointing_generation_) {
                if (deps_.show_caption) deps_.show_caption({});
                if (!spoken) send_to_view(ViewId::Main, protocol::chat_done(request_id, "cancelled", {}, {}));
                return;
            }
            const auto active = settings_.active();
            const auto current_endpoint = url::parse_base_url(active.base_url);
            if (active.id != provider_id || active.model != provider_model || !current_endpoint.ok() ||
                current_endpoint.url->to_string() != base_url) {
                const std::string changed = "The selected provider changed. Please try again.";
                if (spoken) report_voice_point_failure("Provider changed", changed);
                else send_to_view(ViewId::Main, protocol::chat_error(request_id, "provider_changed", changed));
                return;
            }
            if (decision == pointing::IntentDecision::Invalid) {
                if (spoken) report_voice_point_failure("Couldn't route request", failure);
                else send_to_view(ViewId::Main, protocol::chat_error(request_id, "point_intent", failure));
                return;
            }

            if (decision == pointing::IntentDecision::Pointing) {
                if (const auto refusal = begin_pointing(request_id, std::move(utterance), std::move(display_prompt),
                                                        source, voice_window, true)) {
                    if (spoken) {
                        const std::string cue = refusal->code == "point_window" ? "Keep the target app open"
                            : refusal->code == "busy" ? "Buddy is busy" : "Pointing unavailable";
                        report_voice_point_failure(cue, refusal->message);
                    } else {
                        send_to_view(ViewId::Main, protocol::chat_error(request_id, refusal->code, refusal->message));
                    }
                }
                return;
            }

            if (spoken && deps_.show_caption) deps_.show_caption({});
            if (const auto refusal = begin_chat(request_id, utterance, source, spoken, {}, !spoken)) {
                if (spoken) send(protocol::voice_state("error", refusal->message + " The request could not continue."));
                else send_to_view(ViewId::Main, protocol::chat_error(request_id, refusal->code, refusal->message));
            }
        });
    });
    return std::nullopt;
}

// Starts a reply to `text`. Returns why not when the request cannot be started; nothing has been
// sent to the UI in that case, so the caller decides where the reason is shown.
std::optional<AppController::ChatRefusal> AppController::begin_chat(const std::string& request_id,
                                                                    const std::string& text, ViewId source,
                                                                    bool voice_request, std::string_view capture_id,
                                                                    bool already_started) {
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
    start_request(request_id, voice_request, false);
    if (!settings_.muted && settings_.speech_provider == "kokoro" && deps_.prepare_local_speech)
        deps_.prepare_local_speech();
    const auto* current = lesson_steps_.empty() ? nullptr : &lesson_steps_[lesson_index_];
    const auto* memory = current && current->memory ? &*current->memory : nullptr;
    const bool text_only = lesson::text_only(text);
    pending_lesson_ = capture_id.empty() && !text_only
        ? lesson::prepare_pointer(text, memory)
        : lesson::Steps{};
    allow_model_example_ = capture_id.empty() && pending_lesson_.empty() && !text_only &&
        lesson::may_illustrate_answer(text);
    const bool selected_scene_context = current && prepared_lesson_ && current->rotatable &&
        !selected_lesson_axis_.empty() && !text_only && pending_lesson_.empty() &&
        !allow_model_example_ && capture_id.empty() && lesson::refers_to_cube(text);
    keep_cube_for_reply_ = selected_scene_context;
    conversation_.push_back({Role::User, text});
    reply_so_far_.clear();
    active_model_ = provider.model;
    if (!already_started)
        send_to_view(ViewId::Main, protocol::chat_started(request_id, provider.id, provider.model, text));

    // Everything the worker needs is copied in, so it shares no mutable state with this thread.
    std::vector<ChatMessage> messages;
    messages.reserve(conversation_.size() + 1);
    const bool request_drawing = pending_lesson_.empty() && lesson::asks_to_draw(text,current && current->source.is_object());
    const bool allow_drawing = pending_lesson_.empty() && !text_only && (!selected_scene_context || request_drawing);
    const bool plan_only = request_drawing && !allow_model_example_;
    std::string instruction = plan_only ? kCanvasPlanFormat : kTutorSystemPrompt;
    if (voice_request && !plan_only)
        instruction += "\nThis user message is a microphone transcript. If the words are garbled or the intent "
                       "is unclear, ask one short clarifying question. Do not invent a topic or draw a lesson "
                       "from a fragment. Do not explain a topic when the user is asking where to find it.";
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
    // Only the host-authored cube and its validated selection belong in this turn's
    // system context. Keep the user's text and stored conversation unchanged.
    if (selected_scene_context) {
        instruction += "\nUse this canvas context only for related questions. Ignore it for other topics."
                       "\nSelected axis: " + selected_lesson_axis_ +
                       "\nCurrent cube pose: " + current->source.dump();
        if (!plan_only)
            instruction += "\nExplain axis motion in words. Keep the current drawing unless asked to change it.";
    }
    messages.push_back({Role::System, std::move(instruction)});
    messages.insert(messages.end(), conversation_.begin(), conversation_.end());
    if (allow_drawing && current && current->source.is_object() && selected_lesson_axis_.empty()) {
        // A panel example belongs with the question, even when there is no chat history yet.
        if (prepared_lesson_)
            messages.back().text += "\nCurrently displayed canvas step: " + current->source.dump();
        else if (messages.size() >= 3 && messages[messages.size()-2].role == Role::Assistant)
            messages[messages.size()-2].text += "\nCurrently displayed canvas step: " + current->source.dump();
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
          images = std::move(images), displayed = allow_drawing && current &&
              (selected_lesson_axis_.empty() || selected_scene_context) ? current->source : nlohmann::json(nullptr),
         options, request_id, question = text, allow_drawing, request_drawing, plan_only, voice_request,
         pointer_example = allow_model_example_](std::stop_token stop) {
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

            auto provider_client = make_chat_provider(provider_id, *transport, base_url, api_key);
            log::info(voice_request ? "voice dispatch: one reply model request" : "chat dispatch: reply model request");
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
                // Voice is one turn and one reply generation; keep usable prose, not a second answer.
                // Typed chat may repair once. A reviewed screenshot is sent only once.
                if (failed && !voice_request && (images.empty() || !answer_excerpt.empty())) {
                    log::info("chat dispatch: drawing repair model request");
                    auto repair = messages;
                    repair.back().text += "\nProvide the missing or corrected drawing now. Return only the complete "
                        "JSON object with a steps array. The say fields must carry the complete spoken explanation. "
                        "Preserve the important points and match each step to its drawing. Your explanation so far:\n" +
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
            run_on_ui([this, alive, buffer, request_id, stop, result = std::move(result), drawing = std::move(drawing), failed]() mutable {
                if (!alive->load()) return;
                if (stop.stop_requested()) {
                    result.status = ChatStatus::Cancelled;
                    result.stop_reason = "cancelled";
                }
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
        // Older or weaker models may produce one useful diagram but put the actual explanation
        // only in prose. Keep that single scene visible and speak the fuller answer as its narration.
        if (drawing.size() == 1 && drawing.front().source.is_object()) {
            auto& step = drawing.front();
            const auto full = caption::to_plain(spoken_reply);
            if (full.size() >= step.caption.size() + 100 && full.size() >= step.caption.size() * 2) {
                const auto scene_intro = caption::to_plain(step.caption);
                if (text::to_lower_ascii(full).find(text::to_lower_ascii(scene_intro)) != std::string::npos)
                    step.caption = text::truncate_utf8(full, caption::kMaxSpeechBytes);
                else
                    step.caption = text::truncate_utf8(scene_intro + " " + full, caption::kMaxSpeechBytes);
            }
        }
        // A cancelled or failed explanation should leave the selected example
        // available for a retry. A cancelled drawing must never be revealed.
        if (!keep_cube_for_reply_ && (drawing.empty() || result.status == ChatStatus::Cancelled)) dismiss_lesson();
        if (result.status == ChatStatus::Ok && !drawing.empty()) {
            selected_lesson_axis_.clear();
            lesson_steps_ = std::move(drawing);
            prepared_lesson_ = false;
            lesson_index_ = 0;
            show_lesson_step();
            if (deps_.reveal_drawing) deps_.reveal_drawing();
        } else if (result.status == ChatStatus::Ok && !spoken_reply.empty() && waiting_questions_.empty()) {
            if (drawing_failed)
                send_to_view(ViewId::Main, protocol::host_error("drawing_failed",
                    "Buddy could not draw this explanation. Try asking for a simpler diagram."));
            if ((settings_.captions_first || active_voice_request_) && deps_.show_caption)
                deps_.show_caption(!settings_.muted && deps_.speak ? "Speaking" : "Reply ready");
            if (!settings_.muted && deps_.speak) {
                const std::string spoken = caption::for_speech(spoken_reply);
                if (!spoken.empty()) deps_.speak(spoken);
            }
        }
        send_to_view(ViewId::Main, protocol::chat_done(request_id, result.stop_reason, result.input_tokens, result.output_tokens));
    } else {
        if (!keep_cube_for_reply_) dismiss_lesson();
        log::warn(std::string("chat failed: ") + to_code(result.status) + ", HTTP " +
                  std::to_string(result.http_status));
        send_to_view(ViewId::Main, protocol::chat_error(request_id, to_code(result.status), result.message));
    }
    resume_after_request();
}

}  // namespace buddy
