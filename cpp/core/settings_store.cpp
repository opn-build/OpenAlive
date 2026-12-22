#include "core/settings_store.hpp"

#include "core/json.hpp"

namespace oa {
namespace {

bool is_blank(std::string_view text) { return text.find_first_not_of(" \t\r\n") == std::string_view::npos; }

}  // namespace

Settings SettingsStore::load() {
    const auto file = storage_.read();
    if (!file) {
        damaged_ = true;  // it may have something that cannot be read now
        return {};
    }
    const std::string_view text = *file ? std::string_view{**file} : std::string_view{};
    damaged_ = !is_blank(text) && !json::parse_object(without_bom(text));
    return load_settings(text);
}

Result SettingsStore::save(const Settings& settings) {
    if (damaged_) {
        if (const Result copied = storage_.keep_copy(); !copied) return copied;
        damaged_ = false;
    }
    return storage_.write(to_json(settings));
}

bool SettingsStore::take_setup(SettingsStorage& setup) {
    const auto file = setup.read();
    if (!file || !*file) return false;
    Settings settings = load();
    const Settings before = settings;
    apply_setup(**file, settings);
    return settings == before || save(settings).has_value();
}

}  // namespace oa
