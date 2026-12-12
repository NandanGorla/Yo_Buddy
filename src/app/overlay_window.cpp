#include "app/overlay_window.h"

#include <d2d1.h>
#include <dwrite.h>
#include <algorithm>
#include <cmath>
#include <type_traits>
#include <utility>
#include <wrl/client.h>

#include "app/win_util.h"
#include "core/log.h"
#include "platform/win_text.h"

namespace buddy {
namespace {

using Microsoft::WRL::ComPtr;
constexpr wchar_t kClassName[] = L"BuddyOverlayWindow";
constexpr COLORREF kTransparentKey = RGB(0, 0, 0);
constexpr UINT_PTR kAnimationTimer = 1;
constexpr UINT kAnimationIntervalMs = 16;
constexpr LONG kIndicatorOffsetPixels = 24;
constexpr ULONGLONG kIndicatorBlinkIntervalMs = 500;
constexpr ULONGLONG kCaptionExpandDurationMs = 350;

D2D1_COLOR_F visible_color(COLORREF color) {
    // Pure black is the window's transparency key. Preserve black foreground strokes.
    if (color == kTransparentKey) color = RGB(1, 1, 1);
    return D2D1::ColorF(GetRValue(color) / 255.f, GetGValue(color) / 255.f, GetBValue(color) / 255.f);
}

void draw_arrow(ID2D1RenderTarget* target, ID2D1Factory* factory, ID2D1Brush* brush,
                D2D1_POINT_2F start, D2D1_POINT_2F end) {
    target->DrawLine(start, end, brush, 3.0f);
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 1.0f) return;

    const float ux = dx / length;
    const float uy = dy / length;
    const float head = std::min(18.0f, length * 0.4f);
    const float half = head * 0.42f;
    const D2D1_POINT_2F base{end.x - ux * head, end.y - uy * head};
    const D2D1_POINT_2F left{base.x - uy * half, base.y + ux * half};
    const D2D1_POINT_2F right{base.x + uy * half, base.y - ux * half};

    ComPtr<ID2D1PathGeometry> geometry;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink))) return;
    sink->BeginFigure(end, D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(left);
    sink->AddLine(right);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (SUCCEEDED(sink->Close())) target->FillGeometry(geometry.Get(), brush);
}

}  // namespace

OverlayWindow::OverlayWindow(HINSTANCE instance, const theme::Theme& theme)
    : instance_(instance),
      theme_(&theme),
      ring_color_(theme.overlay.count("ring") ? theme.overlay.at("ring") : "#ffb000"),
      dot_color_(theme.overlay.count("dot") ? theme.overlay.at("dot") : "#ffffff"),
      caption_color_(theme.overlay.count("caption-text") ? theme.overlay.at("caption-text") : "#ffffff") {}

OverlayWindow::~OverlayWindow() { destroy(); }

bool OverlayWindow::create() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OverlayWindow::window_proc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    if (!RegisterClassExW(&wc)) {
        const DWORD error = GetLastError();
        if (error != ERROR_CLASS_ALREADY_EXISTS) {
            log::error("overlay: RegisterClassExW failed with error " + std::to_string(error));
            return false;
        }
    }

    hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                            kClassName, L"Buddy overlay", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance_, this);
    if (!hwnd_) {
        log::error("overlay: CreateWindowExW failed with error " + std::to_string(GetLastError()));
        return false;
    }
    if (!SetLayeredWindowAttributes(hwnd_, kTransparentKey, 0, LWA_COLORKEY)) {
        log::error("overlay: could not enable the transparent background");
        destroy();
        return false;
    }
    if (!SetWindowDisplayAffinity(hwnd_, WDA_EXCLUDEFROMCAPTURE)) {
        log::warn("overlay: SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE) failed with error " +
                  std::to_string(GetLastError()));
    }
    const bool ready = create_device();
    log::info(std::string("overlay: created hwnd=") +
              std::to_string(reinterpret_cast<std::uintptr_t>(hwnd_)) +
              " render_ready=" + (ready ? "true" : "false"));
    return ready;
}

