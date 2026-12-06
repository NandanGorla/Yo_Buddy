#include <catch2/catch_test_macros.hpp>
#include "core/drawing_lesson.h"
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>

using namespace buddy;
using nlohmann::json;

TEST_CASE("saved Gemma drawing attempts are checked against their original questions", "[lesson][drawing]") {
    std::ifstream file(std::filesystem::path(BUDDY_SOURCE_DIR) /
                       "docs/verification/m2.1/integration-2026-12-05.json");
    REQUIRE(file.is_open());
    const auto trials = json::parse(file).at("trials");
    REQUIRE(trials.size() == 3);
    for (size_t i = 0; i < trials.size(); ++i) {
        const auto& trial = trials.at(i);
        CAPTURE(i, trial.at("id"));
        REQUIRE(trial.at("id") == (i == 2 ? "marked_lines" : "unequal_radii"));
        const auto& attempts = trial.at("attempts");
        REQUIRE(attempts.size() == (i == 0 ? 1 : 2));
        for (const auto& plan : attempts) {
            std::string error;
            const auto scene = lesson::parse_drawing(plan.dump(), trial.at("prompt").get<std::string>(), &error);
            if (i == 0) {
                CHECK(scene.empty());
                CHECK(error.find("radii") != std::string::npos);
            } else {
                CHECK(scene.size() == 1);
                CHECK(error.empty());
            }
        }
    }
}

TEST_CASE("region and line markers must match the drawn geometry", "[lesson][drawing]") {
    std::string error;
    const std::string circle_question = "Draw two different-sized circles that overlap, with a large X inside both.";
    json step = {{"say", "The X marks the shared region."},
                 {"draw", {{"circle",200,170,80}, {"circle",260,170,79},
                           {"line",215,152,245,188}, {"line",245,152,215,188}}}};
    auto parse_step = [&](const std::string& question) {
        return lesson::parse_drawing(json{{"steps", json::array({step})}}.dump(), question, &error);
    };
    CHECK(parse_step(circle_question).size() == 1);
    step["draw"][3] = {"line",215,159,245,195}; // Two parallel strokes cannot form X.
    CHECK(parse_step(circle_question).empty());
    step["draw"][3] = {"line",270,120,205,200}; // They cross, but one tip escapes the shared area.
    CHECK(parse_step(circle_question).empty());

    const std::string sets_question = "Draw two overlapping sets. Put an X only in their intersection.";
    step = {{"say", "X belongs to both sets."},
            {"draw", {{"circle",200,176,100}, {"circle",376,176,100}, {"line",280,160,300,192},
                      {"line",300,160,280,192}, {"text",280,180,"X"}}}};
    CHECK(parse_step(sets_question).empty());
    step["draw"][2] = {"line",284,165,294,187};
    step["draw"][3] = {"line",294,165,284,187};
    CHECK(parse_step(sets_question).size() == 1);

    const std::string line_question = "Draw two crossing lines with a dot marking their intersection.";
    step = {{"say", "The dot marks the intersection."},
            {"draw", {{"line",30,100,300,100}, {"line",100,60,100,200}, {"circle",80,100,4}}}};
    CHECK(parse_step(line_question).empty());
    step["draw"][2][1] = 100;
    CHECK(parse_step(line_question).size() == 1);
}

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

TEST_CASE("a cycle connects its last and first stages while a flow stays open", "[lesson][drawing]") {
    const auto steps = lesson::parse_drawing(R"({"steps":[
        {"say":"Linear.","draw":[["flow",["A","B","C"]]]},
        {"say":"Repeat.","draw":[["cycle",["A","B","C"]]]}]})");
    REQUIRE(steps.size() == 2);
    REQUIRE(steps[0].drawing.size() == 8);
    const auto& loop = steps[1].drawing;
    REQUIRE(loop.size() == 11);
    const auto first = std::get<overlay::Highlight>(loop[0]);
    const auto last = std::get<overlay::Highlight>(loop[6]);
    const auto out = std::get<overlay::Line>(loop[8]);
    const auto up = std::get<overlay::Line>(loop[9]);
    const auto back = std::get<overlay::Arrow>(loop[10]);
    CHECK(out.x1 == last.x + last.width);
    CHECK(out.y1 == last.y + last.height / 2);
    CHECK(out.x2 == up.x1);
    CHECK(out.y2 == up.y1);
    CHECK(up.x2 == back.x1);
    CHECK(up.y2 == back.y1);
    CHECK(back.x2 == first.x + first.width);
    CHECK(back.y2 == first.y + first.height / 2);
}

