#pragma once

#include <span>
#include <string>
#include <vector>

// Element grounding: maps visible UI elements to numbered IDs so the model can say
// "click element 7" instead of guessing pixel coordinates.
//
// Three grounding layers, tried in priority order:
//   1. UI Automation (UIA)  — fastest, most reliable, works for most Win32/WPF/WinUI apps
//   2. OCR                  — text boxes with bounding rects for apps that bypass UIA
//   3. Vision (future)      — full visual understanding; placeholder here
//
// All three produce the same GroundedElement type so the guidance loop is layer-agnostic.

namespace buddy::grounding {

// A single UI element that has been identified and assigned a stable ID for the current frame.
struct GroundedElement {
    int    id     = 0;      // 1-based, assigned during the grounding run; stable within a frame
    std::string label;      // human-readable name: UIA Name, OCR text, or vision description
    int    x      = 0;      // screen coordinates (pixels), top-left corner
    int    y      = 0;
    int    width  = 0;
    int    height = 0;
    std::string source;     // "uia" | "ocr" | "vision"
    std::string control;    // UIA control type ("Button", "Edit", …) or empty for OCR/vision
};

// All elements found on a single grounding pass, plus the annotated image ready for the model.
struct GroundingResult {
    std::vector<GroundedElement> elements;
    // PNG image with numbered boxes drawn on it, base64-encoded — send this to the vision model.
    std::string annotated_png_b64;
    std::string error;      // non-empty if the grounding layer failed completely

    bool ok() const { return error.empty(); }
};

struct PixelRect {
    int x = 0, y = 0, width = 0, height = 0;
    bool operator==(const PixelRect&) const = default;
};

// Pixels in a cropped/scaled frame map to this screen-space rectangle.
// Produce IDs for one observation only. UIA boxes are already screen-relative;
// OCR and vision boxes are frame-relative. Reject out-of-crop and malformed boxes.
std::vector<GroundedElement> merge_observation(PixelRect crop_on_screen, int image_width, int image_height,
    std::span<const GroundedElement> uia, std::span<const GroundedElement> ocr,
    std::span<const GroundedElement> vision = {});

// Abstract grounder interface. Each grounding layer implements this.
// Implementations live in src/platform/ because they call Windows APIs.
class IElementGrounder {
public:
    virtual ~IElementGrounder() = default;

    // Ground the target window and return all discovered elements.
    // `hwnd`         — the window to inspect (NULL = whole desktop)
    // `frame_bgra`   — raw BGRA8 pixel data from the latest WGC frame; some layers ignore it
    // `frame_width`, `frame_height` — dimensions of frame_bgra
    // `frame_stride` — bytes per row
    virtual GroundingResult ground(
        void*                 hwnd,          // HWND, void* so the header stays Windows-free
        const unsigned char*  frame_bgra,
        int                   frame_width,
        int                   frame_height,
        int                   frame_stride
    ) = 0;
};

}  // namespace buddy::grounding
