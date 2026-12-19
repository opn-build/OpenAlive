#pragma once
#include "core/config.hpp"
#include "core/time_of_day.hpp"
#include "tests/fake_clock.hpp"
#include "tests/files.hpp"

// One line of schedule.txt.
struct GoldenSchedule {
    explicit GoldenSchedule(const std::string& line) {
        const auto parts = split(line, '|');
        manual_on = parts.at(0) == "1";
        settings.schedule_enabled = parts.at(1) == "1";
        settings.lunch_enabled = parts.at(2) == "1";
        settings.work_start = parts.at(3);
        settings.work_end = parts.at(4);
        settings.lunch_start = parts.at(5);
        settings.lunch_end = parts.at(6);
        clock = FakeClock(time_of_day(parts.at(7)));
        status = parts.at(8);
        next_event = parts.at(9);
    }

    // Overnight hours work in this build (ADR 0008); in v1.3.0 they never do.
    bool is_overnight() const {
        const auto start = oa::parse_time(settings.work_start);
        const auto end = oa::parse_time(settings.work_end);
        return manual_on && settings.schedule_enabled && start && end && *end < *start;
    }

    // HH:MM:SS.mmm
    static oa::Duration time_of_day(const std::string& text) {
        const auto number = [&](int at, int size) { return std::stoi(text.substr(at, size)); };
        return std::chrono::hours{number(0, 2)} + std::chrono::minutes{number(3, 2)} +
               std::chrono::seconds{number(6, 2)} + std::chrono::milliseconds{number(9, 3)};
    }

    oa::Settings settings;
    bool manual_on;
    FakeClock clock;
    std::string status;
    std::string next_event;
};
