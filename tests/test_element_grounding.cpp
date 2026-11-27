#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "core/element_grounding.h"

// Tests for element_grounding core types and interface contract.
// The platform-level grounders (UiaGrounder, OcrGrounder) require Windows
// APIs and are tested by running the app against real windows (see TESTING.md).

using namespace buddy::grounding;

TEST_CASE("GroundedElement: default construction", "[grounding]") {
    GroundedElement el;
    REQUIRE(el.id == 0);
    REQUIRE(el.label.empty());
    REQUIRE(el.x == 0);
    REQUIRE(el.y == 0);
    REQUIRE(el.width == 0);
    REQUIRE(el.height == 0);
    REQUIRE(el.source.empty());
    REQUIRE(el.control.empty());
}

TEST_CASE("GroundingResult: ok when no error", "[grounding]") {
    GroundingResult r;
    REQUIRE(r.ok());
    REQUIRE(r.elements.empty());
    REQUIRE(r.annotated_png_b64.empty());
}

TEST_CASE("GroundingResult: not ok when error set", "[grounding]") {
    GroundingResult r;
    r.error = "UIA not initialised";
    REQUIRE_FALSE(r.ok());
}

// Verify that multiple GroundedElement objects can be built and held.
TEST_CASE("GroundedElement: construct and collect", "[grounding]") {
    std::vector<GroundedElement> elems;

    GroundedElement a;
    a.id      = 1;
    a.label   = "Run";
    a.x       = 100; a.y = 200; a.width = 80; a.height = 24;
    a.source  = "uia";
    a.control = "Button";
    elems.push_back(a);

    GroundedElement b;
    b.id      = 2;
    b.label   = "Build output";
    b.x       = 0; b.y = 400; b.width = 1200; b.height = 300;
    b.source  = "ocr";
    elems.push_back(b);

    REQUIRE(elems.size() == 2);
    REQUIRE(elems[0].label == "Run");
    REQUIRE(elems[0].source == "uia");
    REQUIRE(elems[1].source == "ocr");
    REQUIRE(elems[1].control.empty());
}

// A mock grounder for unit-testing the loop without real Windows APIs.
class MockGrounder final : public IElementGrounder {
public:
    GroundingResult result_to_return;

    GroundingResult ground(void*, const unsigned char*, int, int, int) override {
        return result_to_return;
    }
};

TEST_CASE("MockGrounder: returns configured result", "[grounding]") {
    MockGrounder g;
    GroundedElement el;
    el.id = 1; el.label = "Button"; el.source = "uia";
    g.result_to_return.elements.push_back(el);

    GroundingResult r = g.ground(nullptr, nullptr, 0, 0, 0);
    REQUIRE(r.ok());
    REQUIRE(r.elements.size() == 1);
    REQUIRE(r.elements[0].label == "Button");
}
