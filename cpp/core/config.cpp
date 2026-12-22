#include "core/config.hpp"

#include "core/i18n.hpp"
#include "core/input.hpp"
#include "core/json.hpp"
#include "core/time_of_day.hpp"

#include <variant>

namespace oa {
namespace {

using Member = std::variant<std::string Settings::*, bool Settings::*, std::int64_t Settings::*>;

struct Field {
    std::string_view name;
    Member member;
};

// In the order they are written.
constexpr Field kFields[] = {
    {"work_start", &Settings::work_start},
    {"work_end", &Settings::work_end},
    {"lunch_start", &Settings::lunch_start},
    {"lunch_end", &Settings::lunch_end},
    {"lunch_enabled", &Settings::lunch_enabled},
    {"mouse_move_pixels", &Settings::mouse_move_pixels},
    {"mouse_interval_seconds", &Settings::mouse_interval_seconds},
    {"keystroke_enabled", &Settings::keystroke_enabled},
    {"keystroke_key", &Settings::keystroke_key},
    {"minimize_on_close", &Settings::minimize_on_close},
    {"start_active", &Settings::start_active},
    {"start_with_windows", &Settings::start_with_windows},
    {"schedule_enabled", &Settings::schedule_enabled},
    {"language", &Settings::language},
    {"tray_hint_shown", &Settings::tray_hint_shown},
    {"theme", &Settings::theme},
    {"update_check", &Settings::update_check},
    {"update_notified", &Settings::update_notified},
    {"update_checked", &Settings::update_checked},
};

// Go ignores case in names, and for that purpose two other characters are also
// an "s" and a "k".
std::string folded(std::string_view key) {
    std::string out;
    while (!key.empty()) {
        if (key.starts_with("\u017F")) {
            out += 's';
            key.remove_prefix(2);
        } else if (key.starts_with("\u212A")) {
            out += 'k';
            key.remove_prefix(3);
        } else {
            const char c = key.front();
            out += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            key.remove_prefix(1);
        }
    }
    return out;
}

template <class T>
void assign(T& setting, std::optional<T> value) {
    if (value) setting = *std::move(value);
}

struct Reader {
    Settings& settings;
    const json::Value& value;

    void operator()(std::string Settings::* member) const { assign(settings.*member, value.as_string()); }
    void operator()(bool Settings::* member) const { assign(settings.*member, value.as_bool()); }
    void operator()(std::int64_t Settings::* member) const { assign(settings.*member, value.as_integer()); }
};

struct Writer {
    const Settings& settings;
    std::string& out;

    void operator()(std::string Settings::* member) const { json::append_string(out, settings.*member); }
    void operator()(bool Settings::* member) const { out += settings.*member ? "true" : "false"; }
    void operator()(std::int64_t Settings::* member) const { out += std::to_string(settings.*member); }
};

}  // namespace

std::optional<ThemeChoice> find_theme(std::string_view name) {
    for (std::size_t i = 0; i < kThemeNames.size(); ++i) {
        if (kThemeNames[i] == name) return static_cast<ThemeChoice>(i);
    }
    return {};
}

Settings parse_settings(std::string_view json) {
    Settings settings;
    const auto members = json::parse_object(json);
    if (!members) return settings;
    for (const auto& [key, value] : *members) {
        const std::string name = folded(key);
        for (const Field& field : kFields) {
            if (field.name == name) std::visit(Reader{settings, value}, field.member);
        }
    }
    return settings;
}

std::string_view without_bom(std::string_view text) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    return text;
}

Settings load_settings(std::string_view json) {
    Settings settings = parse_settings(without_bom(json));
    const Settings defaults;
    for (const auto member : {&Settings::work_start, &Settings::work_end, &Settings::lunch_start, &Settings::lunch_end}) {
        if (!parse_time(settings.*member)) settings.*member = defaults.*member;
    }
    if (settings.mouse_move_pixels < kMinPixels || settings.mouse_move_pixels > kMaxPixels)
        settings.mouse_move_pixels = defaults.mouse_move_pixels;
    if (settings.mouse_interval_seconds < kMinIntervalSeconds || settings.mouse_interval_seconds > kMaxIntervalSeconds)
        settings.mouse_interval_seconds = defaults.mouse_interval_seconds;
    if (!find_key(settings.keystroke_key)) settings.keystroke_key = defaults.keystroke_key;
    if (!find_language(settings.language)) settings.language = defaults.language;
    if (!find_theme(settings.theme)) settings.theme = defaults.theme;
    return settings;
}

std::string to_json(const Settings& settings) {
    std::string out = "{";
    for (const Field& field : kFields) {
        out += &field == kFields ? "\n  \"" : ",\n  \"";
        out += field.name;
        out += "\": ";
        std::visit(Writer{settings, out}, field.member);
    }
    return out + "\n}";
}

void apply_setup(std::string_view json, Settings& settings) {
    const auto members = json::parse_object(without_bom(json));
    if (!members) return;
    for (const auto& [key, value] : *members) {
        if (key == "language") {
            if (auto code = value.as_string(); code && find_language(*code)) settings.language = *std::move(code);
        } else if (key == "update_check") {
            assign(settings.update_check, value.as_bool());
        }
    }
}

}  // namespace oa
