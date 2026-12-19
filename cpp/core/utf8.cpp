#include "core/utf8.hpp"

namespace oa {

void append_utf8(std::string& out, char32_t c) {
    const auto tail = [](char32_t bits) { return static_cast<char>(0x80 | (bits & 0x3F)); };
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += tail(c);
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += tail(c >> 6);
        out += tail(c);
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += tail(c >> 12);
        out += tail(c >> 6);
        out += tail(c);
    }
}

Decoded decode_utf8(std::string_view text) {
    constexpr Decoded invalid{kReplacement, 1, false};
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char first = byte(0);
    if (first < 0x80) return {first, 1, true};

    std::size_t size = 0;
    char32_t code = 0;
    char32_t smallest = 0;
    if ((first & 0xE0) == 0xC0) {
        size = 2, code = first & 0x1F, smallest = 0x80;
    } else if ((first & 0xF0) == 0xE0) {
        size = 3, code = first & 0x0F, smallest = 0x800;
    } else if ((first & 0xF8) == 0xF0) {
        size = 4, code = first & 0x07, smallest = 0x10000;
    } else {
        return invalid;
    }
    if (text.size() < size) return invalid;
    for (std::size_t i = 1; i < size; ++i) {
        if ((byte(i) & 0xC0) != 0x80) return invalid;
        code = code << 6 | (byte(i) & 0x3F);
    }
    if (code < smallest || code > 0x10FFFF || is_surrogate(code)) return invalid;
    return {code, size, true};
}

}  // namespace oa
