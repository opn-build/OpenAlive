#include "core/presentation.hpp"

#include <algorithm>
#include <utility>

namespace oa {
namespace {

Message success(std::string_view text) { return {"\u2713 " + std::string(text), true}; }
Message error(std::string_view text) { return {"\u2715 " + std::string(text), false}; }

Message failure(Lang lang, StringKey key, ErrorCode code) {
    return error(text(lang, key, {{"code", std::to_string(code)}}));
}

std::string two_digits(int number) {
    return {static_cast<char>('0' + number / 10), static_cast<char>('0' + number % 10)};
}

// Leaves out the hours when there are none.
std::string time_left(Lang lang, StringKey with_hours, StringKey only_minutes, int minutes) {
    const std::string m = std::to_string(minutes % 60);
    if (minutes < 60) return text(lang, only_minutes, {{"m", m}});
    return text(lang, with_hours, {{"h", std::to_string(minutes / 60)}, {"m", m}});
}

}  // namespace

StatusView view_of(Status status) {
    constexpr Color green{39, 174, 96};
    constexpr Color orange{230, 126, 34};
    constexpr Color red{192, 57, 43};
    switch (status) {
        case Status::active:
            return {green, "status.btn.active", "status.label.active", "tray.active"};
        case Status::outside_hours:
            return {orange, "status.btn.outside_hours", "status.label.outside_hours", "tray.outside_hours"};
        case Status::lunch:
            return {orange, "status.btn.lunch", "status.label.lunch", "tray.lunch"};
        case Status::manual_off:
            break;
    }
    return {red, "status.btn.manual_off", "status.label.manual_off", "tray.manual_off"};
}

std::string next_event_text(Lang lang, const NextEvent& event) {
    using Kind = NextEvent::Kind;
    switch (event.kind) {
        case Kind::switched_off:
            return std::string(text(lang, "sched.no_event"));
        case Kind::no_schedule:
            return std::string(text(lang, "sched.no_schedule"));
        case Kind::work_starts:
            return time_left(lang, "sched.work_starts", "sched.work_starts_m", event.minutes);
        case Kind::work_ends:
            return time_left(lang, "sched.work_ends", "sched.work_ends_m", event.minutes);
        case Kind::lunch_starts:
            return time_left(lang, "sched.lunch_in", "sched.lunch_in_m", event.minutes);
        case Kind::lunch_ends:
            return time_left(lang, "sched.lunch_ends", "sched.lunch_ends_m", event.minutes);
        case Kind::unknown:
            break;
    }
    return "\u2014";
}

std::string legend(Lang lang, StringKey label, const std::string& start, const std::string& end) {
    return std::string(text(lang, label)) + " " + start + "\u2013" + end;
}

std::string schedule_summary(Lang lang, const Settings& settings) {
    if (!settings.schedule_enabled) return {};
    std::string summary = legend(lang, "sched.label_work", settings.work_start, settings.work_end);
    if (settings.lunch_enabled)
        summary += " \u00b7 " + legend(lang, "sched.label_lunch", settings.lunch_start, settings.lunch_end);
    return summary;
}

StatusLook look_of(Status status) {
    switch (status) {
        case Status::active:
            return {Tone::green, "status.title.active"};
        case Status::outside_hours:
            return {Tone::orange, "status.title.outside_hours"};
        case Status::lunch:
            return {Tone::orange, "status.title.lunch"};
        case Status::manual_off:
            break;
    }
    return {Tone::red, "status.title.manual_off"};
}

Glyph glyph_of(Status status, const Settings& settings, int minute_of_day) {
    if (status == Status::active) return Glyph::pulse;
    if (status != Status::outside_hours) return Glyph::flat;
    const auto start = parse_time(settings.work_start);
    const auto end = parse_time(settings.work_end);
    if (!start || !end) return Glyph::sunset;
    // The day splits at midnight; a night shift, at the middle of the time off.
    if (*start < *end) return minute_of_day < *start ? Glyph::sunrise : Glyph::sunset;
    constexpr int day = 24 * 60;
    const int since_end = ((minute_of_day - *end) % day + day) % day;
    const int until_start = ((*start - minute_of_day) % day + day) % day;
    return since_end < until_start ? Glyph::sunset : Glyph::sunrise;
}

EventView event_view(Lang lang, const NextEvent& event) {
    using Kind = NextEvent::Kind;
    StringKey title = "event.work_starts";
    switch (event.kind) {
        case Kind::work_starts:
            break;
        case Kind::work_ends:
            title = "event.work_ends";
            break;
        case Kind::lunch_starts:
            title = "event.lunch_starts";
            break;
        case Kind::lunch_ends:
            title = "event.lunch_ends";
            break;
        case Kind::switched_off:
            return {std::string(text(lang, "event.none")), std::string(text(lang, "status.chip_manual_off"))};
        case Kind::no_schedule:
        case Kind::unknown:
            return {next_event_text(lang, event), ""};
    }
    return {std::string(text(lang, title)), time_left(lang, "status.chip", "status.chip_m", event.minutes)};
}

std::optional<DayBar> day_bar(const Settings& settings, int minute_of_day) {
    if (!settings.schedule_enabled) return std::nullopt;
    const auto start = parse_time(settings.work_start);
    const auto end = parse_time(settings.work_end);
    if (!start || !end || *end <= *start) return std::nullopt;  // an end before the start is overnight
    const double length = *end - *start;
    const auto fraction = [&](int minute) { return std::clamp((minute - *start) / length, 0.0, 1.0); };

    DayBar bar{fraction(minute_of_day), std::nullopt, std::nullopt};
    if (minute_of_day >= *start && minute_of_day <= *end) bar.now = bar.progress;
    if (settings.lunch_enabled) {
        const auto lunch_start = parse_time(settings.lunch_start);
        const auto lunch_end = parse_time(settings.lunch_end);
        if (lunch_start && lunch_end && *lunch_start < *lunch_end) {
            const double from = fraction(*lunch_start);
            const double to = fraction(*lunch_end);
            if (from < to) bar.lunch = {from, to};
        }
    }
    return bar;
}

LogLine split_log(std::string_view line) {
    const auto close = line.find("] ");
    if (!line.starts_with('[') || close == std::string_view::npos) return {"", std::string(line)};
    return {std::string(line.substr(0, close + 1)), std::string(line.substr(close + 2))};
}

LinkedText split_link(std::string_view html) {
    // A break after Chinese or Japanese joins the lines, which have no spaces; any other
    // becomes one. Korean has spaces.
    std::string flat;
    char32_t last = 0;
    for (std::size_t i = 0; i < html.size(); ++i) {
        const auto byte = static_cast<unsigned char>(html[i]);
        if (byte == '\n') {
            const bool joined = (last >= 0x3000 && last <= 0x9FFF) || (last >= 0xFF00 && last <= 0xFFEF);
            if (!joined) flat += ' ';
            continue;
        }
        flat += html[i];
        if (byte < 0x80)
            last = byte;
        else if (byte >= 0xE0 && byte < 0xF0 && i + 2 < html.size())  // three bytes, as all of these
            last = (byte & 0x0Fu) << 12 | (static_cast<unsigned char>(html[i + 1]) & 0x3Fu) << 6 |
                   (static_cast<unsigned char>(html[i + 2]) & 0x3Fu);
        else if (byte >= 0xC0)
            last = 0x80;  // another letter, whose value does not matter here
    }
    const std::string_view all = flat;
    constexpr std::string_view open = "<a href=\"";
    const auto start = all.find(open);
    const auto url_end = start == all.npos ? all.npos : all.find("\">", start + open.size());
    const auto close = url_end == all.npos ? all.npos : all.find("</a>", url_end);
    if (close == all.npos) return {flat, "", "", ""};
    return {std::string(all.substr(0, start)), std::string(all.substr(url_end + 2, close - url_end - 2)),
            std::string(all.substr(start + open.size(), url_end - start - open.size())), std::string(all.substr(close + 4))};
}

bool should_show_tray_hint(const Settings& settings, Status status) {
    return !settings.tray_hint_shown && status == Status::active;
}

std::string_view key_label(Lang lang, Key key) {
    switch (key) {
        case Key::shift:
            return text(lang, "key.shift");
        case Key::scroll_lock:
            return text(lang, "key.scroll_lock");
        case Key::num_lock:
            return text(lang, "key.num_lock");
        case Key::caps_lock:
            return text(lang, "key.caps_lock");
        case Key::ctrl:
            return "Ctrl";
        case Key::alt:
            return "Alt";
        case Key::f13:
            return "F13";
        case Key::f14:
            return "F14";
        case Key::f15:
            return "F15";
        case Key::f16:
            return "F16";
    }
    return {};
}

std::string toggle_text(Lang lang, Status status) {
    return text(lang, "status.toggle_log", {{"label", text(lang, view_of(status).label)}});
}

std::string action_text(Lang lang, const ActionDone& action) {
    std::string key;
    if (action.key)
        key = " " + text(lang, "engine.key_action", {{"key", key_label(lang, *action.key)}});
    return text(lang, "engine.mouse_action", {{"px", std::to_string(action.pixels)}, {"extra", key}});
}

std::string failure_text(Lang lang, const ActionFailed& failure) {
    return text(lang, "engine.input_failed", {{"code", std::to_string(failure.code)}});
}

void ActivityLog::add(int time_of_day, std::string_view message) {
    previous_ = std::move(current_);
    current_ = "[" + two_digits(time_of_day / 3600) + ":" + two_digits(time_of_day / 60 % 60) + ":" +
               two_digits(time_of_day % 60) + "] " + std::string(message);
}

ScheduleForm ScheduleForm::from(const Settings& s) {
    return {s.schedule_enabled, s.work_start, s.work_end, s.lunch_enabled, s.lunch_start, s.lunch_end};
}

bool ScheduleForm::differs_from(const Settings& settings) const { return *this != from(settings); }

Message ScheduleForm::apply(Lang lang, Settings& settings) const {
    const auto invalid = [&](StringKey part) {
        return error(text(lang, "schedule.invalid_time", {{"key", text(lang, part)}}));
    };
    const auto work_from = parse_time(work_start);
    const auto work_to = parse_time(work_end);
    if (!work_from || !work_to) return invalid("sched.label_work");
    if (*work_to == *work_from) return error(text(lang, "schedule.err_order_work"));
    if (lunch_enabled) {
        const auto lunch_from = parse_time(lunch_start);
        const auto lunch_to = parse_time(lunch_end);
        if (!lunch_from || !lunch_to) return invalid("sched.label_lunch");
        const Shift shift{*work_from, *work_to};
        const bool inside = shift.contains(*lunch_from) && shift.contains(*lunch_to);
        const bool ordered = shift.order(*lunch_from) < shift.order(*lunch_to);
        // Outside an overnight shift the order means nothing.
        if (!ordered && (inside || !shift.overnight())) return error(text(lang, "schedule.err_order_lunch"));
        if (!inside) return error(text(lang, "schedule.err_lunch_in_work"));
    }

    settings.schedule_enabled = enabled;
    settings.work_start = work_start;
    settings.work_end = work_end;
    settings.lunch_enabled = lunch_enabled;
    settings.lunch_start = lunch_start;
    settings.lunch_end = lunch_end;
    return success(text(lang, "schedule.saved"));
}

Message ScheduleForm::save(Lang lang, Settings& settings, SettingsStore& store) const {
    const Message message = apply(lang, settings);
    if (!message.ok) return message;
    const Result stored = store.save(settings);
    return stored ? message : failure(lang, "settings.err_save", stored.error());
}

SettingsForm SettingsForm::from(const Settings& s, Lang current) {
    // A value that is not in its list shows the first entry.
    const Key key = find_key(s.keystroke_key).value_or(Key{});
    const Lang language = s.language.empty() ? current : find_language(s.language).value_or(Lang{});
    return {s.mouse_move_pixels,
            s.mouse_interval_seconds,
            s.keystroke_enabled,
            static_cast<std::size_t>(key),
            static_cast<std::size_t>(language),
            s.minimize_on_close,
            s.start_with_windows,
            s.start_active,
            static_cast<std::size_t>(find_theme(s.theme).value_or(ThemeChoice::system))};
}

bool SettingsForm::differs_from(const Settings& s, Lang current) const {
    if (pixels != s.mouse_move_pixels || interval != s.mouse_interval_seconds ||
        key_enabled != s.keystroke_enabled || minimize_on_close != s.minimize_on_close ||
        start_with_windows != s.start_with_windows || start_active != s.start_active ||
        kThemeNames[theme] != s.theme)
        return true;
    if (key && kKeyNames[*key] != s.keystroke_key) return true;
    const std::string_view saved =
        s.language.empty() ? kLanguages[static_cast<std::size_t>(current)].code : s.language;
    return language && kLanguages[*language].code != saved;
}

Message SettingsForm::apply(Lang& lang, Settings& settings) const {
    if (pixels < kMinPixels) return error(text(lang, "settings.err_pixels"));
    if (pixels > kMaxPixels) return error(text(lang, "settings.err_pixels_max"));
    if (interval < kMinIntervalSeconds) return error(text(lang, "settings.err_interval"));
    if (interval > kMaxIntervalSeconds) return error(text(lang, "settings.err_interval_max"));
    if (!key) return error(text(lang, "settings.err_invalid_key"));

    const std::string_view code = language ? kLanguages[*language].code : std::string_view{};
    const bool language_changed = language && static_cast<Lang>(*language) != lang;

    settings.mouse_move_pixels = pixels;
    settings.mouse_interval_seconds = interval;
    settings.keystroke_enabled = key_enabled;
    settings.keystroke_key = kKeyNames[*key];
    settings.minimize_on_close = minimize_on_close;
    settings.start_with_windows = start_with_windows;
    settings.start_active = start_active;
    settings.theme = kThemeNames[theme];
    settings.language = code;

    if (!language_changed) return success(text(lang, "settings.saved"));
    lang = static_cast<Lang>(*language);
    return success(text(lang, "settings.lang_applied"));
}

Message SettingsForm::save(Lang& lang, Settings& settings, SettingsStore& store, Autostart& autostart) const {
    const bool started_with_windows = settings.start_with_windows;
    const Message message = apply(lang, settings);
    if (!message.ok) return message;
    // The user may have changed it in the settings of Windows, and only a change of the
    // box says otherwise (ADR 0029).
    const std::optional<bool> on = start_with_windows == started_with_windows ? autostart.is_on() : std::nullopt;
    if (on) settings.start_with_windows = *on;
    const Result changed = on ? Result{} : autostart.set(start_with_windows);
    if (!changed) settings.start_with_windows = started_with_windows;
    if (const Result stored = store.save(settings); !stored)
        return failure(lang, "settings.err_save", stored.error());
    return changed ? message : failure(lang, "settings.err_autostart", changed.error());
}

}  // namespace oa