TEST_CASE("sequence brackets align with the chosen cells and reject invalid indices", "[lesson][drawing]") {
    json row = {"sequence",{"A","BB","CCC","D"},1,"Inspect",2,3,"Kept"};
    auto parse = [&] {
        return lesson::parse_drawing(json{{"steps", {{{"say","Inspect the row."},{"draw", {row}}}}}}.dump());
    };
    const auto plan = parse();
    REQUIRE(plan.size() == 1);
    const auto& commands = plan[0].drawing;
    REQUIRE(commands.size() == 14);
    const auto& start = std::get<overlay::Highlight>(commands[4]);
    const auto& end = std::get<overlay::Highlight>(commands[6]);
    const auto& bracket = std::get<overlay::Line>(commands[11]);
    CHECK(bracket.x1 == start.x);
    CHECK(bracket.x2 == end.x + end.width);
    row[4] = 3;
    row[5] = 1;
    CHECK(parse().empty());
    row[5] = 4;
    CHECK(parse().empty());
    row[5] = 3;
    row[2] = -1;
    CHECK(parse().empty());
}

TEST_CASE("the captured left and right ranges request a sequence repair while free-form diagrams remain available", "[lesson][drawing]") {
    std::ifstream file(std::filesystem::path(BUDDY_SOURCE_DIR) / "docs/verification/m2.1/ordered-ranges/before.json");
    REQUIRE(file.is_open());
    const auto trials = json::parse(file).at("trials");
    size_t manual_rows = 0;
    for (const auto& trial : trials) {
        if (!trial.contains("modelPlan")) continue; // The timed-out request produced no scene.
        const auto plan = trial.at("modelPlan").dump();
        const auto question = trial.at("prompt").get<std::string>();
        std::string error;
        const auto drawing = lesson::parse_drawing(plan, question, &error);
        CAPTURE(trial.at("id"));
        if (trial.at("id") == "weekdays") {
            REQUIRE(drawing.size() == 1);
        } else {
            ++manual_rows;
            CHECK(drawing.empty());
            CHECK(error.find("sequence") != std::string::npos);
            CHECK(lesson::parse_drawing(plan, "Draw a diagram of these boxes.", &error).size() == 1);
            auto variant = trial.at("modelPlan");
            auto& step = variant["steps"][0];
            step["say"] = "The remaining range is marked below the row.";
            for (auto& command : step["draw"])
                if (command[0] == "text" && command[3].get<std::string>().find("Range") != std::string::npos)
                    command[3] = "Next Step";
            step["draw"].push_back(json::array({"path",json::array({{10,30},{100,30}})}));
            CHECK(lesson::parse_drawing(variant.dump(), question, &error).empty());
        }
    }
    CHECK(manual_rows == 2);
}

TEST_CASE("only a single focused list binds the local drawing schema to its items", "[lesson][drawing]") {
    auto command_schema = [](std::string_view question) {
        return lesson::drawing_schema(question).at("properties").at("steps").at("items")
            .at("properties").at("draw").at("items");
    };
    const auto row = command_schema(R"(Draw ["Red","Blue","Gold"] in order and highlight Blue through Gold.)");
    const auto& fields = row.at("prefixItems");
    REQUIRE(fields.at(0).at("const") == "sequence");
    CHECK(fields.at(1).at("prefixItems") == json::array({{{"const","Red"}},{{"const","Blue"}},{{"const","Gold"}}}));
    CHECK(command_schema("Plot [1,2,3] in order and highlight the midpoint.").contains("anyOf"));
    CHECK(command_schema("Draw the midpoint of a line.").contains("anyOf"));
    CHECK(command_schema("Draw [2,4,6] in order and also draw a tree. Highlight the middle value.").contains("anyOf"));
}

TEST_CASE("a focused ordered range cannot contradict its directional caption", "[lesson][drawing]") {
    const std::string question =
        R"(Draw the ordered list ["A","B","C","D","E"] and show the remaining items after the pivot.)";
    auto plan = [](const char* caption, int first, int last) {
        return json{{"steps",json::array({{
            {"say",caption},{"draw",json::array({json{"sequence",{"A","B","C","D","E"},2,"Pivot",first,last,"Remaining"}})}
        }})}}.dump();
    };
    std::string issue;
    const char* right = "The remaining items are to the right of the pivot.";
    const char* left = "Keep the items to the left of the pivot.";
    CHECK(buddy::lesson::parse_drawing(plan(right,0,4),question,&issue).empty());
    CHECK(issue.find("after the focus") != std::string::npos);
    CHECK_FALSE(buddy::lesson::parse_drawing(plan(right,3,4),question,&issue).empty());
    CHECK(buddy::lesson::parse_drawing(plan(left,0,2),question,&issue).empty());
    CHECK(issue.find("before the focus") != std::string::npos);
    CHECK_FALSE(buddy::lesson::parse_drawing(plan(left,0,1),question,&issue).empty());
    CHECK_FALSE(buddy::lesson::parse_drawing(plan("Highlight the whole list.",0,4),question,&issue).empty());
    CHECK_FALSE(buddy::lesson::parse_drawing(plan("Show labels to the right of the pivot.",0,4),question,&issue).empty());
}

