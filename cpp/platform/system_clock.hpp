#pragma once
#include "core/clock.hpp"
#include "platform/windows.hpp"

namespace oa {

class SystemClock : public Clock {
public:
    SystemClock();

    int minute_of_day() override;
    Duration until(int days_ahead, int minute) override;
    Duration monotonic() override;
    void pause(Duration time) override;

private:
    Handle timer_;
};

// Seconds since local midnight, for the log.
int local_time_of_day();

}  // namespace oa
