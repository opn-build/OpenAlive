// Build step: turns the string files into C++ tables.
// Usage: generate_strings <output folder> <file.json>...
// A later file replaces the texts of an earlier one. Fails if a language lacks a key or
// uses different placeholders.
#include "core/json.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>

namespace {

constexpr const char* kLanguages[] = {"es", "en", "pt-BR", "fr", "ja", "zh-CN", "ko", "ht"};

using Texts = std::map<std::string, std::string>;

int fail(const std::string& reason) {
    std::cerr << "generate_strings: " << reason << '\n';
    return 1;
}

std::multiset<std::string> placeholders(const std::string& text) {
    std::multiset<std::string> found;
    for (std::size_t open = text.find('{'); open != std::string::npos; open = text.find('{', open + 1))
        found.insert(text.substr(open, text.find('}', open) - open + 1));
    return found;
}

// The tables are compiled as UTF-8, so only a few characters need an escape.
std::string literal(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\n') {
            out += "\\n";
        } else {
            if (c == '"' || c == '\\') out += '\\';
            out += c;
        }
    }
    return out + '"';
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return fail("missing arguments");

    std::map<std::string, Texts> table;
    for (int i = 2; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        const std::string content{std::istreambuf_iterator<char>(file), {}};
        const auto languages = oa::json::parse_object(content);
        if (!languages) return fail(std::string("cannot read ") + argv[i]);
        for (const auto& [language, texts] : *languages) {
            const auto members = oa::json::parse_object(texts.raw);
            if (!members) return fail(language + " is not an object");
            std::set<std::string> seen;
            for (const auto& [key, value] : *members) {
                const auto text = value.as_string();
                if (!text) return fail(language + ": " + key + " is not a string");
                if (!seen.insert(key).second) return fail(language + ": " + key + " is repeated");
                table[language][key] = *text;
            }
        }
    }

    if (table.size() != std::size(kLanguages)) return fail("unexpected number of languages");
    const Texts& english = table["en"];
    for (const auto& [language, texts] : table) {
        if (texts.size() != english.size()) return fail(language + " has a different number of keys");
        for (const auto& [key, text] : english) {
            const auto other = texts.find(key);
            if (other == texts.end()) return fail(language + " lacks " + key);
            if (placeholders(other->second) != placeholders(text)) return fail(language + ": placeholders of " + key);
        }
    }

    const std::string folder = argv[1];
    std::ofstream keys(folder + "/string_keys.inc", std::ios::binary);
    for (const auto& [key, text] : english) keys << literal(key) << ",\n";

    // One block of text per language and the position where every string starts,
    // which avoids a pointer per string.
    std::ofstream data(folder + "/string_data.inc", std::ios::binary);
    std::string blocks;
    std::string starts;
    for (const char* language : kLanguages) {
        std::size_t position = 0;
        blocks += "{\n";
        starts += "{";
        for (const auto& [key, text] : table[language]) {
            starts += std::to_string(position) + ",";
            blocks += literal(text) + "\n";
            position += text.size();
        }
        if (position > 0xFFFF) return fail(std::string(language) + " is too long");
        starts += std::to_string(position) + "},\n";
        blocks += "},\n";
    }
    data << "constexpr const char* kBlocks[] = {\n" << blocks << "};\n"
         << "constexpr std::uint16_t kStarts[][" << english.size() + 1 << "] = {\n" << starts << "};\n";
    return keys.flush() && data.flush() ? 0 : fail("cannot write the output");
}
