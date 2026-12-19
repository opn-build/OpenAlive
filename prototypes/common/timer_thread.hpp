#pragma once
#include "messages.hpp"
#include "raii.hpp"
#include "timing.hpp"

#include <mutex>
#include <optional>
#include <thread>

namespace oa {

// Written by the UI thread, copied by the timer thread.
struct Inputs {
    bool active = false;
    bool ignore_idle = false;
    int interval_seconds = 30;
    std::optional<WorkHours> work;
    Ms clock_offset = 0;               // test hook
    std::optional<bool> forced_lock;   // test hook
};

// Local time of day, moved by the test offset.
Ms time_of_day(Ms offset);
Status status_of(const Inputs& inputs);

class TimerThread {
public:
    TimerThread(HWND window, const Inputs& inputs);
    ~TimerThread();
    TimerThread(const TimerThread&) = delete;
    TimerThread& operator=(const TimerThread&) = delete;

    void publish(const Inputs& inputs);
    // Time, power or session changed: compute everything again.
    void wake(const char* reason);

private:
    void run() noexcept;
    Inputs copy();

    HWND window_;
    std::mutex mutex_;
    Inputs inputs_;
    Handle timer_, wake_, exit_;
    std::thread thread_;  // last: starts when everything above exists
};

}  // namespace oa
