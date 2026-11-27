#include "platform/element_annotator.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// GDI+ for drawing; Wincodecsdk / IWICImagingFactory for PNG encoding.
#include <windows.h>
#include <ole2.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include "core/log.h"

// base64 encoding
static std::string b64_encode(const unsigned char* data, std::size_t len) {
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (std::size_t i = 0; i < len; i += 3) {
        unsigned char b0 = data[i];
        unsigned char b1 = (i + 1 < len) ? data[i + 1] : 0;
        unsigned char b2 = (i + 2 < len) ? data[i + 2] : 0;
        out += kAlphabet[(b0 >> 2) & 0x3f];
        out += kAlphabet[((b0 & 0x03) << 4) | ((b1 >> 4) & 0x0f)];
        out += (i + 1 < len) ? kAlphabet[((b1 & 0x0f) << 2) | ((b2 >> 6) & 0x03)] : '=';
        out += (i + 2 < len) ? kAlphabet[b2 & 0x3f] : '=';
    }
    return out;
}

namespace buddy::grounding {

// --- palette ----------------------------------------------------------------

struct Colour { BYTE r, g, b; };

static constexpr Colour kPalette[] = {
    {220,  60,  60},   // red
    { 60, 180,  60},   // green
    { 60, 100, 220},   // blue
    {220, 160,  20},   // amber
    {160,  60, 220},   // purple
    { 20, 190, 190},   // teal
    {230, 100,  30},   // orange
    {160, 220,  40},   // lime
};
static constexpr int kPaletteSize = static_cast<int>(std::size(kPalette));

static Colour pick(int element_id) {
    return kPalette[(element_id - 1) % kPaletteSize];
}

// --- GDI+ RAII helpers ------------------------------------------------------

struct GdiplusScope {
    ULONG_PTR token = 0;
    bool ok = false;

