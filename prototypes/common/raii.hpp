#pragma once
#include <windows.h>

#include <memory>
#include <type_traits>

namespace oa {

template <auto Fn>
struct Closer {
    template <class T>
    void operator()(T* p) const noexcept { Fn(p); }
};

using Handle = std::unique_ptr<void, Closer<CloseHandle>>;
template <class H>
using Gdi = std::unique_ptr<std::remove_pointer_t<H>, Closer<DeleteObject>>;
using Icon = std::unique_ptr<std::remove_pointer_t<HICON>, Closer<DestroyIcon>>;
using Menu = std::unique_ptr<std::remove_pointer_t<HMENU>, Closer<DestroyMenu>>;
using MemoryDc = std::unique_ptr<std::remove_pointer_t<HDC>, Closer<DeleteDC>>;

}  // namespace oa
