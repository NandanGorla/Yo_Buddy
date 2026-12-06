#include "core/canvas_shape.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>

namespace buddy::lesson {
double canvas_label_width(std::string_view text) {
    const auto codepoints = std::count_if(text.begin(), text.end(),
        [](unsigned char c) { return (c & 0xc0) != 0x80; });
    return 10.5 * std::max(1.0, static_cast<double>(codepoints));
}

namespace {

constexpr double canvas_width = 576;
constexpr double canvas_height = 352;
constexpr double epsilon = 1e-8;

struct Point { double x, y; };
struct Bounds {
    double left, top, right, bottom;
    double width() const { return right - left; }
    double height() const { return bottom - top; }
    Point center() const { return {(left + right) / 2, (top + bottom) / 2}; }
    bool on_canvas() const {
        return left >= -epsilon && right <= canvas_width + epsilon &&
               top >= -epsilon && bottom <= canvas_height + epsilon &&
               left <= right && top <= bottom;
    }
};

Bounds bounds_of(const overlay::Command& command) {
    return std::visit([](const auto& shape) -> Bounds {
        using T = std::decay_t<decltype(shape)>;
        if constexpr (std::is_same_v<T, overlay::Arrow> || std::is_same_v<T, overlay::Line>) {
            return {std::min(shape.x1, shape.x2), std::min(shape.y1, shape.y2),
                    std::max(shape.x1, shape.x2), std::max(shape.y1, shape.y2)};
        } else if constexpr (std::is_same_v<T, overlay::Circle> || std::is_same_v<T, overlay::Pulse>) {
            return {shape.x - shape.radius, shape.y - shape.radius,
                    shape.x + shape.radius, shape.y + shape.radius};
        } else if constexpr (std::is_same_v<T, overlay::Label>) {
            return {shape.x, shape.y, shape.x + canvas_label_width(shape.text), shape.y + canvas_label_height};
        } else {
            return {shape.x, shape.y, shape.x + shape.width, shape.y + shape.height};
        }
    }, command);
}

// A zero-width line stays zero-width, including when it moves along that axis.
bool compatible_axis(double before, double after) {
    return before == 0 ? after == 0 : after > 0;
}

double map_axis(double value, double old_start, double old_size, double new_start, double new_size) {
    if (old_size == new_size) return value + (new_start - old_start);
    return new_start + (value - old_start) * (new_size / old_size);
}

bool transform(overlay::Command& command, Bounds from, Bounds to) {
    const Bounds original = bounds_of(command);
    auto map_x = [&](double x) { return map_axis(x, from.left, from.width(), to.left, to.width()); };
    auto map_y = [&](double y) { return map_axis(y, from.top, from.height(), to.top, to.height()); };
    return std::visit([&](auto& shape) {
        using T = std::decay_t<decltype(shape)>;
        if constexpr (std::is_same_v<T, overlay::Arrow> || std::is_same_v<T, overlay::Line>) {
            shape.x1 = map_x(shape.x1);
            shape.x2 = map_x(shape.x2);
            shape.y1 = map_y(shape.y1);
            shape.y2 = map_y(shape.y2);
        } else if constexpr (std::is_same_v<T, overlay::Circle> || std::is_same_v<T, overlay::Pulse>) {
            const double diameter = map_x(original.right) - map_x(original.left);
            if (std::abs(diameter - (map_y(original.bottom) - map_y(original.top))) > epsilon) return false;
            shape.x = map_x(shape.x);
            shape.y = map_y(shape.y);
            shape.radius = diameter / 2;
        } else if constexpr (std::is_same_v<T, overlay::Label>) {
            // Map the space available to the anchor. The glyphs themselves do not scale.
            auto place = [](double& anchor, double size, double start, double end,
                            double new_start, double new_end) {
                const double old_room = end - start - size;
                const double new_room = new_end - new_start - size;
                if (new_room < -epsilon) return false;
                anchor = old_room <= epsilon ? new_start + std::max(0.0, new_room) / 2
                    : map_axis(anchor, start, old_room, new_start, std::max(0.0, new_room));
                return true;
            };
            if (!place(shape.x, original.width(), from.left, from.right, to.left, to.right) ||
                !place(shape.y, original.height(), from.top, from.bottom, to.top, to.bottom)) return false;
        } else {
            shape.x = map_x(original.left);
            shape.y = map_y(original.top);
            shape.width = map_x(original.right) - shape.x;
            shape.height = map_y(original.bottom) - shape.y;
        }
        return true;
    }, command);
}

class CanvasShape {
public:
    explicit CanvasShape(std::span<overlay::Command> parts) : parts_(parts) {}
    virtual ~CanvasShape() = default;

