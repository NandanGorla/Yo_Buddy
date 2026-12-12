#include "core/activity_feed.h"

#include <catch2/catch_test_macros.hpp>

using namespace buddy::activity;
using namespace std::chrono_literals;

TEST_CASE("permission stays visible under routine activity floods", "[activity-feed]") {
    const Clock::time_point t{};
    Feed feed(3);
    REQUIRE(feed.submit({Kind::Timer, 1, 1, t+2s, {}}, t) == Update::Accepted);
    REQUIRE(feed.submit({Kind::Timer, 2, 1, t+3s, {}}, t) == Update::Accepted);
    REQUIRE(feed.submit({Kind::Lesson, 1, 1, t+3s, 40}, t) == Update::Accepted);
    REQUIRE(feed.submit({Kind::Permission, 1, 1, t+3s, {}}, t) == Update::Accepted);
    for (std::uint64_t i = 10; i < 1010; ++i)
        CHECK(feed.submit({Kind::Timer, i, 1, t+3s, {}}, t) == Update::Full);
    const auto visible = feed.snapshot(t);
    REQUIRE(visible.size() == 3);
    CHECK(visible.front().kind == Kind::Permission);
    CHECK(feed.snapshot(t, Kind::Lesson).size() == 1);
    CHECK(feed.snapshot(t+3s).empty());
}

TEST_CASE("activity revisions coalesce and cancellation wins", "[activity-feed]") {
    const Clock::time_point t{};
    Feed feed;
    const auto deadline = t+5s;
    REQUIRE(feed.submit({Kind::Voice, 1, 1, deadline, 10}, t) == Update::Accepted);
    CHECK(feed.submit({Kind::Voice, 1, 2, deadline, 5}, t) == Update::Stale);
    CHECK(feed.submit({Kind::Voice, 1, 2, deadline, 25}, t) == Update::Accepted);
    CHECK(feed.submit({Kind::Voice, 1, 2, deadline, 25}, t) == Update::Stale);
    REQUIRE(feed.snapshot(t).size() == 1);
    CHECK(feed.snapshot(t).front().percent == 25);
    CHECK(feed.submit({Kind::Voice, 1, 3, t+1s, {}, true}, t) == Update::Accepted);
    CHECK(feed.snapshot(t+2s).empty());
    CHECK(feed.submit({Kind::Voice, 1, 4, deadline, 80}, t+2s) == Update::Stale);
    CHECK(feed.submit({Kind::Timer, 2, 1, deadline, 101}, t) == Update::Invalid);
    CHECK(feed.submit({Kind::Timer, 3, 1, deadline, {}}, t) == Update::Accepted);
    feed.clear();
    CHECK(feed.snapshot(t).empty());
}