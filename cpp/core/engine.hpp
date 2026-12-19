// Decides when to act and does it. Used by one thread, which sleeps for as long as
// run() says, or until something changes.
#pragma once
#include "core/clock.hpp"
#include "core/config.hpp"
#include "core/input.hpp"
#include "core/schedule.hpp"

#include <optional>
#include <random>
#include <variant>

namespace oa {

struct StatusChanged {
    Status status;
};
struct ActionDone {
    std::int64_t pixels;
    std::optional<Key> key;
};
struct ActionFailed {
    ErrorCode code;
};
using EngineEvent = std::variant<StatusChanged, ActionDone, ActionFailed>;

class EventSink {
public:
    virtual ~EventSink() = default;
    virtual void publish(const EngineEvent& event) = 0;
};

class Engine {
public:
    Engine(Clock& clock, Input& input, EventSink& sink, std::uint32_t seed);

    // Call when the settings, the switch, the system clock or the session changed,
    // and after resuming from suspend.
    void notify();

    // Does what is due, if anything. Returns how long to sleep; empty means until
    // the next notify().
    std::optional<Duration> run(const Settings& settings, bool manual_on);

private:
    Duration on_grid(Duration moment) const;
    std::optional<Duration> check(const Settings& settings, bool manual_on);
    bool user_is_idle(Duration now, Duration interval);
    void act(const Settings& settings);
    InputResult move_back(std::optional<Position> origin, std::int32_t dx, std::int32_t dy);

    Clock& clock_;
    Input& input_;
    EventSink& sink_;
    std::minstd_rand random_;

    // Moments of the monotonic clock.
    Duration start_;
    Duration next_action_;
    std::optional<Duration> due_;  // next check, always on the grid
    std::optional<Duration> own_input_end_;
    Duration last_user_input_{};

    std::optional<Status> last_status_;
};

}  // namespace oa
