#include "platform/timer_thread.hpp"

#include "platform/system_clock.hpp"

#include <gtest/gtest.h>

#include <atomic>

namespace {

using namespace oa;
using namespace std::chrono_literals;

// Counts instead of sending. Nobody uses this PC.
struct CountingInput : Input {
    Result move_by(std::int32_t, std::int32_t) override { return ++moves, Result{}; }
    Result set_cursor(Position) override { return {}; }
    Result tap(Key) override { return {}; }
    std::optional<Position> cursor() override { return Position{1, 2}; }
    std::optional<Duration> since_last_input() override { return 24h; }
    std::optional<bool> session_locked() override { return locked.load(); }

    std::atomic<int> moves = 0;
    std::atomic<bool> locked = false;
};

struct Recorder : EventSink {
    void publish(const EngineEvent& event) override {
        const std::scoped_lock lock(mutex);
        events.push_back(event);
    }
    std::size_t count() {
        const std::scoped_lock lock(mutex);
        return events.size();
    }
    std::mutex mutex;
    std::vector<EngineEvent> events;
};

bool eventually(auto condition, Duration limit) {
    for (Duration waited{}; waited < limit; waited += 10ms) {
        if (condition()) return true;
        Sleep(10);
    }
    return condition();
}

DWORD handles() {
    DWORD count = 0;
    GetProcessHandleCount(GetCurrentProcess(), &count);
    return count;
}

TEST(TimerThread, ActsOnTimeAndStops) {
    SystemClock clock;
    CountingInput input;
    Recorder recorder;
    const Duration start = clock.monotonic();
    TimerThread thread(clock, input, recorder, {Settings{}, true});
    EXPECT_TRUE(eventually([&] { return recorder.count() == 2; }, 8s));  // status and action
    const Duration passed = clock.monotonic() - start;
    EXPECT_GE(passed, 6s);
    EXPECT_LT(passed, 6300ms);
    EXPECT_EQ(input.moves, 1);
}

TEST(TimerThread, FollowsPublishedChanges) {
    SystemClock clock;
    CountingInput input;
    Recorder recorder;
    TimerThread thread(clock, input, recorder, {Settings{}, false});
    ASSERT_TRUE(eventually([&] { return recorder.count() == 1; }, 2s));
    thread.publish({Settings{}, true});
    ASSERT_TRUE(eventually([&] { return recorder.count() == 2; }, 3s));
    const std::scoped_lock lock(recorder.mutex);
    EXPECT_EQ(std::get<StatusChanged>(recorder.events[0]).status, Status::manual_off);
    EXPECT_EQ(std::get<StatusChanged>(recorder.events[1]).status, Status::active);
}

TEST(TimerThread, StartsAndStopsManyTimesWithoutLeaks) {
    SystemClock clock;
    CountingInput input;
    Recorder recorder;
    const auto cycle = [&](int i) {
        TimerThread thread(clock, input, recorder, {Settings{}, i % 2 == 0});
        if (i % 3 == 0) thread.wake();
        if (i % 5 == 0) thread.publish({Settings{}, true});
    };
    for (int i = 0; i < 20; ++i) cycle(i);
    const DWORD before = handles();
    for (int i = 0; i < 500; ++i) cycle(i);
    EXPECT_LE(handles(), before + 2);
    EXPECT_EQ(input.moves, 0);
}

TEST(PostedEvents, KeepTheirData) {
    for (const Status status : {Status::active, Status::manual_off, Status::outside_hours, Status::lunch})
        EXPECT_EQ(std::get<StatusChanged>(decode(encode(StatusChanged{status}))).status, status);
    const auto done = std::get<ActionDone>(decode(encode(ActionDone{500, Key::caps_lock})));
    EXPECT_EQ(done.pixels, 500);
    EXPECT_EQ(done.key, Key::caps_lock);
    EXPECT_EQ(std::get<ActionDone>(decode(encode(ActionDone{1, Key::shift}))).key, Key::shift);
    EXPECT_FALSE(std::get<ActionDone>(decode(encode(ActionDone{1, {}}))).key);
    EXPECT_EQ(std::get<ActionFailed>(decode(encode(ActionFailed{0xFFFFFFFF}))).code, 0xFFFFFFFFu);
}

}  // namespace
