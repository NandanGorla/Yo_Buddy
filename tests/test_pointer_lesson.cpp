#include <catch2/catch_test_macros.hpp>
#include "core/pointer_lesson.h"

using namespace buddy;

TEST_CASE("a pointer diagram follows user variable names, addresses and indirect writes", "[lesson]") {
    const auto start = lesson::prepare_pointer("Explain this: int north=-7, south=5; int *cursor=&north;");
    REQUIRE(start.size() == 1);
    const auto& first = start.front().memory;
    CHECK(first.pointer == "cursor");
    CHECK(first.target == "north");
    const auto next = lesson::prepare_pointer("cursor=&south; *cursor=8;", &first);
    REQUIRE(next.size() == 2);
    CHECK(next[0].memory.target == "south");
    CHECK(next[0].memory.cells[1].value == 5);
    CHECK(next[1].memory.cells[1].value == 8);
    CHECK(next[1].memory.cells[0].value == -7);
    CHECK(first.target == "north");
    auto arrow = [](const lesson::Memory& memory) {
        for (const auto& cmd : lesson::draw_pointer(memory))
            if (const auto* a = std::get_if<overlay::Arrow>(&cmd)) return a->y2;
        return -1.0;
    };
    CHECK(arrow(first) > 0);
    CHECK(arrow(next[0].memory) > arrow(first));
    CHECK(arrow(next[1].memory) == arrow(next[0].memory));
    REQUIRE(lesson::prepare_pointer("Reassign cursor to south.", &first).size() == 1);
}

TEST_CASE("unsupported pointer code never produces a partial or invented scene", "[lesson]") {
    for (const auto* input : {"Explain sorting", "int a=3; int *p=&missing;", "int a=3; int *p=&a; if(false) *p=1;",
         "int a=3; int *p=&a; *p=3+5;", "int a=09; int *p=&a;", "int a=2147483648; int *p=&a;",
         "int a=3, a=4; int *p=&a;", "int a=2; int *p=&a; // unsupported\np++;",
         "int a=1,b=2,c=3,d=4,e=5; int *p=&a;", "p=&a;", "int a=1; int *p=&a; broken",
         "int if=3; int *p=&if;", "Don't draw this: int a=3; int *p=&a;"}) CHECK(lesson::prepare_pointer(input).empty());
    auto bounded = std::string("int a=1; int *p=&a;");
    for (int i=0; i<16; ++i) bounded += "*p=3;";
    CHECK(lesson::prepare_pointer(bounded).empty());
}

TEST_CASE("pointer examples work in Markdown and in ordinary introductory questions", "[lesson]") {
    for (const auto* s : {"Explain \x60int a=1; int *p=&a;\x60.",
                         "What does this do?\n\x60\x60\x60" "cpp\nint a=1; int *p=&a;\n\x60\x60\x60"}) {
        INFO(s);
        REQUIRE_FALSE(lesson::prepare_pointer(s).empty());
    }
    CHECK(lesson::may_illustrate_answer("Could you explain a C++ pointer visually?"));
    CHECK_FALSE(lesson::may_illustrate_answer("Why does this pointer code fail? int *p = nullptr;"));
    auto generated = lesson::pointer_example_in_answer("Here is one.\n~~~cpp\nint count=9; // a cell\nint* at=&count;\n~~~");
    REQUIRE(generated.size() == 1);
    CHECK(generated[0].memory.target == "count");
    CHECK(lesson::pointer_example_in_answer("~~~cpp\nint x=2; int* p=&x;\n").empty());
}

