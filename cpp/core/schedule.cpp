#include "core/schedule.hpp"

#include <algorithm>

namespace oa {
namespace {

// Empty if a time is not valid; then the app is always within hours.
std::optional<Shift> shift_of(const Settings& settings) {
    const auto start = parse_time(settings.work_start);
    const auto end = parse_time(settings.work_end);
    if (!start || !end) return {};
    return Shift{*start, *end};
}

int order(const std::optional<Shift>& shift, int minute) { return shift ? shift->order(minute) : minute; }

}  // namespace

Status status_at(const Settings& settings, bool manual_on, int minute_of_day) {
    if (!manual_on) return Status::manual_off;
    if (!settings.schedule_enabled) return Status::active;
    const auto shift = shift_of(settings);
    if (shift && !shift->contains(minute_of_day)) return Status::outside_hours;
    const auto lunch_start = parse_time(settings.lunch_start);
    const auto lunch_end = parse_time(settings.lunch_end);
    const int now = order(shift, minute_of_day);
    if (settings.lunch_enabled && lunch_start && lunch_end && order(shift, *lunch_start) <= now &&
        now <= order(shift, *lunch_end))
        return Status::lunch;
    return Status::active;
}

NextEvent next_event(const Settings& settings, Status status, Clock& clock) {
    using Kind = NextEvent::Kind;
    const auto shift = shift_of(settings);
    const int now = clock.minute_of_day();
    const auto event = [&](Kind kind, const std::string& time) -> NextEvent {
        const auto minute = parse_time(time);
        if (!minute) return {Kind::unknown};
        const bool tomorrow = shift && shift->overnight() && *minute < now;
        const auto left = std::chrono::duration_cast<std::chrono::minutes>(clock.until(tomorrow, *minute));
        return {kind, std::max(0, static_cast<int>(left.count()))};
    };
    switch (status) {
        case Status::manual_off:
            return {Kind::switched_off};
        case Status::outside_hours:
            if (const auto start = parse_time(settings.work_start)) {
                Duration left = clock.until(0, *start);
                if (left <= Duration::zero()) left = clock.until(1, *start);
                return {Kind::work_starts, static_cast<int>(left / std::chrono::minutes{1})};
            }
            break;
        case Status::lunch:
            return event(Kind::lunch_ends, settings.lunch_end);
        case Status::active: {
            if (!settings.schedule_enabled) return {Kind::no_schedule};
            const auto lunch = parse_time(settings.lunch_start);
            if (settings.lunch_enabled && lunch && order(shift, now) < order(shift, *lunch))
                return event(Kind::lunch_starts, settings.lunch_start);
            return event(Kind::work_ends, settings.work_end);
        }
    }
    return {Kind::unknown};
}

std::optional<Duration> until_status_change(const Settings& settings, bool manual_on, Clock& clock) {
    if (!manual_on || !settings.schedule_enabled) return {};

    const auto status = [&](int minute) { return status_at(settings, true, minute % kMinutesPerDay); };
    std::optional<Duration> nearest;
    const auto consider = [&](const std::string& time, int offset) {
        const auto parsed = parse_time(time);
        if (!parsed) return;
        const int minute = *parsed + offset;
        if (status(minute) == status(minute + kMinutesPerDay - 1)) return;
        Duration left = clock.until(0, minute);
        if (left <= Duration::zero()) left = clock.until(1, minute);
        if (!nearest || left < *nearest) nearest = left;
    };
    // The last minute of a range still belongs to it.
    consider(settings.work_start, 0);
    consider(settings.work_end, 1);
    consider(settings.lunch_start, 0);
    consider(settings.lunch_end, 1);
    return nearest;
}

}  // namespace oa