bool OverlayWindow::create_device() {
    if (!factory_ && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory_.GetAddressOf()))) return false;
    // A color-keyed layered window presents its redirected GDI surface. Draw into its
    // paint DC, in physical pixels, so the compositor receives the same surface we paint.
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.f, 96.f);
    if (FAILED(factory_->CreateDCRenderTarget(&props, &render_target_))) return false;
    const auto highlight = theme_->overlay.find("highlight");
    const auto color = win::color_from_hex(highlight == theme_->overlay.end() ? "" : highlight->second, RGB(255,176,0));
    const auto backdrop = win::color_from_hex(theme_->overlay.at("label-bg"), RGB(25, 28, 32));
    const auto label = win::color_from_hex(theme_->overlay.at("label-text"), RGB(255, 255, 255));
    if (FAILED(render_target_->CreateSolidColorBrush(visible_color(backdrop), &backdrop_brush_)) ||
        FAILED(render_target_->CreateSolidColorBrush(visible_color(label), &label_brush_)) ||
        FAILED(render_target_->CreateSolidColorBrush(visible_color(color), &brush_)) ||
        FAILED(render_target_->CreateSolidColorBrush(visible_color(win::color_from_hex(ring_color_, color)), &ring_brush_)) ||
        FAILED(render_target_->CreateSolidColorBrush(visible_color(win::color_from_hex(dot_color_, RGB(255,255,255))), &dot_brush_)) ||
        FAILED(render_target_->CreateSolidColorBrush(visible_color(win::color_from_hex(caption_color_, RGB(255,255,255))), &text_brush_))) {
        discard_target();
        return false;
    }
    if (text_format_) return true;
    ComPtr<IDWriteFactory> write_factory;
    ComPtr<IDWriteTextFormat> text_format;
    if (SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(write_factory.GetAddressOf()))) &&
        SUCCEEDED(write_factory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                                  DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16.0f,
                                                  L"", &text_format))) {
        text_format_ = std::move(text_format);
    }
    return true;
}

