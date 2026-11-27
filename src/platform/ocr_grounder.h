#pragma once

#include "core/element_grounding.h"

// OCR-based element grounder.
//
// Runs Windows.Media.Ocr on the captured frame and returns each recognised word
// (or line, depending on granularity) as a GroundedElement with source="ocr".
//
// Falls back gracefully: if OCR is unavailable or the frame is null, it returns
// an empty element list (not an error) so the guidance loop can continue with
// whatever UIA already found.
//
// Requires: windowsapp.lib (already linked by buddy_platform for WinRT).

namespace buddy::grounding {

class OcrGrounder final : public IElementGrounder {
public:
    OcrGrounder();
    ~OcrGrounder() override = default;

    // IElementGrounder
    GroundingResult ground(
        void*                hwnd,
        const unsigned char* frame_bgra,
        int                  frame_width,
        int                  frame_height,
        int                  frame_stride
    ) override;
};

}  // namespace buddy::grounding
