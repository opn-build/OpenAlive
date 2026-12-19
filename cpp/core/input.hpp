#pragma once
#include "core/clock.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

namespace oa {

enum class Key : std::uint8_t { shift, ctrl, alt, f13, f14, f15, f16, scroll_lock, num_lock, caps_lock };

// The names saved in config.json, in display order and in the order of Key.
inline constexpr std::array<std::string_view, 10> kKeyNames{
    "shift", "ctrl", "alt", "f13", "f14", "f15", "f16", "scrolllock", "numlock", "capslock"};

std::optional<Key> find_key(std::string_view name);

struct Position {
    std::int32_t x;
    std::int32_t y;

    bool operator==(const Position&) const = default;
};

using ErrorCode = std::uint32_t;  // of the system, 0 if it gave none
using InputResult = std::expected<void, ErrorCode>;

// Interface to simulated input and to what the user is doing.
class Input {
public:
    virtual ~Input() = default;

    virtual InputResult move_by(std::int32_t dx, std::int32_t dy) = 0;
    virtual InputResult set_cursor(Position position) = 0;
    virtual InputResult tap(Key key) = 0;

    // Empty when it cannot be read.
    virtual std::optional<Position> cursor() = 0;
    // Counts simulated input too.
    virtual std::optional<Duration> since_last_input() = 0;
    virtual std::optional<bool> session_locked() = 0;
};

}  // namespace oa
