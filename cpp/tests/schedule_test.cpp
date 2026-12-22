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
    settings.work_start = "08:00";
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
        if (c.is_overnight()) continue;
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

// ADR 0008: hours that cross midnight.

Settings overnight() {
    Settings settings = scheduled();
    settings.work_start = "22:00";
    settings.work_end = "06:00";
    settings.lunch_start = "23:30";
    settings.lunch_end = "00:30";
    return settings;
}

TEST(Overnight, FollowsWorkHoursAcrossMidnight) {
    Settings settings = overnight();
    settings.lunch_enabled = false;
    for (const int minute : {at(22, 0), at(23, 59), at(0, 0), at(3, 0), at(6, 0)})
        EXPECT_EQ(status_at(settings, true, minute), Status::active) << minute;
    for (const int minute : {at(6, 1), at(12, 0), at(21, 59)})
        EXPECT_EQ(status_at(settings, true, minute), Status::outside_hours) << minute;
}

TEST(Overnight, LunchMayCrossMidnight) {
    for (const int minute : {at(23, 30), at(0, 0), at(0, 30)})
        EXPECT_EQ(status_at(overnight(), true, minute), Status::lunch) << minute;
    for (const int minute : {at(22, 0), at(23, 29), at(0, 31), at(6, 0)})
        EXPECT_EQ(status_at(overnight(), true, minute), Status::active) << minute;
}

TEST(Overnight, LunchMayBeOnEitherSideOfMidnight) {
    Settings settings = overnight();
    settings.lunch_start = "02:00";
    settings.lunch_end = "03:00";
    EXPECT_EQ(status_at(settings, true, at(2, 30)), Status::lunch);
    EXPECT_EQ(status_at(settings, true, at(23, 0)), Status::active);
    settings.lunch_start = "22:30";
    settings.lunch_end = "23:00";
    EXPECT_EQ(status_at(settings, true, at(22, 45)), Status::lunch);
    EXPECT_EQ(status_at(settings, true, at(2, 30)), Status::active);
}

TEST(Overnight, LunchInTheWrongOrderNeverHappens) {
    Settings settings = overnight();
    settings.lunch_start = "03:00";
    settings.lunch_end = "02:00";
    for (int minute = 0; minute < at(24, 0); ++minute)
        EXPECT_NE(status_at(settings, true, minute), Status::lunch) << minute;
}

TEST(Overnight, AnnouncesTheNextEventAcrossMidnight) {
    using Kind = NextEvent::Kind;
    const auto event = [](oa::Duration now) {
        FakeClock clock(now);
        return next_event(overnight(), status_at(overnight(), true, clock.minute_of_day()), clock);
    };
    EXPECT_EQ(event(22h), (NextEvent{Kind::lunch_starts, 90}));
    EXPECT_EQ(event(23h + 45min), (NextEvent{Kind::lunch_ends, 45}));
    EXPECT_EQ(event(10min), (NextEvent{Kind::lunch_ends, 20}));
    EXPECT_EQ(event(30min + 30s), (NextEvent{Kind::lunch_ends, 0}));
    EXPECT_EQ(event(1h), (NextEvent{Kind::work_ends, 300}));
    EXPECT_EQ(event(6h + 30s), (NextEvent{Kind::work_ends, 0}));
    EXPECT_EQ(event(7h), (NextEvent{Kind::work_starts, 15 * 60}));

    Settings no_lunch = overnight();
    no_lunch.lunch_enabled = false;
    FakeClock clock(23h);
    EXPECT_EQ(next_event(no_lunch, Status::active, clock), (NextEvent{Kind::work_ends, 7 * 60}));

    Settings lunch_after_midnight = overnight();
    lunch_after_midnight.lunch_start = "02:00";
    lunch_after_midnight.lunch_end = "03:00";
    EXPECT_EQ(next_event(lunch_after_midnight, Status::active, clock), (NextEvent{Kind::lunch_starts, 180}));
}

TEST(Overnight, ChangesAtTheRightMoments) {
    const auto left = [](oa::Duration now) {
        FakeClock clock(now);
        return until_status_change(overnight(), true, clock);
    };
    EXPECT_EQ(left(21h), 1h);
    EXPECT_EQ(left(22h), 90min);
    EXPECT_EQ(left(23h + 30min), 61min);
    EXPECT_EQ(left(1h), 5h + 1min);
    EXPECT_EQ(left(6h + 1min), 15h + 59min);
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
