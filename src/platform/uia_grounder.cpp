#include "platform/uia_grounder.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

// UIAutomation headers must come before windows.h guards fire.
#include <windows.h>
#include <ole2.h>
#include <oleacc.h>
#include <UIAutomation.h>

#include "core/log.h"
#include "platform/win_text.h"

// Link: uiautomationcore.lib  (added to buddy_platform in CMakeLists.txt)
#pragma comment(lib, "uiautomationcore.lib")

namespace buddy::grounding {

// ---- helpers ---------------------------------------------------------------

static std::string narrow(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, ws, -1, out.data(), len, nullptr, nullptr) != len) return {};
    out.pop_back();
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

std::vector<GroundedElement> UiaGrounder::named_controls(void* hwnd, std::string_view label) {
    return matching_controls(hwnd, UIA_NamePropertyId, win::widen(label));
}

std::vector<GroundedElement> UiaGrounder::hint_buttons(void* hwnd) {
    return matching_controls(hwnd, UIA_ControlTypePropertyId, {}, UIA_ButtonControlTypeId);
}

std::vector<GroundedElement> UiaGrounder::taskbar_apps(void* hwnd, bool clock) {
    return matching_controls(hwnd, UIA_ClassNamePropertyId,
        clock ? L"SystemTray.OmniButton" : L"Taskbar.TaskListButtonAutomationPeer");
}

namespace {
IUIAutomationCondition* make_string_cond(IUIAutomation* automation, PROPERTYID prop, std::wstring_view value,
                                         bool ignore_case = false) {
    VARIANT var{};
    var.vt = VT_BSTR;
    var.bstrVal = SysAllocStringLen(value.data(), static_cast<UINT>(value.size()));
    IUIAutomationCondition* cond = nullptr;
    if (var.bstrVal) {
        automation->CreatePropertyConditionEx(
            prop, var, ignore_case ? PropertyConditionFlags_IgnoreCase : PropertyConditionFlags_None, &cond);
    }
    VariantClear(&var);
    return cond;
}

IUIAutomationCondition* make_int_cond(IUIAutomation* automation, PROPERTYID prop, int value) {
    VARIANT var{};
    var.vt = VT_I4;
    var.lVal = value;
    IUIAutomationCondition* cond = nullptr;
    automation->CreatePropertyCondition(prop, var, &cond);
    return cond;
}

IUIAutomationCondition* combine_and(IUIAutomation* automation, IUIAutomationCondition* a, IUIAutomationCondition* b) {
    IUIAutomationCondition* combined = nullptr;
    if (a && b) automation->CreateAndCondition(a, b, &combined);
    if (a) a->Release();
    if (b) b->Release();
    return combined;
}

std::string classify_taskbar_source(const std::wstring& cls, const std::wstring& aid,
                                    const std::wstring& name, CONTROLTYPEID type) {
    if (cls == L"Taskbar.TaskListButtonAutomationPeer") return "taskbar_app";
    if (cls == L"SystemTray.OmniButton") {
        if (name.size() >= 5 && _wcsnicmp(name.c_str(), L"Clock", 5) == 0 &&
            (name.size() == 5 || name[5] == L' ' || name[5] == L'\t' || name[5] == L'\r' || name[5] == L'\n')) {
            return "taskbar_clock";
        }
        return {};
    }
    if (aid == L"StartButton" || (type == UIA_ButtonControlTypeId && _wcsicmp(name.c_str(), L"Start") == 0)) {
        return "taskbar_start";
    }
    if (aid == L"SearchButton" || aid == L"SearchBox" ||
        ((type == UIA_ButtonControlTypeId || type == UIA_EditControlTypeId) &&
         (_wcsicmp(name.c_str(), L"Search") == 0 || _wcsicmp(name.c_str(), L"Type here to search") == 0))) {
        return "taskbar_search";
    }
    return {};
}
}  // namespace

