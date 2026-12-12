#pragma once

#include <string_view>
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

    // Exact, case-insensitive accessibility label query scoped to one window.
    std::vector<GroundedElement> named_controls(void* hwnd, std::string_view label);
    // Bounded button labels, for local clarification after an exact lookup misses.
    std::vector<GroundedElement> hint_buttons(void* hwnd);
    // Read only the app buttons, or the system tray peers when looking for the clock.
    std::vector<GroundedElement> taskbar_apps(void* hwnd, bool clock = false);
    // Enumerate visible taskbar apps, Start, Search, and Clock controls on one Explorer bar.
    std::vector<GroundedElement> taskbar_controls(void* hwnd);

private:
    std::vector<GroundedElement> matching_controls(void* hwnd, int property, std::wstring_view value, int control_type = 0);
    // IUIAutomation COM object; held as void* so the header does not pull in UIAutomation.h.
    void* automation_ = nullptr;   // IUIAutomation*, AddRef'd in ctor, Released in dtor

    // Walk the UIA tree rooted at `element` (void* = IUIAutomationElement*) and append
    // grounded elements. `next_id` is incremented for each appended element.
    void walk(void* element, int& next_id, std::vector<GroundedElement>& out);
};

}  // namespace buddy::grounding
