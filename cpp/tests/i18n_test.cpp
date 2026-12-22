#include "core/i18n.hpp"
#include "core/json.hpp"
#include "tests/files.hpp"

#include <gtest/gtest.h>

#include <set>

namespace {

using oa::Lang;
using oa::text;

TEST(I18n, HasEightLanguagesInDisplayOrder) {
    const char* codes[] = {"es", "en", "pt-BR", "fr", "ja", "zh-CN", "ko", "ht"};
    for (std::size_t i = 0; i < std::size(codes); ++i) {
        EXPECT_EQ(oa::kLanguages[i].code, codes[i]);
        EXPECT_EQ(oa::find_language(codes[i]), static_cast<Lang>(i));
    }
}

TEST(I18n, UnknownLanguageIsEnglish) {
    for (const char* code : {"", "xx", "ES", "pt"}) {
        EXPECT_FALSE(oa::find_language(code)) << code;
        EXPECT_EQ(oa::language_or_english(code), Lang::en) << code;
    }
    EXPECT_EQ(oa::language_or_english("fr"), Lang::fr);
}

TEST(I18n, ResolvesSpanish) { EXPECT_EQ(text(Lang::es, "tab.status"), "Estado"); }

TEST(I18n, ReplacesPlaceholders) {
    EXPECT_EQ(text(Lang::en, "status.state", {{"label", "Active"}}), "Status: Active");
    EXPECT_EQ(text(Lang::en, "sched.lunch_in", {{"h", "4"}, {"m", "21"}}), "Lunch in 4h 21m");
    EXPECT_EQ(text(Lang::en, "status.state", {{"other", "x"}}), "Status: {label}");
}

// Like v1.3.0: a later placeholder also applies to text inserted by an earlier one.
TEST(I18n, ReplacesInOrder) {
    EXPECT_EQ(text(Lang::en, "engine.mouse_action", {{"px", "{extra}"}, {"extra", "!"}}),
              "Mouse \u00b1!px!");
}

// Version 2.0.0 gives new texts to these keys: in Spanish, English and Portuguese the
// ones of its design, and shorter labels in every language (ADR 0023).
bool redesigned(std::string_view key, std::string_view code) {
    if (key == "settings.pixels" || key == "settings.interval") return true;
    if (code != "es" && code != "en" && code != "pt-BR") return false;
    for (const std::string_view changed :
         {"status.title.outside_hours", "status.chip_manual_off", "schedule.master_toggle", "schedule.lunch_toggle", "schedule.save_btn",
          "settings.minimize", "settings.key_toggle", "support.body", "tab.status", "event.work_ends", "event.work_starts", "event.none", "sched.work_starts", "sched.work_starts_m",
          "sched.work_ends", "sched.work_ends_m"}) {
        if (key == changed) return true;
    }
    return false;
}

TEST(I18n, MatchesTheStringsOfTheGoBuildExceptTheDonateButton) {  // ADR 0020
    const std::string file = read_file(GO_STRINGS);
    const auto languages = oa::json::parse_object(file);
    ASSERT_TRUE(languages);
    ASSERT_EQ(languages->size(), oa::kLanguages.size());
    for (const auto& [code, value] : *languages) {
        const auto lang = oa::find_language(code);
        ASSERT_TRUE(lang) << code;
        const auto strings = oa::json::parse_object(value.raw);
        ASSERT_TRUE(strings);
        ASSERT_EQ(strings->size(), 79u);
        std::set<std::string> missing;
        for (const auto& [key, expected] : *strings) {
            missing.insert(key);
            for (std::size_t i = 0; i < std::size(oa::kStringKeys); ++i) {
                if (oa::kStringKeys[i] != key) continue;
                const std::string_view actual = text(*lang, oa::StringKey(i));
                if (key == "support.donate_btn")
                    EXPECT_NE(actual.find("Ko-fi"), actual.npos) << code;
                else if (key == "tab.support")  // a word for screen readers, under the heart (ADR 0022)
                    EXPECT_FALSE(actual.empty()) << code;
                else if (redesigned(key, code))  // the texts of version 2.0.0 (ADR 0023)
                    EXPECT_FALSE(actual.empty()) << code << ' ' << key;
                else if (key == "support.title")  // without the emoji, which GDI draws in one color
                    EXPECT_EQ(std::string(actual) + " \u2764\ufe0f", expected.as_string()) << code;
                else
                    EXPECT_EQ(actual, expected.as_string()) << code << ' ' << key;
                EXPECT_EQ(actual.find("PayPal"), actual.npos) << code << ' ' << key;
                missing.erase(key);
            }
        }
        EXPECT_TRUE(missing.empty()) << code << " lacks " << *missing.begin();
    }
}

TEST(I18n, AddsOnlyTheApprovedStrings) {
    EXPECT_EQ(std::size(oa::kStringKeys), 114u);  // 17 for ADR 0022, 3 for ADR 0023, 3 for ADR 0025 and 1 for ADR 0027
    EXPECT_EQ(text(Lang::en, "engine.input_failed", {{"code", "5"}}), "Input simulation failed (code 5)");
    EXPECT_EQ(text(Lang::es, "engine.input_failed", {{"code", "5"}}),
              "Error al simular la entrada (c\u00f3digo 5)");
    EXPECT_EQ(text(Lang::en, "settings.err_autostart", {{"code", "5"}}),
              "Could not change startup with Windows (code 5)");
}

// ADR 0023: the labels of Settings fit in 440 pixels.
TEST(I18n, HasTheTextsOfVersionTwo) {
    EXPECT_EQ(text(Lang::en, "settings.pixels"), "Movement (px):");
    EXPECT_EQ(text(Lang::es, "settings.interval"), "Intervalo (s):");
    EXPECT_EQ(text(Lang::pt_br, "tab.status"), "Estado");
    EXPECT_EQ(text(Lang::en, "status.title.outside_hours"), "Off hours");
    EXPECT_EQ(text(Lang::es, "tray.status", {{"state", "Activo"}}), "OpenAlive \u00b7 Activo");
    EXPECT_EQ(text(Lang::pt_br, "tray.deactivate"), "Desativar");
}

// ADR 0027: the explanation is in the tooltip, not between parentheses.
TEST(I18n, SaysTheNoticeOfNewVersionsInShort) {
    EXPECT_EQ(text(Lang::en, "support.updates"), "Notify me about new versions");
    EXPECT_EQ(text(Lang::es, "support.updates"), "Avisarme cuando haya una versi\u00f3n nueva");
    EXPECT_EQ(text(Lang::pt_br, "support.updates"), "Avisar-me quando houver uma nova vers\u00e3o");
    for (std::size_t i = 0; i < oa::kLanguages.size(); ++i) {
        const auto lang = static_cast<Lang>(i);
        for (const std::string_view mark : {"(", "\uff08"})
            EXPECT_EQ(text(lang, "support.updates").find(mark), std::string_view::npos) << oa::kLanguages[i].code;
        EXPECT_NE(text(lang, "support.updates.tooltip").find("GitHub"), std::string_view::npos) << oa::kLanguages[i].code;
    }
}

}  // namespace