TEST_CASE("binary-search sequence includes every remaining value without overlapping labels", "[lesson][drawing]") {
    const json command = {"sequence",{"2","4","6","8","10","12","14"},
                          3,"Midpoint",4,6,"Remaining"};
    const auto plan = lesson::parse_drawing(
        json{{"steps", {{{"say","Keep 10, 12 and 14."},{"draw", {command}}}}}}.dump());
    REQUIRE(plan.size() == 1);
    const auto& drawing = plan[0].drawing;
    REQUIRE(drawing.size() == 20);
    for (size_t i = 0; i < 7; ++i) {
        const auto& cell = std::get<overlay::Highlight>(drawing[i*2]);
        const auto& value = std::get<overlay::Label>(drawing[i*2+1]);
        CHECK(cell.x == 155 + 38*static_cast<double>(i));
        CHECK(value.text == command[1][i].get<std::string>());
        CHECK(value.x >= cell.x);
        CHECK(value.x + 11*value.text.size() <= cell.x + cell.width);
    }
    const auto& midpoint = std::get<overlay::Label>(drawing[14]);
    const auto& range = std::get<overlay::Label>(drawing[19]);
    const auto& start = std::get<overlay::Line>(drawing[16]);
    const auto& span = std::get<overlay::Line>(drawing[17]);
    const auto& end = std::get<overlay::Line>(drawing[18]);
    const auto third = std::get<overlay::Highlight>(drawing[6]);
    const auto fourth = std::get<overlay::Highlight>(drawing[8]);
    const auto last = std::get<overlay::Highlight>(drawing[12]);
    CHECK(midpoint.text == "Midpoint");
    CHECK(range.text == "Remaining");
    CHECK(midpoint.y < 145);
    CHECK(range.y > 208);
    CHECK(start.x1 == fourth.x);
    CHECK(start.x1 == third.x + third.width);
    CHECK(span.x1 == fourth.x);
    CHECK(span.x2 == last.x + last.width);
    CHECK(end.x1 == last.x + last.width);
}

TEST_CASE("sequence bounds include a single selected cell and the final cell in a range", "[lesson][drawing]") {
    json row = {"sequence",{"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"},
                3,"Start",3,3,"Selected"};
    auto parse = [&] {
        return lesson::parse_drawing(json{{"steps", {{{"say","The selected range is marked."},{"draw", {row}}}}}}.dump());
    };
    auto plan = parse();
    REQUIRE(plan.size() == 1);
    auto bounds = [&](const std::vector<overlay::Command>& commands) {
        std::array<overlay::Highlight,7> cells{};
        CHECK(commands.size() == 20);
        if (commands.size() != 20) return cells;
        for (size_t i = 0; i < cells.size(); ++i) {
            cells[i] = std::get<overlay::Highlight>(commands[i*2]);
            CHECK(cells[i].x == cells[0].x);
            if (i) CHECK(std::abs(cells[i].y - cells[i-1].y - cells[i-1].height) < 1e-9);
        }
        const auto& start = std::get<overlay::Line>(commands[16]);
        const auto& bracket = std::get<overlay::Line>(commands[17]);
        const auto& end = std::get<overlay::Line>(commands[18]);
        CHECK(start.x1 == cells[3].x + cells[3].width);
        CHECK(start.x2 == bracket.x1);
        CHECK(start.y1 == cells[3].y);
        CHECK(bracket.x1 == bracket.x2);
        CHECK(end.x1 == cells[3].x + cells[3].width);
        return cells;
    };
    auto cells = bounds(plan[0].drawing);
    const auto& single_range = std::get<overlay::Line>(plan[0].drawing[17]);
    CHECK(single_range.y1 == cells[3].y);
    CHECK(std::abs(single_range.y2 - cells[3].y - cells[3].height) < 1e-9);

    row[4] = 3;
    row[5] = 6;
    plan = parse();
    REQUIRE(plan.size() == 1);
    cells = bounds(plan[0].drawing);
    const auto& last_range = std::get<overlay::Line>(plan[0].drawing[17]);
    CHECK(last_range.y1 == cells[3].y);
    CHECK(std::abs(last_range.y1 - cells[2].y - cells[2].height) < 1e-9);
    CHECK(std::abs(last_range.y2 - cells[6].y - cells[6].height) < 1e-9);
    CHECK(cells[6].x + cells[6].width <= 576);

    // If the captions move above and below the list, the focus still points to its own cell.
    row[2] = 1;
    row[3] = "Item inspected before choosing a range";
    row[6] = "Items included in the selected interval";
    plan = parse();
    REQUIRE(plan.size() == 1);
    const auto& drawing = plan.front().drawing;
    const auto& focus_cell = std::get<overlay::Highlight>(drawing[2]);
    const auto& arrow = std::get<overlay::Arrow>(drawing[15]);
    CHECK(arrow.x1 < arrow.x2);
    CHECK(arrow.x2 == focus_cell.x-2);
    CHECK(std::abs(arrow.y2 - focus_cell.y - focus_cell.height/2) < 1e-9);
}