void OverlayWindow::paint(HDC dc, const RECT& area) {
    if (IsRectEmpty(&area)) return;
    if ((!render_target_ && !create_device()) || FAILED(render_target_->BindDC(dc, &area))) {
        if (!paint_error_logged_) log::warn("overlay: could not bind the window paint surface");
        paint_error_logged_ = true;
        discard_target();
        return;
    }
    auto* target = render_target_.Get();
    auto* brush = brush_.Get();
    target->BeginDraw();
    target->SetTransform(D2D1::Matrix3x2F::Translation(-static_cast<float>(area.left), -static_cast<float>(area.top)));
    target->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    const ULONGLONG now = GetTickCount64();
    for (const auto& command : commands_) {
        std::visit(
            [target, brush, now, backdrop = backdrop_brush_.Get(), label = label_brush_.Get(), text_format = text_format_.Get(), factory = factory_.Get()](const auto& item) {
                using T = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<T, overlay::Line>) {
                    target->DrawLine(D2D1::Point2F(static_cast<float>(item.x1), static_cast<float>(item.y1)),
                                     D2D1::Point2F(static_cast<float>(item.x2), static_cast<float>(item.y2)), brush, 2);
                } else if constexpr (std::is_same_v<T, overlay::Arrow>) {
                    draw_arrow(target, factory, brush,
                               D2D1::Point2F(static_cast<float>(item.x1), static_cast<float>(item.y1)),
                               D2D1::Point2F(static_cast<float>(item.x2), static_cast<float>(item.y2)));
                } else if constexpr (std::is_same_v<T, overlay::Backdrop>) {
                    const auto bounds = D2D1::RectF(static_cast<float>(item.x), static_cast<float>(item.y),
                        static_cast<float>(item.x + item.width), static_cast<float>(item.y + item.height));
                    target->FillRoundedRectangle(D2D1::RoundedRect(bounds, 12, 12), backdrop);
                } else if constexpr (std::is_same_v<T, overlay::Circle>) {
                    target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(static_cast<float>(item.x), static_cast<float>(item.y)),
                                                      static_cast<float>(item.radius), static_cast<float>(item.radius)),
                                        brush, 3.0f);
                } else if constexpr (std::is_same_v<T, overlay::Highlight>) {
                    target->DrawRectangle(D2D1::RectF(static_cast<float>(item.x), static_cast<float>(item.y),
                                                       static_cast<float>(item.x + item.width),
                                                       static_cast<float>(item.y + item.height)),
                                          brush, 3.0f);
                } else if constexpr (std::is_same_v<T, overlay::Pulse>) {
                    const float phase = static_cast<float>((now % item.duration_ms) / static_cast<double>(item.duration_ms));
                    const float radius = static_cast<float>(item.radius) * (1.0f + phase);
                    target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(static_cast<float>(item.x), static_cast<float>(item.y)),
                                                      radius, radius),
                                        brush, 3.0f);
                } else if constexpr (std::is_same_v<T, overlay::Label>) {
                    const auto rect = D2D1::RectF(static_cast<float>(item.x), static_cast<float>(item.y),
                                                  static_cast<float>(item.x + 500), static_cast<float>(item.y + 80));
                    if (text_format) {
                        const std::wstring text = win::widen(item.text);
                        target->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()),
                                          text_format, rect, label);
                    }
                }
            },
            command);
    }
    const bool caption_visible = !caption_.empty() && now < caption_collapse_until_;
    if (indicator_enabled_ || point_window_ || caption_visible) {
        const auto center = D2D1::Point2F(static_cast<float>(indicator_.x), static_cast<float>(indicator_.y));
        const bool showing_caption = !caption_.empty() && now < caption_until_;
        float radius = 9.0f;
        float capsule_width = 0.0f;
        if (showing_caption) {
            const float progress = std::min(
                1.0f, static_cast<float>(now - caption_started_) / static_cast<float>(kCaptionExpandDurationMs));
            radius = 9.0f + 5.0f * progress;
            capsule_width = (24.0f + static_cast<float>(caption_.size()) * 8.0f) * progress;
        } else if (caption_visible) {
            const float progress = 1.0f - std::min(
                1.0f, static_cast<float>(now - caption_until_) / static_cast<float>(kCaptionExpandDurationMs));
            radius = 9.0f + 5.0f * progress;
            capsule_width = (24.0f + static_cast<float>(caption_.size()) * 8.0f) * progress;
        }
        if (capsule_width > 0.0f) {
            const auto capsule = D2D1::RoundedRect(
                D2D1::RectF(static_cast<float>(indicator_.x) - radius,
                            static_cast<float>(indicator_.y) - radius,
                            static_cast<float>(indicator_.x) + capsule_width,
                            static_cast<float>(indicator_.y) + radius),
                radius, radius);
            target->DrawRoundedRectangle(capsule, ring_brush_.Get(), 3.0f);
            if (showing_caption && text_format_ && capsule_width > 8.0f) {
                const auto rect = D2D1::RectF(static_cast<float>(indicator_.x + 12),
                                              static_cast<float>(indicator_.y - radius + 2),
                                              static_cast<float>(indicator_.x + capsule_width - 8),
                                              static_cast<float>(indicator_.y + radius - 2));
                target->DrawTextW(caption_.c_str(), static_cast<UINT32>(caption_.size()),
                                  text_format_.Get(), rect, text_brush_.Get());
            }
        } else {
            target->DrawEllipse(D2D1::Ellipse(center, radius, radius), ring_brush_.Get(), 3.0f);
        }
        if ((now / kIndicatorBlinkIntervalMs) % 2 == 0) {
            target->FillEllipse(D2D1::Ellipse(center, 3.0f, 3.0f), dot_brush_.Get());
        }
    }
    const HRESULT hr = target->EndDraw();
#ifndef NDEBUG
    if (SUCCEEDED(hr) && point_window_ && !point_paint_reported_ &&
        indicator_.x == indicator_target_.x && indicator_.y == indicator_target_.y &&
        PtInRect(&area, indicator_)) {
        point_paint_reported_ = true;
        log::info("pointing: companion painted at the target");
    }
#endif
    if (FAILED(hr)) {
        if (!paint_error_logged_) log::warn("overlay: drawing failed with HRESULT " + std::to_string(hr));
        if (!paint_error_logged_) InvalidateRect(hwnd_, nullptr, FALSE);
        discard_target();
    }
    paint_error_logged_ = FAILED(hr);
}

