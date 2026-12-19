#pragma once
#include "core/clock.hpp"

// Days of 24 hours, moved by the test.
class FakeClock : public oa::Clock {
public:
    explicit FakeClock(oa::Duration time_of_day = {}) : local_(time_of_day) {}

    int minute_of_day() override {
        return static_cast<int>(local_ % std::chrono::days{1} / std::chrono::minutes{1});
    }
    oa::Duration until(int days_ahead, int minute) override {
        return std::chrono::days{days_ahead} + std::chrono::minutes{minute} - local_ % std::chrono::days{1};
    }
    oa::Duration monotonic() override { return monotonic_; }
    void pause(oa::Duration time) override { advance(time); }

    void advance(oa::Duration time) {
        local_ += time;
        monotonic_ += time;
    }
    void set_local(oa::Duration time_of_day) { local_ = time_of_day; }

private:
    oa::Duration local_;
    oa::Duration monotonic_ = std::chrono::hours{5};
};
