// Buddy: the Win32 host process.
//
// Buddy lives in the notification area ("tray"). A hidden host window owns the tray icon, the
// global hotkey and the single-instance handshake. Two windows show the web UI:
//   - the floating canvas, shown for illustrated lessons (app/panel_window.*)
//   - the main window with chat and settings, opened from the tray (app/main_window.*)
// Both are views of the same AppController, so they always show the same conversation.

#include <atomic>
#include <cwctype>
#include <memory>
#include <string>

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include "app/app_controller.h"
#include "app/main_window.h"
#include "app/overlay_window.h"
#include "app/panel_window.h"
#include "app/voice_session.h"
#include "app/win_util.h"
#include "core/hotkey.h"
#include "core/log.h"
#include "core/push_to_talk.h"
#include "platform/credential_store.h"
#include "platform/elevenlabs_player.h"
#include "platform/paths.h"
#include "platform/managed_whisper.h"
#include "platform/kokoro_voice.h"
#include "platform/wasapi_recorder.h"
#include "platform/win_text.h"
#include "platform/winhttp_transport.h"
#include "providers/transcription.h"

#ifndef BUDDY_VERSION
#define BUDDY_VERSION "0.0.0"
#endif

namespace {

using namespace buddy;

// Tray menu command ids.
constexpr UINT kCmdOpen = 1001;
constexpr UINT kCmdSettings = 1002;
constexpr UINT kCmdMute = 1003;
constexpr UINT kCmdQuit = 1004;
constexpr UINT kCmdCancelVoice = 1005;
constexpr UINT kCmdOpenPanel = 1006;
constexpr UINT kCmdSetupWhisper = 1007;
constexpr UINT kTrayIconId = 1;
// Polls the hotkey while recording and foreground changes until transcription is complete.
constexpr UINT_PTR kVoiceTimer = 7;
constexpr UINT_PTR kWhisperSetupTimer = 8;
constexpr UINT kVoicePollMs = 16;

// The real RegisterHotKey behind hotkey::IRegistrar.
class WinHotkeyRegistrar final : public hotkey::IRegistrar {
public:
    void attach(HWND hwnd) { hwnd_ = hwnd; }

    hotkey::RegisterOutcome register_hotkey(int id, const hotkey::Binding& binding) override {
        // MOD_NOREPEAT: holding the keys down sends one WM_HOTKEY, not a stream of them.
        if (RegisterHotKey(hwnd_, id, binding.modifiers | MOD_NOREPEAT, binding.key)) return hotkey::RegisterOutcome::Ok;
        const DWORD error = GetLastError();
        log::warn("RegisterHotKey failed with error " + std::to_string(error));
        return error == ERROR_HOTKEY_ALREADY_REGISTERED ? hotkey::RegisterOutcome::AlreadyTaken
                                                        : hotkey::RegisterOutcome::Failed;
    }
    void unregister_hotkey(int id) override { UnregisterHotKey(hwnd_, id); }

private:
    HWND hwnd_ = nullptr;
};

class App {
public:
    App(HINSTANCE instance, std::wstring profile) : instance_(instance), profile_(std::move(profile)) {}

    // The window class of the hidden host window. A second launch finds the first by this name.
    static std::wstring host_class(const std::wstring& profile) {
        return profile.empty() ? L"BuddyHostWindow" : L"BuddyHostWindow-" + profile;
    }

