// Strings in the eight languages. The table is generated at build time, which also
// checks that every language has the same keys and placeholders.
#pragma once
#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace oa {

enum class Lang : std::uint8_t { es, en, pt_br, fr, ja, zh_cn, ko, ht };

struct Language {
    std::string_view code;
    std::string_view label;  // not translated
};

// In display order, the same as the values of Lang.
inline constexpr std::array<Language, 8> kLanguages{{
    {"es", "Español"},
    {"en", "English"},
    {"pt-BR", "Português (Brasil)"},
    {"fr", "Français"},
    {"ja", "日本語"},
    {"zh-CN", "中文 (简体)"},
    {"ko", "한국어"},
    {"ht", "Kreyòl ayisyen"},
}};

std::optional<Lang> find_language(std::string_view code);

// English for an empty or unknown code.
Lang language_or_english(std::string_view code);

inline constexpr std::string_view kStringKeys[] = {
#include "string_keys.inc"
};

// A key of the table. One that does not exist is a compilation error.
struct StringKey {
    std::size_t index;

    consteval StringKey(const char* name) : index(0) {
        while (kStringKeys[index] != name) ++index;
    }
    constexpr explicit StringKey(std::size_t i) : index(i) {}
};

struct Placeholder {
    std::string_view name;
    std::string_view value;
};

std::string_view text(Lang lang, StringKey key);

// Replaces every {name}, in the given order.
std::string text(Lang lang, StringKey key, std::initializer_list<Placeholder> values);

}  // namespace oa
