#include "platform/uia_grounder.h"

#include <string>
#include <vector>

// UIAutomation headers must come before windows.h guards fire.
#include <windows.h>
#include <ole2.h>
#include <oleacc.h>
#include <UIAutomation.h>

#include "core/log.h"

// Link: uiautomationcore.lib  (added to buddy_platform in CMakeLists.txt)
#pragma comment(lib, "uiautomationcore.lib")

namespace buddy::grounding {

// ---- helpers ---------------------------------------------------------------

static std::string narrow(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, out.data(), len, nullptr, nullptr);
    return out;
}

// Map a UIA control type ID to a readable string.  Only common ones listed.
static std::string control_name(CONTROLTYPEID id) {
    switch (id) {
        case UIA_ButtonControlTypeId:        return "Button";
        case UIA_EditControlTypeId:          return "Edit";
        case UIA_TextControlTypeId:          return "Text";
        case UIA_ListControlTypeId:          return "List";
        case UIA_ListItemControlTypeId:      return "ListItem";
        case UIA_MenuControlTypeId:          return "Menu";
        case UIA_MenuItemControlTypeId:      return "MenuItem";
        case UIA_ComboBoxControlTypeId:      return "ComboBox";
        case UIA_CheckBoxControlTypeId:      return "CheckBox";
        case UIA_RadioButtonControlTypeId:   return "RadioButton";
        case UIA_TabControlTypeId:           return "Tab";
        case UIA_TabItemControlTypeId:       return "TabItem";
        case UIA_TreeControlTypeId:          return "Tree";
        case UIA_TreeItemControlTypeId:      return "TreeItem";
        case UIA_HyperlinkControlTypeId:     return "Link";
        case UIA_ImageControlTypeId:         return "Image";
        case UIA_ToolBarControlTypeId:       return "ToolBar";
        case UIA_StatusBarControlTypeId:     return "StatusBar";
        case UIA_SliderControlTypeId:        return "Slider";
        case UIA_ProgressBarControlTypeId:   return "ProgressBar";
        case UIA_WindowControlTypeId:        return "Window";
        case UIA_PaneControlTypeId:          return "Pane";
        case UIA_GroupControlTypeId:         return "Group";
        case UIA_DocumentControlTypeId:      return "Document";
        default:                             return "Other";
    }
}

// ---- UiaGrounder -----------------------------------------------------------

UiaGrounder::UiaGrounder() {
    // CoInitialize must have been called on this thread before constructing UiaGrounder.
    IUIAutomation* automation = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_IUIAutomation,
                                  reinterpret_cast<void**>(&automation));
    if (FAILED(hr)) {
        log::warn("UiaGrounder: CoCreateInstance failed hr=" + std::to_string(hr));
        automation_ = nullptr;
    } else {
        automation_ = automation;
    }
}

UiaGrounder::~UiaGrounder() {
    if (automation_) {
        reinterpret_cast<IUIAutomation*>(automation_)->Release();
        automation_ = nullptr;
    }
}

GroundingResult UiaGrounder::ground(
    void*                hwnd_void,
    const unsigned char* /*frame_bgra*/,
    int                  /*frame_width*/,
    int                  /*frame_height*/,
    int                  /*frame_stride*/)
{
    GroundingResult result;

    if (!automation_) {
        result.error = "UIA not initialised";
        return result;
    }

    auto* automation = reinterpret_cast<IUIAutomation*>(automation_);
    HWND hwnd = static_cast<HWND>(hwnd_void);

    IUIAutomationElement* root = nullptr;
    HRESULT hr;
    if (hwnd) {
        hr = automation->ElementFromHandle(hwnd, &root);
    } else {
        hr = automation->GetRootElement(&root);
    }

    if (FAILED(hr) || !root) {
        result.error = "UIA: could not get root element hr=" + std::to_string(hr);
        return result;
    }

    int next_id = 1;
    walk(root, next_id, result.elements);
    root->Release();

    return result;
}

void UiaGrounder::walk(void* elem_void, int& next_id, std::vector<GroundedElement>& out) {
    // Limit total elements to avoid runaway on complex apps (e.g. IDE with thousands of tokens).
    constexpr int kMaxElements = 500;
    if (next_id > kMaxElements) return;

    auto* elem = reinterpret_cast<IUIAutomationElement*>(elem_void);
    auto* automation = reinterpret_cast<IUIAutomation*>(automation_);

    // Skip if invisible.
    BOOL is_offscreen = FALSE;
    if (SUCCEEDED(elem->get_CurrentIsOffscreen(&is_offscreen)) && is_offscreen) return;

    // Get bounding rect — skip zero-area elements.
    RECT rect{};
    if (FAILED(elem->get_CurrentBoundingRectangle(&rect))) return;
    int w = rect.right - rect.left;
    int h = rect.bottom - rect.top;
    if (w <= 0 || h <= 0) return;

    // Get name.
    BSTR name_bstr = nullptr;
    std::string label;
    if (SUCCEEDED(elem->get_CurrentName(&name_bstr)) && name_bstr) {
        label = narrow(name_bstr);
        SysFreeString(name_bstr);
    }

    // Get control type.
    CONTROLTYPEID ct_id = UIA_CustomControlTypeId;
    elem->get_CurrentControlType(&ct_id);
    std::string ct = control_name(ct_id);

    // Record elements that have a name or are interactive controls.
    bool has_name = !label.empty();
    bool interactive = (ct_id == UIA_ButtonControlTypeId ||
                        ct_id == UIA_EditControlTypeId   ||
                        ct_id == UIA_ComboBoxControlTypeId ||
                        ct_id == UIA_CheckBoxControlTypeId ||
                        ct_id == UIA_RadioButtonControlTypeId ||
                        ct_id == UIA_HyperlinkControlTypeId ||
                        ct_id == UIA_MenuItemControlTypeId  ||
                        ct_id == UIA_ListItemControlTypeId  ||
                        ct_id == UIA_TabItemControlTypeId   ||
                        ct_id == UIA_TreeItemControlTypeId  ||
                        ct_id == UIA_SliderControlTypeId);

    if (has_name || interactive) {
        GroundedElement ge;
        ge.id      = next_id++;
        ge.label   = has_name ? label : ct;
        ge.x       = rect.left;
        ge.y       = rect.top;
        ge.width   = w;
        ge.height  = h;
        ge.source  = "uia";
        ge.control = ct;
        out.push_back(std::move(ge));
    }

    // Recurse into children.
    IUIAutomationCondition* true_cond = nullptr;
    if (FAILED(automation->CreateTrueCondition(&true_cond)) || !true_cond) return;

    IUIAutomationElementArray* children = nullptr;
    if (SUCCEEDED(elem->FindAll(TreeScope_Children, true_cond, &children)) && children) {
        int count = 0;
        children->get_Length(&count);
        for (int i = 0; i < count && next_id <= kMaxElements; ++i) {
            IUIAutomationElement* child = nullptr;
            if (SUCCEEDED(children->GetElement(i, &child)) && child) {
                walk(child, next_id, out);
                child->Release();
            }
        }
        children->Release();
    }
    true_cond->Release();
}

}  // namespace buddy::grounding
