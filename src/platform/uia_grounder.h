#pragma once

#include "core/element_grounding.h"

// UIA-based element grounder.
//
// Walks the UI Automation tree of the target window and collects every visible,
// on-screen element that has a name and a non-zero bounding rect. Each element is
// assigned a sequential ID starting at 1.
//
// Requires: uiautomationcore.lib (linked by buddy_platform).

namespace buddy::grounding {

class UiaGrounder final : public IElementGrounder {
public:
    UiaGrounder();
    ~UiaGrounder() override;

    // IElementGrounder
    GroundingResult ground(
        void*                hwnd,
        const unsigned char* frame_bgra,
        int                  frame_width,
        int                  frame_height,
        int                  frame_stride
    ) override;

private:
    // IUIAutomation COM object; held as void* so the header does not pull in UIAutomation.h.
    void* automation_ = nullptr;   // IUIAutomation*, AddRef'd in ctor, Released in dtor

    // Walk the UIA tree rooted at `element` (void* = IUIAutomationElement*) and append
    // grounded elements. `next_id` is incremented for each appended element.
    void walk(void* element, int& next_id, std::vector<GroundedElement>& out);
};

}  // namespace buddy::grounding
