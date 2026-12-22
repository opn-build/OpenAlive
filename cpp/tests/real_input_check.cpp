// MOVES THE MOUSE AND PRESSES KEYS, for about 45 seconds. Nobody may use the PC
// meanwhile. Run it only with --send. Prints what it finds.
#include "platform/system_clock.hpp"
#include "platform/system_input.hpp"
#include "platform/timer_thread.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

using namespace oa;
using namespace std::chrono_literals;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    std::fflush(stdout);
}

std::string ms(Duration time) { return std::to_string(time / 1ms) + " ms"; }

struct Recorder : EventSink {
    void publish(const EngineEvent& event) override {
        const std::scoped_lock lock(mutex);
        if (std::holds_alternative<ActionDone>(event)) ++done;
        if (std::holds_alternative<ActionFailed>(event)) ++failed;
    }
    std::mutex mutex;
    int done = 0;
    int failed = 0;
};

std::vector<RECT> monitors() {
    std::vector<RECT> found;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR, HDC, RECT* area, LPARAM result) -> BOOL {
        reinterpret_cast<std::vector<RECT>*>(result)->push_back(*area);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&found));
    return found;
}

bool on_a_monitor(Position at) { return MonitorFromPoint({at.x, at.y}, MONITOR_DEFAULTTONULL) != nullptr; }

std::string words(Position at) { return std::to_string(at.x) + "," + std::to_string(at.y); }

void check_moves(SystemInput& input, SystemClock& clock) {
    const auto origin = input.cursor();
    if (!origin) return check(false, "the cursor position can be read");
    const int sizes[] = {1, 2, 5, 25, 500};
    Duration slowest[std::size(sizes)]{};
    int still[std::size(sizes)]{};
    bool exact = true;
    bool steady = true;
    const int width = GetSystemMetrics(SM_CXSCREEN);
    const int height = GetSystemMetrics(SM_CYSCREEN);
    std::vector<Position> places{{width / 2, height / 2}, {0, 0}, {width - 1, height - 1}, {width / 3, 7}};
    for (const RECT& m : monitors()) {  // also the ones with negative coordinates
        if (m.left == 0 && m.top == 0) continue;
        places.insert(places.end(), {{(m.left + m.right) / 2, (m.top + m.bottom) / 2}, {m.left, m.top}, {m.right - 1, m.bottom - 1}});
    }
    int measured = 0;
    int wrong = 0;
    for (const Position place : places) {
        for (std::size_t i = 0; i < std::size(sizes); ++i) {
            const int pixels = sizes[i];
            (void)input.set_cursor(place);
            clock.pause(20ms);
            const auto before = input.cursor();
            const HMONITOR monitor = MonitorFromPoint({place.x, place.y}, MONITOR_DEFAULTTONEAREST);
            MONITORINFO info{.cbSize = sizeof info};
            GetMonitorInfoW(monitor, &info);
            const int direction = place.x > (info.rcMonitor.left + info.rcMonitor.right) / 2 ? -1 : 1;
            const Duration start = clock.monotonic();
            if (!input.move_by(direction * pixels, direction * pixels)) check(false, "the move is accepted");
            while (input.cursor() == before && clock.monotonic() - start < 200ms) clock.pause(1ms);
            if (input.cursor() == before)
                ++still[i];
            else
                slowest[i] = std::max(slowest[i], clock.monotonic() - start);
            clock.pause(20ms);
            const auto settled = input.cursor();
            // Out of the monitors the edge cuts the move.
            const Position target{before->x + direction * pixels, before->y + direction * pixels};
            if (on_a_monitor(target)) {
                ++measured;
                if (settled != target) {
                    ++wrong;
                    std::printf("     from %s, %d px: %s and not %s\n", words(*before).c_str(), pixels,
                                settled ? words(*settled).c_str() : "unknown", words(target).c_str());
                }
            }
            clock.pause(60ms);
            steady = steady && input.cursor() == settled;
            (void)input.set_cursor(*before);
            exact = exact && input.cursor() == before;
        }
    }
    (void)input.set_cursor(*origin);
    check(measured > 0 && wrong == 0, "the distance is exact in " + std::to_string(measured - wrong) + " of " + std::to_string(measured) +
                                          " moves inside of the monitors");  // ADR 0030
    check(exact, "the cursor returns to the exact position, also at the corners");
    check(steady, "the cursor stays still during the pause");
    for (std::size_t i = 0; i < std::size(sizes); ++i) {
        check(slowest[i] < 20ms && still[i] == 0,
              std::to_string(sizes[i]) + " px: visible after " + ms(slowest[i]) + " at most; no movement in " +
                  std::to_string(still[i]) + " of " + std::to_string(places.size()));
    }
}

