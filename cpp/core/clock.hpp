#pragma once
#include <chrono>

namespace oa {

using Duration = std::chrono::nanoseconds;

// Interface to the system clocks.
class Clock {
public:
    virtual ~Clock() = default;

    // Local minutes since midnight.
    virtual int minute_of_day() = 0;

    // Real time left until a local time, today or on a later day. Negative if it
    // has passed. `minute` may be 1440, the next midnight. Days with a daylight
    // saving change are not 24 hours long.
    virtual Duration until(int days_ahead, int minute) = 0;

    // Never goes back, and includes the time spent in suspend.
    virtual Duration monotonic() = 0;

    virtual void pause(Duration time) = 0;
};

}  // namespace oa
