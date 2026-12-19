#include "timing.hpp"

#include <cstdio>

using namespace oa;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}

int main() {
    const Conditions base{.now = 0, .interval = 30'000, .active = true, .locked = false,
                          .idle_for = kDay, .until_change = {}};
    auto at = [&](Ms now) { auto c = base; c.now = now; return c; };

    {
        Timing t(0);
        auto s = t.step(at(0));
        check(!s.act && s.wake_at == 6000, "first action on the first grid point after 5 s");
        s = t.step(at(6000));
        check(s.act && s.wake_at == 38'000, "next action keeps the v1.3.0 spacing");
        s = t.step(at(20'000));
        check(!s.act && s.wake_at == 38'000, "an early wake-up changes nothing");
    }
    {
        Timing t(0);
        auto c = at(6000);
        c.idle_for = 1000;
        auto s = t.step(c);
        check(!s.act && s.wake_at == 36'000, "user active: last input + interval, on the grid");
        check(t.step(at(36'000)).act, "acts once the user is idle");
    }
    {
        Timing t(0);
        auto c = at(6000);
        c.idle_for = {};
        check(!t.step(c).act, "unknown idle time never acts");
    }
    {
        Timing t(0);
        auto c = at(6000);
        c.locked = true;
        auto s = t.step(c);
        check(!s.act && s.wake_at == 36'000, "locked: reads the state again after one interval");
        c.until_change = 10'000;
        check(t.step(c).wake_at == 16'000, "locked: still follows the schedule");
    }
    {
        Timing t(0);
        auto c = at(6000);
        c.active = false;
        check(!t.step(c).wake_at, "off: no wake-ups");
        c.until_change = 60'000;
        check(t.step(c).wake_at == 66'000, "outside hours: only the next change");
        check(t.step(at(8000)).act, "acts at once when activated later");
    }
    {
        Timing t(0);
        auto s = t.step(at(3'600'000));
        check(s.act && s.wake_at == 3'632'000, "one action after a long sleep, not several");
    }
    {
        constexpr WorkHours work{9 * 3'600'000, 18 * 3'600'000};
        check(day_state(work, 9 * 3'600'000).inside, "start is inside");
        check(!day_state(work, 18 * 3'600'000).inside, "end is outside");
        check(day_state(work, 8 * 3'600'000).until_change == 3'600'000, "before work");
        check(day_state(work, 23 * 3'600'000).until_change == 10 * 3'600'000, "after work: tomorrow");
    }
    std::printf("%d failures\n", failures);
    return failures != 0;
}
