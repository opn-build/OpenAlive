#include "core/presentation.hpp"
#include "tests/fake_storage.hpp"
#include "tests/files.hpp"
#include "tests/golden_schedule.hpp"

#include <gtest/gtest.h>

#include <functional>

namespace {

using namespace oa;

Settings scheduled() {
    Settings settings;
    settings.work_start = "08:00";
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
    EXPECT_EQ(action_text(Lang::en, {3, Key::scroll_lock}), "Mouse \u00b13px + key [Scroll Lock]");
    EXPECT_EQ(action_text(Lang::es, {3, Key::caps_lock}), "Mouse \u00b13px + tecla [Bloq May\u00fas]");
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

TEST(Presentation, KeyNames) {  // ADR 0017
    EXPECT_EQ(key_label(Lang::en, Key::shift), "Shift");
    EXPECT_EQ(key_label(Lang::es, Key::shift), "May\u00fas");
    EXPECT_EQ(key_label(Lang::fr, Key::num_lock), "Verr Num");
    for (const Key key : {Key::ctrl, Key::alt, Key::f13, Key::f14, Key::f15, Key::f16})
        EXPECT_EQ(key_label(Lang::es, key), key_label(Lang::en, key));
    EXPECT_EQ(key_label(Lang::ja, Key::ctrl), "Ctrl");
    EXPECT_EQ(key_label(Lang::ja, Key::f16), "F16");
}

// ADR 0022: green, red, and amber for the pauses of the schedule, as in v1.3.0.
TEST(StatusCard, HasAToneAndATitle) {
    const auto check = [](Status status, Tone tone, const char* en, const char* es) {
        const StatusLook look = look_of(status);
        EXPECT_EQ(look.tone, tone) << en;
        EXPECT_EQ(text(Lang::en, look.title), en);
        EXPECT_EQ(text(Lang::es, look.title), es);
    };
    check(Status::active, Tone::green, "Active", "Activo");
    check(Status::manual_off, Tone::red, "Inactive", "Inactivo");
    check(Status::outside_hours, Tone::orange, "Off hours", "Fuera de horario");
    check(Status::lunch, Tone::orange, "Lunch", "Almuerzo");
}

// ADR 0023: the sun sets after the work hours and rises before them.
TEST(StatusCard, HasAGlyphForEachStatus) {
    Settings settings = scheduled();  // 08:00-18:00
    EXPECT_EQ(glyph_of(Status::active, settings, 600), Glyph::pulse);
    EXPECT_EQ(glyph_of(Status::manual_off, settings, 600), Glyph::flat);
    EXPECT_EQ(glyph_of(Status::lunch, settings, 13 * 60 + 10), Glyph::flat);
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 19 * 60), Glyph::sunset);
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 23 * 60 + 59), Glyph::sunset);
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 0), Glyph::sunrise);
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 7 * 60 + 59), Glyph::sunrise);
    // Overnight, 22:00-06:00: the nearer end decides.
    settings.work_start = "22:00";
    settings.work_end = "06:00";
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 7 * 60), Glyph::sunset);
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 21 * 60), Glyph::sunrise);
    // Without times it can read, the sun just sets.
    settings.work_start = "x";
    EXPECT_EQ(glyph_of(Status::outside_hours, settings, 600), Glyph::sunset);
}

TEST(StatusCard, SplitsTheNextEventFromTheTimeLeft) {
    using Kind = NextEvent::Kind;
    EXPECT_EQ(event_view(Lang::en, {Kind::work_ends, 38}), (EventView{"Work ends", "in 38 min"}));
    EXPECT_EQ(event_view(Lang::en, {Kind::work_starts, 90}), (EventView{"Work starts", "in 1h 30m"}));
    EXPECT_EQ(event_view(Lang::es, {Kind::work_ends, 38}), (EventView{"Fin laboral", "en 38 min"}));
    EXPECT_EQ(event_view(Lang::es, {Kind::lunch_starts, 5}), (EventView{"Almuerzo", "en 5 min"}));
    EXPECT_EQ(event_view(Lang::es, {Kind::lunch_ends, 60}), (EventView{"Fin almuerzo", "en 1h 0m"}));
    EXPECT_EQ(event_view(Lang::en, {Kind::switched_off}), (EventView{"No event", "manual OFF"}));
    EXPECT_EQ(event_view(Lang::es, {Kind::switched_off}), (EventView{"Sin evento", "OFF manual"}));
    EXPECT_EQ(event_view(Lang::en, {Kind::no_schedule}), (EventView{"No active schedule", ""}));
    EXPECT_EQ(event_view(Lang::en, {Kind::unknown}), (EventView{"\u2014", ""}));
}

