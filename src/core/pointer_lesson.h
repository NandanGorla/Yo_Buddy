#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/overlay_commands.h"

namespace buddy::lesson {

struct Cell { std::string name; int value; };
struct Memory {
    std::vector<Cell> cells;
    std::string pointer;
    std::string target;
};
struct Step {
    Memory memory;
    std::string caption;
};
using Steps = std::vector<Step>;

// A bounded, straight-line integer example. Parsing is all-or-nothing and never executes code.
Steps prepare_pointer(std::string_view question, const Memory* previous = nullptr);
bool may_illustrate_answer(std::string_view question);
Steps pointer_example_in_answer(std::string_view reply, const Memory* previous = nullptr);
std::vector<overlay::Command> draw_pointer(const Memory& memory);
}  // namespace buddy::lesson