// What the move is for: Windows counts it as activity.
void check_last_input(SystemInput& input, SystemClock& clock) {
    const auto origin = input.cursor();
    const auto worst_of = [&](auto move) {
        Duration worst{};
        for (int i = 0; i < 20; ++i) {
            clock.pause(37ms);
            const Duration sent = clock.monotonic();
            move(i);
            clock.pause(5ms);
            const Duration stamp = clock.monotonic() - input.since_last_input().value_or(24h);
            worst = std::max(worst, std::chrono::abs(stamp - sent));
        }
        return worst;
    };
    const Duration moving = worst_of([&](int i) { (void)input.move_by(i % 2 ? 1 : -1, 0); });
    check(moving < 50ms, "own input is stamped within 50 ms of sending it: " + ms(moving));
    // Against a corner of the desktop the pointer has nowhere to go.
    for (const RECT& m : monitors()) {
        const Position corner{m.left, m.top};
        if (on_a_monitor({m.left - 1, m.top}) || on_a_monitor({m.left, m.top - 1}) || on_a_monitor({m.left - 1, m.top - 1})) continue;
        (void)input.set_cursor(corner);
        clock.pause(100ms);
        const Duration stopped = worst_of([&](int) { (void)input.move_by(-25, -25); });
        check(stopped < 50ms, "also against the corner " + words(corner) + ": " + ms(stopped));
    }
    if (origin) (void)input.set_cursor(*origin);
}

void check_lock_keys(SystemInput& input, SystemClock& clock) {
    const struct {
        Key key;
        int code;
        const char* name;
    } locks[] = {{Key::caps_lock, VK_CAPITAL, "Caps Lock"}, {Key::num_lock, VK_NUMLOCK, "Num Lock"}, {Key::scroll_lock, VK_SCROLL, "Scroll Lock"}};
    const auto state = [&](int code) {
        // The state of this thread follows its messages; a fresh one has the current state.
        bool on = false;
        std::thread([&] { on = GetKeyState(code) & 1; }).join();
        return on;
    };
    for (const auto& lock : locks) {
        for (int round = 0; round < 2; ++round) {
            const bool before = state(lock.code);
            const bool sent = input.tap(lock.key).has_value();
            clock.pause(150ms);
            check(sent && state(lock.code) == before, std::string(lock.name) + (before ? " stays on" : " stays off"));
            // One plain tap to try the other state, and another at the end to undo it.
            INPUT events[2]{};
            events[0].type = events[1].type = INPUT_KEYBOARD;
            events[0].ki.wVk = events[1].ki.wVk = static_cast<WORD>(lock.code);
            events[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, events, sizeof(INPUT));
            clock.pause(150ms);
        }
    }
}

void check_engine(SystemInput& input, SystemClock& clock) {
    const auto origin = input.cursor();
    Recorder recorder;
    Settings settings;
    settings.mouse_interval_seconds = 5;
    settings.keystroke_enabled = true;
    settings.keystroke_key = "f15";
    {
        TimerThread thread(clock, input, recorder, {settings, true});
        Sleep(31'000);
    }
    check(recorder.done == 5 && recorder.failed == 0,
          "engine, 31 s every 5 s: " + std::to_string(recorder.done) + " actions, 5 expected; own input does not delay it");
    check(input.cursor() == origin, "engine: the cursor is where it was");
}

}  // namespace

int main(int argc, char** argv) {
    const bool only_moves = argc == 2 && std::strcmp(argv[1], "--send-moves") == 0;  // some seconds
    if (!only_moves && (argc != 2 || std::strcmp(argv[1], "--send") != 0)) {
        std::puts("This moves the mouse and presses keys. Run with --send to accept.");
        return 2;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
    SystemInput input;
    SystemClock clock;
    check_moves(input, clock);
    if (only_moves) return failures ? 1 : 0;
    check_last_input(input, clock);
    check_lock_keys(input, clock);
    check_engine(input, clock);
    std::printf("%d failed\n", failures);
    return failures ? 1 : 0;
}
