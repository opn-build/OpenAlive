// When to act and when to wake up. No Windows headers: time comes in as numbers.
#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>

namespace oa {

using Ms = std::int64_t;

inline constexpr Ms kGrid = 2000;          // v1.3.0 checks every 2 s
inline constexpr Ms kStartupDelay = 5000;  // v1.3.0 waits before the first action
inline constexpr Ms kDwell = 80;           // pause between moving out and back
inline constexpr Ms kDay = 24LL * 60 * 60 * 1000;

struct WorkHours {
    Ms start;  // milliseconds since midnight
    Ms end;
};

struct DayState {
    bool inside;
    Ms until_change;
};

constexpr DayState day_state(WorkHours work, Ms time_of_day) {
    if (time_of_day >= work.start && time_of_day < work.end) return {true, work.end - time_of_day};
    const Ms until = work.start - time_of_day;
    return {false, until > 0 ? until : until + kDay};
}

struct Conditions {
    Ms now;
    Ms interval;
    bool active;
    bool locked;
    std::optional<Ms> idle_for;      // empty: could not be read
    std::optional<Ms> until_change;  // next schedule change
};

struct Step {
    bool act;
    std::optional<Ms> wake_at;  // empty: sleep until something changes
};

class Timing {
public:
    explicit constexpr Timing(Ms now) : origin_(now), next_action_(now + kStartupDelay) {}

    constexpr Step step(const Conditions& c) {
        const Ms change = c.until_change ? c.now + *c.until_change : kNever;
        if (!c.active) return {false, wake(change)};
        // ADR 0003: skip, and read the lock state again once per interval.
        if (c.locked) return {false, wake(std::min(change, c.now + c.interval))};

        bool act = false;
        if (c.now >= next_action_) {
            if (!c.idle_for) {
                next_action_ = c.now + c.interval;
            } else if (*c.idle_for < c.interval) {
                // ADR 0002: last user input + interval.
                next_action_ = c.now - *c.idle_for + c.interval;
            } else {
                act = true;
                next_action_ = c.now + kDwell + c.interval;
            }
        }
        return {act, wake(std::min(change, on_grid(next_action_)))};
    }

private:
    static constexpr Ms kNever = INT64_MAX;

    constexpr Ms on_grid(Ms t) const { return origin_ + (t - origin_ + kGrid - 1) / kGrid * kGrid; }
    static constexpr std::optional<Ms> wake(Ms t) {
        return t == kNever ? std::nullopt : std::optional{t};
    }

    Ms origin_;
    Ms next_action_;
};

}  // namespace oa
