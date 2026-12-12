#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace buddy::activity {

// In-process UI state only. An activity never authorizes a desktop action.
enum class Kind { Voice, Lesson, Timer, Permission };
enum class Update { Accepted, Stale, Invalid, Full };

using Clock = std::chrono::steady_clock;

struct Event {
    Kind kind;
    std::uint64_t id;
    std::uint64_t revision;
    Clock::time_point deadline;
    std::optional<unsigned> percent;
    bool cancelled = false;
};

// Owned by the UI thread. Consumers pull snapshots by scope rather than blocking
// producers with callbacks. A cancelled ID stays retired through its deadline.
class Feed {
public:
    explicit Feed(std::size_t capacity = 64);
    Update submit(Event event, Clock::time_point now);
    std::vector<Event> snapshot(Clock::time_point now, std::optional<Kind> kind = {});
    void clear() noexcept { events_.clear(); }

private:
    void expire(Clock::time_point now);
    const std::size_t capacity_;
    std::vector<Event> events_;
};

}  // namespace buddy::activity