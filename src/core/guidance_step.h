#pragma once

#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

// A single step that the guidance loop asks the user to execute.
//
// Schema (produced by the model and validated here — treat model output as hostile):
//
//   {
//     "element_id":  7,                       // integer ≥ 1; 0 means "no specific element"
//     "instruction": "Click the Run button",  // non-empty, ≤ 1000 chars
//     "highlight":   "circle",                // "circle" | "arrow" | "highlight" | "" (none)
//     "expect":      "Build output appears",  // what success looks like; may be empty
//     "why":         "Starts compilation"     // brief rationale; may be empty
//   }

namespace buddy::guidance {

struct GuidanceStep {
    int         element_id  = 0;    // 0 = no grounded element targeted
    std::string instruction;        // what the user should do
    std::string highlight;          // overlay shape to draw: "" | "circle" | "arrow" | "highlight"
    std::string expect;             // how to recognise completion
    std::string why;                // one-line reason for this step
};

// Strict JSON → GuidanceStep.  Throws std::invalid_argument on any schema violation.
GuidanceStep parse_step(const nlohmann::json& j);

// Convenience wrappers: parse from a raw JSON string.
GuidanceStep parse_step(std::string_view json_text);
inline GuidanceStep parse_step(const std::string& s) { return parse_step(std::string_view(s)); }
inline GuidanceStep parse_step(const char* s) { return parse_step(std::string_view(s)); }

}  // namespace buddy::guidance
