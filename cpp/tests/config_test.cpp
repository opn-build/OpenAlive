#include "core/config.hpp"
#include "tests/files.hpp"

#include <gtest/gtest.h>

namespace {

using oa::parse_settings;
using oa::Settings;

TEST(Config, MissingFileUsesDefaults) { EXPECT_EQ(parse_settings(""), Settings{}); }

TEST(Config, MergesPartialFileOverDefaults) {
    Settings expected;
    expected.mouse_move_pixels = 99;
    expected.language = "es";
    EXPECT_EQ(parse_settings(R"({"mouse_move_pixels": 99, "language": "es"})"), expected);
}

TEST(Config, BrokenFileFallsBackToDefaults) { EXPECT_EQ(parse_settings("{not valid json"), Settings{}); }

TEST(Config, SurvivesRoundTrip) {
    Settings settings;
    settings.mouse_move_pixels = 42;
    settings.schedule_enabled = true;
    settings.keystroke_key = "f13";
    EXPECT_EQ(parse_settings(to_json(settings)), settings);
}

TEST(Config, WrongTypeAffectsOnlyItsSetting) {
    Settings expected;
    expected.language = "fr";
    EXPECT_EQ(parse_settings(R"({"mouse_move_pixels": "x", "lunch_enabled": 0, "language": "fr"})"), expected);
}

TEST(Config, WritesTheSameTextAsGo) {
    EXPECT_EQ(to_json(Settings{}),
              "{\n  \"work_start\": \"08:00\",\n  \"work_end\": \"18:00\",\n  \"lunch_start\": \"13:00\",\n"
              "  \"lunch_end\": \"14:00\",\n  \"lunch_enabled\": true,\n  \"mouse_move_pixels\": 25,\n"
              "  \"mouse_interval_seconds\": 30,\n  \"keystroke_enabled\": false,\n"
              "  \"keystroke_key\": \"shift\",\n  \"minimize_on_close\": true,\n  \"start_active\": false,\n"
              "  \"start_with_windows\": false,\n  \"schedule_enabled\": false,\n  \"language\": \"\",\n"
              "  \"tray_hint_shown\": false\n}");
}

TEST(Config, LoadsAndSavesEveryReferenceFileLikeGo) {
    const auto lines = golden_lines("config.txt");
    EXPECT_GT(lines.size(), 500u);
    for (const auto& line : lines) {
        const auto parts = split(line, ' ');
        ASSERT_EQ(parts.size(), 2u);
        const std::string file = from_hex(parts[0]);
        EXPECT_EQ(to_json(parse_settings(file)), from_hex(parts[1])) << file.substr(0, 200);
    }
}

}  // namespace
