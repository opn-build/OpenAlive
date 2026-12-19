#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "core/result.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

namespace oa {

inline std::unexpected<ErrorCode> last_error() { return std::unexpected<ErrorCode>(GetLastError()); }

// Throws std::system_error if the handle is null. For what the app cannot run without.
HANDLE require(HANDLE handle);

std::wstring to_wide(std::string_view utf8);
std::string to_utf8(std::wstring_view wide);

template <auto Function>
struct Closer {
    template <class T>
    void operator()(T* handle) const noexcept { Function(handle); }
};

// For handles whose invalid value is null.
using Handle = std::unique_ptr<void, Closer<CloseHandle>>;
template <class T>
using GdiObject = std::unique_ptr<std::remove_pointer_t<T>, Closer<DeleteObject>>;
using Icon = std::unique_ptr<std::remove_pointer_t<HICON>, Closer<DestroyIcon>>;
using Menu = std::unique_ptr<std::remove_pointer_t<HMENU>, Closer<DestroyMenu>>;

}  // namespace oa
