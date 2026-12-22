#pragma once
#include "core/input.hpp"
#include "platform/windows.hpp"

#include <vector>

namespace oa {

// The exact events, apart from sending them so they can be tested.
INPUT move_event(std::int32_t dx, std::int32_t dy);
// To the exact pixel, or to the nearest one of the desktop: the rectangle around all the
// monitors, which starts below zero if there is one to the left or above (ADR 0030).
INPUT move_to_event(Position target, const RECT& desktop);
// Down and up. Twice for the lock keys, so their state does not change (ADR 0005).
std::vector<INPUT> key_events(Key key);

class SystemInput : public Input {
public:
    using Send = UINT(WINAPI*)(UINT count, INPUT* events, int size);

    explicit SystemInput(Send send = SendInput) : send_(send) {}

    Result move_by(std::int32_t dx, std::int32_t dy) override;
    Result set_cursor(Position position) override;
    Result tap(Key key) override;
    std::optional<Position> cursor() override;
    std::optional<Duration> since_last_input() override;
    std::optional<bool> session_locked() override;

private:
    Send send_;
};

}  // namespace oa
