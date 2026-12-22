// Loads and saves the settings without losing a file it could not read.
#pragma once
#include "core/config.hpp"
#include "core/result.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace oa {

// Interface to the settings file.
class SettingsStorage {
public:
    virtual ~SettingsStorage() = default;

    // Empty if there is no file.
    virtual std::expected<std::optional<std::string>, ErrorCode> read() = 0;
    // Leaves either the old text or the new one, never a part.
    virtual Result write(std::string_view text) = 0;
    // Keeps the current file under another name.
    virtual Result keep_copy() = 0;
};

class SettingsStore {
public:
    explicit SettingsStore(SettingsStorage& storage) : storage_(storage) {}

    Settings load();
    // The first save after loading a damaged file keeps a copy of it (ADR 0012).
    Result save(const Settings& settings);
    // Saves the choices of the installer (ADR 0026). True if setup.json is not needed
    // any more; false if it is missing, or must wait for the next start.
    bool take_setup(SettingsStorage& setup);

private:
    SettingsStorage& storage_;
    bool damaged_ = false;
};

}  // namespace oa