    Bounds bounds() const {
        Bounds result = bounds_of(parts_.front());
        for (const auto& command : parts_.subspan(1)) {
            const Bounds part = bounds_of(command);
            result = {std::min(result.left, part.left), std::min(result.top, part.top),
                      std::max(result.right, part.right), std::max(result.bottom, part.bottom)};
        }
        return result;
    }
    bool move(Point from, Point to) {
        const double dx = to.x - from.x, dy = to.y - from.y;
        return resize(-dy, dy, -dx, dx);
    }
    bool resize(double top, double bottom, double left, double right) {
        const Bounds from = bounds();
        const Bounds to{from.left - left, from.top - top, from.right + right, from.bottom + bottom};
        if (!to.on_canvas() || !compatible_axis(from.width(), to.width()) ||
            !compatible_axis(from.height(), to.height())) return false;
        for (auto& command : parts_)
            if (!transform(command, from, to)) return false;
        // A request to stretch a fixed-size standalone label cannot achieve those bounds.
        const Bounds actual = bounds();
        return std::abs(actual.left - to.left) <= epsilon && std::abs(actual.right - to.right) <= epsilon &&
               std::abs(actual.top - to.top) <= epsilon && std::abs(actual.bottom - to.bottom) <= epsilon;
    }
    bool swap(CanvasShape& other) {
        const Point here = bounds().center(), there = other.bounds().center();
        return move(here, there) && other.move(there, here);
    }
    virtual bool set_radius(double) { return false; }

private:
    std::span<overlay::Command> parts_;
};

class CircleShape final : public CanvasShape {
public:
    using CanvasShape::CanvasShape;
    bool set_radius(double radius) override {
        if (radius <= 0) return false;
        const double change = radius - bounds().width() / 2;
        return resize(change, change, change, change);
    }
};

using Span = std::pair<std::size_t, std::size_t>;
std::optional<Span> select(const nlohmann::json& index, const std::vector<Span>& spans, std::size_t count) {
    if (!index.is_number_integer() || index < 0 || index.get<std::uint64_t>() >= spans.size()) return {};
    const auto span = spans[index.get<std::size_t>()];
    if (span.first >= span.second || span.second > count) return {};
    return span;
}

std::unique_ptr<CanvasShape> shape_at(std::vector<overlay::Command>& drawing, Span span) {
    auto parts = std::span(drawing).subspan(span.first, span.second - span.first);
    if (parts.size() == 1 && std::holds_alternative<overlay::Circle>(parts.front()))
        return std::make_unique<CircleShape>(parts);
    return std::make_unique<CanvasShape>(parts);
}

bool bounded(const nlohmann::json& value) {
    return value.is_number() && std::abs(value.get<double>()) <= canvas_width;
}

}  // namespace

bool apply_shape_action(std::vector<overlay::Command>& drawing, const std::vector<Span>& spans,
                        const nlohmann::json& action) {
    if (!action.is_array() || action.size() < 3 || !action[0].is_string()) return false;
    const auto& name = action[0].get_ref<const std::string&>();
    const auto first = select(action[1], spans, drawing.size());
    if (!first) return false;
    auto candidate = drawing;
    auto shape = shape_at(candidate, *first);
    bool ok = false;
    if ((name == "snap" || name == "swap") && action.size() == 3) {
        const auto second = select(action[2], spans, candidate.size());
        if (!second) return false;
        if (*first == *second) return shape->bounds().on_canvas();
        if (first->first < second->second && second->first < first->second) return false;
        auto other = shape_at(candidate, *second);
        ok = name == "swap" ? shape->swap(*other) : shape->move(shape->bounds().center(), other->bounds().center());
    } else {
        if (!std::all_of(action.begin() + 2, action.end(), bounded)) return false;
        if (name == "move" && action.size() == 4)
            ok = shape->move(shape->bounds().center(), {action[2], action[3]});
        else if (name == "resize" && action.size() == 6)
            ok = shape->resize(action[2], action[3], action[4], action[5]);
        else if (name == "radius" && action.size() == 3)
            ok = shape->set_radius(action[2]);
    }
    if (ok) drawing.swap(candidate);
    return ok;
}

}  // namespace buddy::lesson
