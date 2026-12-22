#include "platform/ui/dpi.hpp"

namespace oa {
namespace {

template <class Function>
Function user32(const char* name) {
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), name)));
}

}  // namespace

int dpi_of(HWND window) {
    static const auto get_dpi = user32<UINT(WINAPI*)(HWND)>("GetDpiForWindow");
    if (get_dpi) return static_cast<int>(get_dpi(window));
    const HDC screen = GetDC(nullptr);
    const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    return dpi;
}

RECT window_frame(HWND window, SIZE client, int dpi) {
    static const auto adjust = user32<BOOL(WINAPI*)(RECT*, DWORD, BOOL, DWORD, UINT)>("AdjustWindowRectExForDpi");
    const auto style = static_cast<DWORD>(GetWindowLongW(window, GWL_STYLE));
    const auto extended = static_cast<DWORD>(GetWindowLongW(window, GWL_EXSTYLE));
    RECT r{0, 0, client.cx, client.cy};
    if (adjust)
        adjust(&r, style, FALSE, extended, static_cast<UINT>(dpi));
    else
        AdjustWindowRectEx(&r, style, FALSE, extended);
    return r;
}

SIZE window_size(HWND window, SIZE client, int dpi) {
    const RECT r = window_frame(window, client, dpi);
    return {r.right - r.left, r.bottom - r.top};
}

}  // namespace oa
