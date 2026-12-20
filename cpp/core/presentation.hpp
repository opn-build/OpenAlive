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

// One-time balloon when the window goes to the tray.
bool should_show_tray_hint(const Settings& settings, Status status);

// Name of a key as keyboards show it.
std::string_view key_label(Lang lang, Key key);

// Activity log.

std::string toggle_text(Lang lang, Status status);
std::string action_text(Lang lang, const ActionDone& action);
std::string failure_text(Lang lang, const ActionFailed& failure);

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
