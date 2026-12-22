#include "core/engine.hpp"
#include "tests/files.hpp"
#include "tests/golden_schedule.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <set>
#include <sstream>

namespace {

using namespace std::chrono_literals;
using oa::Duration;
using oa::Key;
using oa::Position;
using oa::Settings;

constexpr std::int32_t kAcceleration = 2;  // the pointer moves more than asked

// A desktop: own input counts as the last input, as in Windows.
class FakeInput : public oa::Input {
public:
    explicit FakeInput(FakeClock& clock) : clock_(clock) {}

    oa::Result move_by(std::int32_t dx, std::int32_t dy) override {
        log("move", dx, dy);
        ++moves;
        if (move_errors.contains(moves)) return std::unexpected(move_errors[moves]);
        last_input = clock_.monotonic();
        position.x += dx * kAcceleration;
        position.y += dy * kAcceleration;
        return {};
    }
    oa::Result set_cursor(Position to) override {
        log("set", to.x, to.y);
        if (set_error) return std::unexpected(*set_error);
        position = to;
        return {};
    }
    oa::Result tap(Key key) override {
        log("key", static_cast<int>(key), 0);
        if (key_error) return std::unexpected(*key_error);
        last_input = clock_.monotonic();
        return {};
    }
    std::optional<Position> cursor() override {
        ++cursor_reads;
        if (on_cursor_read) on_cursor_read(cursor_reads);
        if (!cursor_readable) return {};
        return position;
    }
    std::optional<Duration> since_last_input() override {
        if (!idle_readable) return {};
        return clock_.monotonic() - last_input;
    }
    std::optional<bool> session_locked() override {
        ++lock_reads;
        return locked;
    }

    struct Call {
        std::string name;
        std::int32_t a, b;
        Duration at;
    };
    std::vector<Call> calls;
    std::map<int, oa::ErrorCode> move_errors;  // by number of the call
    std::optional<oa::ErrorCode> set_error;
    std::optional<oa::ErrorCode> key_error;
    std::function<void(int)> on_cursor_read;
    bool cursor_readable = true;
    bool idle_readable = true;
    std::optional<bool> locked = false;
    Duration last_input = -24h;
    Position position{100, 200};
    int moves = 0;
    int cursor_reads = 0;
    int lock_reads = 0;

private:
    void log(const char* name, std::int32_t a, std::int32_t b) { calls.push_back({name, a, b, clock_.monotonic()}); }
    FakeClock& clock_;
};

struct Harness : oa::EventSink {
    struct Change {
        Duration at;
        std::function<void(Harness&)> apply;
    };

    explicit Harness(Duration local = 10h) : clock(local) {}

    void publish(const oa::EngineEvent& event) override { events.push_back({time(), event}); }
    Duration time() { return clock.monotonic() - start; }

    void at(Duration moment, std::function<void(Harness&)> apply) { changes.push_back({moment, std::move(apply)}); }
    void user_input_at(Duration moment) {
        // No notify: the app is not told about input.
        at(moment, [](Harness& h) { h.input.last_input = h.clock.monotonic(); });
    }

    // Sleeps as the timer thread does.
    void run_until(Duration end) {
        while (time() <= end) {
            while (!changes.empty() && changes.front().at <= time()) {
                const auto change = changes.front();
                changes.erase(changes.begin());
                change.apply(*this);
            }
            ++wakeups;
            const auto sleep = engine.run(settings, manual_on);
            if (sleep) {
                EXPECT_GT(*sleep, 0s);
            }
            Duration next = sleep ? time() + *sleep : Duration::max();
            if (!changes.empty()) next = std::min(next, changes.front().at);
            if (next > end) break;
            if (next > time()) clock.advance(next - time());
        }
        if (time() < end) clock.advance(end - time());
    }

