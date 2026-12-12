#include "core/pointing_hint.h"
#include <catch2/catch_test_macros.hpp>
#include <vector>

using buddy::pointing::repeat_hint;

TEST_CASE("local pointing candidates suggest a repeat, including split and one-edit names", "[pointing-hint]") {
    const std::vector<std::string> visible{"Settings", "Obsidian", "New Chat"};
    CHECK(repeat_hint("obsidain", visible) == 1);
    CHECK(repeat_hint("obsid ian", visible) == 1);
    CHECK(repeat_hint("obsidien", visible) == 1);
    CHECK(repeat_hint("ne wchat", visible) == 2);
    CHECK_FALSE(repeat_hint("Obsidian", visible));
    CHECK_FALSE(repeat_hint("obscure museum", visible));
}

TEST_CASE("local pointing hints reject competing or unsafe labels and short targets", "[pointing-hint]") {
    CHECK_FALSE(repeat_hint("Obsidien", std::vector<std::string>{"Obsidian", "Obsidion"}));
    CHECK_FALSE(repeat_hint("Obsidien", std::vector<std::string>{"Obsidian", "Obsidian"}));
    CHECK_FALSE(repeat_hint("Clok", std::vector<std::string>{"Clock"}));
    CHECK_FALSE(repeat_hint("Obsidien", std::vector<std::string>{"Obsidian\n"})); // trailing newline is not a display label
    CHECK_FALSE(repeat_hint("Obsidien", std::vector<std::string>(129, "Obsidian")));
}