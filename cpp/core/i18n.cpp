#include "core/i18n.hpp"

namespace oa {
namespace {

#include "string_data.inc"

}  // namespace

std::optional<Lang> find_language(std::string_view code) {
    for (std::size_t i = 0; i < kLanguages.size(); ++i) {
        if (kLanguages[i].code == code) return static_cast<Lang>(i);
    }
    return {};
}

Lang language_or_english(std::string_view code) { return find_language(code).value_or(Lang::en); }

std::string_view text(Lang lang, StringKey key) {
    const auto language = static_cast<std::size_t>(lang);
    const std::size_t start = kStarts[language][key.index];
    return {kBlocks[language] + start, kStarts[language][key.index + 1] - start};
}

std::string text(Lang lang, StringKey key, std::initializer_list<Placeholder> values) {
    std::string out{text(lang, key)};
    for (const auto& [name, value] : values) {
        const std::string mark = "{" + std::string(name) + "}";
        for (std::size_t at = out.find(mark); at != std::string::npos; at = out.find(mark, at + value.size()))
            out.replace(at, mark.size(), value);
    }
    return out;
}

}  // namespace oa
