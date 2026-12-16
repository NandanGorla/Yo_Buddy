#pragma once
#include "core/pointer_lesson.h"
#include <nlohmann/json.hpp>

namespace buddy::lesson {
struct IllustratedStep {
    std::string caption;
    overlay::Drawing drawing;
    std::optional<Memory> memory;
    nlohmann::json source;  // The currently displayed model scene, for rotation and follow-ups.
    bool rotatable = false;
    std::vector<overlay::Drawing> frames; // Start and endpoints of this step's actions, in order.
};
using Walkthrough = std::vector<IllustratedStep>;

enum class PreparedExample { VectorProjection, LocalWorldCube };

inline constexpr std::size_t max_plan_bytes = 24576;
Walkthrough parse_drawing(std::string_view plan);
Walkthrough parse_drawing(std::string_view plan, std::string_view question,
                          std::string* error = nullptr, const nlohmann::json& displayed = nullptr);
nlohmann::json drawing_schema(std::string_view question = {});
Walkthrough illustrate_pointer(Steps steps);
Walkthrough prepared_example(PreparedExample example);
bool rotate(IllustratedStep& step, int degrees);
bool text_only(std::string_view question);
bool refers_to_cube(std::string_view question);
bool asks_to_draw(std::string_view question, bool has_scene = false);

// The tagged drawing is private to the host. Hold a partial opening tag across network chunks.
class DrawingStream {
public:
    std::string feed(std::string_view piece);
    std::string finish();
    bool started() const { return started_; }
    std::string_view plan() const;
private:
    bool started_ = false;
    bool oversized_ = false;
    std::string tail_, body_;
};
}  // namespace buddy::lesson
