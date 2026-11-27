#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <stdexcept>

#include "core/guidance_step.h"

using namespace buddy::guidance;
using json = nlohmann::json;

// ---- valid cases -----------------------------------------------------------

TEST_CASE("parse_step: valid full step", "[guidance]") {
    json j = {
        {"element_id",  7},
        {"instruction", "Click the Run button"},
        {"highlight",   "circle"},
        {"expect",      "Build output appears"},
        {"why",         "Starts compilation"}
    };
    auto s = parse_step(j);
    REQUIRE(s.element_id  == 7);
    REQUIRE(s.instruction == "Click the Run button");
    REQUIRE(s.highlight   == "circle");
    REQUIRE(s.expect      == "Build output appears");
    REQUIRE(s.why         == "Starts compilation");
}

TEST_CASE("parse_step: element_id = 0 is valid", "[guidance]") {
    json j = {
        {"element_id",  0},
        {"instruction", "Press Ctrl+S to save"},
        {"highlight",   ""},
        {"expect",      "Title bar loses asterisk"},
        {"why",         "Saves the file"}
    };
    REQUIRE_NOTHROW(parse_step(j));
    REQUIRE(parse_step(j).element_id == 0);
}

TEST_CASE("parse_step: all highlight types accepted", "[guidance]") {
    for (const auto& h : {"", "circle", "arrow", "highlight"}) {
        json j = {{"element_id", 1}, {"instruction", "Do it"}, {"highlight", h},
                  {"expect", ""}, {"why", ""}};
        REQUIRE_NOTHROW(parse_step(j));
    }
}

TEST_CASE("parse_step: optional fields default to empty string", "[guidance]") {
    json j = {{"element_id", 1}, {"instruction", "Do it"}, {"highlight", ""}};
    auto s = parse_step(j);
    REQUIRE(s.expect.empty());
    REQUIRE(s.why.empty());
}

TEST_CASE("parse_step: from JSON string", "[guidance]") {
    std::string text = R"({"element_id":3,"instruction":"Open menu","highlight":"arrow","expect":"Menu opens","why":"Navigation"})";
    auto s = parse_step(text);
    REQUIRE(s.element_id == 3);
    REQUIRE(s.instruction == "Open menu");
}

// ---- invalid cases ---------------------------------------------------------

TEST_CASE("parse_step: not an object", "[guidance]") {
    REQUIRE_THROWS_AS(parse_step(json(42)), std::invalid_argument);
    REQUIRE_THROWS_AS(parse_step(json("hello")), std::invalid_argument);
}

TEST_CASE("parse_step: missing instruction", "[guidance]") {
    json j = {{"element_id", 1}, {"highlight", ""}, {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: empty instruction rejected", "[guidance]") {
    json j = {{"element_id", 1}, {"instruction", ""}, {"highlight", ""}, {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: instruction too long rejected", "[guidance]") {
    json j = {{"element_id", 1}, {"instruction", std::string(1001, 'x')},
              {"highlight", ""}, {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: invalid highlight value rejected", "[guidance]") {
    json j = {{"element_id", 1}, {"instruction", "Do it"}, {"highlight", "sparkle"},
              {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: element_id out of range rejected", "[guidance]") {
    json j = {{"element_id", -1}, {"instruction", "Do it"}, {"highlight", ""},
              {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);

    j["element_id"] = 10000;
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: element_id not an integer rejected", "[guidance]") {
    json j = {{"element_id", "foo"}, {"instruction", "Do it"}, {"highlight", ""},
              {"expect", ""}, {"why", ""}};
    REQUIRE_THROWS_AS(parse_step(j), std::invalid_argument);
}

TEST_CASE("parse_step: invalid JSON string throws", "[guidance]") {
    REQUIRE_THROWS_AS(parse_step("{not json}"), std::invalid_argument);
}

TEST_CASE("parse_step: DONE sentinel parses cleanly", "[guidance]") {
    json j = {{"element_id", 0}, {"instruction", "DONE"}, {"highlight", ""},
              {"expect", ""}, {"why", "Goal is already achieved."}};
    auto s = parse_step(j);
    REQUIRE(s.instruction == "DONE");
}