void OverlayWindow::set_commands(std::vector<overlay::Command> commands) {
    commands_ = std::move(commands);
    if (hwnd_) {
        if (commands_.empty() && !indicator_enabled_ && GetTickCount64() >= caption_collapse_until_) {
            caption_.clear();
        }
        if (!commands_.empty()) {
            update_indicator();
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        } else if (!indicator_enabled_ && caption_.empty()) {
            ShowWindow(hwnd_, SW_HIDE);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        update_animation_timer();
    }
}

void OverlayWindow::clear() {
    point_window_ = nullptr;
    commands_.clear();
    manual_indicator_ = false;
    listening_ = false;
    indicator_enabled_ = false;
    caption_.clear();
    caption_started_ = 0;
    caption_until_ = 0;
    caption_collapse_until_ = 0;
    if (hwnd_) {
        ShowWindow(hwnd_, SW_HIDE);
        InvalidateRect(hwnd_, nullptr, FALSE);
        update_animation_timer();
    }
    log::info("overlay: cleared");
}

bool OverlayWindow::point_at(HWND window, const RECT& observed_window, POINT target,
                             std::wstring caption, DWORD hold_ms, HWND taskbar_reference_foreground) {
    const HWND expected_foreground = taskbar_reference_foreground ? taskbar_reference_foreground : window;
    RECT actual{};
    if (!hwnd_ || !window || !IsWindowVisible(window) || GetForegroundWindow() != expected_foreground || IsIconic(window)) {
        log::info(std::string("pointing declined: overlay=") + (hwnd_ ? "yes" : "no") +
                  ", target=" + (window ? "yes" : "no") +
                  ", foreground=" + (GetForegroundWindow() == expected_foreground ? "yes" : "no") +
                  ", visible=" + (IsWindowVisible(window) ? "yes" : "no") +
                  ", minimized=" + (IsIconic(window) ? "yes" : "no"));
        return false;
    }
    if (!GetWindowRect(window, &actual) || !EqualRect(&actual, &observed_window) || !PtInRect(&actual, target)) {
        log::info("pointing declined: the target window or position changed");
        return false;
    }
    MONITORINFO monitor{sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromPoint(target, MONITOR_DEFAULTTONULL), &monitor) ||
        (!taskbar_reference_foreground && !PtInRect(&monitor.rcWork, target)) ||
        (taskbar_reference_foreground && GetAncestor(WindowFromPoint(target), GA_ROOT) != window)) {
        log::info("pointing declined: the target is outside an available work area");
        return false;
    }
    if (!indicator_positioned_) update_indicator();
    point_window_ = window;
    point_foreground_ = expected_foreground;
    point_window_bounds_ = actual;
    point_target_ = target;
#ifndef NDEBUG
    point_paint_reported_ = false;
#endif
    point_until_ = GetTickCount64() + hold_ms;
    set_caption(std::move(caption));
    update_indicator();
    update_animation_timer();
    return true;
}

void OverlayWindow::return_to_cursor() {
    if (!point_window_) return;
    point_window_ = nullptr;
    set_caption(L"");
    if (indicator_enabled_) update_indicator();
}

void OverlayWindow::set_indicator(bool enabled) {
    manual_indicator_ = enabled;
    update_indicator_visibility();
}

void OverlayWindow::set_listening(bool listening) {
    listening_ = listening;
    update_indicator_visibility();
}

void OverlayWindow::update_indicator_visibility() {
    const bool enabled = manual_indicator_ || listening_;
    if (indicator_enabled_ == enabled) return;
    indicator_enabled_ = enabled;
    log::info(std::string("overlay: indicator ") + (enabled ? "enabled" : "disabled"));
    if (hwnd_) {
        if (!enabled && GetTickCount64() >= caption_collapse_until_) caption_.clear();
        if (enabled) update_indicator();
        else if (commands_.empty() && caption_.empty()) ShowWindow(hwnd_, SW_HIDE);
        InvalidateRect(hwnd_, nullptr, FALSE);
        update_animation_timer();
    }
}

