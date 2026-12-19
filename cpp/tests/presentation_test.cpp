#include "core/presentation.hpp"
#include "tests/files.hpp"
#include "tests/golden_schedule.hpp"

#include <gtest/gtest.h>

#include <functional>

namespace {

using namespace oa;

Settings scheduled() {
    Settings settings;
    settings.schedule_enabled = true;
    return settings;
}

TEST(Presentation, ShowsEveryStatus) {
    const auto check = [](Status status, Color color, const char* badge, const char* label, const char* tooltip) {
        const StatusView view = view_of(status);
        EXPECT_EQ(view.color, color) << badge;
        EXPECT_EQ(text(Lang::en, view.badge), badge);
        EXPECT_EQ(text(Lang::en, view.label), label);
        EXPECT_EQ(text(Lang::en, view.tooltip), tooltip);
    };
    check(Status::active, {39, 174, 96}, "\u25cf  ACTIVE", "Active", "OpenAlive \u2014 Active");
    check(Status::manual_off, {192, 57, 43}, "\u25cb  INACTIVE", "Manual OFF", "OpenAlive \u2014 Inactive (manual)");
    check(Status::outside_hours, {230, 126, 34}, "\u23f8  OUTSIDE HOURS", "Outside hours", "OpenAlive \u2014 Outside hours");
    check(Status::lunch, {230, 126, 34}, "\u23f8  LUNCH", "Lunch", "OpenAlive \u2014 Lunch");
}

TEST(Presentation, NextEventTextMatchesGo) {
    for (const auto& line : golden_lines("schedule.txt")) {
        GoldenSchedule c(line);
        if (c.is_overnight()) continue;
        const Status status = status_at(c.settings, c.manual_on, c.clock.minute_of_day());
        EXPECT_EQ(next_event_text(Lang::en, next_event(c.settings, status, c.clock)), c.next_event) << line;
    }
}

TEST(Presentation, NextEventTextIsTranslated) {
    EXPECT_EQ(next_event_text(Lang::es, {NextEvent::Kind::lunch_starts, 90}),
              text(Lang::es, "sched.lunch_in", {{"h", "1"}, {"m", "30"}}));
}

TEST(Presentation, SummarizesTheSchedule) {
    Settings settings = scheduled();
    EXPECT_EQ(schedule_summary(Lang::en, settings), "Work 08:00\u201318:00 \u00b7 Lunch 13:00\u201314:00");
    settings.lunch_enabled = false;
    EXPECT_EQ(schedule_summary(Lang::en, settings), "Work 08:00\u201318:00");
    settings.schedule_enabled = false;
    EXPECT_EQ(schedule_summary(Lang::en, settings), "");
}

TEST(Presentation, TrayHintIsShownOnceAndOnlyWhenActive) {
    Settings settings;
    EXPECT_TRUE(should_show_tray_hint(settings, Status::active));
    for (const Status status : {Status::manual_off, Status::lunch, Status::outside_hours})
        EXPECT_FALSE(should_show_tray_hint(settings, status));
    settings.tray_hint_shown = true;
    EXPECT_FALSE(should_show_tray_hint(settings, Status::active));
}

TEST(Presentation, WritesLogMessages) {
    EXPECT_EQ(toggle_text(Lang::en, Status::manual_off), "Manual toggle \u2192 Manual OFF");
    EXPECT_EQ(action_text(Lang::en, {25, std::nullopt}), "Mouse \u00b125px");
    EXPECT_EQ(action_text(Lang::en, {3, Key::scroll_lock}), "Mouse \u00b13px + key [scrolllock]");
    EXPECT_EQ(failure_text(Lang::en, {5}), "Input simulation failed (code 5)");
}

TEST(Presentation, LogKeepsTwoLinesWithTime) {
    ActivityLog log;
    EXPECT_EQ(log.current(), "");
    log.add(8 * 3600 + 5 * 60 + 9, "one");
    EXPECT_EQ(log.current(), "[08:05:09] one");
    EXPECT_EQ(log.previous(), "");
    log.add(23 * 3600 + 59 * 60 + 59, "two");
    EXPECT_EQ(log.current(), "[23:59:59] two");
    EXPECT_EQ(log.previous(), "[08:05:09] one");
}

TEST(Presentation, MessageColors) {
    EXPECT_EQ((Message{"", true}).color(), (Color{30, 120, 30}));
    EXPECT_EQ((Message{"", false}).color(), (Color{160, 30, 30}));
}

TEST(ScheduleForm, StartsUnchanged) {
    EXPECT_FALSE(ScheduleForm::from(Settings{}).differs_from(Settings{}));
}

TEST(ScheduleForm, NoticesEveryChange) {
    const std::function<void(ScheduleForm&)> edits[] = {
        [](auto& f) { f.enabled = true; },          [](auto& f) { f.work_start = "8:00"; },
        [](auto& f) { f.work_end = "x"; },          [](auto& f) { f.lunch_enabled = false; },
        [](auto& f) { f.lunch_start = "12:00"; },   [](auto& f) { f.lunch_end = ""; },
    };
    for (const auto& edit : edits) {
        ScheduleForm form = ScheduleForm::from(Settings{});
        edit(form);
        EXPECT_TRUE(form.differs_from(Settings{}));
    }
}

TEST(ScheduleForm, SavesTextAsTyped) {
    ScheduleForm form{true, "8:5", "17:00", false, "x", ""};
    Settings settings;
    settings.mouse_move_pixels = 9;
    EXPECT_EQ(form.save(Lang::en, settings), (Message{"\u2713 Schedule saved", true}));
    Settings expected;
    expected.mouse_move_pixels = 9;
    expected.schedule_enabled = true;
    expected.work_start = "8:5";
    expected.work_end = "17:00";
    expected.lunch_enabled = false;
    expected.lunch_start = "x";
    expected.lunch_end = "";
    EXPECT_EQ(settings, expected);
}

TEST(ScheduleForm, RejectsInvalidTimes) {
    const struct {
        const char *work_start, *work_end, *lunch_start, *lunch_end, *error;
    } cases[] = {
        {"x", "18:00", "13:00", "14:00", "Invalid format for 'work': use HH:MM"},
        {"08:00", "24:00", "x", "14:00", "Invalid format for 'work': use HH:MM"},
        {"08:00", "08:00", "x", "x", "Work end must be after work start"},
        {"08:00", "18:00", "x", "14:00", "Invalid format for 'lunch': use HH:MM"},
        {"08:00", "18:00", "13:00", "", "Invalid format for 'lunch': use HH:MM"},
        {"08:00", "18:00", "14:00", "14:00", "Lunch end must be after lunch start"},
        {"08:00", "18:00", "07:59", "14:00", "Lunch break must fall within work hours"},
        {"08:00", "18:00", "13:00", "18:01", "Lunch break must fall within work hours"},
    };
    for (const auto& c : cases) {
        Settings settings;
        // Checked even if the schedule itself is off.
        const ScheduleForm form{false, c.work_start, c.work_end, true, c.lunch_start, c.lunch_end};
        EXPECT_EQ(form.save(Lang::en, settings), (Message{std::string("\u2715 ") + c.error, false}));
        EXPECT_EQ(settings, Settings{});
    }
}

TEST(ScheduleForm, AcceptsLunchAtTheEdges) {
    Settings settings;
    EXPECT_TRUE((ScheduleForm{true, "08:00", "18:00", true, "08:00", "18:00"}).save(Lang::en, settings).ok);
}

// ADR 0008
TEST(ScheduleForm, AcceptsOvernightHours) {
    const struct {
        const char *lunch_start, *lunch_end, *error;
    } cases[] = {
        {"23:30", "00:30", nullptr},
        {"22:00", "06:00", nullptr},
        {"22:30", "23:00", nullptr},
        {"02:00", "03:00", nullptr},
        {"02:00", "02:00", "Lunch end must be after lunch start"},
        {"03:00", "02:00", "Lunch end must be after lunch start"},
        {"00:30", "23:30", "Lunch end must be after lunch start"},
        {"21:59", "23:00", "Lunch break must fall within work hours"},
        {"05:00", "06:01", "Lunch break must fall within work hours"},
        {"13:00", "14:00", "Lunch break must fall within work hours"},
    };
    for (const auto& c : cases) {
        Settings settings;
        const Message message =
            ScheduleForm{true, "22:00", "06:00", true, c.lunch_start, c.lunch_end}.save(Lang::en, settings);
        EXPECT_EQ(message.text, c.error ? std::string("\u2715 ") + c.error : "\u2713 Schedule saved")
            << c.lunch_start;
        EXPECT_EQ(settings.work_start, c.error ? "08:00" : "22:00");
    }
}

TEST(SettingsForm, ShowsTheSettings) {
    Settings settings;
    settings.keystroke_key = "f15";
    settings.language = "ja";
    const SettingsForm form = SettingsForm::from(settings, Lang::en);
    EXPECT_EQ(form.pixels, 25);
    EXPECT_EQ(form.interval, 30);
    EXPECT_EQ(form.key, 5u);
    EXPECT_EQ(form.language, 4u);
    EXPECT_FALSE(form.differs_from(settings, Lang::en));
}

TEST(SettingsForm, ShowsTheLanguageInUseIfNoneIsSaved) {
    const SettingsForm form = SettingsForm::from(Settings{}, Lang::en);
    EXPECT_EQ(form.language, 1u);
    EXPECT_FALSE(form.differs_from(Settings{}, Lang::en));
}

// As in v1.3.0, although load_settings() already replaces these values (ADR 0009).
TEST(SettingsForm, ShowsTheFirstEntryForUnknownValuesAndCountsItAsAChange) {
    Settings unknown_key;
    unknown_key.keystroke_key = "f99";
    SettingsForm form = SettingsForm::from(unknown_key, Lang::en);
    EXPECT_EQ(form.key, 0u);
    EXPECT_TRUE(form.differs_from(unknown_key, Lang::en));

    Settings unknown_language;
    unknown_language.language = "xx";
    form = SettingsForm::from(unknown_language, Lang::en);
    EXPECT_EQ(form.language, 0u);
    EXPECT_TRUE(form.differs_from(unknown_language, Lang::en));
}

TEST(SettingsForm, NoticesEveryChange) {
    const std::function<void(SettingsForm&)> edits[] = {
        [](auto& f) { f.pixels = 1; },               [](auto& f) { f.interval = 5; },
        [](auto& f) { f.key_enabled = true; },       [](auto& f) { f.key = 3; },
        [](auto& f) { f.language = 0; },             [](auto& f) { f.minimize_on_close = false; },
        [](auto& f) { f.start_with_windows = true; }, [](auto& f) { f.start_active = true; },
    };
    for (const auto& edit : edits) {
        SettingsForm form = SettingsForm::from(Settings{}, Lang::en);
        edit(form);
        EXPECT_TRUE(form.differs_from(Settings{}, Lang::en));
    }
}

TEST(SettingsForm, SavesEverySetting) {
    const SettingsForm form{500, 3600, true, 9, 1, false, true, true};
    Settings settings;
    settings.language = "en";
    settings.work_start = "07:00";
    Lang lang = Lang::en;
    EXPECT_EQ(form.save(lang, settings), (Message{"\u2713 Settings saved", true}));
    Settings expected;
    expected.work_start = "07:00";
    expected.mouse_move_pixels = 500;
    expected.mouse_interval_seconds = 3600;
    expected.keystroke_enabled = true;
    expected.keystroke_key = "capslock";
    expected.language = "en";
    expected.minimize_on_close = false;
    expected.start_with_windows = true;
    expected.start_active = true;
    EXPECT_EQ(settings, expected);
}

TEST(SettingsForm, AppliesAnotherLanguage) {
    Settings settings;
    settings.language = "en";
    SettingsForm form = SettingsForm::from(settings, Lang::en);
    form.language = 0;
    Lang lang = Lang::en;
    const Message message = form.save(lang, settings);
    EXPECT_EQ(lang, Lang::es);
    EXPECT_EQ(settings.language, "es");
    EXPECT_EQ(message, (Message{"\u2713 " + std::string(text(Lang::es, "settings.lang_applied")), true}));
}

// PD-21, as in v1.3.0.
TEST(SettingsForm, FirstSaveWithoutALanguageReportsItAsApplied) {
    Settings settings;
    Lang lang = Lang::en;
    EXPECT_EQ(SettingsForm::from(settings, lang).save(lang, settings),
              (Message{"\u2713 Language applied", true}));
    EXPECT_EQ(settings.language, "en");
}

TEST(SettingsForm, RejectsValuesOutOfRange) {
    const struct {
        std::function<void(SettingsForm&)> edit;
        const char* error;
    } cases[] = {
        {[](auto& f) { f.pixels = 0; }, "Pixels must be \u2265 1"},
        {[](auto& f) { f.pixels = 501; }, "Pixels must be \u2264 500"},
        {[](auto& f) { f.interval = 4; }, "Minimum interval is 5 seconds"},
        {[](auto& f) { f.interval = 3601; }, "Maximum interval is 3600 seconds"},
        {[](auto& f) { f.key.reset(); }, "Invalid key \u2014 select from the list"},
        {[](auto& f) { f.pixels = 0, f.interval = 0; }, "Pixels must be \u2265 1"},
    };
    for (const auto& c : cases) {
        Settings settings;
        Lang lang = Lang::en;
        SettingsForm form = SettingsForm::from(settings, lang);
        c.edit(form);
        EXPECT_EQ(form.save(lang, settings), (Message{std::string("\u2715 ") + c.error, false}));
        EXPECT_EQ(settings, Settings{});
    }
}

TEST(SettingsForm, KeepsTheLanguageInUseIfNoneIsChosen) {
    Settings settings;
    settings.language = "fr";
    Lang lang = Lang::fr;
    SettingsForm form = SettingsForm::from(settings, lang);
    form.language.reset();
    EXPECT_FALSE(form.differs_from(settings, lang));
    EXPECT_TRUE(form.save(lang, settings).ok);
    EXPECT_EQ(lang, Lang::fr);
    EXPECT_EQ(settings.language, "");
}

}  // namespace
