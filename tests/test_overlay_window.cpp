#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include "app/overlay_window.h"
#include "core/pointer_lesson.h"

namespace {
// Count the ring's chosen colour anywhere inside the overlay, independent of cursor
// movement, DPI, monitor origin, and the side on which the edge offset places it.
bool has_red_ring(HWND hwnd) {
    RECT bounds{};
    GetClientRect(hwnd, &bounds);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = bounds.right;
    info.bmiHeader.biHeight = -bounds.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    HDC source = GetDC(hwnd);
    HDC buffer = CreateCompatibleDC(source);
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(source, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(buffer, bitmap);
    bool found = false;
    if (bits && BitBlt(buffer, 0, 0, bounds.right, bounds.bottom, source, 0, 0, SRCCOPY)) {
        GdiFlush();
        const auto* pixels = static_cast<const DWORD*>(bits);
        const auto count = static_cast<size_t>(bounds.right) * bounds.bottom;
        found = std::count_if(pixels, pixels + count, [](DWORD p) { return (p & 0xffffff) == 0xff0000; }) > 20;
    }
    SelectObject(buffer, old);
    DeleteObject(bitmap);
    DeleteDC(buffer);
    ReleaseDC(hwnd, source);
    return found;
}
}

TEST_CASE("the lesson moves the visible pointer arrow and updates the target value", "[.overlay-window][.lesson-display]") {
    using namespace buddy;
    OverlayWindow window(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(window.create());
    const auto steps = lesson::prepare_pointer("int apples=3, pears=5; int* p=&apples; p=&pears; *p=8;");
    REQUIRE(steps.size() == 3);
    const auto region = [&](int x, int y, int width, int height) {
        std::vector<COLORREF> pixels;
        HDC dc = GetDC(window.hwnd());
        for (int row=0; row<height; ++row)
            for (int col=0; col<width; ++col) pixels.push_back(GetPixel(dc,x+col,y+row));
        ReleaseDC(window.hwnd(),dc);
        return pixels;
    };
    auto show = [&](size_t index) {
        window.set_commands(lesson::draw_pointer(steps[index].memory));
        UpdateWindow(window.hwnd());
    };
    show(0);
    REQUIRE(IsWindowVisible(window.hwnd()));
    CHECK((GetWindowLongPtrW(window.hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);
    const auto first_arrow = region(276,109,14,17);
    const auto second_empty = region(276,168,14,17);
    const auto old_value = region(301,176,18,23);
    REQUIRE(first_arrow != second_empty);
    show(1);
    CHECK(region(276,109,14,17) == second_empty);
    CHECK(region(276,168,14,17) != second_empty);
    CHECK(region(301,176,18,23) == old_value);
    show(2);
    CHECK(region(301,176,18,23) != old_value);
    window.set_commands({});
    CHECK_FALSE(IsWindowVisible(window.hwnd()));
}

// This exercises a real layered window. Read only Buddy's own paint surface.
TEST_CASE("overlay paints the demo and keeps the manual ring after listening", "[.overlay-window]") {
    using namespace buddy;
    OverlayWindow overlay(GetModuleHandleW(nullptr), theme::builtin_theme());
    REQUIRE(overlay.create());
    const HWND hwnd = overlay.hwnd();
    overlay.set_palette("#ff0000", "#ffffff", "#ffffff");
    overlay.set_indicator(true);
    overlay.set_listening(true);
    overlay.set_listening(false);
    REQUIRE(IsWindowVisible(hwnd));
    UpdateWindow(hwnd);
    CHECK(has_red_ring(hwnd));
    overlay.set_commands({overlay::Highlight{45, 45, 75, 50}});
    UpdateWindow(hwnd);

    const auto pixel = [hwnd](int x, int y) {
        const HDC dc = GetDC(hwnd);
        const COLORREF value = GetPixel(dc, x, y);
        ReleaseDC(hwnd, dc);
        return value;
    };
    const auto background = pixel(60, 75);
    CHECK(background == RGB(0, 0, 0));
    const auto outline = pixel(60, 45);
    CHECK(outline != background);
    CHECK(outline != CLR_INVALID);
    // Repaint only part of the shape at a nonzero origin (the normal animation path).
    RECT part{55, 40, 70, 50};
    InvalidateRect(hwnd, &part, FALSE);
    UpdateWindow(hwnd);
    CHECK(pixel(60, 45) == outline);
    auto alternate = theme::builtin_theme();
    alternate.overlay["highlight"] = "#00ff00";
    overlay.set_theme(alternate);
    UpdateWindow(hwnd);
    CHECK(pixel(60, 45) != outline);
    CHECK(has_red_ring(hwnd));
    overlay.set_theme(theme::builtin_theme());
    overlay.set_commands({});
    UpdateWindow(hwnd);
    CHECK(pixel(60, 45) == background);
    CHECK(IsWindowVisible(hwnd));
    overlay.clear();
    CHECK_FALSE(IsWindowVisible(hwnd));
    overlay.set_listening(true);
    CHECK(IsWindowVisible(hwnd));
    overlay.set_listening(false);
    CHECK_FALSE(IsWindowVisible(hwnd));
}