TEST(StatusCard, TitleAndChipSayWhatTheLogSays) {
    using Kind = NextEvent::Kind;
    for (const Lang lang : {Lang::es, Lang::en, Lang::pt_br, Lang::fr, Lang::ht}) {
        for (const Kind kind : {Kind::work_starts, Kind::work_ends, Kind::lunch_starts, Kind::lunch_ends}) {
            for (const int minutes : {7, 125}) {
                const EventView view = event_view(lang, {kind, minutes});
                EXPECT_EQ(view.title + " " + view.chip, next_event_text(lang, {kind, minutes}));
            }
        }
    }
}

TEST(DayBar, ShowsTheWorkHoursGoneLunchAndNow) {
    const auto bar = day_bar(scheduled(), 17 * 60 + 22);  // 08:00-18:00, lunch 13:00-14:00
    ASSERT_TRUE(bar);
    EXPECT_NEAR(bar->progress, 562.0 / 600, 1e-9);
    ASSERT_TRUE(bar->now);
    EXPECT_NEAR(*bar->now, 562.0 / 600, 1e-9);
    ASSERT_TRUE(bar->lunch);
    EXPECT_NEAR(bar->lunch->first, 0.5, 1e-9);
    EXPECT_NEAR(bar->lunch->second, 0.6, 1e-9);
}

TEST(DayBar, HasNoMarkOutsideTheWorkHours) {
    const auto before = day_bar(scheduled(), 7 * 60);
    ASSERT_TRUE(before);
    EXPECT_EQ(before->progress, 0);
    EXPECT_FALSE(before->now);
    const auto after = day_bar(scheduled(), 19 * 60);
    ASSERT_TRUE(after);
    EXPECT_EQ(after->progress, 1);
    EXPECT_FALSE(after->now);
    const auto at_end = day_bar(scheduled(), 18 * 60);
    ASSERT_TRUE(at_end && at_end->now);
    EXPECT_EQ(*at_end->now, 1);
}

TEST(DayBar, LeavesOutTheLunchWhenOffOrOutside) {
    Settings settings = scheduled();
    settings.lunch_enabled = false;
    EXPECT_FALSE(day_bar(settings, 600)->lunch);
    settings.lunch_enabled = true;
    settings.lunch_start = "19:00";
    settings.lunch_end = "20:00";
    EXPECT_FALSE(day_bar(settings, 600)->lunch);
    settings.lunch_start = "17:30";
    settings.lunch_end = "18:30";
    const auto bar = day_bar(settings, 600);
    ASSERT_TRUE(bar->lunch);
    EXPECT_NEAR(bar->lunch->first, 570.0 / 600, 1e-9);
    EXPECT_EQ(bar->lunch->second, 1);
}

TEST(DayBar, IsHiddenWithoutAScheduleItCanDraw) {
    Settings settings = scheduled();
    settings.schedule_enabled = false;
    EXPECT_FALSE(day_bar(settings, 600));
    settings = scheduled();
    settings.work_start = "22:00";  // overnight (ADR 0008)
    settings.work_end = "06:00";
    EXPECT_FALSE(day_bar(settings, 600));
    settings.work_start = "08:00";
    settings.work_end = "08:00";
    EXPECT_FALSE(day_bar(settings, 600));
    settings.work_end = "nope";
    EXPECT_FALSE(day_bar(settings, 600));
}

