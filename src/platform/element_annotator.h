#pragma once

#include <string>
#include <vector>

#include "core/element_grounding.h"

// Draws numbered bounding boxes on a copy of the captured frame, then encodes it
// as a PNG and returns a base64 string ready to send to the vision model.
//
// The annotation style:
//   - Semi-transparent coloured rectangle over each element
//   - Small coloured chip in the top-left corner with the element's ID number
//   - Each element gets a colour from a fixed palette (cycles on overflow)
//
// Uses GDI+ — available on every Windows 10+ machine; linked via gdiplus.lib in buddy_platform.

namespace buddy::grounding {

struct AnnotatorConfig {
    int   label_font_size = 11;        // pt
    bool  fill_rect       = true;      // semi-transparent fill inside the box
    float fill_alpha      = 0.20f;     // 0..1
    bool  draw_border     = true;
    int   border_width_px = 2;
};

// Annotate `frame` (BGRA8) with the elements in `elements`.
// Returns the annotated image as a base64-encoded PNG, or an empty string on error.
std::string annotate_elements(
    const unsigned char*                  frame_bgra,
    int                                   frame_width,
    int                                   frame_height,
    int                                   frame_stride,
    const std::vector<GroundedElement>&   elements,
    const AnnotatorConfig&                cfg = {});

}  // namespace buddy::grounding
