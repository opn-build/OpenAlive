// Just enough JSON for config.json, with the reading and writing rules of v1.3.0:
// the whole text is checked first, then values are taken one by one.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::json {

// One value, kept as the text it was written with.
struct Value {
    std::string_view raw;

    bool is_null() const { return raw == "null"; }
    std::optional<bool> as_bool() const;
    // Empty for fractions, exponents and numbers beyond 64 bits.
    std::optional<std::int64_t> as_integer() const;
    // Invalid UTF-8 and lone surrogates become U+FFFD.
    std::optional<std::string> as_string() const;
};

struct Member {
    std::string key;
    Value value;
};

// Members in file order, repeated keys included. Empty if the text is not valid
// JSON or is not an object. The values point into `text`.
std::optional<std::vector<Member>> parse_object(std::string_view text);

// Appends `text` as a quoted string.
void append_string(std::string& out, std::string_view text);

}  // namespace oa::json
