#pragma once
#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

inline std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    EXPECT_TRUE(file) << path;
    return {std::istreambuf_iterator<char>(file), {}};
}

inline std::vector<std::string> split(std::string_view text, char separator) {
    std::vector<std::string> parts;
    for (;;) {
        const std::size_t end = text.find(separator);
        parts.emplace_back(text.substr(0, end));
        if (end == std::string_view::npos) return parts;
        text.remove_prefix(end + 1);
    }
}

// Lines of a file recorded by tests/golden/make.sh.
inline std::vector<std::string> golden_lines(const std::string& name) {
    const std::string content = read_file(std::string(GOLDEN_DIR) + "/" + name);
    EXPECT_TRUE(content.ends_with('\n')) << name;
    return split(std::string_view(content).substr(0, content.size() - 1), '\n');
}

// "-" is empty text.
inline std::string from_hex(std::string_view hex) {
    std::string out;
    if (hex == "-") return out;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
        out += static_cast<char>(std::stoi(std::string(hex.substr(i, 2)), nullptr, 16));
    return out;
}