TEST(Presentation, WritesTheLegendOfTheBar) {
    EXPECT_EQ(legend(Lang::en, "sched.label_work", "08:00", "18:00"), "Work 08:00\u201318:00");
    EXPECT_EQ(legend(Lang::es, "sched.label_lunch", "13:00", "14:00"), "Almuerzo 13:00\u201314:00");
}

TEST(Presentation, SplitsALogLineIntoTimeAndMessage) {
    EXPECT_EQ(split_log("[08:05:09] Mouse \u00b125px"), (LogLine{"[08:05:09]", "Mouse \u00b125px"}));
    EXPECT_EQ(split_log(""), (LogLine{"", ""}));
    EXPECT_EQ(split_log("no time"), (LogLine{"", "no time"}));
}

TEST(Presentation, SplitsTheLinkOfTheSupportText) {  // ADR 0022
    EXPECT_EQ(split_link("Free and <a href=\"https://x.org/l\">open source</a>.\nThanks!"),
              (LinkedText{"Free and ", "open source", "https://x.org/l", ". Thanks!"}));
    EXPECT_EQ(split_link("No link\nhere"), (LinkedText{"No link here", "", "", ""}));
    const LinkedText support = split_link(text(Lang::en, "support.body"));
    EXPECT_EQ(support.link, "open source");
    EXPECT_EQ(support.url, "https://github.com/opn-build/OpenAlive/blob/main/LICENSE");
    EXPECT_EQ(support.before + support.link + support.after,
              "OpenAlive is free and open source. If useful, a voluntary contribution is welcome. Thank you for your support!");
    const LinkedText japanese = split_link(text(Lang::ja, "support.body"));
    EXPECT_EQ(japanese.after, "\u3067\u3059\u3002\u3054\u652f\u63f4\u306f\u4efb\u610f\u306e\u5bc4\u4ed8\u3068\u3057\u3066"
                              "\u6b53\u8fce\u3044\u305f\u3057\u307e\u3059\u3002\u3042\u308a\u304c\u3068\u3046"
                              "\u3054\u3056\u3044\u307e\u3059\uff01");
    EXPECT_NE(split_link(text(Lang::ko, "support.body")).after.find(" "), std::string::npos);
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
    EXPECT_EQ(form.apply(Lang::en, settings), (Message{"\u2713 Schedule saved", true}));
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
        {"x", "18:00", "13:00", "14:00", "Invalid format for 'Work': use HH:MM"},
        {"08:00", "24:00", "x", "14:00", "Invalid format for 'Work': use HH:MM"},
        {"08:00", "08:00", "x", "x", "Work end must be after work start"},
        {"08:00", "18:00", "x", "14:00", "Invalid format for 'Lunch': use HH:MM"},
        {"08:00", "18:00", "13:00", "", "Invalid format for 'Lunch': use HH:MM"},
        {"08:00", "18:00", "14:00", "14:00", "Lunch end must be after lunch start"},
        {"08:00", "18:00", "07:59", "14:00", "Lunch break must fall within work hours"},
        {"08:00", "18:00", "13:00", "18:01", "Lunch break must fall within work hours"},
    };
    for (const auto& c : cases) {
        Settings settings;
        // Checked even if the schedule itself is off.
        const ScheduleForm form{false, c.work_start, c.work_end, true, c.lunch_start, c.lunch_end};
        EXPECT_EQ(form.apply(Lang::en, settings), (Message{std::string("\u2715 ") + c.error, false}));
        EXPECT_EQ(settings, Settings{});
    }
}

TEST(ScheduleForm, AcceptsLunchAtTheEdges) {
    Settings settings;
    EXPECT_TRUE((ScheduleForm{true, "08:00", "18:00", true, "08:00", "18:00"}).apply(Lang::en, settings).ok);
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
            ScheduleForm{true, "22:00", "06:00", true, c.lunch_start, c.lunch_end}.apply(Lang::en, settings);
        EXPECT_EQ(message.text, c.error ? std::string("\u2715 ") + c.error : "\u2713 Schedule saved")
            << c.lunch_start;
        EXPECT_EQ(settings.work_start, c.error ? Settings{}.work_start : "22:00");
    }
}

