// Whether the app should be active now, and what comes next.
#pragma once
#include "core/clock.hpp"
#include "core/config.hpp"
#include "core/time_of_day.hpp"

#include <optional>

namespace oa {

enum class Status { active, manual_off, outside_hours, lunch };

// Work hours, in minutes since midnight. An end before the start is on the next day
// (ADR 0008).
struct Shift {
    int start;
    int end;  // included

    bool overnight() const { return end < start; }
    // Puts the minutes of an overnight shift in order by counting from its start.
    int order(int minute) const { return overnight() ? (minute - start + kMinutesPerDay) % kMinutesPerDay : minute; }
    bool contains(int minute) const { return order(start) <= order(minute) && order(minute) <= order(end); }
};

Status status_at(const Settings& settings, bool manual_on, int minute_of_day);

struct NextEvent {
    enum class Kind { switched_off, no_schedule, work_starts, work_ends, lunch_starts, lunch_ends, unknown };
    Kind kind;
    int minutes = 0;  // whole minutes left, for the kinds that happen at a time

    bool operator==(const NextEvent&) const = default;
};

NextEvent next_event(const Settings& settings, Status status, Clock& clock);

// Time left until the schedule changes the status. Empty if it never does.
std::optional<Duration> until_status_change(const Settings& settings, bool manual_on, Clock& clock);

}  // namespace oa
