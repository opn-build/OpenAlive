#include "core/schedule.hpp"
#include "tests/fake_clock.hpp"
#include "tests/files.hpp"
#include "tests/golden_schedule.hpp"

#include <gtest/gtest.h>

#include <map>

namespace {

using namespace std::chrono_literals;
using oa::next_event;
using oa::NextEvent;
using oa::parse_time;
using oa::Settings;
using oa::Status;
using oa::status_at;
using oa::until_status_change;

Settings scheduled() {
    Settings settings;
    settings.schedule_enabled = true;
    return settings;
}

constexpr int at(int hour, int minute) { return hour * 60 + minute; }

TEST(Schedule, ManualOff) { EXPECT_EQ(status_at(scheduled(), false, at(10, 0)), Status::manual_off); }

TEST(Schedule, ActiveWhenScheduleDisabled) { EXPECT_EQ(status_at(Settings{}, true, at(3, 0)), Status::active); }

TEST(Schedule, FollowsWorkHours) {
    EXPECT_EQ(status_at(scheduled(), true, at(10, 0)), Status::active);
    EXPECT_EQ(status_at(scheduled(), true, at(6, 30)), Status::outside_hours);
    EXPECT_EQ(status_at(scheduled(), true, at(19, 0)), Status::outside_hours);
}

TEST(Schedule, Lunch) {
    Settings settings = scheduled();
    EXPECT_EQ(status_at(settings, true, at(13, 30)), Status::lunch);
    settings.lunch_enabled = false;
    EXPECT_EQ(status_at(settings, true, at(13, 30)), Status::active);
}

TEST(Schedule, WorkHourBoundariesAreInclusive) {
    EXPECT_EQ(status_at(scheduled(), true, at(8, 0)), Status::active);
    EXPECT_EQ(status_at(scheduled(), true, at(18, 0)), Status::active);
    EXPECT_EQ(status_at(scheduled(), true, at(18, 1)), Status::outside_hours);
}

TEST(Schedule, ParsesTimesLikeGo) {
    for (const auto& line : golden_lines("parse_time.txt")) {
        const auto parts = split(line, ' ');
        ASSERT_EQ(parts.size(), 2u);
        const auto minutes = parse_time(from_hex(parts[0]));
        EXPECT_EQ(minutes ? std::to_string(*minutes) : "-", parts[1]) << parts[0];
    }
}

TEST(Schedule, StatusMatchesGo) {
    const std::map<std::string, Status> names{{"active", Status::active},
                                              {"manual_off", Status::manual_off},
                                              {"outside_hours", Status::outside_hours},
                                              {"lunch", Status::lunch}};
    const auto lines = golden_lines("schedule.txt");
    EXPECT_GT(lines.size(), 2000u);
    for (const auto& line : lines) {
        GoldenSchedule c(line);
        EXPECT_EQ(status_at(c.settings, c.manual_on, c.clock.minute_of_day()), names.at(c.status)) << line;
    }
}

TEST(Schedule, NextEventGivesKindAndWholeMinutes) {
    using Kind = NextEvent::Kind;
    const Settings settings = scheduled();
    FakeClock clock(12h + 30min + 1s);
    EXPECT_EQ(next_event(settings, Status::active, clock), (NextEvent{Kind::lunch_starts, 29}));
    clock.set_local(15h);
    EXPECT_EQ(next_event(settings, Status::active, clock), (NextEvent{Kind::work_ends, 180}));
    clock.set_local(13h + 30min);
    EXPECT_EQ(next_event(settings, Status::lunch, clock), (NextEvent{Kind::lunch_ends, 30}));
    clock.set_local(19h);
    EXPECT_EQ(next_event(settings, Status::outside_hours, clock), (NextEvent{Kind::work_starts, 13 * 60}));
    EXPECT_EQ(next_event(settings, Status::manual_off, clock), (NextEvent{Kind::switched_off}));
    EXPECT_EQ(next_event(Settings{}, Status::active, clock), (NextEvent{Kind::no_schedule}));
}

TEST(Schedule, NextEventIsUnknownWithoutValidTimes) {
    Settings settings = scheduled();
    settings.work_start = settings.work_end = settings.lunch_end = "x";
    settings.lunch_enabled = false;
    FakeClock clock(10h);
    for (const Status status : {Status::active, Status::outside_hours, Status::lunch})
        EXPECT_EQ(next_event(settings, status, clock).kind, NextEvent::Kind::unknown);
}

TEST(Schedule, NextEventUsesRealTimeOnDaysWithClockChange) {
    struct ShortDay : FakeClock {  // clocks go forward one hour before the event
        using FakeClock::FakeClock;
        oa::Duration until(int days, int minute) override { return FakeClock::until(days, minute) - 1h; }
    } clock(1h);
    EXPECT_EQ(next_event(scheduled(), Status::outside_hours, clock).minutes, 6 * 60);
}

TEST(Schedule, NothingChangesWithoutASchedule) {
    FakeClock clock(10h);
    EXPECT_FALSE(until_status_change(Settings{}, true, clock));
    EXPECT_FALSE(until_status_change(scheduled(), false, clock));
    Settings invalid = scheduled();
    invalid.work_start = "x";
    invalid.lunch_enabled = false;
    EXPECT_FALSE(until_status_change(invalid, true, clock));
}

TEST(Schedule, ChangesAfterTheInclusiveLastMinute) {
    FakeClock clock(17h + 59min + 30s);
    EXPECT_EQ(until_status_change(scheduled(), true, clock), 90s);
}

// The first minute with a different status must be the one announced.
TEST(Schedule, AnnouncesTheFirstChange) {
    for (const auto& line : golden_lines("schedule.txt")) {
        GoldenSchedule c(line);
        const int now = c.clock.minute_of_day();
        const auto status = [&](int minute) { return status_at(c.settings, c.manual_on, minute % at(24, 0)); };
        std::optional<oa::Duration> expected;
        for (int minute = now + 1; minute <= now + at(24, 0) && !expected; ++minute) {
            if (status(minute) != status(now)) expected = c.clock.until(0, minute);
        }
        EXPECT_EQ(until_status_change(c.settings, c.manual_on, c.clock), expected) << line;
    }
}

}  // namespace
