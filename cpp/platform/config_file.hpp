#pragma once
#include "core/settings_store.hpp"

#include <string>

namespace oa {

// Full path of this program.
std::wstring executable_path();

class ConfigFile : public SettingsStorage {
public:
    // config.json next to the program.
    ConfigFile();
    explicit ConfigFile(std::wstring path) : path_(std::move(path)) {}

    std::expected<std::optional<std::string>, ErrorCode> read() override;
    // Writes config.json.tmp and then puts it in place of the old file.
    Result write(std::string_view text) override;
    // To config.json.damaged, which replaces an earlier one.
    Result keep_copy() override;

private:
    std::wstring path_;
};

}  // namespace oa
