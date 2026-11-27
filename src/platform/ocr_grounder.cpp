#include "platform/ocr_grounder.h"

#include <string>
#include <vector>

// WinRT headers for Windows.Media.Ocr and Windows.Graphics.Imaging.
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.Streams.h>

#include "core/log.h"

// Linked via windowsapp.lib (already in buddy_platform target_link_libraries).

namespace buddy::grounding {

namespace winrt_ocr = winrt::Windows::Media::Ocr;
namespace winrt_img = winrt::Windows::Graphics::Imaging;
namespace winrt_streams = winrt::Windows::Storage::Streams;

OcrGrounder::OcrGrounder() = default;

GroundingResult OcrGrounder::ground(
    void*                /*hwnd*/,
    const unsigned char* frame_bgra,
    int                  frame_width,
    int                  frame_height,
    int                  frame_stride)
{
    GroundingResult result;

    if (!frame_bgra || frame_width <= 0 || frame_height <= 0) {
        // No frame — return empty set so UIA results are still used.
        return result;
    }

    // Check OCR availability.
    if (!winrt_ocr::OcrEngine::IsLanguageSupported(winrt::Windows::Globalization::Language(L"en"))) {
        // No OCR language pack; silently return nothing.
        return result;
    }

    try {
        winrt_ocr::OcrEngine engine = winrt_ocr::OcrEngine::TryCreateFromUserProfileLanguages();
        if (!engine) {
            // No suitable engine — not a hard error, just no OCR results.
            return result;
        }

        // --- Build a SoftwareBitmap from the BGRA8 frame. ---
        // Pack rows into a contiguous buffer (tightly packed, no extra stride).
        std::vector<uint8_t> tight(static_cast<std::size_t>(frame_width) * frame_height * 4);
        for (int row = 0; row < frame_height; ++row) {
            const uint8_t* src = frame_bgra + static_cast<std::ptrdiff_t>(row) * frame_stride;
            uint8_t* dst = tight.data() + static_cast<std::ptrdiff_t>(row) * frame_width * 4;
            std::memcpy(dst, src, static_cast<std::size_t>(frame_width) * 4);
        }

        // Write pixel data into a DataWriter and detach as IBuffer.
        winrt_streams::DataWriter writer;
        writer.WriteBytes(winrt::array_view<const uint8_t>(tight.data(),
                                                           tight.data() + tight.size()));
        winrt_streams::IBuffer buf = writer.DetachBuffer();

        // Create SoftwareBitmap from buffer directly.
        winrt_img::SoftwareBitmap bmp = winrt_img::SoftwareBitmap::CreateCopyFromBuffer(
            buf,
            winrt_img::BitmapPixelFormat::Bgra8,
            static_cast<int32_t>(frame_width),
            static_cast<int32_t>(frame_height),
            winrt_img::BitmapAlphaMode::Premultiplied);

        // Run OCR (blocking — this is called from a worker thread).
        winrt_ocr::OcrResult ocr_result = engine.RecognizeAsync(bmp).get();

        // Map OcrLine/OcrWord → GroundedElement.
        int next_id = 1;
        for (auto const& line : ocr_result.Lines()) {
            for (auto const& word : line.Words()) {
                auto bounds = word.BoundingRect();
                GroundedElement ge;
                ge.id     = next_id++;
                ge.label  = winrt::to_string(word.Text());
                ge.x      = static_cast<int>(bounds.X);
                ge.y      = static_cast<int>(bounds.Y);
                ge.width  = static_cast<int>(bounds.Width);
                ge.height = static_cast<int>(bounds.Height);
                ge.source  = "ocr";
                ge.control = "";
                result.elements.push_back(std::move(ge));
            }
        }
    } catch (const winrt::hresult_error& ex) {
        log::warn("OcrGrounder: WinRT error: " + winrt::to_string(ex.message()));
        // Return whatever we managed to collect.
    } catch (...) {
        log::warn("OcrGrounder: unknown exception");
    }

    return result;
}

}  // namespace buddy::grounding