    bool start() {
        log::init(paths::data_dir() / L"logs" / L"buddy.log");
        log::info(std::string("Buddy ") + BUDDY_VERSION + " starting");

        taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
        icon_large_ = win::create_app_icon(GetSystemMetrics(SM_CXICON));
        icon_small_ = win::create_app_icon(GetSystemMetrics(SM_CXSMICON));

        const std::wstring class_name = host_class(profile_);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &App::window_proc;
        wc.hInstance = instance_;
        wc.lpszClassName = class_name.c_str();
        if (!RegisterClassExW(&wc)) return false;
        // A normal (never shown) top-level window, not a message-only one: it must be findable
        // by a second launch and must receive the TaskbarCreated broadcast.
        host_ = CreateWindowExW(0, class_name.c_str(), L"Buddy host", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr,
                                instance_, this);
        if (!host_) return false;

        dispatcher_ = std::make_shared<win::UiDispatcher>();
        dispatcher_->attach(host_);
        registrar_.attach(host_);
        transport_ = std::make_unique<WinHttpTransport>(win::widen(std::string("Buddy/") + BUDDY_VERSION));
        auto report_speech = [this](std::string status) {
            dispatcher_->post([this, status = std::move(status)] {
                if (controller_) controller_->report_playback(status);
            });
        };
        speech_ = std::make_unique<kokoro::Narrator>(paths::exe_dir() / "kokoro", paths::data_dir() / "kokoro-v1", report_speech);
        cloud_speech_ = std::make_unique<elevenlabs::Player>(*transport_, report_speech);
        credentials_ = std::make_unique<WinCredentialStore>(profile_.empty() ? L"Buddy/" : L"Buddy-" + profile_ + L"/");

        AppController::Deps deps;
        deps.transport = transport_.get();
        deps.credentials = credentials_.get();
        deps.settings_path = paths::data_dir() / L"settings.json";
        deps.theme_folders = {paths::exe_dir() / L"themes", paths::data_dir() / L"themes"};
        deps.app_version = BUDDY_VERSION;
        deps.send_to_ui = [this](const std::string& json) { post_ui(json); };
        deps.send_to_view = [this](ViewId view, const std::string& json) {
            if (view == ViewId::Panel) {
                if (panel_) panel_->post(json);
            } else if (main_) {
                main_->post(json);
            }
        };
        deps.run_on_ui = [dispatcher = dispatcher_](std::function<void()> task) { dispatcher->post(std::move(task)); };
        deps.hotkeys = &registrar_;
        deps.hide_window = [this](ViewId view) {
            if (view == ViewId::Panel) {
                if (panel_) panel_->hide(true);
            } else if (main_) {
                main_->hide();
            }
        };
        deps.capture_foreground_window = [this](ViewId view) {
            if (view == ViewId::Panel && panel_) return panel_->capture_target_window();
            if (view == ViewId::Main && main_) return main_->capture_target_window();
            return GetForegroundWindow();
        };
        deps.point_companion = [this](HWND window, const RECT& observed_window, POINT target, std::string label) {
            return overlay_ && overlay_->point_at(window, observed_window, target, win::widen(label));
        };
        deps.point_taskbar = [this](HWND foreground, HWND taskbar, const RECT& bounds, POINT target, std::string label) {
            return overlay_ && overlay_->point_at(taskbar, bounds, target, win::widen(label), 5000, foreground);
        };
        deps.stop_pointing = [this] { if (overlay_) overlay_->return_to_cursor(); };
        deps.leave_for_pointing = [this](ViewId view, HWND target) {
            if (view == ViewId::Panel) {
                if (panel_) panel_->hide(panel_->capture_target_window() == target);
            } else if (main_) {
                main_->hide(main_->capture_target_window() == target);
            }
        };
        deps.open_main = [this](bool settings) { open_main(settings); };
        deps.open_panel = [this] { if (panel_) panel_->show_at_cursor(); };
        deps.speak = [this](std::string text) { speak(std::move(text)); };
        deps.draw_lesson = [this](const overlay::Drawing& commands, const std::vector<overlay::Drawing>& frames) {
            if (panel_) panel_->set_drawing(commands, frames);
        };
        deps.reveal_drawing = [this] { if (panel_ && !panel_->visible()) panel_->show_at_cursor(false); };
        deps.narrate_lesson = [this](std::string sentence, std::string next, std::function<void(bool)> finished) {
            speak(std::move(sentence), std::move(finished), std::move(next));
        };
        deps.stop_speech = [this] { stop_speech(); };
        deps.prepare_local_speech = [this] { if (speech_) speech_->prepare(); };
        deps.clear_cloud_audio = [this] { if (cloud_speech_) cloud_speech_->clear(); };
        deps.show_caption = [this](std::string text) {
            if (overlay_) overlay_->set_caption(win::widen(text));
        };
        deps.cancel_voice = [this] { cancel_voice(); };
        deps.overlay_debug = [this](const protocol::OverlayDebug& command) {
            if (!overlay_) {
                log::warn("overlay.debug ignored: overlay window is not constructed");
                return;
            }
            log::info("overlay.debug dispatch action=" + command.action);
            if (command.action == "clear") {
                overlay_->clear();
                if (panel_) panel_->set_drawing({});
            } else if (command.action == "indicator") {
                overlay_->set_indicator(true);
            } else if (command.action == "caption") {
                overlay_->set_caption(win::widen(command.caption));
            } else if (command.action == "demo") {
                if (panel_) {
                    panel_->set_drawing({overlay::Circle{120, 160, 43}, overlay::Highlight{332, 105, 160, 110},
                                         overlay::Arrow{166, 160, 327, 160}});
                    if (!panel_->visible()) panel_->show_at_cursor(false);
                }
            }
        };
        controller_ = std::make_unique<AppController>(std::move(deps));

        WindowServices services;
        services.instance = instance_;
        services.icon = icon_large_;
        services.ui_dir = ui_dir();
        services.user_data_dir = paths::data_dir() / L"WebView2";
#ifndef NDEBUG
        services.developer_mode = true;
#endif
        services.on_ui_message = [this](const std::string& json, ViewId source) {
            if (!controller_) return;
            controller_->handle_ui_message(json, source);
            if (overlay_) {
                const auto& overlay = controller_->settings();
                overlay_->set_palette(overlay.overlay_ring_color, overlay.overlay_dot_color,
                                      overlay.overlay_caption_color);
            }
            sync_shell();   // the message may have changed the theme, the panel options or voice
        };
        services.theme = [this]() -> const theme::Theme& { return controller_->active_theme(); };

        main_ = std::make_unique<MainWindow>(services);
        panel_ = std::make_unique<PanelWindow>(services);
        overlay_ = std::make_unique<OverlayWindow>(instance_, controller_->active_theme());
        if (!overlay_->create()) log::warn("could not create the overlay window");
        const auto& overlay_settings = controller_->settings();
        overlay_->set_palette(overlay_settings.overlay_ring_color, overlay_settings.overlay_dot_color,
                              overlay_settings.overlay_caption_color);
        panel_->on_resized([this](placement::Size size) { controller_->set_panel_size(size.width, size.height); });
        if (!panel_->create()) log::error("could not create the floating panel");

        // Voice: the microphone, the speech-to-text server on this PC, and the session that
        // ties them to the shortcut. sync_shell() below gives them the stored settings.
        recorder_ = std::make_unique<WasapiRecorder>();
        transcriber_ = std::make_unique<ManagedWhisper>(*transport_, paths::data_dir() / L"whisper");
        voice_ = std::make_unique<VoiceSession>(
            *recorder_, *transcriber_,
            VoiceSession::Callbacks{
                [this](VoiceSession::State state, const std::string& error) { on_voice_state(state, error); },
                [this](std::string text) {
                    if (!dispatcher_) return;
                    const auto generation = voice_generation_.load();
                    dispatcher_->post([this, generation, text = std::move(text)] {
                        if (!controller_ || generation != voice_generation_.load()) return;
                        check_voice_foreground();
                        controller_->submit_voice_text(text, voice_window_);
                        voice_window_ = nullptr;
                    });
                }});

        add_tray_icon();
        const hotkey::Status hotkey_status = controller_->apply_stored_hotkey();
        sync_shell();

        if (hotkey_status != hotkey::Status::Active) {
            // Say so where the user will see it: a notification now, and a banner in the window.
            notify(L"Buddy's shortcut is not working",
                   win::widen(controller_->hotkey_message() + " Choose another shortcut in Buddy's settings."));
        }
        // Normally Buddy starts quietly in the tray. The very first run opens the main window
        // so there is something to see, and so does a start-up without a working hotkey.
        if (controller_->first_run() || hotkey_status != hotkey::Status::Active) {
            open_main(hotkey_status != hotkey::Status::Active);
        }
        log::info(std::string("started; hotkey ") + hotkey::to_code(hotkey_status) + " " + controller_->hotkey_active());
        return true;
    }

