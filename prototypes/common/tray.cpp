#include "tray.hpp"

#include "trace.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace oa {

static Icon circle(COLORREF color) {
    const int size = GetSystemMetrics(SM_CXSMICON);
    BITMAPINFO info{};
    info.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = size, .biHeight = -size,
                      .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB};
    void* bits = nullptr;
    const Gdi<HBITMAP> bitmap(CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
    const Gdi<HBITMAP> mask(CreateBitmap(size, size, 1, 1, nullptr));
    if (!bitmap || !mask) return nullptr;
    const float center = size / 2.0f, radius = center - 1.0f;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float d = std::hypot(x + 0.5f - center, y + 0.5f - center);
            const auto a = static_cast<std::uint32_t>(std::clamp(radius - d + 0.5f, 0.0f, 1.0f) * 255);
            static_cast<std::uint32_t*>(bits)[y * size + x] =
                a << 24 | static_cast<std::uint32_t>(GetRValue(color)) << 16 |
                static_cast<std::uint32_t>(GetGValue(color)) << 8 | GetBValue(color);
        }
    }
    ICONINFO icon{.fIcon = TRUE, .hbmMask = mask.get(), .hbmColor = bitmap.get()};
    return Icon(CreateIconIndirect(&icon));
}

static const wchar_t* tooltip(Status s) {
    switch (s) {
    case Status::active: return L"OpenAlive — Activo";
    case Status::outside_hours: return L"OpenAlive — Fuera de horario";
    default: return L"OpenAlive — Inactivo (manual)";
    }
}

Tray::Tray(HWND window)
    : window_(window),
      icons_{circle(RGB(39, 174, 96)), circle(RGB(230, 126, 34)), circle(RGB(192, 57, 43))} {
    add();
}

Tray::~Tray() {
    if (present_) send(NIM_DELETE);
}

void Tray::send(DWORD message) {
    NOTIFYICONDATAW data{.cbSize = sizeof data, .hWnd = window_, .uID = 1,
                         .uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP, .uCallbackMessage = kTrayEvent,
                         .hIcon = icons_[static_cast<std::size_t>(status_)].get()};
    wcscpy_s(data.szTip, tooltip(status_));
    bool ok = Shell_NotifyIconW(message, &data);
    if (!ok && message == NIM_ADD) ok = Shell_NotifyIconW(NIM_MODIFY, &data);  // already there
    if (message == NIM_ADD) present_ = ok;
    if (!ok) trace("tray message %lu failed", message);
}

void Tray::add() { send(NIM_ADD); }

void Tray::update(Status status) {
    status_ = status;
    if (present_) send(NIM_MODIFY);
}

int Tray::menu() {
    const Menu menu(CreatePopupMenu());
    AppendMenuW(menu.get(), MF_STRING, kShow, L"Mostrar");
    AppendMenuW(menu.get(), MF_STRING, kToggle, L"Activar / Desactivar");
    AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu.get(), MF_STRING, kExit, L"Salir");
    POINT at;
    GetCursorPos(&at);
    SetForegroundWindow(window_);  // otherwise the menu does not close on an outside click
    const int command = TrackPopupMenu(menu.get(), TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                       at.x, at.y, 0, window_, nullptr);
    PostMessageW(window_, WM_NULL, 0, 0);
    return command;
}

}  // namespace oa