void OverlayWindow::set_caption(std::wstring text, DWORD /*duration_ms*/) {
    caption_ = std::move(text);
    if (caption_.empty()) {
        caption_started_ = caption_until_ = caption_collapse_until_ = 0;
        if (hwnd_) {
            if (!indicator_enabled_ && commands_.empty()) ShowWindow(hwnd_, SW_HIDE);
            InvalidateRect(hwnd_, nullptr, FALSE);
            update_animation_timer();
        }
        return;
    }
    caption_started_ = GetTickCount64();
    const DWORD length_duration = 4000 + static_cast<DWORD>(std::min<std::size_t>(caption_.size() * 80, 4000));
    caption_until_ = caption_started_ + std::clamp<DWORD>(length_duration, DWORD{4000}, DWORD{8000});
    caption_collapse_until_ = caption_until_ + kCaptionExpandDurationMs;
    if (hwnd_) {
        update_indicator();
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        InvalidateRect(hwnd_, nullptr, FALSE);
        update_animation_timer();
    }
}

bool OverlayWindow::has_pulsing_commands() const {
    return std::any_of(commands_.begin(), commands_.end(),
                       [](const overlay::Command& command) { return std::holds_alternative<overlay::Pulse>(command); });
}

void OverlayWindow::update_animation_timer() {
    if (!hwnd_) return;
    const ULONGLONG now = GetTickCount64();
    const bool caption_animating = !caption_.empty() && now < caption_collapse_until_;
    const bool needed = indicator_enabled_ || point_window_ || caption_animating || has_pulsing_commands();
    if (needed && !animation_timer_running_) {
        animation_timer_running_ = SetTimer(hwnd_, kAnimationTimer, kAnimationIntervalMs, nullptr) != 0;
        if (!animation_timer_running_) log::warn("overlay: could not start the animation timer");
    } else if (!needed && animation_timer_running_) {
        KillTimer(hwnd_, kAnimationTimer);
        animation_timer_running_ = false;
    }
}

