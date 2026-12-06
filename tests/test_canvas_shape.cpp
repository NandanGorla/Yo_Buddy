#include "core/canvas_shape.h"
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <limits>

using namespace buddy;
using lesson::apply_shape_action;
using Spans = std::vector<std::pair<std::size_t, std::size_t>>;

TEST_CASE("Canvas actions use the actual bounds of complete draw entries", "[drawing][canvas-shape]") {
    const Spans spans{{0,2}, {2,3}, {3,4}};
    std::vector<overlay::Command> drawing{
        overlay::Line{70,80,30,80}, overlay::Line{30,80,30,20},
        overlay::Circle{200,150,25}, overlay::Label{570,345,"unrelated existing overflow"}
    };
    REQUIRE(apply_shape_action(drawing, spans, {"snap",0,1}));
    const auto first = std::get<overlay::Line>(drawing[0]);
    CHECK(first.x1 == 220);
    CHECK(first.y1 == 180);
    CHECK(first.x2 == 180);
    const auto second = std::get<overlay::Line>(drawing[1]);
    CHECK(second.x2 == 180);
    CHECK(second.y2 == 120);
    REQUIRE(apply_shape_action(drawing, spans, {"move",0,60,50}));
    REQUIRE(apply_shape_action(drawing, spans, {"swap",0,1}));
    CHECK(std::get<overlay::Circle>(drawing[2]).x == 60);
    CHECK(std::get<overlay::Circle>(drawing[2]).y == 50);
    CHECK(std::get<overlay::Circle>(drawing[2]).radius == 25);
    CHECK(std::get<overlay::Line>(drawing[0]).x1 == 220);
    CHECK(std::get<overlay::Label>(drawing[3]).x == 570);
}

TEST_CASE("Canvas resize applies signed deltas and preserves primitive geometry", "[drawing][canvas-shape]") {
    const Spans spans{{0,1}, {1,2}, {2,3}, {3,4}};
    std::vector<overlay::Command> drawing{
        overlay::Highlight{60,60,40,20}, overlay::Arrow{100,160,100,70},
        overlay::Circle{230,160,20}, overlay::Label{50,50,"πé"}
    };
    REQUIRE(apply_shape_action(drawing, spans, {"resize",0,10,-5,-3,7}));
    const auto box = std::get<overlay::Highlight>(drawing[0]);
    CHECK(box.x == 63);
    CHECK(box.y == 50);
    CHECK(box.width == 44);
    CHECK(box.height == 25);
    REQUIRE(apply_shape_action(drawing, spans, {"resize",1,10,-5,0,0}));
    CHECK(std::get<overlay::Arrow>(drawing[1]).y1 == 155);
    CHECK(std::get<overlay::Arrow>(drawing[1]).y2 == 60);
    CHECK_FALSE(apply_shape_action(drawing, spans, {"resize",1,0,0,10,0}));
    REQUIRE(apply_shape_action(drawing, spans, {"radius",2,40}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"resize",2,0,0,0,5}));
    CHECK(std::get<overlay::Circle>(drawing[2]).radius == 40);
    REQUIRE(apply_shape_action(drawing, spans, {"resize",2,10,0,4,6}));
    CHECK(std::get<overlay::Circle>(drawing[2]).radius == 45);
    CHECK(std::get<overlay::Circle>(drawing[2]).y == 155);
    CHECK_FALSE(apply_shape_action(drawing, spans, {"radius",0,40}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"resize",3,0,0,0,20}));
    REQUIRE(apply_shape_action(drawing, spans, {"move",3,70.5,79}));
    CHECK(std::get<overlay::Label>(drawing[3]).x == 60);
    CHECK(std::get<overlay::Label>(drawing[3]).y == 70);
}

TEST_CASE("Canvas rejects invalid and off-canvas actions atomically", "[drawing][canvas-shape]") {
    const Spans spans{{0,1}, {1,2}};
    std::vector<overlay::Command> drawing{overlay::Circle{5,5,5}, overlay::Circle{150,100,40}};
    CHECK_FALSE(apply_shape_action(drawing, spans, {"swap",0,1}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"move",0,0,0}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"radius",1,-20}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"resize",0,-20,0,0,0}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"move",1,1e100,70}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"move",1,std::numeric_limits<double>::quiet_NaN(),70}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"move",-1,20,70}));
    CHECK_FALSE(apply_shape_action(drawing, spans, {"snap",0,9}));
    CHECK_FALSE(apply_shape_action(drawing, {{0,3}}, {"move",0,40,40}));
    CHECK(std::get<overlay::Circle>(drawing[0]).x == 5);
    CHECK(std::get<overlay::Circle>(drawing[1]).x == 150);
    CHECK(std::get<overlay::Circle>(drawing[1]).radius == 40);
}

TEST_CASE("Resizing a compound shape keeps its fixed-size labels attached", "[drawing][canvas-shape]") {
    std::vector<overlay::Command> group{overlay::Highlight{50,60,100,80}, overlay::Label{129,122,"AB"}};
    REQUIRE(apply_shape_action(group, {{0,2}}, {"resize",0,0,10,0,20}));
    CHECK(std::get<overlay::Highlight>(group[0]).width == 120);
    CHECK(std::get<overlay::Label>(group[1]).x == 149);
    CHECK(std::get<overlay::Label>(group[1]).y == 132);
    CHECK_FALSE(apply_shape_action(group, {{0,2}}, {"resize",0,0,0,0,-110}));
    CHECK(std::get<overlay::Highlight>(group[0]).width == 120);
    CHECK(std::get<overlay::Label>(group[1]).x == 149);
}