TEST(SettingsForm, ShowsTheSettings) {
    Settings settings;
    settings.keystroke_key = "f15";
    settings.language = "ja";
    settings.theme = "dark";
    const SettingsForm form = SettingsForm::from(settings, Lang::en);
    EXPECT_EQ(form.pixels, 25);
    EXPECT_EQ(form.interval, 30);
    EXPECT_EQ(form.key, 5u);
    EXPECT_EQ(form.language, 4u);
    EXPECT_EQ(form.theme, 2u);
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
        [](auto& f) { f.theme = 1; },
    };
    for (const auto& edit : edits) {
        SettingsForm form = SettingsForm::from(Settings{}, Lang::en);
        edit(form);
        EXPECT_TRUE(form.differs_from(Settings{}, Lang::en));
    }
}

TEST(SettingsForm, SavesEverySetting) {
    const SettingsForm form{500, 3600, true, 9, 1, false, true, true, 2};
    Settings settings;
    settings.language = "en";
    settings.work_start = "07:00";
    Lang lang = Lang::en;
    EXPECT_EQ(form.apply(lang, settings), (Message{"\u2713 Settings saved", true}));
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
    expected.theme = "dark";
    EXPECT_EQ(settings, expected);
}

TEST(SettingsForm, AppliesAnotherLanguage) {
    Settings settings;
    settings.language = "en";
    SettingsForm form = SettingsForm::from(settings, Lang::en);
    form.language = 0;
    Lang lang = Lang::en;
    const Message message = form.apply(lang, settings);
    EXPECT_EQ(lang, Lang::es);
    EXPECT_EQ(settings.language, "es");
    EXPECT_EQ(message, (Message{"\u2713 " + std::string(text(Lang::es, "settings.lang_applied")), true}));
}

TEST(SettingsForm, FirstSaveWithoutALanguageIsNotAChange) {  // ADR 0019
    Settings settings;
    Lang lang = Lang::en;
    EXPECT_EQ(SettingsForm::from(settings, lang).apply(lang, settings),
              (Message{"\u2713 Settings saved", true}));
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
        EXPECT_EQ(form.apply(lang, settings), (Message{std::string("\u2715 ") + c.error, false}));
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
    EXPECT_TRUE(form.apply(lang, settings).ok);
    EXPECT_EQ(lang, Lang::fr);
    EXPECT_EQ(settings.language, "");
}

// ADR 0013: problems when saving are shown.

struct FakeAutostart : Autostart {
    Result set(bool enabled) override {
        calls.push_back(enabled);
        return result;
    }
    std::optional<bool> is_on() override { return on; }
    std::vector<bool> calls;
    Result result;
    std::optional<bool> on;  // empty, as with the Run entry
};

struct Saving {
    FakeStorage storage;
    SettingsStore store{storage};
    FakeAutostart autostart;
    Settings settings;
    Lang lang = Lang::en;
};

TEST(Saving, StoresTheSchedule) {
    Saving t;
    ScheduleForm form = ScheduleForm::from(t.settings);
    form.enabled = true;
    EXPECT_EQ(form.save(t.lang, t.settings, t.store), (Message{"\u2713 Schedule saved", true}));
    EXPECT_EQ(parse_settings(*t.storage.text), t.settings);
    EXPECT_TRUE(t.settings.schedule_enabled);
}

TEST(Saving, StoresNothingIfAFormIsNotValid) {
    Saving t;
    ScheduleForm schedule = ScheduleForm::from(t.settings);
    schedule.work_start = "x";
    EXPECT_FALSE(schedule.save(t.lang, t.settings, t.store).ok);
    SettingsForm form = SettingsForm::from(t.settings, t.lang);
    form.pixels = 0;
    EXPECT_FALSE(form.save(t.lang, t.settings, t.store, t.autostart).ok);
    EXPECT_FALSE(t.storage.text);
    EXPECT_TRUE(t.autostart.calls.empty());
    EXPECT_EQ(t.settings, Settings{});
}

