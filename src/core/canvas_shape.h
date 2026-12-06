#pragma once

#include "core/overlay_commands.h"
#include <nlohmann/json_fwd.hpp>
#include <cstddef>
#include <utility>

namespace buddy::lesson {

// Logical text extents used by the native layout for the floating canvas's 18px monospace font.
inline constexpr double canvas_label_height = 18;
double canvas_label_width(std::string_view text);

// Each half-open span holds the primitives produced by one original draw command.
// Edge deltas grow outwards. Circles require equal final diameters, and labels retain
// their font size. A rejected operation leaves every primitive in its original position.
bool apply_shape_action(std::vector<overlay::Command>& drawing,
                        const std::vector<std::pair<std::size_t, std::size_t>>& spans,
                        const nlohmann::json& action);

}  // namespace buddy::lesson