    std::vector<std::int64_t> action_times() const {
        std::vector<std::int64_t> times;
        for (const auto& call : input.calls) {
            if (call.name == "move" && (times.empty() || call.at - start - std::chrono::milliseconds{times.back()} > 80ms))
                times.push_back((call.at - start) / 1ms);
        }
        return times;
    }
    template <class T>
    std::vector<T> of() const {
        std::vector<T> found;
        for (const auto& [at, event] : events) {
            if (const T* match = std::get_if<T>(&event)) found.push_back(*match);
        }
        return found;
    }
    std::vector<std::string> call_names() const {
        std::vector<std::string> names;
        for (const auto& call : input.calls) names.push_back(call.name);
        return names;
    }

    Settings settings;
    bool manual_on = true;
    FakeClock clock;
    Duration start = clock.monotonic();
    FakeInput input{clock};
    oa::Engine engine{clock, input, *this, 1};
    std::vector<std::pair<Duration, oa::EngineEvent>> events;
    std::vector<Change> changes;
    int wakeups = 0;
};

using Times = std::vector<std::int64_t>;
using Names = std::vector<std::string>;

TEST(Keys, AreFoundByName) {
    for (std::size_t i = 0; i < oa::kKeyNames.size(); ++i)
        EXPECT_EQ(oa::find_key(oa::kKeyNames[i]), static_cast<Key>(i));
    for (const char* name : {"", "f99", "Shift"}) EXPECT_FALSE(oa::find_key(name)) << name;
}

// Same moments, order, sizes, keys and statuses as the engine of v1.3.0 when
// nobody uses the PC.
TEST(Engine, MatchesGoWhileNobodyUsesThePc) {
    const std::map<std::string, int> virtual_keys{{"f15", 126}, {"capslock", 20}};
    const char* status_names[] = {"active", "manual_off", "outside_hours", "lunch"};
    const auto lines = golden_lines("engine.txt");
    int scenarios = 0;
    for (std::size_t i = 0; i < lines.size();) {
        const auto head = split(lines[i++], ' ');
        ASSERT_EQ(head.at(0), "scenario");
        ++scenarios;
        SCOPED_TRACE(head.at(1));
        Harness h(GoldenSchedule::time_of_day(head.at(2)));
        h.manual_on = false;
        std::vector<std::string> expected;
        for (; i < lines.size() && !lines[i].starts_with("scenario"); ++i) {
            const auto parts = split(lines[i], ' ');
            if (parts[0] != "set") {
                expected.push_back(lines[i]);
                continue;
            }
            const Duration when = std::chrono::milliseconds{std::stoll(parts[1])};
            const auto apply = [what = parts[2]](Harness& target) {
                const auto pair = split(what, '=');
                Settings& s = target.settings;
                if (pair[0] == "toggle") target.manual_on = !target.manual_on;
                if (pair[0] == "interval") s.mouse_interval_seconds = std::stoll(pair[1]);
                if (pair[0] == "pixels") s.mouse_move_pixels = std::stoll(pair[1]);
                if (pair[0] == "key") s.keystroke_enabled = true, s.keystroke_key = pair[1];
                if (pair[0] == "hours") {
                    const auto hours = split(pair[1], ',');
                    s.schedule_enabled = true;
                    s.lunch_enabled = !hours[2].empty();
                    s.work_start = hours[0], s.work_end = hours[1];
                    s.lunch_start = hours[2], s.lunch_end = hours[3];
                }
            };
            if (when == 0s) {
                apply(h);
            } else {
                h.at(when, [apply](Harness& target) { apply(target), target.engine.notify(); });
            }
        }
        std::ranges::stable_sort(h.changes, {}, &Harness::Change::at);
        h.run_until(std::chrono::milliseconds{std::stoll(head.at(3))});

        struct Fact {
            Duration at;
            int order;
            std::string text;
        };
        std::vector<Fact> facts;
        const auto add = [&](Duration at, int order, const std::string& kind, const std::string& value) {
            facts.push_back({at, order, kind + " " + std::to_string(at / 1ms) + " " + value});
        };
        for (const auto& call : h.input.calls) {
            const Duration at = call.at - h.start;
            if (call.name == "move")
                add(at, 1, "move", std::to_string(std::abs(call.a)) + "," + std::to_string(std::abs(call.b)));
            if (call.name == "key")
                add(at, 2, "key", std::to_string(virtual_keys.at(std::string(oa::kKeyNames[call.a]))));
        }
        for (const auto& [at, event] : h.events) {
            if (const auto* status = std::get_if<oa::StatusChanged>(&event))
                add(at, 0, "status", status_names[static_cast<int>(status->status)]);
            if (const auto* done = std::get_if<oa::ActionDone>(&event)) {
                std::string text = "Mouse \u00b1" + std::to_string(done->pixels) + "px";
                if (done->key) text += " + key [" + std::string(oa::kKeyNames[static_cast<int>(*done->key)]) + "]";
                add(at, 3, "log", text);
            }
        }
        std::ranges::stable_sort(facts, [](const Fact& a, const Fact& b) {
            return std::pair(a.at, a.order) < std::pair(b.at, b.order);
        });
        std::vector<std::string> actual;
        for (const auto& fact : facts) actual.push_back(fact.text);
        if (head.at(1) == "overnight") {
            EXPECT_NE(actual, expected);  // ADR 0008
        } else {
            EXPECT_EQ(actual, expected);
        }
    }
    EXPECT_EQ(scenarios, 19);
}

// ADR 0008
TEST(Engine, ActsDuringOvernightHours) {
    Harness h(23h + 59min + 30s);
    h.settings.schedule_enabled = true;
    h.settings.lunch_enabled = false;
    h.settings.work_start = "22:00";
    h.settings.work_end = "00:01";
    h.run_until(5min);
    EXPECT_EQ(h.action_times(), (Times{6000, 38000, 70000, 102000, 134000}));  // until 00:01:59
    ASSERT_EQ(h.events.back().first, 150s);
    EXPECT_EQ(h.of<oa::StatusChanged>().back().status, oa::Status::outside_hours);
}

TEST(Engine, MovesInEveryDiagonalDirection) {
    Harness h;
    h.settings.mouse_interval_seconds = 5;
    h.run_until(10min);
    std::set<std::pair<int, int>> directions;
    for (const auto& call : h.input.calls) {
        if (call.name == "move") directions.insert({call.a, call.b});
    }
    EXPECT_EQ(directions, (std::set<std::pair<int, int>>{{25, 25}, {25, -25}, {-25, 25}, {-25, -25}}));
}

// They cannot come from the file or the window, but must not overflow.
TEST(Engine, AcceptsExtremeSettings) {
    Harness h;
    h.settings.mouse_interval_seconds = INT64_MAX;
    h.settings.mouse_move_pixels = INT64_MAX;
    h.run_until(1h);
    EXPECT_LE(h.input.calls.size(), 2u);
}

// No polling.

TEST(Engine, SleepsUntilNotifiedWhileOff) {
    Harness h;
    h.manual_on = false;
    EXPECT_FALSE(h.engine.run(h.settings, h.manual_on));
    h.clock.advance(1h + 300ms);
    h.engine.notify();
    EXPECT_EQ(h.engine.run(h.settings, h.manual_on), 1700ms);  // still on the grid of the start
}

TEST(Engine, WakesOnlyForActions) {
    Harness h;
    h.run_until(10min);
    const int actions = static_cast<int>(h.action_times().size());
    EXPECT_EQ(actions, 19);
    EXPECT_LE(h.wakeups, actions + 2);
}

TEST(Engine, SleepsUntilTheScheduleChanges) {
    Harness h(19h);
    h.settings.schedule_enabled = true;
    h.settings.work_start = "08:00";
    EXPECT_EQ(h.engine.run(h.settings, true), 13h);
}

TEST(Engine, RecomputesAfterTheClockChanges) {
    Harness h(19h);
    h.settings.schedule_enabled = true;
    h.settings.work_start = "08:00";
    h.at(10s, [](Harness& t) { t.clock.set_local(9h), t.engine.notify(); });
    h.run_until(20s);
    const auto statuses = h.of<oa::StatusChanged>();
    ASSERT_EQ(statuses.size(), 2u);
    EXPECT_EQ(statuses[1].status, oa::Status::active);
    EXPECT_EQ(h.action_times(), Times{10000});
}

// The wall clock and the monotonic one may disagree by a little.
TEST(Engine, ChecksAgainIfItWokeTooEarlyForAScheduleChange) {
    Harness h(7h + 59min + 50s);
    h.settings.schedule_enabled = true;
    h.settings.work_start = "08:00";
    h.at(9s, [](Harness& t) { t.clock.set_local(7h + 59min + 58500ms); });
    h.run_until(14s);
    ASSERT_EQ(h.of<oa::StatusChanged>().size(), 2u);
    EXPECT_EQ(h.events[1].first, 12s);
}

// ADR 0002: act only when the user is idle.

TEST(Engine, WaitsOneIntervalAfterUserInput) {
    Harness h;
    h.user_input_at(5s);
    h.run_until(60s);
    EXPECT_EQ(h.action_times(), Times{36000});  // 5 s + 30 s, on the grid
}

TEST(Engine, DoesNotActWhileTheUserIsActive) {
    Harness h;
    for (int second = 1; second < 600; second += 10) h.user_input_at(std::chrono::seconds{second});
    h.run_until(10min);
    EXPECT_TRUE(h.input.calls.empty());
    EXPECT_EQ(h.events.size(), 1u);  // only the first status
    EXPECT_LE(h.wakeups, 100);       // 60 are from the test
}

TEST(Engine, FirstActionAlsoWaitsForTheUser) {
    Harness h;
    h.input.last_input = h.start - 10s;
    h.run_until(30s);
    EXPECT_EQ(h.action_times(), Times{20000});
}

TEST(Engine, OwnInputIsNotUserActivity) {
    Harness h;
    h.settings.keystroke_enabled = true;
    h.run_until(80s);
    EXPECT_EQ(h.action_times(), (Times{6000, 38000, 70000}));
}

TEST(Engine, RemembersTheUserBehindItsOwnInput) {
    Harness h;
    h.settings.mouse_interval_seconds = 5;
    h.user_input_at(1s);
    h.at(7s, [](Harness& t) { t.settings.mouse_interval_seconds = 60, t.engine.notify(); });
    h.run_until(100s);
    // Acts at 6 s. The next one, due at 12 s, must respect the new interval.
    EXPECT_EQ(h.action_times(), (Times{6000, 62000}));
}

TEST(Engine, DoesNotActIfIdleTimeIsUnknown) {
    Harness h;
    h.input.idle_readable = false;
    h.at(60s, [](Harness& t) { t.input.idle_readable = true; });
    h.run_until(80s);
    EXPECT_EQ(h.action_times(), Times{66000});  // looks again once per interval
}

// ADR 0003: pause while the session is locked.

TEST(Engine, PausesFromStartWhileLocked) {
    Harness h;
    h.input.locked = true;
    h.run_until(5min);
    EXPECT_TRUE(h.input.calls.empty());
    EXPECT_EQ(h.events.size(), 1u);
    EXPECT_LE(h.wakeups, 12);  // once per interval
    EXPECT_GE(h.wakeups, 9);
}

TEST(Engine, ContinuesAfterUnlockNotice) {
    Harness h;
    h.input.locked = true;
    h.at(100s + 500ms, [](Harness& t) {
        t.input.locked = false;
        t.input.last_input = t.clock.monotonic();
        t.engine.notify();
    });
    h.run_until(150s);
    EXPECT_EQ(h.action_times(), Times{132000});
}

TEST(Engine, ContinuesEvenIfTheUnlockNoticeIsLost) {
    Harness h;
    h.input.locked = true;
    h.at(95s, [](Harness& t) { t.input.locked = false; });
    h.run_until(130s);
    EXPECT_EQ(h.action_times(), Times{120000});
}

TEST(Engine, SkipsTheActionIfLockedWhileWaiting) {
    Harness h;
    h.at(3s, [](Harness& t) { t.input.locked = true; });
    h.run_until(20s);
    EXPECT_TRUE(h.input.calls.empty());
}

TEST(Engine, FollowsTheScheduleWhileLocked) {
    Harness h(17h + 59min);
    h.settings.schedule_enabled = true;
    h.settings.mouse_interval_seconds = 3600;
    h.input.locked = true;
    h.run_until(3min);
    const auto statuses = h.of<oa::StatusChanged>();
    ASSERT_EQ(statuses.size(), 2u);
    EXPECT_EQ(statuses[1].status, oa::Status::outside_hours);
    EXPECT_EQ(h.events[1].first, 2min);
}

TEST(Engine, AssumesUnlockedIfTheStateIsUnknown) {
    Harness h;
    h.input.locked = std::nullopt;
    h.run_until(10s);
    EXPECT_EQ(h.action_times(), Times{6000});
}

// ADR 0004: the cursor returns to where it was.

TEST(Engine, ReturnsTheCursorExactly) {
    Harness h;
    h.run_until(7s);
    EXPECT_EQ(h.call_names(), (Names{"move", "set"}));
    EXPECT_EQ(h.input.position, (Position{100, 200}));
    EXPECT_EQ(h.input.calls[1].at - h.input.calls[0].at, 80ms);
}

TEST(Engine, LeavesTheCursorIfTheUserMovedIt) {
    Harness h;
    h.input.on_cursor_read = [&](int read) {
        if (read == 3) h.input.position = {7, 8};
    };
    h.run_until(7s);
    EXPECT_EQ(h.call_names(), Names{"move"});
    EXPECT_EQ(h.input.position, (Position{7, 8}));
    EXPECT_EQ(h.of<oa::ActionDone>().size(), 1u);
}

TEST(Engine, ReturnsWithARelativeMoveIfThePositionIsUnknown) {
    Harness h;
    h.input.cursor_readable = false;
    h.run_until(7s);
    ASSERT_EQ(h.call_names(), (Names{"move", "move"}));
    EXPECT_EQ(h.input.calls[1].a, -h.input.calls[0].a);
    EXPECT_EQ(h.input.calls[1].b, -h.input.calls[0].b);
}

// ADR 0006: failures are reported.

struct Failure {
    const char* name;
    std::function<void(FakeInput&)> arrange;
    Names calls;
};

TEST(Engine, ReportsFailuresInsteadOfSuccess) {
    const Failure failures[] = {
        {"outward move", [](FakeInput& i) { i.move_errors[1] = 5; }, {"move"}},
        {"absolute return", [](FakeInput& i) { i.set_error = 5; }, {"move", "set", "key"}},
        {"relative return", [](FakeInput& i) { i.move_errors[2] = 5, i.cursor_readable = false; }, {"move", "move", "key"}},
        {"key", [](FakeInput& i) { i.key_error = 5; }, {"move", "set", "key"}},
        {"two, the first is reported", [](FakeInput& i) { i.set_error = 5, i.key_error = 6; }, {"move", "set", "key"}},
    };
    for (const auto& failure : failures) {
        SCOPED_TRACE(failure.name);
        Harness h;
        h.settings.keystroke_enabled = true;
        failure.arrange(h.input);
        h.run_until(10s);
        EXPECT_EQ(h.call_names(), failure.calls);
        EXPECT_TRUE(h.of<oa::ActionDone>().empty());
        ASSERT_EQ(h.of<oa::ActionFailed>().size(), 1u);
        EXPECT_EQ(h.of<oa::ActionFailed>()[0].code, 5u);
        EXPECT_EQ(h.of<oa::StatusChanged>().size(), 1u);
    }
}

TEST(Engine, TriesAgainOneIntervalAfterAFailure) {
    Harness h;
    h.input.move_errors[1] = 5;
    h.run_until(45s);
    EXPECT_EQ(h.action_times(), (Times{6000, 36000}));
    EXPECT_EQ(h.of<oa::ActionFailed>().size(), 1u);
    EXPECT_EQ(h.of<oa::ActionDone>().size(), 1u);
}

}  // namespace