std::vector<GroundedElement> UiaGrounder::taskbar_controls(void* hwnd) {
    std::vector<GroundedElement> result;
    if (!automation_ || !hwnd) return result;
    auto* automation = reinterpret_cast<IUIAutomation*>(automation_);
    IUIAutomationElement* root = nullptr;
    if (FAILED(automation->ElementFromHandle(static_cast<HWND>(hwnd), &root)) || !root) return result;

    std::vector<IUIAutomationCondition*> branches;
    auto add_branch = [&](IUIAutomationCondition* cond) {
        if (cond) branches.push_back(cond);
    };
    add_branch(make_string_cond(automation, UIA_ClassNamePropertyId, L"Taskbar.TaskListButtonAutomationPeer"));
    add_branch(make_string_cond(automation, UIA_ClassNamePropertyId, L"SystemTray.OmniButton"));
    add_branch(make_string_cond(automation, UIA_AutomationIdPropertyId, L"StartButton"));
    add_branch(make_string_cond(automation, UIA_AutomationIdPropertyId, L"SearchButton"));
    add_branch(make_string_cond(automation, UIA_AutomationIdPropertyId, L"SearchBox"));
    add_branch(combine_and(automation, make_int_cond(automation, UIA_ControlTypePropertyId, UIA_ButtonControlTypeId),
                           make_string_cond(automation, UIA_NamePropertyId, L"Start", true)));
    add_branch(combine_and(automation, make_int_cond(automation, UIA_ControlTypePropertyId, UIA_ButtonControlTypeId),
                           make_string_cond(automation, UIA_NamePropertyId, L"Search", true)));
    add_branch(combine_and(automation, make_int_cond(automation, UIA_ControlTypePropertyId, UIA_ButtonControlTypeId),
                           make_string_cond(automation, UIA_NamePropertyId, L"Type here to search", true)));
    add_branch(combine_and(automation, make_int_cond(automation, UIA_ControlTypePropertyId, UIA_EditControlTypeId),
                           make_string_cond(automation, UIA_NamePropertyId, L"Search", true)));
    add_branch(combine_and(automation, make_int_cond(automation, UIA_ControlTypePropertyId, UIA_EditControlTypeId),
                           make_string_cond(automation, UIA_NamePropertyId, L"Type here to search", true)));

    IUIAutomationCondition* query = nullptr;
    if (!branches.empty()) {
        automation->CreateOrConditionFromNativeArray(branches.data(), static_cast<int>(branches.size()), &query);
    }
    for (auto* cond : branches) cond->Release();

    IUIAutomationElementArray* matches = nullptr;
    if (query) {
        root->FindAll(TreeScope_Descendants, query, &matches);
        query->Release();
    }
    root->Release();
    if (!matches) return result;

    int count = 0;
    matches->get_Length(&count);
    const int limit = std::min(count, 256);
    for (int i = 0; i < limit; ++i) {
        IUIAutomationElement* item = nullptr;
        if (FAILED(matches->GetElement(i, &item)) || !item) continue;
        BOOL offscreen = TRUE;
        RECT rect{};
        BSTR name_bstr = nullptr;
        if (SUCCEEDED(item->get_CurrentIsOffscreen(&offscreen)) && !offscreen &&
            SUCCEEDED(item->get_CurrentBoundingRectangle(&rect)) && rect.right > rect.left && rect.bottom > rect.top &&
            SUCCEEDED(item->get_CurrentName(&name_bstr)) && name_bstr && *name_bstr) {
            BSTR cls_bstr = nullptr;
            BSTR aid_bstr = nullptr;
            item->get_CurrentClassName(&cls_bstr);
            item->get_CurrentAutomationId(&aid_bstr);
            CONTROLTYPEID type = UIA_CustomControlTypeId;
            item->get_CurrentControlType(&type);

            const std::wstring cls = cls_bstr ? cls_bstr : L"";
            const std::wstring aid = aid_bstr ? aid_bstr : L"";
            const std::wstring wname = name_bstr;
            const std::string source = classify_taskbar_source(cls, aid, wname, type);
            if (!source.empty()) {
                const int x = static_cast<int>(rect.left);
                const int y = static_cast<int>(rect.top);
                const int w = static_cast<int>(rect.right - rect.left);
                const int h = static_cast<int>(rect.bottom - rect.top);
                const bool dup = std::any_of(result.begin(), result.end(), [&](const GroundedElement& existing) {
                    return existing.x == x && existing.y == y && existing.width == w && existing.height == h &&
                           existing.source == source;
                });
                if (!dup) {
                    result.push_back({static_cast<int>(result.size() + 1), narrow(wname.c_str()),
                                      x, y, w, h, source, control_name(type)});
                }
            }
            SysFreeString(cls_bstr);
            SysFreeString(aid_bstr);
        }
        SysFreeString(name_bstr);
        item->Release();
    }
    matches->Release();
    return result;
}

std::vector<GroundedElement> UiaGrounder::matching_controls(void* hwnd, int property, std::wstring_view value, int control_type) {
    std::vector<GroundedElement> result;
    if (!automation_ || !hwnd) return result;
    auto* automation = reinterpret_cast<IUIAutomation*>(automation_);
    IUIAutomationElement* root = nullptr;
    if (FAILED(automation->ElementFromHandle(static_cast<HWND>(hwnd), &root)) || !root) return result;
    VARIANT cls{};
    IUIAutomationCondition* app_button = nullptr;
    if (control_type) {
        cls.vt = VT_I4;
        cls.lVal = control_type;
        automation->CreatePropertyCondition(property, cls, &app_button);
    } else {
        cls.vt = VT_BSTR;
        cls.bstrVal = SysAllocStringLen(value.data(), static_cast<UINT>(value.size()));
        if (cls.bstrVal) automation->CreatePropertyConditionEx(property, cls, PropertyConditionFlags_IgnoreCase, &app_button);
    }
    VariantClear(&cls);
    IUIAutomationElementArray* matches = nullptr;
    if (app_button) {
        root->FindAll(TreeScope_Descendants, app_button, &matches);
        app_button->Release();
    }
    root->Release();
    if (!matches) return result;
    int count = 0;
    matches->get_Length(&count);
    // Fail closed rather than selecting from a truncated set with potentially duplicate names.
    const int limit = control_type ? 64 : 256;
    for (int i = 0; count <= limit && i < count; ++i) {
        IUIAutomationElement* item = nullptr;
        if (FAILED(matches->GetElement(i, &item)) || !item) continue;
        BOOL offscreen = TRUE;
        RECT rect{};
        BSTR name = nullptr;
        if (SUCCEEDED(item->get_CurrentIsOffscreen(&offscreen)) && !offscreen &&
            SUCCEEDED(item->get_CurrentBoundingRectangle(&rect)) && rect.right > rect.left && rect.bottom > rect.top &&
            SUCCEEDED(item->get_CurrentName(&name)) && name) {
            CONTROLTYPEID type = UIA_CustomControlTypeId;
            item->get_CurrentControlType(&type);
            result.push_back({i + 1, narrow(name), static_cast<int>(rect.left), static_cast<int>(rect.top),
                static_cast<int>(rect.right - rect.left), static_cast<int>(rect.bottom - rect.top), "uia", control_name(type)});
        }
        SysFreeString(name);
        item->Release();
    }
    matches->Release();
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
