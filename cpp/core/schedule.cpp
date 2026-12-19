#include "core/schedule.hpp"

#include "core/utf8.hpp"

#include <algorithm>
#include <charconv>

namespace oa {
namespace {

constexpr int kDay = 24 * 60;

bool is_space(char32_t c) {
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

// Takes a number from the start of the text as Go's "%d" does: spaces before it
// and a sign are fine, a line feed is not.
std::optional<std::int64_t> take_number(std::string_view& text) {
    while (!text.empty()) {
        const Decoded next = decode_utf8(text);
        if (next.code == '\n') return {};
        if (!is_space(next.code)) break;
        text.remove_prefix(next.size);
    }
    if (text.starts_with('+')) {
        text.remove_prefix(1);
        if (text.starts_with('-')) return {};
    }
    std::int64_t number = 0;
    const auto [stop, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{}) return {};
    text.remove_prefix(stop - text.data());
    return number;
}

struct Range {
    int first;
    int last;  // included

    bool contains(int minute) const { return first <= minute && minute <= last; }
};

std::optional<Range> range(const std::string& start, const std::string& end) {
    const auto first = parse_time(start);
    const auto last = parse_time(end);
    if (!first || !last) return {};
    return Range{*first, *last};
}

std::optional<int> minutes_until(Clock& clock, const std::string& time) {
    const auto minute = parse_time(time);
    if (!minute) return {};
    const auto left = std::chrono::duration_cast<std::chrono::minutes>(clock.until(0, *minute));
    return std::max(0, static_cast<int>(left.count()));
}

}  // namespace

std::optional<int> parse_time(std::string_view text) {
    const auto hour = take_number(text);
    if (!hour || !text.starts_with(':')) return {};
    text.remove_prefix(1);
    const auto minute = take_number(text);
    if (!minute || *hour < 0 || *hour > 23 || *minute < 0 || *minute > 59) return {};
    return static_cast<int>(*hour * 60 + *minute);
}

Status status_at(const Settings& settings, bool manual_on, int minute_of_day) {
    if (!manual_on) return Status::manual_off;
    if (!settings.schedule_enabled) return Status::active;
    const auto work = range(settings.work_start, settings.work_end);
    if (work && !work->contains(minute_of_day)) return Status::outside_hours;
    const auto lunch = range(settings.lunch_start, settings.lunch_end);
    if (settings.lunch_enabled && lunch && lunch->contains(minute_of_day)) return Status::lunch;
    return Status::active;
}

NextEvent next_event(const Settings& settings, Status status, Clock& clock) {
    using Kind = NextEvent::Kind;
    const auto event = [&](Kind kind, const std::string& time) {
        const auto minutes = minutes_until(clock, time);
        return minutes ? NextEvent{kind, *minutes} : NextEvent{Kind::unknown};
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
            if (settings.lunch_enabled && lunch && clock.minute_of_day() < *lunch)
                return event(Kind::lunch_starts, settings.lunch_start);
            return event(Kind::work_ends, settings.work_end);
        }
    }
    return {Kind::unknown};
}

std::optional<Duration> until_status_change(const Settings& settings, bool manual_on, Clock& clock) {
    if (!manual_on || !settings.schedule_enabled) return {};

    const auto status = [&](int minute) { return status_at(settings, true, minute % kDay); };
    std::optional<Duration> nearest;
    const auto consider = [&](const std::string& time, int offset) {
        const auto parsed = parse_time(time);
        if (!parsed) return;
        const int minute = *parsed + offset;
        if (status(minute) == status(minute + kDay - 1)) return;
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
