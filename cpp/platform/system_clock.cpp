#include "platform/system_clock.hpp"

#include <realtimeapiset.h>

namespace oa {
namespace {

using Ticks = std::chrono::duration<std::int64_t, std::ratio<1, 10'000'000>>;  // those of FILETIME

constexpr Ticks to_ticks(FILETIME time) {
    return Ticks{static_cast<std::int64_t>(time.dwHighDateTime) << 32 | time.dwLowDateTime};
}

constexpr FILETIME to_filetime(Ticks ticks) {
    return {static_cast<DWORD>(ticks.count()), static_cast<DWORD>(ticks.count() >> 32)};
}

}  // namespace

// Windows 10 before version 1803 has no high resolution timers.
SystemClock::SystemClock()
    : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS)) {
    if (!timer_) timer_.reset(require(CreateWaitableTimerW(nullptr, FALSE, nullptr)));
}

int SystemClock::minute_of_day() { return local_time_of_day() / 60; }

Duration SystemClock::until(int days_ahead, int minute) {
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    SYSTEMTIME utc;
    SYSTEMTIME local;
    FileTimeToSystemTime(&now, &utc);
    SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local);

    // The same calculation on local time, and only then back to UTC, so a daylight
    // saving change on the way counts.
    local.wHour = local.wMinute = local.wSecond = local.wMilliseconds = 0;
    FILETIME midnight;
    SystemTimeToFileTime(&local, &midnight);
    const FILETIME target = to_filetime(to_ticks(midnight) + std::chrono::days{days_ahead} + std::chrono::minutes{minute});
    FILETIME target_utc;
    FileTimeToSystemTime(&target, &local);
    TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc);
    SystemTimeToFileTime(&utc, &target_utc);
    return to_ticks(target_utc) - to_ticks(now);
}

Duration SystemClock::monotonic() {
    ULONGLONG ticks = 0;
    QueryInterruptTimePrecise(&ticks);
    return Ticks{static_cast<std::int64_t>(ticks)};
}

void SystemClock::pause(Duration time) {
    const LARGE_INTEGER due{.QuadPart = -std::chrono::ceil<Ticks>(time).count()};
    if (!SetWaitableTimer(timer_.get(), &due, 0, nullptr, nullptr, FALSE) ||
        WaitForSingleObject(timer_.get(), INFINITE) != WAIT_OBJECT_0)
        Sleep(static_cast<DWORD>(time / std::chrono::milliseconds{1}));
}

int local_time_of_day() {
    SYSTEMTIME now;
    GetLocalTime(&now);
    return (now.wHour * 60 + now.wMinute) * 60 + now.wSecond;
}

}  // namespace oa
