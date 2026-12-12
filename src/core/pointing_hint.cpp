#include "core/pointing_hint.h"
#include "core/text.h"

namespace buddy::pointing {
namespace {
std::string comparison_key(std::string_view value) {
    if (value.find_first_of("\r\n\t") != std::string_view::npos) return {};
    value = text::trim_ascii(value);
    if (value.size() > 36) return {};
    std::string compact;
    bool letter = false;
    for (const unsigned char c : value) {
        if (c == ' ' || c == '-' || c == '_') continue;
        if (!text::is_ascii_alnum(c)) return {};
        if (c < '0' || c > '9') letter = true;
        compact.push_back(static_cast<char>(c));
    }
    return letter && compact.size() >= 6 ? text::to_lower_ascii(compact) : std::string{};
}

bool one_edit_or_same(std::string_view a, std::string_view b) {
    if (a.size() > b.size()) a.swap(b);
    if (b.size() - a.size() > 1) return false;
    const bool equal_length = a.size() == b.size();
    std::size_t i = 0;
    while (i < a.size() && a[i] == b[i]) ++i;
    if (i == a.size()) return true;
    if (!equal_length) return a.substr(i) == b.substr(i+1);
    if (a.substr(i+1) == b.substr(i+1)) return true;
    return i+1 < a.size() && a[i] == b[i+1] && a[i+1] == b[i] && a.substr(i+2) == b.substr(i+2);
}
}

std::optional<std::size_t> repeat_hint(std::string_view heard, std::span<const std::string> visible) {
    if (visible.size() > 128) return {};
    const auto key = comparison_key(heard);
    if (key.empty()) return {};
    std::optional<std::size_t> result;
    const auto exact = text::to_lower_ascii(text::trim_ascii(heard));
    for (std::size_t i = 0; i < visible.size(); ++i) {
        if (text::to_lower_ascii(text::trim_ascii(visible[i])) == exact) return {};
        const auto candidate = comparison_key(visible[i]);
        if (candidate.empty() || !one_edit_or_same(key, candidate)) continue;
        if (result) return {};
        result = i;
    }
    return result;
}
}