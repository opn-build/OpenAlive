// UTF-8 with the rules of Go: an invalid character is read as U+FFFD, one byte at
// a time.
#pragma once
#include <string>
#include <string_view>

namespace oa {

inline constexpr char32_t kReplacement = 0xFFFD;

constexpr bool is_surrogate(char32_t c) { return c >= 0xD800 && c < 0xE000; }

void append_utf8(std::string& out, char32_t c);

struct Decoded {
    char32_t code;
    std::size_t size;
    bool valid;
};

// First character of a non-empty text.
Decoded decode_utf8(std::string_view text);

}  // namespace oa
