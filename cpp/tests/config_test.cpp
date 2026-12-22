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

// The settings that v1.3.0 does not have, always last (ADR 0021 and 0025).
std::string with_theme(std::string go_text) {
    EXPECT_TRUE(go_text.ends_with("\n}"));
    go_text.resize(go_text.size() - 2);
    return go_text + ",\n  \"theme\": \"system\",\n  \"update_check\": false,\n  \"update_notified\": \"\",\n  \"update_checked\": 0\n}";
}

// ADR 0028
TEST(Config, StartsWithEightHoursOfWorkAndLunch) {
    const Settings settings;
    EXPECT_EQ(settings.work_start, "09:00");
    EXPECT_EQ(settings.work_end, "18:00");
    EXPECT_EQ(settings.lunch_start, "13:00");
    EXPECT_EQ(settings.lunch_end, "14:00");
    // Who already has a file keeps its hours.
    EXPECT_EQ(oa::load_settings(R"({"work_start":"08:00","work_end":"18:00"})").work_start, "08:00");
}

TEST(Config, WritesTheSameTextAsGoPlusTheTheme) {
    Settings settings;
    settings.work_start = "08:00";  // the default of v1.3.0
    EXPECT_EQ(to_json(settings),
              with_theme("{\n  \"work_start\": \"08:00\",\n  \"work_end\": \"18:00\",\n  \"lunch_start\": \"13:00\",\n"
              "  \"lunch_end\": \"14:00\",\n  \"lunch_enabled\": true,\n  \"mouse_move_pixels\": 25,\n"
              "  \"mouse_interval_seconds\": 30,\n  \"keystroke_enabled\": false,\n"
              "  \"keystroke_key\": \"shift\",\n  \"minimize_on_close\": true,\n  \"start_active\": false,\n"
              "  \"start_with_windows\": false,\n  \"schedule_enabled\": false,\n  \"language\": \"\",\n"
              "  \"tray_hint_shown\": false\n}"));
}

TEST(Config, LoadsAndSavesEveryReferenceFileLikeGo) {
    const auto lines = golden_lines("config.txt");
    EXPECT_GT(lines.size(), 500u);
    for (const auto& line : lines) {
        const auto parts = split(line, ' ');
        ASSERT_EQ(parts.size(), 2u);
        const std::string file = from_hex(parts[0]);
        Settings settings = parse_settings(file);
        // Without a work start in the file, v1.3.0 has another default (ADR 0028).
        if (settings.work_start == Settings{}.work_start && file.find(settings.work_start) == file.npos &&
            file.find("08:00") == file.npos)
            settings.work_start = "08:00";
        EXPECT_EQ(to_json(settings), with_theme(from_hex(parts[1]))) << file.substr(0, 200);
    }
}

// ADR 0009: values that the window would not accept.

TEST(Config, LoadingReplacesInvalidValuesByTheirDefaults) {
    for (const char* json : {
             R"({"work_start":"x"})", R"({"work_end":"24:00"})", R"({"lunch_start":""})", R"({"lunch_end":"8"})",
             R"({"mouse_move_pixels":0})", R"({"mouse_move_pixels":-5})", R"({"mouse_move_pixels":501})",
             R"({"mouse_interval_seconds":4})", R"({"mouse_interval_seconds":3601})",
             R"({"mouse_interval_seconds":9223372036854775807})", R"({"keystroke_key":"f99"})",
             R"({"keystroke_key":"Shift"})", R"({"keystroke_key":""})", R"({"language":"xx"})", R"({"language":"ES"})",
             R"({"theme":"blue"})", R"({"theme":"Dark"})", R"({"theme":""})"}) {
        EXPECT_NE(parse_settings(json), Settings{}) << json;
        EXPECT_EQ(oa::load_settings(json), Settings{}) << json;
    }
}

TEST(Config, LoadingChecksEverySettingOnItsOwn) {
    Settings expected;
    expected.work_start = "10:00";
    expected.mouse_move_pixels = 7;
    expected.language = "fr";
    EXPECT_EQ(oa::load_settings(R"({"work_start":"10:00","work_end":"x","mouse_move_pixels":7,
                                    "mouse_interval_seconds":1,"keystroke_key":"f99","language":"fr"})"),
              expected);
}

TEST(Config, LoadingKeepsValidValues) {
    for (const char* json : {
             R"({"mouse_move_pixels":1,"mouse_interval_seconds":5})",
             R"({"mouse_move_pixels":500,"mouse_interval_seconds":3600})",
             R"({"work_start":"22:00","work_end":"06:00"})",   // ADR 0008
             R"({"work_start":"8:5","work_end":"18:30abc"})",  // loose forms stay (PD-09)
             R"({"work_start":"08:00","work_end":"08:00"})", R"({"keystroke_key":"capslock"})", R"({"language":"ht"})",
             R"({"theme":"light"})", R"({"theme":"dark"})"}) {
        EXPECT_NE(parse_settings(json), Settings{}) << json;
        EXPECT_EQ(oa::load_settings(json), parse_settings(json)) << json;
    }
}

TEST(Config, FindsTheThemes) {
    EXPECT_EQ(oa::find_theme("system"), oa::ThemeChoice::system);
    EXPECT_EQ(oa::find_theme("light"), oa::ThemeChoice::light);
    EXPECT_EQ(oa::find_theme("dark"), oa::ThemeChoice::dark);
    EXPECT_FALSE(oa::find_theme("x"));
}

// ADR 0012
TEST(Config, LoadingSkipsTheByteOrderMark) {
    EXPECT_EQ(oa::load_settings("\xEF\xBB\xBF{\"language\":\"es\"}").language, "es");
}

}  // namespace
