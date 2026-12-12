#include "core/activity_feed.h"

#include <algorithm>

namespace buddy::activity {
namespace {
int priority(Kind kind) {
    switch (kind) {
        case Kind::Permission: return 3;
        case Kind::Voice: return 2;
        case Kind::Lesson: return 1;
        case Kind::Timer: return 0;
    }
    return -1;
}
}

Feed::Feed(std::size_t capacity) : capacity_(std::clamp<std::size_t>(capacity, 1, 256)) {
    events_.reserve(capacity_);
}

void Feed::expire(Clock::time_point now) {
    std::erase_if(events_, [now](const Event& item) { return item.deadline <= now; });
}

Update Feed::submit(Event event, Clock::time_point now) {
    if (priority(event.kind) < 0 || !event.id || !event.revision || event.deadline <= now ||
        (event.percent && *event.percent > 100))
        return Update::Invalid;
    expire(now);
    const auto current = std::find_if(events_.begin(), events_.end(), [&](const Event& item) {
        return item.id == event.id && item.kind == event.kind;
    });
    if (current != events_.end()) {
        if (current->cancelled || event.revision <= current->revision ||
            (!event.cancelled && current->percent && event.percent && *event.percent < *current->percent))
            return Update::Stale;
        event.deadline = current->deadline; // Updates cannot extend or shorten the original activity lifetime.
        *current = event;
        return Update::Accepted;
    }
    if (events_.size() == capacity_) {
        auto victim = events_.end();
        for (auto it = events_.begin(); it != events_.end(); ++it) {
            if (it->cancelled || priority(it->kind) >= priority(event.kind)) continue;
            if (victim == events_.end() || priority(it->kind) < priority(victim->kind) ||
                (priority(it->kind) == priority(victim->kind) && it->deadline < victim->deadline))
                victim = it;
        }
        if (victim == events_.end()) return Update::Full;
        *victim = event;
        return Update::Accepted;
    }
    events_.push_back(event);
    return Update::Accepted;
}

std::vector<Event> Feed::snapshot(Clock::time_point now, std::optional<Kind> kind) {
    expire(now);
    std::vector<Event> visible;
    for (const auto& item : events_) {
        if (!item.cancelled && (!kind || *kind == item.kind)) visible.push_back(item);
    }
    std::stable_sort(visible.begin(), visible.end(), [](const Event& a, const Event& b) {
        return priority(a.kind) > priority(b.kind);
    });
    return visible;
}

}  // namespace buddy::activity