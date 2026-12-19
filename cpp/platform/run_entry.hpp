#pragma once
#include "core/autostart.hpp"
#include "platform/windows.hpp"

namespace oa {

inline constexpr const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

// The value that starts the app with Windows, for this user only.
class RunEntry : public Autostart {
public:
    // `key` is inside HKEY_CURRENT_USER. Tests use another one.
    explicit RunEntry(std::wstring key = kRunKey);
    RunEntry(std::wstring key, std::wstring program);

    Result set(bool enabled) override;

    // If the app starts with Windows from another path, changes it to this one
    // (ADR 0014). Never turns it on.
    Result update_path();

private:
    std::wstring key_;
    std::wstring command_;
};

}  // namespace oa
