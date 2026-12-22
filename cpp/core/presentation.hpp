// What the window and the tray show, and the rules of their forms. No windows here.
#pragma once
#include "core/autostart.hpp"
#include "core/config.hpp"
#include "core/engine.hpp"
#include "core/i18n.hpp"
#include "core/schedule.hpp"
#include "core/settings_store.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace oa {

struct Color {
    std::uint8_t r, g, b;

    bool operator==(const Color&) const = default;
};

struct StatusView {
    Color color;  // badge and tray icon
    StringKey badge;
    StringKey label;
    StringKey tooltip;
};

StatusView view_of(Status status);

std::string next_event_text(Lang lang, const NextEvent& event);

// Empty when the schedule is off.
std::string schedule_summary(Lang lang, const Settings& settings);

// The status button of the Status tab (ADR 0022). Orange for the pauses of the
// schedule, as in v1.3.0 (ADR 0023).
enum class Tone : std::uint8_t { green, orange, red };

struct StatusLook {
    Tone tone;
    StringKey title;
};

StatusLook look_of(Status status);

// The sign before the title. Outside the work hours, a sun that sets after them or
// rises before them (ADR 0023).
enum class Glyph : std::uint8_t { pulse, flat, sunset, sunrise };

Glyph glyph_of(Status status, const Settings& settings, int minute_of_day);

// The next event and the time left to it, apart. Switched off, the chip says why; the
// other kinds without a time have no chip.
struct EventView {
    std::string title;
    std::string chip;

    bool operator==(const EventView&) const = default;
};

EventView event_view(Lang lang, const NextEvent& event);

// The work hours as a bar, in fractions of their length.
struct DayBar {
    double progress;             // the part gone, from 0 to 1
    std::optional<double> now;   // only during the work hours
    std::optional<std::pair<double, double>> lunch;
};

// Empty without a schedule that a bar can show: off, not valid or past midnight.
std::optional<DayBar> day_bar(const Settings& settings, int minute_of_day);

// "Work 08:00–18:00".
std::string legend(Lang lang, StringKey label, const std::string& start, const std::string& end);

// The text of the Support tab, around its one link: "... <a href="url">link</a> ...".
// Line breaks become spaces, since the paragraph wraps by itself.
struct LinkedText {
    std::string before, link, url, after;

    bool operator==(const LinkedText&) const = default;
};

LinkedText split_link(std::string_view html);

// One-time balloon when the window goes to the tray.
bool should_show_tray_hint(const Settings& settings, Status status);

// Name of a key as keyboards show it.
std::string_view key_label(Lang lang, Key key);

// Activity log.

std::string toggle_text(Lang lang, Status status);
std::string action_text(Lang lang, const ActionDone& action);
std::string failure_text(Lang lang, const ActionFailed& failure);

struct LogLine {
    std::string time;  // with its brackets, as written by ActivityLog
    std::string message;

    bool operator==(const LogLine&) const = default;
};

LogLine split_log(std::string_view line);

// The last two lines.
class ActivityLog {
public:
    // Time is in seconds since midnight.
    void add(int time_of_day, std::string_view message);
    const std::string& previous() const { return previous_; }
    const std::string& current() const { return current_; }

private:
    std::string previous_;
    std::string current_;
};

// Result of saving a form.
struct Message {
    std::string text;
    bool ok;

    bool operator==(const Message&) const = default;
};

struct ScheduleForm {
    bool enabled;
    std::string work_start;
    std::string work_end;
    bool lunch_enabled;
    std::string lunch_start;
    std::string lunch_end;

    bool operator==(const ScheduleForm&) const = default;

    static ScheduleForm from(const Settings& settings);
    bool differs_from(const Settings& settings) const;
    // Writes valid values into the settings. The message says if it did.
    Message apply(Lang lang, Settings& settings) const;
    // Applies and stores them. They stay applied if the file cannot be written
    // (ADR 0013).
    Message save(Lang lang, Settings& settings, SettingsStore& store) const;
};

struct SettingsForm {
    std::int64_t pixels;
    std::int64_t interval;
    bool key_enabled;
    std::optional<std::size_t> key;       // position in kKeyNames
    std::optional<std::size_t> language;  // position in kLanguages
    bool minimize_on_close;
    bool start_with_windows;
    bool start_active;
    std::size_t theme;  // position in kThemeNames

    // `current` is the language in use, shown when none is saved.
    static SettingsForm from(const Settings& settings, Lang current);
    bool differs_from(const Settings& settings, Lang current) const;
    // As above. Changes `lang` if another language was chosen, and the message is
    // already in it.
    Message apply(Lang& lang, Settings& settings) const;
    Message save(Lang& lang, Settings& settings, SettingsStore& store, Autostart& autostart) const;
};

}  // namespace oa
