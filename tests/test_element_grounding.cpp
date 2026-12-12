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

TEST_CASE("grounding merges scaled crop coordinates without duplicating IDs", "[grounding]") {
    using namespace buddy::grounding;
    const std::vector<GroundedElement> uia{
        {1,"Run",-220,160,60,20,"uia","Button"},
        {2,"Run",-160,160,50,20,"uia","Button"},
        {3,"Off crop",-301,160,20,20,"uia","Button"}};
    const std::vector<GroundedElement> ocr{
        {1," run ",40,30,30,10,"ocr",{}},
        {2,"Build",10,9,20,10,"ocr",{}},
        {3,"Invalid",-1,0,20,20,"ocr",{}}};
    const std::vector<GroundedElement> vision{
        {1,"Play icon",70,50,10,10,"vision",{}}};
    const auto result = merge_observation({-300,100,400,200},200,100,uia,ocr,vision);
    REQUIRE(result.size() == 4);
    CHECK(result[0].id == 1);
    CHECK(result[1].id == 2);
    CHECK(result[2].id == 3);
    CHECK(result[2].label == "Build");
    CHECK(result[2].x == -280);
    CHECK(result[2].y == 118);
    CHECK(result[2].width == 40);
    CHECK(result[3].id == 4);
    CHECK(result[3].source == "vision");
}

TEST_CASE("grounding preserves a subpixel target and rejects invalid frame metadata", "[grounding]") {
    using namespace buddy::grounding;
    const std::vector<GroundedElement> ocr{{1,"Run",1,1,1,1,"ocr",{}}};
    CHECK(merge_observation({200,100,5,5},0,10,{},ocr).empty());
    const auto result = merge_observation({200,100,5,5},10,10,{},ocr);
    REQUIRE(result.size() == 1);
    CHECK(result[0].x == 200);
    CHECK(result[0].width == 1);
}
