// The settings of config.json. Reading and writing follow v1.3.0, so both builds
// can share the file: see docs/CONFIGURATION_SCHEMA.md.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa {

// Limits of the window.
inline constexpr std::int64_t kMinPixels = 1;
inline constexpr std::int64_t kMaxPixels = 500;
inline constexpr std::int64_t kMinIntervalSeconds = 5;
inline constexpr std::int64_t kMaxIntervalSeconds = 3600;

// In display order (ADR 0021).
enum class ThemeChoice : std::uint8_t { system, light, dark };
inline constexpr std::array<std::string_view, 3> kThemeNames{"system", "light", "dark"};
std::optional<ThemeChoice> find_theme(std::string_view name);

struct Settings {
    std::string work_start = "09:00";  // 08:00 in v1.3.0 (ADR 0028)
    std::string work_end = "18:00";
    std::string lunch_start = "13:00";
    std::string lunch_end = "14:00";
    bool lunch_enabled = true;
    std::int64_t mouse_move_pixels = 25;
    std::int64_t mouse_interval_seconds = 30;
    bool keystroke_enabled = false;
    std::string keystroke_key = "shift";
    bool minimize_on_close = true;
    bool start_active = false;
    bool start_with_windows = false;
    bool schedule_enabled = false;
    std::string language;
    bool tray_hint_shown = false;
    // Not in v1.3.0:
    std::string theme = "system";
    bool update_check = false;        // ADR 0025
    std::string update_notified;      // last version told about
    std::int64_t update_checked = 0;  // last answer, in seconds since 1970

    bool operator==(const Settings&) const = default;
};

// Never fails: a wrong type keeps the default of that setting, and text that is
// not a JSON object gives all the defaults.
Settings parse_settings(std::string_view json);

// What the app uses at startup: parse_settings(), with the default in place of every
// value that the window would not accept (ADR 0009).
Settings load_settings(std::string_view json);

// Some editors start the file with a byte order mark; load_settings() skips it.
std::string_view without_bom(std::string_view text);

std::string to_json(const Settings& settings);

// The choices made in the installer, from setup.json (ADR 0026): the language and the
// notice of new versions. Anything else is ignored.
void apply_setup(std::string_view json, Settings& settings);

}  // namespace oa