    GdiplusScope() {
        Gdiplus::GdiplusStartupInput in;
        ok = (Gdiplus::GdiplusStartup(&token, &in, nullptr) == Gdiplus::Ok);
    }
    ~GdiplusScope() {
        if (ok) Gdiplus::GdiplusShutdown(token);
    }
};

// Get the CLSID for a GDI+ image encoder by MIME type (e.g. L"image/png").
static bool get_encoder_clsid(const WCHAR* mime, CLSID* out) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buf(size);
    auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, codecs);
    for (UINT i = 0; i < num; ++i) {
        if (std::wcscmp(codecs[i].MimeType, mime) == 0) {
            *out = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

// --- annotate_elements ------------------------------------------------------

std::string annotate_elements(
    const unsigned char*                  frame_bgra,
    int                                   frame_width,
    int                                   frame_height,
    int                                   frame_stride,
    const std::vector<GroundedElement>&   elements,
    const AnnotatorConfig&                cfg)
{
    if (!frame_bgra || frame_width <= 0 || frame_height <= 0) return {};

    // Start GDI+ for this call (safe to nest: each scope is paired).
    GdiplusScope gdiplus;
    if (!gdiplus.ok) {
        log::warn("annotate_elements: GDI+ startup failed");
        return {};
    }

    // Create a 32-bpp ARGB bitmap and copy the frame into it.
    // GDI+ Bitmap expects the pixels to be in BGRA order (which is what we have).
    Gdiplus::Bitmap bmp(frame_width, frame_height, PixelFormat32bppARGB);
    {
        Gdiplus::BitmapData bmd;
        Gdiplus::Rect full(0, 0, frame_width, frame_height);
        if (bmp.LockBits(&full, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bmd)
            != Gdiplus::Ok) {
            log::warn("annotate_elements: LockBits failed");
            return {};
        }

        for (int row = 0; row < frame_height; ++row) {
            const BYTE* src = frame_bgra + static_cast<std::ptrdiff_t>(row) * frame_stride;
            BYTE* dst = static_cast<BYTE*>(bmd.Scan0) +
                        static_cast<std::ptrdiff_t>(row) * bmd.Stride;
            std::memcpy(dst, src, static_cast<std::size_t>(frame_width) * 4);
        }
        bmp.UnlockBits(&bmd);
    }

    // Draw onto the bitmap.
    {
        Gdiplus::Graphics g(&bmp);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        Gdiplus::FontFamily font_family(L"Segoe UI");
        Gdiplus::Font label_font(&font_family,
                                 static_cast<Gdiplus::REAL>(cfg.label_font_size),
                                 Gdiplus::FontStyleBold,
                                 Gdiplus::UnitPoint);
        Gdiplus::StringFormat fmt;
        fmt.SetAlignment(Gdiplus::StringAlignmentNear);
        fmt.SetLineAlignment(Gdiplus::StringAlignmentNear);

        for (const GroundedElement& el : elements) {
            Colour c = pick(el.id);

            // Clamp bounding rect to image.
            int x  = std::max(0, el.x);
            int y  = std::max(0, el.y);
            int x2 = std::min(frame_width,  el.x + el.width);
            int y2 = std::min(frame_height, el.y + el.height);
            int w  = x2 - x;
            int h  = y2 - y;
            if (w <= 0 || h <= 0) continue;

            Gdiplus::RectF rect_f(static_cast<float>(x),  static_cast<float>(y),
                                  static_cast<float>(w),  static_cast<float>(h));

            // Semi-transparent fill.
            if (cfg.fill_rect) {
                BYTE alpha = static_cast<BYTE>(cfg.fill_alpha * 255.0f);
                Gdiplus::SolidBrush fill(Gdiplus::Color(alpha, c.r, c.g, c.b));
                g.FillRectangle(&fill, rect_f);
            }

            // Border.
            if (cfg.draw_border) {
                Gdiplus::Pen pen(Gdiplus::Color(230, c.r, c.g, c.b),
                                 static_cast<float>(cfg.border_width_px));
                g.DrawRectangle(&pen, rect_f);
            }

            // Label chip: small filled box in the top-left corner with the element number.
            std::wstring id_str = std::to_wstring(el.id);
            Gdiplus::RectF chip(static_cast<float>(x), static_cast<float>(y), 26.0f, 18.0f);
            Gdiplus::SolidBrush chip_fill(Gdiplus::Color(230, c.r, c.g, c.b));
            g.FillRectangle(&chip_fill, chip);

            Gdiplus::SolidBrush text_brush(Gdiplus::Color(255, 255, 255, 255));
            Gdiplus::RectF text_rect(static_cast<float>(x) + 2.0f,
                                     static_cast<float>(y) + 1.0f,
                                     24.0f, 17.0f);
            g.DrawString(id_str.c_str(), -1, &label_font, text_rect, &fmt, &text_brush);
        }
    }

    // Encode to PNG via GDI+ into an IStream, then read the bytes out.
    CLSID png_clsid{};
    if (!get_encoder_clsid(L"image/png", &png_clsid)) {
        log::warn("annotate_elements: PNG encoder not found");
        return {};
    }

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || !stream) {
        log::warn("annotate_elements: CreateStreamOnHGlobal failed");
        return {};
    }

    if (bmp.Save(stream, &png_clsid) != Gdiplus::Ok) {
        stream->Release();
        log::warn("annotate_elements: Bitmap::Save failed");
        return {};
    }

    // Read the PNG bytes from the stream.
    LARGE_INTEGER seek{};
    stream->Seek(seek, STREAM_SEEK_SET, nullptr);

    STATSTG stat{};
    stream->Stat(&stat, STATFLAG_NONAME);
    std::size_t byte_count = static_cast<std::size_t>(stat.cbSize.QuadPart);

    std::vector<unsigned char> png_bytes(byte_count);
    ULONG actually_read = 0;
    stream->Read(png_bytes.data(), static_cast<ULONG>(byte_count), &actually_read);
    stream->Release();

    if (actually_read == 0) return {};

    return b64_encode(png_bytes.data(), actually_read);
}

}  // namespace buddy::grounding