void OverlayWindow::set_palette(std::string ring, std::string dot, std::string caption) {
    if (ring_color_ == ring && dot_color_ == dot && caption_color_ == caption) return;
    ring_color_ = std::move(ring);
    dot_color_ = std::move(dot);
    caption_color_ = std::move(caption);
    if (!hwnd_) return;
    discard_target();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void OverlayWindow::set_theme(const theme::Theme& theme) {
    if (theme_ == &theme) return;
    theme_ = &theme;
    discard_target();
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void OverlayWindow::discard_target() {
    brush_.Reset();
    ring_brush_.Reset();
    dot_brush_.Reset();
    text_brush_.Reset();
    label_brush_.Reset();
    backdrop_brush_.Reset();
    render_target_.Reset();
}

void OverlayWindow::invalidate_indicator() {
    const LONG width = caption_.empty() ? 18 : 28 + static_cast<LONG>(caption_.size()) * 8;
    const RECT area{indicator_.x - 18, indicator_.y - 18, indicator_.x + width, indicator_.y + 18};
    InvalidateRect(hwnd_, &area, FALSE);
}

void OverlayWindow::update_indicator() {
    if (!hwnd_) return;
    POINT cursor{};
    if (!GetCursorPos(&cursor)) {
        log::warn("overlay: GetCursorPos failed");
        return;
    }
    if (point_window_) {
        RECT actual{};
        if (GetTickCount64() >= point_until_ || GetForegroundWindow() != point_foreground_ ||
            !IsWindowVisible(point_window_) || IsIconic(point_window_) ||
            (point_foreground_ != point_window_ && GetAncestor(WindowFromPoint(point_target_), GA_ROOT) != point_window_) || !GetWindowRect(point_window_, &actual) ||
            !EqualRect(&actual, &point_window_bounds_)) {
#ifndef NDEBUG
            log::info(GetTickCount64() >= point_until_ ? "pointing: hold finished" : "pointing: target lost");
#endif
            point_window_ = nullptr;
            set_caption(L"");
            if (!indicator_enabled_ && commands_.empty()) return;
        }
    }
    const POINT anchor = point_window_ ? point_target_ : cursor;
    HMONITOR monitor = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(monitor, &info)) return;
    const bool taskbar_target = point_window_ && point_foreground_ != point_window_;
    const RECT& area = taskbar_target ? info.rcMonitor : info.rcWork;
    RECT previous{};
    GetWindowRect(hwnd_, &previous);
    const bool moved = !EqualRect(&previous, &area);
    const auto offset = [](LONG pos, LONG span) {
        const LONG delta = pos + kIndicatorOffsetPixels + 18 < span ? kIndicatorOffsetPixels : -kIndicatorOffsetPixels;
        return std::clamp(pos + delta, 18L, std::max(18L, span - 18));
    };
    indicator_target_.x = point_window_
        ? (taskbar_target ? anchor.x - area.left :
            std::clamp(anchor.x - area.left, 18L, std::max(18L, area.right - area.left - 18)))
        : offset(cursor.x - area.left, area.right - area.left);
    indicator_target_.y = point_window_
        ? (taskbar_target ? anchor.y - area.top :
            std::clamp(anchor.y - area.top, 18L, std::max(18L, area.bottom - area.top - 18)))
        : offset(cursor.y - area.top, area.bottom - area.top);
    if (moved || !indicator_positioned_ || !IsWindowVisible(hwnd_)) {
        indicator_ = indicator_target_;
        indicator_positioned_ = true;
    }
    const HWND foreground = GetForegroundWindow();
    if (moved || !IsWindowVisible(hwnd_) || foreground != foreground_) {
        SetWindowPos(hwnd_, HWND_TOPMOST, area.left, area.top, area.right - area.left, area.bottom - area.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        foreground_ = foreground;
    }
}

void OverlayWindow::smooth_indicator() {
    if (!indicator_positioned_) return;
    const auto smooth = [](LONG& current, LONG target) {
        const LONG delta = target - current;
        if (delta == 0) return;
        const LONG step = delta / 2;
        current += step == 0 ? (delta > 0 ? 1 : -1) : step;
    };
    smooth(indicator_.x, indicator_target_.x);
    smooth(indicator_.y, indicator_target_.y);
}

void OverlayWindow::destroy() {
    if (hwnd_ && animation_timer_running_) KillTimer(hwnd_, kAnimationTimer);
    animation_timer_running_ = false;
    discard_target();
    factory_.Reset();
    text_format_.Reset();
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

LRESULT CALLBACK OverlayWindow::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<OverlayWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->handle(message, wparam, lparam) : DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT OverlayWindow::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_PAINT: {
            PAINTSTRUCT paint_struct{};
            HDC dc = BeginPaint(hwnd_, &paint_struct);
            if (dc) paint(dc, paint_struct.rcPaint);
            EndPaint(hwnd_, &paint_struct);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_SIZE: InvalidateRect(hwnd_, nullptr, FALSE); return 0;
        case WM_TIMER:
            if (wparam == kAnimationTimer) {
                const ULONGLONG now = GetTickCount64();
                const bool caption_animating = !caption_.empty() && now < caption_collapse_until_;
                if (indicator_enabled_ || point_window_ || caption_animating) {
                    invalidate_indicator();
                    update_indicator();
                    smooth_indicator();
                    invalidate_indicator();
                }
                if (!caption_animating && !caption_.empty()) {
                    invalidate_indicator();
                    caption_.clear();
                    if (commands_.empty() && !indicator_enabled_ && !point_window_) ShowWindow(hwnd_, SW_HIDE);
                }
                for (const auto& command : commands_) {
                    if (const auto* pulse = std::get_if<overlay::Pulse>(&command)) {
                        const LONG extent = static_cast<LONG>(std::ceil(pulse->radius * 2)) + 4;
                        const LONG x = static_cast<LONG>(pulse->x), y = static_cast<LONG>(pulse->y);
                        const RECT area{x - extent, y - extent, x + extent, y + extent};
                        InvalidateRect(hwnd_, &area, FALSE);
                    }
                }
                update_animation_timer();
            }
            return 0;
        case WM_NCHITTEST: return HTTRANSPARENT;
        default: break;
    }
    return DefWindowProcW(hwnd_, message, wparam, lparam);
}

}  // namespace buddy
