#include "timer_thread.hpp"

#include "trace.hpp"

#include <wtsapi32.h>

#include <system_error>

namespace oa {

static constexpr int kPixels = 5;

static Handle require(HANDLE h) {
    if (!h) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    return Handle(h);
}

Ms time_of_day(Ms offset) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    const Ms now = ((t.wHour * 60LL + t.wMinute) * 60 + t.wSecond) * 1000 + t.wMilliseconds;
    return ((now + offset) % kDay + kDay) % kDay;
}

Status status_of(const Inputs& in) {
    if (!in.active) return Status::manual_off;
    if (in.work && !day_state(*in.work, time_of_day(in.clock_offset)).inside) return Status::outside_hours;
    return Status::active;
}

static std::optional<Ms> idle_for() {
    LASTINPUTINFO info{.cbSize = sizeof info};
    if (!GetLastInputInfo(&info)) return std::nullopt;
    return static_cast<DWORD>(GetTickCount() - info.dwTime);  // survives the 49-day wrap
}

// Unknown counts as unlocked (ADR 0003).
static bool session_locked() {
    WTSINFOEXW* info = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx,
                                     reinterpret_cast<LPWSTR*>(&info), &bytes))
        return false;
    const bool locked = bytes >= sizeof *info && info->Level == 1 &&
                        info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
    WTSFreeMemory(info);
    return locked;
}

TimerThread::TimerThread(HWND window, const Inputs& inputs)
    : window_(window),
      inputs_(inputs),
      timer_(require(CreateWaitableTimerW(nullptr, FALSE, nullptr))),
      wake_(require(CreateEventW(nullptr, FALSE, FALSE, nullptr))),
      exit_(require(CreateEventW(nullptr, TRUE, FALSE, nullptr))),
      thread_([this] { run(); }) {}

TimerThread::~TimerThread() {
    SetEvent(exit_.get());
    thread_.join();
}

void TimerThread::publish(const Inputs& inputs) {
    {
        const std::scoped_lock lock(mutex_);
        inputs_ = inputs;
    }
    wake("inputs");
}

void TimerThread::wake(const char* reason) {
    trace("notice %s", reason);
    SetEvent(wake_.get());
}

Inputs TimerThread::copy() {
    const std::scoped_lock lock(mutex_);
    return inputs_;
}

void TimerThread::run() noexcept {
    Timing timing(static_cast<Ms>(GetTickCount64()));
    std::optional<Status> last;
    const HANDLE handles[] = {exit_.get(), wake_.get(), timer_.get()};

    for (;;) {
        const Inputs in = copy();
        const Status status = status_of(in);
        if (status != last) {
            last = status;
            trace("status %d", static_cast<int>(status));
            PostMessageW(window_, kStatusChanged, static_cast<WPARAM>(status), 0);
        }

        Conditions c{.now = static_cast<Ms>(GetTickCount64()),
                     .interval = in.interval_seconds * 1000LL,
                     .active = status == Status::active,
                     .locked = false,
                     .idle_for = {},
                     .until_change = {}};
        if (c.active) {
            c.locked = in.forced_lock ? *in.forced_lock : session_locked();
            c.idle_for = in.ignore_idle ? std::optional<Ms>(kDay) : idle_for();
        }
        if (in.active && in.work) c.until_change = day_state(*in.work, time_of_day(in.clock_offset)).until_change;

        const Step step = timing.step(c);
        if (step.act) {
            // Dry run: the real build sends input here. Nothing is simulated.
            trace("action");
            PostMessageW(window_, kAction, kPixels, 0);
        }

        if (step.wake_at) {
            // 16 ms more than needed: the tick count advances in steps of that size.
            const Ms wait = std::max<Ms>(*step.wake_at - static_cast<Ms>(GetTickCount64()), 0) + 16;
            LARGE_INTEGER due{.QuadPart = -wait * 10'000};
            SetWaitableTimer(timer_.get(), &due, 0, nullptr, nullptr, FALSE);
            trace("sleep %lld%s", wait, c.locked ? " locked" : "");
        } else {
            CancelWaitableTimer(timer_.get());
            trace("sleep forever");
        }

        for (bool again = false; !again;) {
            switch (MsgWaitForMultipleObjectsEx(3, handles, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE)) {
            case WAIT_OBJECT_0: return;
            case WAIT_OBJECT_0 + 1:
            case WAIT_OBJECT_0 + 2: again = true; break;
            case WAIT_OBJECT_0 + 3: {
                MSG msg;
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
                break;
            }
            default: trace("wait failed %lu", GetLastError()); return;
            }
        }
    }
}

}  // namespace oa
