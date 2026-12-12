#pragma once
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace buddy::pointing {
// A hint is only for asking the user to repeat, never permission to place a ring.
// Returns an index only if exactly one safe visible label is close.
std::optional<std::size_t> repeat_hint(std::string_view heard, std::span<const std::string> visible);
}