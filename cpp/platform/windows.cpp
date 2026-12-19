#include "platform/windows.hpp"

#include <system_error>

namespace oa {

HANDLE require(HANDLE handle) {
    if (!handle) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    return handle;
}

std::wstring to_wide(std::string_view utf8) {
    const int size = static_cast<int>(utf8.size());
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, wide.data(), static_cast<int>(wide.size()));
    return wide;
}

}  // namespace oa