    int run() {
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return static_cast<int>(message.wParam);
    }

private:
    static std::filesystem::path ui_dir() {
#ifndef NDEBUG
        // Debug builds only: BUDDY_UI_DIR points the host at another UI folder.
        wchar_t override_dir[MAX_PATH] = {};
        const DWORD length = GetEnvironmentVariableW(L"BUDDY_UI_DIR", override_dir, MAX_PATH);
        if (length > 0 && length < MAX_PATH) return std::filesystem::path(override_dir);
#endif
        return paths::exe_dir() / L"ui";
    }

    void open_main(bool settings) {
        // An open panel reacts like it does to any other window taking the foreground: it hides,
        // unless it is pinned or click-away hiding is switched off.
        if (main_) {
            main_->show(settings);
            main_->apply_theme();
            if (!settings && speech_) speech_->prepare();
        }
    }

    void post_ui(const std::string& json) {
        // App and lesson state is shared. Conversation messages target the main window.
        if (main_) main_->post(json);
        if (panel_) panel_->post(json);
    }

    // Brings the native side in line with the controller's settings.
    void sync_shell() {
        if (!controller_) return;
        const settings::Settings& s = controller_->settings();
        if (panel_) {
            PanelWindow::Options options;
            options.size_dip = {s.panel_width, s.panel_height};
            options.pinned = s.panel_pinned;
            options.hide_on_click_away = s.hide_on_click_away;
            panel_->set_options(options);
            panel_->apply_theme();
        }
        if (main_) main_->apply_theme();
        if (overlay_) overlay_->set_theme(controller_->active_theme());
        if (transcriber_) transcriber_->configure({s.voice_base_url, s.voice_model}, s.voice_mode == "managed");
        if (speech_) {
            speech_->configure(s.speech_voice, s.speech_rate);
            speech_->set_muted(s.muted || s.speech_provider != "kokoro");
        }
        if (s.muted && cloud_speech_) cloud_speech_->stop();
        update_tray_tip();
    }