TEST(Saving, ReportsAFileErrorAndKeepsTheChanges) {
    Saving t;
    t.storage.write_result = std::unexpected(112u);
    const std::string error =
        "\u2715 Could not save to config.json (code 112). Changes last until you close the app";
    ScheduleForm schedule = ScheduleForm::from(t.settings);
    schedule.enabled = true;
    EXPECT_EQ(schedule.save(t.lang, t.settings, t.store), (Message{error, false}));
    EXPECT_TRUE(t.settings.schedule_enabled);
    SettingsForm form = SettingsForm::from(t.settings, t.lang);
    form.pixels = 3;
    EXPECT_EQ(form.save(t.lang, t.settings, t.store, t.autostart), (Message{error, false}));
    EXPECT_EQ(t.settings.mouse_move_pixels, 3);
}

TEST(Saving, SetsAutostartOnEverySave) {
    Saving t;
    SettingsForm form = SettingsForm::from(t.settings, t.lang);
    EXPECT_TRUE(form.save(t.lang, t.settings, t.store, t.autostart).ok);
    form.start_with_windows = true;
    EXPECT_TRUE(form.save(t.lang, t.settings, t.store, t.autostart).ok);
    EXPECT_EQ(t.autostart.calls, (std::vector<bool>{false, true}));
    EXPECT_TRUE(t.settings.start_with_windows);
}

// ADR 0029: the user may have changed it in the settings of Windows meanwhile.
TEST(Saving, KeepsTheAutostartOfWindowsIfTheBoxDidNotChange) {
    for (const bool on : {true, false}) {
        Saving t;
        t.settings.start_with_windows = !on;
        t.autostart.on = on;
        SettingsForm form = SettingsForm::from(t.settings, t.lang);
        form.interval = 77;
        EXPECT_TRUE(form.save(t.lang, t.settings, t.store, t.autostart).ok);
        EXPECT_TRUE(t.autostart.calls.empty());
        EXPECT_EQ(t.settings.start_with_windows, on);
        EXPECT_EQ(parse_settings(*t.storage.text), t.settings);
    }
}

TEST(Saving, ChangesTheAutostartOfWindowsIfTheBoxChanged) {
    for (const bool wanted : {true, false}) {
        Saving t;
        t.settings.start_with_windows = !wanted;
        t.autostart.on = !wanted;
        SettingsForm form = SettingsForm::from(t.settings, t.lang);
        form.start_with_windows = wanted;
        EXPECT_TRUE(form.save(t.lang, t.settings, t.store, t.autostart).ok);
        EXPECT_EQ(t.autostart.calls, std::vector<bool>{wanted});
        EXPECT_EQ(t.settings.start_with_windows, wanted);
    }
}

TEST(Saving, ReportsAnAutostartErrorAndSavesTheRest) {
    Saving t;
    t.autostart.result = std::unexpected(5u);
    SettingsForm form = SettingsForm::from(t.settings, t.lang);
    form.start_with_windows = true;
    form.pixels = 3;
    EXPECT_EQ(form.save(t.lang, t.settings, t.store, t.autostart),
              (Message{"\u2715 Could not change startup with Windows (code 5)", false}));
    EXPECT_FALSE(t.settings.start_with_windows);  // as it really is
    EXPECT_EQ(parse_settings(*t.storage.text).mouse_move_pixels, 3);
}

TEST(Saving, ReportsErrorsInTheNewLanguage) {
    Saving t;
    t.storage.write_result = std::unexpected(5u);
    SettingsForm form = SettingsForm::from(t.settings, t.lang);
    form.language = 0;
    EXPECT_TRUE(form.save(t.lang, t.settings, t.store, t.autostart).text.starts_with("\u2715 No se pudo guardar"));
    EXPECT_EQ(t.lang, Lang::es);
}

}  // namespace
