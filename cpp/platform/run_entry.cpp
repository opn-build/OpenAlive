#include "platform/run_entry.hpp"

#include "platform/config_file.hpp"

namespace oa {
namespace {

constexpr const wchar_t* kValue = L"OpenAlive";

Result result_of(LSTATUS status) {
    if (status == ERROR_SUCCESS) return {};
    return std::unexpected(static_cast<ErrorCode>(status));
}

}  // namespace

RunEntry::RunEntry(std::wstring key) : RunEntry(std::move(key), executable_path()) {}

RunEntry::RunEntry(std::wstring key, std::wstring program)
    : key_(std::move(key)), command_(L"\"" + std::move(program) + L"\"") {}

Result RunEntry::set(bool enabled) {
    HKEY opened = nullptr;
    if (const LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, key_.c_str(), 0, KEY_SET_VALUE, &opened)) return result_of(status);
    const std::unique_ptr<std::remove_pointer_t<HKEY>, Closer<RegCloseKey>> key(opened);
    if (enabled) {
        const DWORD size = static_cast<DWORD>((command_.size() + 1) * sizeof(wchar_t));
        return result_of(RegSetValueExW(key.get(), kValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(command_.c_str()), size));
    }
    const LSTATUS status = RegDeleteValueW(key.get(), kValue);
    return result_of(status == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : status);
}

Result RunEntry::update_path() {
    std::wstring current(command_.size() + 1, L'\0');
    DWORD size = static_cast<DWORD>(current.size() * sizeof(wchar_t));
    const LSTATUS status =
        RegGetValueW(HKEY_CURRENT_USER, key_.c_str(), kValue, RRF_RT_REG_SZ, nullptr, current.data(), &size);
    if (status == ERROR_FILE_NOT_FOUND) return {};
    // A longer value cannot be the same path.
    if (status != ERROR_SUCCESS && status != ERROR_MORE_DATA) return result_of(status);
    if (status == ERROR_SUCCESS && command_ == current.c_str()) return {};
    return set(true);
}

}  // namespace oa
