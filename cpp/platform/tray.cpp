#include "platform/tray.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cmath>

namespace oa {
namespace {

constexpr UINT kIconId = 1;

Icon circle(Color color) {
    const int size = GetSystemMetrics(SM_CXSMICON);
    BITMAPINFO info{};
    info.bmiHeader = {.biSize = sizeof info.bmiHeader,
                      .biWidth = size,
                      .biHeight = -size,
                      .biPlanes = 1,
                      .biBitCount = 32,
                      .biCompression = BI_RGB};
    void* bits = nullptr;
    const GdiObject<HBITMAP> bitmap(CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
    const GdiObject<HBITMAP> mask(CreateBitmap(size, size, 1, 1, nullptr));
    if (!bitmap || !mask) return nullptr;

    const float center = static_cast<float>(size) / 2;
    const float radius = center * 28 / 32;  // the margin of v1.3.0
    auto* pixel = static_cast<std::uint32_t*>(bits);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float distance = std::hypot(static_cast<float>(x) + 0.5f - center, static_cast<float>(y) + 0.5f - center);
            const auto alpha = static_cast<std::uint32_t>(std::clamp(radius - distance + 0.5f, 0.0f, 1.0f) * 255);
            *pixel++ = alpha << 24 | static_cast<std::uint32_t>(color.r) << 16 | static_cast<std::uint32_t>(color.g) << 8 | color.b;
        }
    }
    ICONINFO icon{.fIcon = TRUE, .hbmMask = mask.get(), .hbmColor = bitmap.get()};
    return Icon(CreateIconIndirect(&icon));
}

std::size_t icon_index(Status status) {
    switch (status) {
        case Status::active:
            return 0;
        case Status::lunch:
        case Status::outside_hours:
            return 1;
        case Status::manual_off:
            break;
    }
    return 2;
}

}  // namespace

Tray::Tray(HWND window, UINT message)
    : window_(window),
      message_(message),
      icons_{circle(view_of(Status::active).color), circle(view_of(Status::lunch).color),
             circle(view_of(Status::manual_off).color)} {
    add();
}

Tray::~Tray() {
    if (present_) send(NIM_DELETE, 0);
}

bool Tray::send(DWORD action, UINT flags, const wchar_t* hint) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof data;
    data.hWnd = window_;
    data.uID = kIconId;
    data.uFlags = flags;
    data.uCallbackMessage = message_;
    data.hIcon = icons_[icon_index(status_)].get();
    wcsncpy_s(data.szTip, to_wide(text(lang_, view_of(status_).tooltip)).c_str(), _TRUNCATE);
    data.uVersion = NOTIFYICON_VERSION;
    if (hint) {
        wcscpy_s(data.szInfoTitle, L"OpenAlive");
        wcsncpy_s(data.szInfo, hint, _TRUNCATE);
        data.dwInfoFlags = NIIF_INFO;
    }
    return Shell_NotifyIconW(action, &data);
}

void Tray::add() {
    constexpr UINT all = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    // It cannot be added if it is still there; then it is enough to refresh it.
    present_ = send(NIM_ADD, all) || send(NIM_MODIFY, all);
    if (present_) send(NIM_SETVERSION, 0);
}

void Tray::update(Lang lang, Status status) {
    if (lang == lang_ && status == status_) return;
    lang_ = lang;
    status_ = status;
    if (present_) send(NIM_MODIFY, NIF_ICON | NIF_TIP);
}

void Tray::show_hint() { send(NIM_MODIFY, NIF_INFO, to_wide(text(lang_, "tray.hint")).c_str()); }

TrayCommand Tray::handle(LPARAM event) {
    switch (LOWORD(event)) {
        case WM_LBUTTONDOWN:
        case NIN_KEYSELECT:  // Enter or the space bar (ADR 0015)
            return TrayCommand::show;
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            return show_menu();
    }
    return TrayCommand::none;
}

TrayCommand Tray::show_menu() {
    if (menu_open_) return TrayCommand::none;
    const Menu menu(CreatePopupMenu());
    const auto item = [&](TrayCommand command, StringKey key) {
        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(command), to_wide(text(lang_, key)).c_str());
    };
    item(TrayCommand::show, "tray.show");
    item(TrayCommand::toggle, "tray.toggle");
    AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
    item(TrayCommand::exit, "tray.exit");

    POINT pointer{};
    GetCursorPos(&pointer);
    NOTIFYICONIDENTIFIER id{.cbSize = sizeof id, .hWnd = window_, .uID = kIconId, .guidItem = {}};
    RECT icon;
    const POINT at = menu_position(pointer, SUCCEEDED(Shell_NotifyIconGetRect(&id, &icon)) ? &icon : nullptr);

    menu_open_ = true;
    SetForegroundWindow(window_);  // otherwise a click outside does not close the menu
    const int command = TrackPopupMenu(menu.get(), TPM_RETURNCMD | TPM_NONOTIFY, at.x, at.y, 0, window_, nullptr);
    PostMessageW(window_, WM_NULL, 0, 0);
    menu_open_ = false;
    return static_cast<TrayCommand>(command);
}

POINT menu_position(POINT pointer, const RECT* icon) {
    if (!icon || PtInRect(icon, pointer)) return pointer;
    return {(icon->left + icon->right) / 2, icon->top};
}

}  // namespace oa