TEST_CASE("overlapping regions validate shared area and marker placement while allowing touching and nested circles", "[lesson][drawing]") {
    // 1. Saved M2.1 sets failure: radius 90, centers 180 apart (touching at one point, X outside second circle).
    const std::string saved_sets = R"({"steps":[{"say":"The 'X' represents the intersection of sets A and B, which contains the elements common to both sets.","draw":[["circle",200,176,90],["circle",380,176,90],["text",120,250,"Set A"],["text",430,250,"Set B"],["text",280,160,"X"]]}]})";
    std::string err;
    CHECK(lesson::parse_drawing(saved_sets,
        "Draw a Venn diagram for sets A and B that partly overlap. Put an X only in their intersection and explain what X means.", &err).empty());
    CHECK_FALSE(err.empty());
    // Also caught from the caption alone even when question is omitted.
    CHECK(lesson::parse_drawing(saved_sets).empty());

    // 2. Partially overlapping circles with X cleanly inside both circles pass (horizontal and diagonal/unequal).
    const std::string valid_sets = R"({"steps":[{"say":"The 'X' represents elements common to both A and B.","draw":[["circle",240,176,90],["circle",336,176,90],["text",168,167,"A"],["text",396,167,"B"],["text",283,167,"X"]]}]})";
    CHECK(lesson::parse_drawing(valid_sets, "Draw two overlapping regions and put X inside both.", &err).size() == 1);
    CHECK(err.empty());

    const std::string valid_diagonal = R"({"steps":[{"say":"Point M is covered by both transmitters.","draw":[["circle",230,140,95],["circle",315,205,75],["text",160,120,"Area 1"],["text",335,215,"Area 2"],["text",275,168,"M"]]}]})";
    CHECK(lesson::parse_drawing(valid_diagonal, "Draw two overlapping coverage areas and mark spot M where both reach.", &err).size() == 1);
    CHECK(err.empty());

    // 3. Partially overlapping circles with marker outside shared area (or only in one circle) are rejected.
    const std::string marker_outside = R"({"steps":[{"say":"Point P is in the shared zone of both coverage areas.","draw":[["circle",240,176,90],["circle",336,176,90],["text",175,167,"P"]]}]})";
    CHECK(lesson::parse_drawing(marker_outside, "Draw two overlapping coverage areas and mark P inside their shared region.", &err).empty());
    CHECK(err.find("'P'") != std::string::npos);

    // 4. Tiny overlap too narrow for the marker is rejected.
    const std::string tiny_overlap = R"({"steps":[{"say":"X is in both.","draw":[["circle",202,176,90],["circle",378,176,90],["text",284,167,"X"]]}]})";
    CHECK(lesson::parse_drawing(tiny_overlap, "Draw overlapping regions with X in both.", &err).empty());

    // 5. Touching and nested circles are preserved when partial overlap is not requested or is negated.
    const std::string touching = R"({"steps":[{"say":"Two circles touching at a single point without overlapping.","draw":[["circle",200,176,90],["circle",380,176,90]]}]})";
    CHECK(lesson::parse_drawing(touching, "Draw two circles that intentionally touch at one point.", &err).size() == 1);

    const std::string nested = R"({"steps":[{"say":"Circle B sits completely inside circle A.","draw":[["circle",288,176,100],["circle",288,176,45]]}]})";
    CHECK(lesson::parse_drawing(nested, "Draw a smaller circle inside a larger circle.", &err).size() == 1);

    const std::string dot_marker = R"({"steps":[{"say":"The dot marks the shared coverage region.","draw":[["circle",240,176,90],["circle",336,176,90],["circle",288,176,4]]}]})";
    CHECK(lesson::parse_drawing(dot_marker, "Draw two overlapping coverage areas and put a dot inside both.", &err).size() == 1);

    // 6. Intersecting lines (0 regions) are unaffected.
    const std::string lines = R"({"steps":[{"say":"Two lines intersect at the center.","draw":[["line",100,100,400,250],["line",100,250,400,100]]}]})";
    CHECK(lesson::parse_drawing(lines, "Draw two lines that intersect.", &err).size() == 1);
}
