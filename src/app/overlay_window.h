#pragma once

#include <vector>

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include "core/overlay_commands.h"
#include "core/theme.h"

namespace buddy {

class OverlayWindow {
public:
    OverlayWindow(HINSTANCE instance, const theme::Theme& theme);
    ~OverlayWindow();

    OverlayWindow(const OverlayWindow&) = delete;
    OverlayWindow& operator=(const OverlayWindow&) = delete;

    bool create();
    void destroy();
    void set_commands(std::vector<overlay::Command> commands);
    void clear();
    void set_indicator(bool enabled);
    void set_listening(bool listening);
    // Screen coordinates; the companion moves, never the system cursor.
    bool point_at(HWND window, const RECT& observed_window, POINT target, std::wstring caption,
                  DWORD hold_ms = 8000, HWND taskbar_reference_foreground = nullptr);
    void return_to_cursor();
    void set_caption(std::wstring text, DWORD duration_ms = 5000);
    void set_palette(std::string ring, std::string dot, std::string caption);
    void set_theme(const theme::Theme& theme);
    HWND hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK window_proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(UINT, WPARAM, LPARAM);
    bool create_device();
    void paint(HDC dc, const RECT& area);
    void discard_target();
    void invalidate_indicator();
    void update_indicator_visibility();
    void update_indicator();
    void smooth_indicator();
    void update_animation_timer();
    bool has_pulsing_commands() const;

    HINSTANCE instance_;
    const theme::Theme* theme_;
    std::string ring_color_;
    std::string dot_color_;
    std::string caption_color_;
    HWND hwnd_ = nullptr;
    HWND foreground_ = nullptr;
    std::vector<overlay::Command> commands_;
    bool indicator_enabled_ = false;
    bool manual_indicator_ = false;
    bool listening_ = false;
    bool animation_timer_running_ = false;
    HWND point_window_ = nullptr;
    HWND point_foreground_ = nullptr;
    RECT point_window_bounds_{};
    POINT point_target_{};
    ULONGLONG point_until_ = 0;
#ifndef NDEBUG
    bool point_paint_reported_ = false;
#endif
    POINT indicator_{};
    POINT indicator_target_{};
    bool indicator_positioned_ = false;
    std::wstring caption_;
    ULONGLONG caption_started_ = 0;
    ULONGLONG caption_until_ = 0;
    ULONGLONG caption_collapse_until_ = 0;
    Microsoft::WRL::ComPtr<ID2D1Factory> factory_;
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> render_target_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_, ring_brush_, dot_brush_, text_brush_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> backdrop_brush_, label_brush_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format_;
    bool paint_error_logged_ = false;
};

}  // namespace buddy
