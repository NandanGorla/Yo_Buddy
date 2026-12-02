#include <catch2/catch_test_macros.hpp>
#include "core/drawing_lesson.h"

using namespace buddy;
using nlohmann::json;

TEST_CASE("a streamed plan stays separate from Markdown, including at every possible split", "[lesson][drawing]") {
    const std::string answer = "Imagine a droplet.\n";
    const std::string plan = R"({"steps":[{"say":"The droplet falls.","draw":[["arrow",200,20,200,150]]}]})";
    const std::string reply = answer + "<buddy_canvas>" + plan + "</buddy_canvas>";
    for (size_t i = 0; i <= reply.size(); ++i) {
        lesson::DrawingStream stream;
        auto visible = stream.feed(reply.substr(0,i));
        visible += stream.feed(reply.substr(i));
        visible += stream.finish();
        REQUIRE(visible == answer);
        REQUIRE(stream.plan() == plan);
    }
    lesson::DrawingStream plain;
    CHECK(plain.feed("2 <") == "2 ");
    CHECK(plain.feed(" 3") == "< 3");
    CHECK(plain.feed(" ends in <bud") == " ends in ");
    CHECK(plain.finish() == "<bud");
    lesson::DrawingStream incomplete;
    incomplete.feed(reply.substr(0,reply.size()-1));
    CHECK(incomplete.plan().empty());
}

TEST_CASE("a model can describe arbitrary 2D diagrams and rotate general 3D geometry", "[lesson][drawing]") {
    auto shapes = lesson::parse_drawing(R"({"steps":[{"say":"Two charges repel.","draw":[
        ["circle",100,100,25],["circle",260,100,25],["arrow",75,100,30,100],["text",94,92,"+"],
        ["arrow",285,100,330,100],["text",254,92,"+"]]},{"say":"Follow the field.","draw":[["line",100,125,260,125]]}]})");
    REQUIRE(shapes.size()==2);
    REQUIRE(shapes[0].drawing.size()==6);
    CHECK(std::get<overlay::Arrow>(shapes[0].drawing[2]).x2==30);
    CHECK_FALSE(shapes[1].rotatable);
    auto wire = lesson::parse_drawing(R"({"steps":[{"say":"Turn the tetrahedron.","draw":[
        ["mesh",250,150,50,30,15,true,[[0,1,0],[-1,-1,1],[1,-1,1],[0,-1,-1]],[[0,1],[0,2],[0,3],[1,2],[2,3],[1,3]]],
        ["text",5,7,"Tetrahedron"]]}]})");
    REQUIRE(wire.size()==1);
    REQUIRE(wire[0].rotatable);
    REQUIRE(wire[0].drawing.size()==13);
    const auto before = std::get<overlay::Line>(wire[0].drawing.front());
    REQUIRE(lesson::rotate(wire[0],15));
    CHECK(std::get<overlay::Line>(wire[0].drawing.front()).x2 != before.x2);
    CHECK(wire[0].source["draw"][0][4] == 45);
    CHECK(std::get<overlay::Label>(wire[0].drawing.back()).x == 5);
}

TEST_CASE("invalid or oversized plans are rejected as a whole", "[lesson][drawing]") {
    const json good = {{"say","Read the arrow."},{"draw",{{"arrow",20,20,80,80}}}};
    for (const json& bad : std::vector<json>{
        {"line",0,0,"100",10}, {"html","<b>no</b>"}, {"circle",0,0,-1}, {"text",0,0,""},
        {"mesh",200,150,60,10,20,false,{{0,0,0},{1,1,1}},{{0,2}}}
    }) {
        const json invalid = {{"say","Next."},{"draw",json::array({bad})}};
        CHECK(lesson::parse_drawing(json{{"steps",json::array({good,invalid})}}.dump()).empty());
    }
    CHECK(lesson::parse_drawing(std::string(10000,'[')).empty());
    CHECK(lesson::parse_drawing(std::string(lesson::max_plan_bytes+1,' ')).empty());
}

TEST_CASE("general layout commands use the supplied measurements, stages and plot samples", "[lesson][drawing]") {
    const auto steps = lesson::parse_drawing(R"({"steps":[
        {"say":"Five, twelve and thirteen.","draw":[["right_triangle",5,12]]},
        {"say":"Move the event through the queue.","draw":[["flow",["Click","Queue","Handler"]]]},
        {"say":"This line goes up and then down.","draw":[["path",[[10,90],[60,40],[110,70]]]]}
    ]})");
    REQUIRE(steps.size() == 3);
    const auto base = std::get<overlay::Line>(steps[0].drawing[0]), rise = std::get<overlay::Line>(steps[0].drawing[1]);
    CHECK(std::abs((base.x2-base.x1)/(rise.y1-rise.y2)-5.0/12) < 0.0001);
    CHECK(std::get<overlay::Label>(steps[0].drawing[5]).text == "13");
    CHECK(std::get<overlay::Label>(steps[1].drawing[4]).text == "Queue");
    CHECK(std::get<overlay::Line>(steps[2].drawing.back()).y2 == 70);
}
