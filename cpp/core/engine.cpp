#include "core/engine.hpp"

#include <algorithm>

namespace oa {
namespace {

using namespace std::chrono_literals;

// The timing of v1.3.0.
constexpr Duration kGrid = 2s;
constexpr Duration kStartupDelay = 5s;
constexpr Duration kDwell = 80ms;  // between moving out and back

// Part of the dwell after which the outward move should be visible in the cursor
// position. A later change comes from the user.
constexpr Duration kSettle = 20ms;

// The system stamps input with a clock of about 16 ms.
constexpr Duration kStampError = 50ms;

constexpr std::int64_t kMinIntervalSeconds = 5;
// Only against overflow, for a value written by hand: a century is never.
constexpr std::int64_t kMaxIntervalSeconds = 100LL * 365 * 24 * 60 * 60;

Duration interval_of(const Settings& settings) {
    return std::chrono::seconds{
        std::clamp(settings.mouse_interval_seconds, kMinIntervalSeconds, kMaxIntervalSeconds)};
}

std::optional<Duration> earliest(std::optional<Duration> a, Duration b) { return a ? std::min(*a, b) : b; }

}  // namespace

std::optional<Key> find_key(std::string_view name) {
    for (std::size_t i = 0; i < kKeyNames.size(); ++i) {
        if (kKeyNames[i] == name) return static_cast<Key>(i);
    }
    return {};
}

Engine::Engine(Clock& clock, Input& input, EventSink& sink, std::uint32_t seed)
    : clock_(clock),
      input_(input),
      sink_(sink),
      random_(seed),
      start_(clock.monotonic()),
      next_action_(start_ + kStartupDelay),
      due_(start_) {}

// v1.3.0 looks every 2 s counted from the start of the engine. Keeping that grid
// keeps the moment of every action.
Duration Engine::on_grid(Duration moment) const {
    const auto steps = (moment - start_ + kGrid - Duration{1}) / kGrid;
    return start_ + steps * kGrid;
}

void Engine::notify() { due_ = earliest(due_, on_grid(clock_.monotonic())); }

std::optional<Duration> Engine::run(const Settings& settings, bool manual_on) {
    if (due_ && clock_.monotonic() >= *due_) due_ = check(settings, manual_on);
    if (!due_) return {};
    return std::max(Duration{1}, *due_ - clock_.monotonic());
}

// Returns the moment of the next check.
std::optional<Duration> Engine::check(const Settings& settings, bool manual_on) {
    const Duration now = clock_.monotonic();
    const Status status = status_at(settings, manual_on, clock_.minute_of_day());
    if (status != last_status_) {
        last_status_ = status;
        sink_.publish(StatusChanged{status});
    }

    std::optional<Duration> change;
    if (const auto left = until_status_change(settings, manual_on, clock_)) change = on_grid(now + *left);
    if (status != Status::active) return change;

    const Duration interval = interval_of(settings);
    // ADR 0003. Looking again once per interval covers a lost unlock notice.
    if (input_.session_locked().value_or(false)) return earliest(change, on_grid(now + interval));

    if (now >= next_action_ && user_is_idle(now, interval)) {
        act(settings);
        next_action_ = clock_.monotonic() + interval;
    }
    return earliest(change, on_grid(next_action_));
}

// ADR 0002. If the user is not idle, postpones the action.
bool Engine::user_is_idle(Duration now, Duration interval) {
    const auto since_last = input_.since_last_input();
    if (!since_last) {
        next_action_ = now + interval;
        return false;
    }
    const Duration last = now - *since_last;
    // The last input may be the app's own; then the user's is the one seen before.
    if (!own_input_end_ || last > *own_input_end_ + kStampError) last_user_input_ = last;
    if (now - last_user_input_ >= interval) return true;
    next_action_ = last_user_input_ + interval;
    return false;
}

void Engine::act(const Settings& settings) {
    const std::int64_t pixels = std::max<std::int64_t>(settings.mouse_move_pixels, 1);
    const auto offset = [&] {
        return static_cast<std::int32_t>((random_() >> 16 & 1) == 0 ? -pixels : pixels);
    };
    const std::int32_t dx = offset();
    const std::int32_t dy = offset();

    const auto origin = input_.cursor();
    if (const auto out = input_.move_by(dx, dy); !out) {
        sink_.publish(ActionFailed{out.error()});
        return;
    }
    InputResult result = move_back(origin, dx, dy);

    const auto key = settings.keystroke_enabled ? find_key(settings.keystroke_key) : std::nullopt;
    if (key) {
        const InputResult tapped = input_.tap(*key);
        if (result) result = tapped;
    }
    own_input_end_ = clock_.monotonic();

    if (result) {
        sink_.publish(ActionDone{pixels, key});
    } else {
        sink_.publish(ActionFailed{result.error()});
    }
}

// ADR 0004: to the exact position, unless the user moved the mouse meanwhile.
InputResult Engine::move_back(std::optional<Position> origin, std::int32_t dx, std::int32_t dy) {
    clock_.pause(kSettle);
    const auto settled = input_.cursor();
    clock_.pause(kDwell - kSettle);
    if (!origin) return input_.move_by(-dx, -dy);
    const auto current = input_.cursor();
    if (settled && current && settled != current) return {};
    return input_.set_cursor(*origin);
}

}  // namespace oa
