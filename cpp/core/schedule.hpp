// Whether the app should be active now, and what comes next.
#pragma once
#include "core/clock.hpp"
#include "core/config.hpp"

#include <optional>
#include <string_view>

namespace oa {

enum class Status { active, manual_off, outside_hours, lunch };

// Minutes since midnight. Accepts the same loose forms as v1.3.0.
std::optional<int> parse_time(std::string_view text);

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
