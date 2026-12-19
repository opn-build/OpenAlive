#include "core/time_of_day.hpp"

#include "core/utf8.hpp"

#include <charconv>
#include <cstdint>

namespace oa {
namespace {

bool is_space(char32_t c) {
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

// Takes a number from the start of the text as Go's "%d" does: spaces before it
// and a sign are fine, a line feed is not.
std::optional<std::int64_t> take_number(std::string_view& text) {
    while (!text.empty()) {
        const Decoded next = decode_utf8(text);
        if (next.code == '\n') return {};
        if (!is_space(next.code)) break;
        text.remove_prefix(next.size);
    }
    if (text.starts_with('+')) {
        text.remove_prefix(1);
        if (text.starts_with('-')) return {};
    }
    std::int64_t number = 0;
    const auto [stop, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{}) return {};
    text.remove_prefix(stop - text.data());
    return number;
}

}  // namespace

std::optional<int> parse_time(std::string_view text) {
    const auto hour = take_number(text);
    if (!hour || !text.starts_with(':')) return {};
    text.remove_prefix(1);
    const auto minute = take_number(text);
    if (!minute || *hour < 0 || *hour > 23 || *minute < 0 || *minute > 59) return {};
    return static_cast<int>(*hour * 60 + *minute);
}

}  // namespace oa