    // ---- notification area ----

    NOTIFYICONDATAW tray_data() const {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = host_;
        data.uID = kTrayIconId;
        return data;
    }

    std::wstring tray_tip() const {
        std::wstring tip = L"Buddy";
        const std::string active = controller_ ? controller_->hotkey_active() : std::string();
        tip += active.empty() ? L" (no shortcut set)" : L" (" + win::widen(active) + L")";
        if (controller_ && controller_->settings().muted) tip += L", muted";
        return tip;
    }

    void add_tray_icon() {
        NOTIFYICONDATAW data = tray_data();
        data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        data.uCallbackMessage = win::kMsgTray;
        data.hIcon = icon_small_;
        wcsncpy_s(data.szTip, tray_tip().c_str(), _TRUNCATE);
        tray_added_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
        // Version 4 delivers modern events (keyboard activation, context-menu position).
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
        if (!tray_added_) log::warn("could not add the notification-area icon");
    }

    void update_tray_tip() {
        if (!tray_added_) return;
        NOTIFYICONDATAW data = tray_data();
        data.uFlags = NIF_TIP | NIF_SHOWTIP;
        wcsncpy_s(data.szTip, tray_tip().c_str(), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void remove_tray_icon() {
        if (!tray_added_) return;
        NOTIFYICONDATAW data = tray_data();
        Shell_NotifyIconW(NIM_DELETE, &data);
        tray_added_ = false;
    }

    // A notification bubble from the tray icon.
    void notify(const std::wstring& title, const std::wstring& text) {
        if (!tray_added_) return;
        NOTIFYICONDATAW data = tray_data();
        data.uFlags = NIF_INFO;
        data.dwInfoFlags = NIIF_WARNING;
        wcsncpy_s(data.szInfoTitle, title.c_str(), _TRUNCATE);
        wcsncpy_s(data.szInfo, text.c_str(), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void show_tray_menu(int x, int y) {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu, MF_STRING, kCmdOpen, L"Open Buddy");
        AppendMenuW(menu, MF_STRING, kCmdOpenPanel, L"Open drawing canvas");
        AppendMenuW(menu, MF_STRING, kCmdSettings, L"Settings");
        AppendMenuW(menu, MF_STRING | (controller_->settings().muted ? MF_CHECKED : 0), kCmdMute, L"Mute");
        AppendMenuW(menu, MF_STRING, kCmdCancelVoice, L"Cancel voice");
        AppendMenuW(menu, MF_STRING, kCmdSetupWhisper, L"Set up local Whisper...");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kCmdQuit, L"Quit");
        SetMenuDefaultItem(menu, kCmdOpen, FALSE);

        // A tray menu only closes on a click elsewhere if its owner is the foreground window.
        SetForegroundWindow(host_);
        TrackPopupMenuEx(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, x, y, host_, nullptr);
        PostMessageW(host_, WM_NULL, 0, 0);
        DestroyMenu(menu);
    }

    void on_command(UINT command) {
        switch (command) {
            case kCmdOpen: open_main(false); break;
            case kCmdOpenPanel: if (panel_) panel_->show_at_cursor(); break;
            case kCmdSettings: open_main(true); break;
            case kCmdMute:
                controller_->set_muted(!controller_->settings().muted);
                sync_shell();
                break;
            case kCmdCancelVoice:
                if (controller_) controller_->cancel_voice();
                else cancel_voice();
                break;
            case kCmdSetupWhisper: offer_whisper_setup(); break;
            case kCmdQuit: DestroyWindow(host_); break;
            default: break;
        }
    }

    void quit() {
        log::info("quitting");
        // Voice first: a recording in progress is dropped (never sent), and speech goes quiet.
        KillTimer(host_, kVoiceTimer);
        KillTimer(host_, kWhisperSetupTimer);
        if (whisper_setup_job_) { CloseHandle(whisper_setup_job_); whisper_setup_job_ = nullptr; }
        if (whisper_setup_) { CloseHandle(whisper_setup_); whisper_setup_ = nullptr; }
        voice_.reset();
        transcriber_.reset();
        cloud_speech_.reset();
        speech_.reset();
        if (controller_) controller_->shutdown();   // also releases the hotkey
        remove_tray_icon();
        panel_.reset();
        main_.reset();
        overlay_.reset();
        dispatcher_->attach(nullptr);
        PostQuitMessage(0);
    }

    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
        App* self = nullptr;
        if (message == WM_NCCREATE) {
            self = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (self) return self->handle(hwnd, message, wparam, lparam);
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    LRESULT handle(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
        if (message == taskbar_created_ && taskbar_created_ != 0) {
            // Explorer restarted and forgot every tray icon: put ours back.
            add_tray_icon();
            return 0;
        }
        switch (message) {
            case win::kMsgRunTasks:
                if (dispatcher_) dispatcher_->drain();
                return 0;

            case WM_HOTKEY:
                if (controller_ && static_cast<int>(wparam) == controller_->hotkey_id()) on_voice_hotkey();
                return 0;

            case WM_TIMER:
                if (wparam == kVoiceTimer) on_voice_timer();
                if (wparam == kWhisperSetupTimer) finish_whisper_setup_if_ready();
                return 0;

            case win::kMsgTray:
                // With NOTIFYICON_VERSION_4 the event is in the low word of lparam and the
                // screen position in wparam.
                switch (LOWORD(lparam)) {
                    case NIN_SELECT:
                    case NIN_KEYSELECT: open_main(false); break;
                    case WM_CONTEXTMENU: show_tray_menu(GET_X_LPARAM_(wparam), GET_Y_LPARAM_(wparam)); break;
                    default: break;
                }
                return 0;

            case WM_COMMAND:
                on_command(LOWORD(wparam));
                return 0;

            case win::kMsgActivateInstance:
                open_main(false);   // a second launch of Buddy: show the running one
                return 0;

            case WM_ENDSESSION:
                if (wparam && controller_) controller_->shutdown();
                return 0;

            case WM_DESTROY:
                quit();
                return 0;

            default: break;
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }

    // ---- voice ----

    void offer_whisper_setup() {
        if (!controller_ || !transcriber_ || whisper_setup_) return;
        if (voice_ && (voice_->state() == VoiceSession::State::Listening ||
                       voice_->state() == VoiceSession::State::Transcribing)) {
            notify(L"Local Whisper setup", L"Finish or cancel the current recording first.");
            return;
        }
        const bool installed = transcriber_->installed();
        const auto text = installed
            ? L"Use the installed local Whisper model for speech recognition? Buddy will start and stop it automatically."
            : L"Set up Whisper for on-device speech recognition? Buddy will download the official Windows helper and reuse a verified cached model if available. Otherwise, the model download is about 148 MB.";
        if (MessageBoxW(host_, text, L"Buddy - local speech recognition",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            if (controller_->settings().voice_mode.empty()) controller_->set_managed_whisper(false);
            return;
        }
        if (installed) { activate_whisper(); return; }
        wchar_t system[MAX_PATH]{};
        if (!GetSystemDirectoryW(system, MAX_PATH)) return;
        const auto powershell = std::filesystem::path(system) / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
        const auto script = paths::exe_dir() / L"setup_whisper.ps1";
        std::error_code ec;
        if (!std::filesystem::is_regular_file(script, ec)) {
            notify(L"Local Whisper setup", L"The setup script is missing. Rebuild or repair Buddy.");
            return;
        }
        auto cmd = L"\"" + powershell.wstring() + L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" +
                   script.wstring() + L"\" -DataDir \"" + paths::data_dir().wstring() + L"\"";
        HANDLE job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) ||
            !CreateProcessW(powershell.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                            nullptr, paths::data_dir().c_str(), &si, &pi)) {
            if (job) CloseHandle(job);
            notify(L"Local Whisper setup", L"Could not start the installer.");
            return;
        }
        const bool running = AssignProcessToJobObject(job, pi.hProcess) &&
                             ResumeThread(pi.hThread) != static_cast<DWORD>(-1);
        CloseHandle(pi.hThread);
        if (!running) {
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hProcess);
            CloseHandle(job);
            notify(L"Local Whisper setup", L"Could not run the isolated installer.");
            return;
        }
        whisper_setup_job_ = job;
        whisper_setup_ = pi.hProcess;
        if (!SetTimer(host_, kWhisperSetupTimer, 300, nullptr)) {
            CloseHandle(whisper_setup_job_);
            CloseHandle(whisper_setup_);
            whisper_setup_ = whisper_setup_job_ = nullptr;
            notify(L"Local Whisper setup", L"Could not track setup. Try again.");
            return;
        }
        notify(L"Local Whisper setup", L"Preparing local speech recognition. You can keep using chat.");
    }

    void activate_whisper() {
        const auto& settings = controller_->settings();
        transcriber_->configure({settings.voice_base_url, settings.voice_model}, true);
        if (!transcriber_->prepare()) {
            transcriber_->configure({settings.voice_base_url, settings.voice_model}, settings.voice_mode == "managed");
            notify(L"Local Whisper", L"The helper could not start. Check Buddy's setup files.");
            return;
        }
        controller_->set_managed_whisper(true);
        notify(L"Local Whisper", L"Set up. Use your voice shortcut to try it.");
    }

    void finish_whisper_setup_if_ready() {
        if (!whisper_setup_ || WaitForSingleObject(whisper_setup_, 0) == WAIT_TIMEOUT) return;
        KillTimer(host_, kWhisperSetupTimer);
        DWORD code = 1;
        GetExitCodeProcess(whisper_setup_, &code);
        CloseHandle(whisper_setup_);
        CloseHandle(whisper_setup_job_);
        whisper_setup_ = whisper_setup_job_ = nullptr;
        if (code == 0 && transcriber_->installed()) activate_whisper();
        else notify(L"Local Whisper setup", L"Setup failed. Chat and your other settings are unchanged. Try the tray setup again.");
    }

    // The voice shortcut was pressed. Hold it to talk and release to send; a quick tap keeps
    // recording until the next press (core/push_to_talk.h).
    void on_voice_hotkey() {
        if (!voice_) return;
        const VoiceSession::State state = voice_->state();
        if (state == VoiceSession::State::Transcribing || whisper_setup_) return;
        if (state != VoiceSession::State::Listening && controller_) {
            const auto& settings = controller_->settings();
            const auto chat = settings.active();
            const bool legacy_default = settings.voice_base_url == "http://127.0.0.1:8000/v1" &&
                                        settings.voice_model == "whisper-1";
            if (settings.voice_mode.empty() && (legacy_default ||
                (chat.base_url == settings.voice_base_url && chat.model == settings.voice_model))) {
                offer_whisper_setup();
                return;
            }
            if (settings.voice_mode == "off") {
                notify(L"Voice is not configured", L"Choose Set up local Whisper in the tray or save a custom local server in Settings.");
                return;
            }
            if (settings.voice_mode == "managed" && !transcriber_->prepare()) {
                notify(L"Local Whisper", L"The helper is unavailable. Use Set up local Whisper from the tray.");
                return;
            }
        }
        // The recording may have ended without the shortcut (cancelled from the tray, say).
        if (state != VoiceSession::State::Listening) push_to_talk_.reset();

        switch (push_to_talk_.on_press(GetTickCount64())) {
            case voice::PushToTalk::Action::Start:
                ++voice_generation_;
                voice_window_ = GetForegroundWindow();
                if (controller_) controller_->pause_lesson();
                stop_speech();
                if (voice_->start()) {
                    if (speech_) speech_->prepare();
                    SetTimer(host_, kVoiceTimer, kVoicePollMs, nullptr);
                } else {
                    push_to_talk_.reset();
                }
                break;
            case voice::PushToTalk::Action::Stop: finish_voice_recording(); break;
            case voice::PushToTalk::Action::None: break;
        }
    }

    void check_voice_foreground() {
        if (voice_window_ != GetForegroundWindow()) voice_window_ = nullptr;
    }

    void on_voice_timer() {
        check_voice_foreground();
        const auto state = voice_ ? voice_->state() : VoiceSession::State::Idle;
        if (state == VoiceSession::State::Transcribing) return;
        if (state != VoiceSession::State::Listening) {
            KillTimer(host_, kVoiceTimer);
            push_to_talk_.reset();
            return;
        }
        const auto action = push_to_talk_.on_poll(GetTickCount64(), voice_hotkey_down());
        if (action == voice::PushToTalk::Action::Latch) {
            post_ui(protocol::voice_state("listening_toggle", ""));
        }
        if (action == voice::PushToTalk::Action::Stop || !voice_->capturing()) finish_voice_recording();
        else if (overlay_ && recorder_->ready()) overlay_->set_listening(true);
    }

    void finish_voice_recording() {
        check_voice_foreground();
        push_to_talk_.reset();
        if (voice_) voice_->stop();   // sends what was recorded for transcription
    }

    // Tray and UI "Cancel voice": drop any recording or transcription, and stop talking.
    void cancel_voice() {
        voice_window_ = nullptr;
        if (voice_) voice_->cancel();
        ++voice_generation_;
        if (controller_) controller_->pause_lesson();
        KillTimer(host_, kVoiceTimer);
        push_to_talk_.reset();
        stop_speech();
    }

    void stop_speech() {
        if (speech_) speech_->stop();
        if (cloud_speech_) cloud_speech_->stop();
    }

    void speak(std::string text, std::function<void(bool)> finished = {}, std::string next = {}) {
        stop_speech();
        const auto input = voice_ ? voice_->state() : VoiceSession::State::Idle;
        if (!controller_ || !speech_ || !cloud_speech_ || controller_->settings().muted ||
            input == VoiceSession::State::Listening || input == VoiceSession::State::Transcribing) {
            if (finished) finished(false);
            return;
        }
        const auto& settings = controller_->settings();
        if (settings.speech_provider == "elevenlabs") {
            auto key = credentials_->get(elevenlabs::credential);
            cloud_speech_->speak(key.value_or(""), settings.eleven_voice, std::move(text), std::move(finished));
        } else {
            speech_->configure(settings.speech_voice, settings.speech_rate);
            speech_->set_muted(false);
            speech_->speak(std::move(text), std::move(finished), std::move(next));
        }
    }

    // Called on whichever thread the voice session reports from.
    void on_voice_state(VoiceSession::State state, const std::string& error) {
        if (!dispatcher_) return;
        dispatcher_->post([this, state, error] {
            const char* code = "idle";
            if (state == VoiceSession::State::Listening) code = "listening";
            else if (state == VoiceSession::State::Transcribing) code = "transcribing";
            else if (state == VoiceSession::State::Error) code = "error";
            if (overlay_) {
                overlay_->set_listening(state == VoiceSession::State::Listening && recorder_ && recorder_->ready());
                if (state == VoiceSession::State::Transcribing) overlay_->set_caption(L"Transcribing", 1800);
                if (state == VoiceSession::State::Error) overlay_->set_caption(L"Voice input failed", 3000);
            }
            post_ui(protocol::voice_state(code, error));
        });
    }

    // GetAsyncKeyState reports every key as up while an elevated window has the keyboard. The
    // shortcut then looks released at once, which push_to_talk treats as a tap.
    bool voice_hotkey_down() const {
        if (!controller_) return false;
        const auto binding = controller_->hotkey_binding();
        if (!binding) return false;
        const auto down = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
        if ((binding->modifiers & hotkey::kAlt) && !down(VK_MENU)) return false;
        if ((binding->modifiers & hotkey::kCtrl) && !down(VK_CONTROL)) return false;
        if ((binding->modifiers & hotkey::kShift) && !down(VK_SHIFT)) return false;
        return down(static_cast<int>(binding->key));
    }

    // Like GET_X_LPARAM / GET_Y_LPARAM, for a position packed into a WPARAM.
    static int GET_X_LPARAM_(WPARAM value) { return static_cast<int>(static_cast<short>(LOWORD(value))); }
    static int GET_Y_LPARAM_(WPARAM value) { return static_cast<int>(static_cast<short>(HIWORD(value))); }

    HINSTANCE instance_;
    std::wstring profile_;
    HWND host_ = nullptr;
    UINT taskbar_created_ = 0;
    HICON icon_large_ = nullptr;
    HICON icon_small_ = nullptr;
    bool tray_added_ = false;

    std::shared_ptr<win::UiDispatcher> dispatcher_;
    WinHotkeyRegistrar registrar_;
    std::unique_ptr<WinHttpTransport> transport_;
    std::unique_ptr<WinCredentialStore> credentials_;
    std::unique_ptr<AppController> controller_;
    std::unique_ptr<MainWindow> main_;
    std::unique_ptr<PanelWindow> panel_;
    std::unique_ptr<OverlayWindow> overlay_;

    // Voice. The session uses the recorder and the transcriber, so it is declared after them.
    std::unique_ptr<kokoro::Narrator> speech_;
    std::unique_ptr<elevenlabs::Player> cloud_speech_;
    std::unique_ptr<WasapiRecorder> recorder_;
    std::unique_ptr<ManagedWhisper> transcriber_;
    HANDLE whisper_setup_ = nullptr, whisper_setup_job_ = nullptr;
    voice::PushToTalk push_to_talk_;
    HWND voice_window_ = nullptr;  // UI thread only; invalidated when another app takes focus
    std::atomic<unsigned> voice_generation_{0};
    std::unique_ptr<VoiceSession> voice_;
};

// Debug builds only: BUDDY_PROFILE=<name> gives the run its own data folder, Credential Manager
// entries and single-instance scope, so testing never touches the real settings or keys.
std::wstring debug_profile() {
#ifndef NDEBUG
    wchar_t profile[64] = {};
    const DWORD length = GetEnvironmentVariableW(L"BUDDY_PROFILE", profile, 64);
    if (length > 0 && length < 64) {
        bool valid = true;
        for (DWORD i = 0; i < length; ++i) valid = valid && (iswalnum(profile[i]) || profile[i] == L'-');
        if (valid) return profile;
    }
#endif
    return {};
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    const std::wstring profile = debug_profile();
    if (!profile.empty()) paths::use_profile(profile);

    // Single instance: the first process owns this named mutex. A later launch finds it taken,
    // asks the first process to show its window, and exits.
    const std::wstring mutex_name = L"Local\\BuddySingleInstance" + (profile.empty() ? L"" : L"-" + profile);
    HANDLE mutex = CreateMutexW(nullptr, FALSE, mutex_name.c_str());
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND first = FindWindowW(App::host_class(profile).c_str(), nullptr)) {
            // This new process was started by the user, so it may pass on the right to take the
            // foreground. Without this the first instance's window could only flash.
            DWORD first_pid = 0;
            GetWindowThreadProcessId(first, &first_pid);
            AllowSetForegroundWindow(first_pid);
            PostMessageW(first, win::kMsgActivateInstance, 0, 0);
        }
        CloseHandle(mutex);
        return 0;
    }

    // WebView2 is a COM API and needs a single-threaded apartment on the UI thread.
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;

    int exit_code = 1;
    {
        App app(instance, profile);
        if (app.start()) exit_code = app.run();
    }
    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return exit_code;
}
