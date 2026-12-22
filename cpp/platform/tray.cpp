#include "platform/tray.hpp"

#include "core/version.h"
#include "platform/ui/canvas.hpp"
#include "platform/ui/dpi.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace oa {
namespace {

constexpr UINT kIconId = 1;

// A dark square, rounded 4.5 in 18, with a thin light border and the glyph of the
// status (ADR 0023). Drawn at the size Windows asks for.
enum class TrayGlyph { pulse, sun, line };

Icon tray_icon(TrayGlyph glyph) {
    const int size = GetSystemMetrics(SM_CXSMICON);
    BITMAPINFO info{};
    info.bmiHeader = {.biSize = sizeof info.bmiHeader,
                      .biWidth = size,
                      .biHeight = -size,
                      .biPlanes = 1,
                      .biBitCount = 32,
                      .biCompression = BI_RGB};
    void* bits = nullptr;
    const HDC screen = GetDC(nullptr);
    const GdiObject<HBITMAP> bitmap(CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
    const std::unique_ptr<std::remove_pointer_t<HDC>, Closer<DeleteDC>> dc(CreateCompatibleDC(screen));
    ReleaseDC(nullptr, screen);
    const GdiObject<HBITMAP> mask(CreateBitmap(size, size, 1, 1, nullptr));
    if (!bitmap || !mask || !dc) return nullptr;
    const HGDIOBJ old = SelectObject(dc.get(), bitmap.get());

    const float u = static_cast<float>(size) / 18;
    const auto scaled = [&](std::initializer_list<float> points) {
        std::vector<float> out(points);
        for (float& v : out) v *= u;
        return out;
    };
    const COLORREF square = RGB(0x0F, 0x15, 0x12);
    const float radius = 4.5f * u;
    {
        const RECT all{0, 0, size, size};
        Canvas canvas(dc.get(), all);
        canvas.fill(all, square);
        canvas.frame(all, static_cast<int>(std::lround(radius)), RGB(0x2F, 0x34, 0x31), 1);  // white at 12%
        switch (glyph) {
            case TrayGlyph::pulse:
                canvas.line(scaled({3, 9, 6, 9, 7.5f, 5.5f, 9.5f, 12.5f, 11, 7.5f, 12, 9, 15, 9}), 1.6f * u, RGB(0x3B, 0xD1, 0x6F));
                break;
            case TrayGlyph::line:
                canvas.line(scaled({4.5f, 9, 13.5f, 9}), 2 * u, RGB(0xF0, 0x70, 0x6A));
                break;
            case TrayGlyph::sun: {
                std::vector<float> sun;
                for (int i = 0; i <= 12; ++i) {
                    const double angle = std::numbers::pi * (1 + i / 12.0);
                    sun.push_back((9 + 4 * static_cast<float>(std::cos(angle))) * u);
                    sun.push_back((11.5f + 4 * static_cast<float>(std::sin(angle))) * u);
                }
                canvas.shape(sun, RGB(0xE6, 0x7E, 0x22));
                canvas.line(scaled({3.5f, 12, 14.5f, 12}), 1.6f * u, RGB(0xE6, 0x7E, 0x22));
                break;
            }
        }
    }
    SelectObject(dc.get(), old);
    GdiFlush();
    // The corners are transparent, smoothly.
    auto* pixel = static_cast<std::uint32_t*>(bits);
    const float half = static_cast<float>(size) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float dx = std::max(std::abs(static_cast<float>(x) + 0.5f - half) - (half - radius), 0.0f);
            const float dy = std::max(std::abs(static_cast<float>(y) + 0.5f - half) - (half - radius), 0.0f);
            const auto alpha = static_cast<std::uint32_t>(std::clamp(radius - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f) * 255);
            *pixel = (*pixel & 0x00FFFFFFu) | alpha << 24;
            ++pixel;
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
      icons_{tray_icon(TrayGlyph::pulse), tray_icon(TrayGlyph::sun), tray_icon(TrayGlyph::line)} {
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
    wcsncpy_s(data.szTip, tooltip().c_str(), _TRUNCATE);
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

std::wstring Tray::tooltip() const {
    return L"OpenAlive " OA_VERSION_WSTR L" \u2014 " + to_wide(text(lang_, look_of(status_).title));
}

std::wstring Tray::header() const {
    return to_wide(text(lang_, "tray.status", {{"state", text(lang_, look_of(status_).title)}}));
}

// What the click will do: switched off, it switches on.
std::wstring Tray::toggle_label() const {
    return to_wide(status_ == Status::manual_off ? text(lang_, "tray.activate") : text(lang_, "tray.deactivate"));
}

HICON Tray::icon() const { return icons_[icon_index(status_)].get(); }

void Tray::update(Lang lang, Status status, const Theme& theme) {
    theme_ = theme;
    if (lang == lang_ && status == status_) return;
    lang_ = lang;
    status_ = status;
    if (present_) send(NIM_MODIFY, NIF_ICON | NIF_TIP);
}

void Tray::show_hint() {
    balloon_is_update_ = false;
    send(NIM_MODIFY, NIF_INFO, to_wide(text(lang_, "tray.hint")).c_str());
}

bool Tray::notify_update() {
    if (!present_ || version_.empty()) return false;
    balloon_is_update_ = send(NIM_MODIFY, NIF_INFO, to_wide(text(lang_, "tray.update_available", {{"version", version_}})).c_str());
    return balloon_is_update_;
}

std::wstring Tray::download_label() const {
    return version_.empty() ? std::wstring{} : to_wide(text(lang_, "tray.update_download", {{"version", version_}}));
}

TrayCommand Tray::handle(LPARAM event) {
    switch (LOWORD(event)) {
        case WM_LBUTTONDOWN:
        case NIN_KEYSELECT:  // Enter or the space bar (ADR 0015)
            return TrayCommand::show;
        case NIN_BALLOONUSERCLICK:
            return balloon_is_update_ ? TrayCommand::download : TrayCommand::none;
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            return show_menu();
    }
    return TrayCommand::none;
}

// The items that are not commands.
constexpr UINT kHeader = 10;
constexpr UINT kFirstSeparator = 11;
constexpr UINT kSecondSeparator = 12;

TrayCommand Tray::show_menu() {
    if (menu_open_) return TrayCommand::none;
    dpi_ = dpi_of(window_);
    const auto font = [&](int pixels, int weight) {
        return GdiObject<HFONT>(CreateFontW(-MulDiv(pixels, dpi_, 96), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"));
    };
    font_ = font(13, FW_NORMAL);
    font_strong_ = font(13, FW_SEMIBOLD);
    background_.reset(CreateSolidBrush(theme_.menu));

    // Drawn by the window, with their text for screen readers (ADR 0023).
    const Menu menu(CreatePopupMenu());
    const auto add = [&](UINT id, const std::wstring& label, UINT type, UINT state) {
        std::wstring copy = label;
        MENUITEMINFOW item{.cbSize = sizeof item,
                           .fMask = MIIM_FTYPE | MIIM_ID | MIIM_STATE | MIIM_STRING,
                           .fType = type | MFT_OWNERDRAW,
                           .fState = state,
                           .wID = id,
                           .dwTypeData = copy.data()};
        InsertMenuItemW(menu.get(), GetMenuItemCount(menu.get()), TRUE, &item);
    };
    add(kHeader, header(), MFT_STRING, MFS_DISABLED);
    add(kFirstSeparator, L"", MFT_SEPARATOR, 0);
    add(static_cast<UINT>(TrayCommand::show), to_wide(text(lang_, "tray.show")), MFT_STRING, MFS_DEFAULT);
    add(static_cast<UINT>(TrayCommand::toggle), toggle_label(), MFT_STRING, 0);
    if (!version_.empty()) add(static_cast<UINT>(TrayCommand::download), download_label(), MFT_STRING, 0);
    add(kSecondSeparator, L"", MFT_SEPARATOR, 0);
    add(static_cast<UINT>(TrayCommand::exit), to_wide(text(lang_, "tray.exit")), MFT_STRING, 0);
    MENUINFO info{.cbSize = sizeof info, .fMask = MIM_BACKGROUND, .hbrBack = background_.get()};
    SetMenuInfo(menu.get(), &info);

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
    if (command == kHeader) return TrayCommand::none;
    return static_cast<TrayCommand>(command);
}

// Rows of 32 and separators of 9, at least 220 wide (ADR 0023).
bool Tray::measure(MEASUREITEMSTRUCT& item) const {
    if (item.CtlType != ODT_MENU) return false;
    const auto px = [&](int size) { return MulDiv(size, dpi_, 96); };
    if (item.itemID == kFirstSeparator || item.itemID == kSecondSeparator) {
        item.itemWidth = 0;
        item.itemHeight = static_cast<UINT>(px(9));
        return true;
    }
    int widest = 0;
    const HDC dc = GetDC(window_);
    for (const std::wstring& label : {header(), to_wide(text(lang_, "tray.show")), toggle_label(), download_label(), to_wide(text(lang_, "tray.exit"))}) {
        const HGDIOBJ old = SelectObject(dc, font_strong_.get());
        RECT r{};
        DrawTextW(dc, label.c_str(), -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);
        widest = std::max<int>(widest, r.right);
    }
    ReleaseDC(window_, dc);
    item.itemWidth = static_cast<UINT>(std::max(px(220), widest + px(52)));
    item.itemHeight = static_cast<UINT>(px(32));
    return true;
}

bool Tray::draw(const DRAWITEMSTRUCT& item) const {
    if (item.CtlType != ODT_MENU) return false;
    const auto px = [&](int size) { return MulDiv(size, dpi_, 96); };
    const float s = static_cast<float>(dpi_) / 96;
    Canvas canvas(item.hDC, item.rcItem);
    const RECT all = canvas.bounds();
    canvas.fill(all, theme_.menu);
    if (item.itemID == kFirstSeparator || item.itemID == kSecondSeparator) {
        const int y = all.bottom / 2;
        canvas.fill({px(8), y, all.right - px(8), y + std::max(1, px(1))}, theme_.menu_divider);
        return true;
    }
    const bool header_row = item.itemID == kHeader;
    if (!header_row && (item.itemState & ODS_SELECTED))
        canvas.round_rect({px(4), 0, all.right - px(4), all.bottom}, theme_.high_contrast ? 0 : px(4), theme_.menu_hover);

    // The icon in a square of 16 at x 12, in lines of about 1.5.
    const float x0 = 12 * s;
    const float y0 = static_cast<float>(all.bottom) / 2 - 8 * s;
    const auto at = [&](std::initializer_list<float> points) {
        std::vector<float> out;
        bool x = true;
        for (const float v : points) {
            out.push_back((x ? x0 : y0) + v * s);
            x = !x;
        }
        return out;
    };
    const COLORREF ink = theme_.text_dim;
    const ToneColors& tone = theme_.tones[static_cast<std::size_t>(look_of(status_).tone)];
    std::wstring label;
    HFONT font = font_.get();
    COLORREF color = theme_.text;
    switch (item.itemID) {
        case kHeader:
            canvas.disk(x0 + 8 * s, y0 + 8 * s, 4 * s, tone.mark);
            label = header();
            font = font_strong_.get();
            color = tone.menu_text;
            break;
        case static_cast<UINT>(TrayCommand::show):
            canvas.line(at({1.5f, 3, 14.5f, 3, 14.5f, 13, 1.5f, 13, 1.5f, 3}), 1.3f * s, ink);
            canvas.line(at({1.5f, 6.5f, 14.5f, 6.5f}), 1.3f * s, ink);
            label = to_wide(text(lang_, "tray.show"));
            font = font_strong_.get();  // what a double click does
            break;
        case static_cast<UINT>(TrayCommand::toggle):
            if (status_ == Status::manual_off) {
                canvas.line(at({1, 8, 4.5f, 8, 6, 5, 8, 11.5f, 9.5f, 6.5f, 10.5f, 8, 15, 8}), 1.4f * s, ink);
            } else {
                canvas.line(at({6, 4, 6, 12}), 1.6f * s, ink);
                canvas.line(at({10, 4, 10, 12}), 1.6f * s, ink);
            }
            label = toggle_label();
            break;
        case static_cast<UINT>(TrayCommand::download):  // an arrow over a line
            canvas.line(at({8, 2, 8, 10}), 1.4f * s, ink);
            canvas.line(at({4.5f, 6.8f, 8, 10.3f, 11.5f, 6.8f}), 1.4f * s, ink);
            canvas.line(at({2.5f, 13.5f, 13.5f, 13.5f}), 1.4f * s, ink);
            label = download_label();
            break;
        case static_cast<UINT>(TrayCommand::exit): {
            std::vector<float> arc;
            for (int i = 0; i <= 20; ++i) {
                const double angle = std::numbers::pi * (-1.0 / 3 + i * (5.0 / 3) / 20);  // from -60 to 240 degrees
                arc.push_back(x0 + (8 + 5.5f * static_cast<float>(std::cos(angle))) * s);
                arc.push_back(y0 + (9 + 5.5f * static_cast<float>(std::sin(angle))) * s);
            }
            canvas.line(arc, 1.4f * s, ink);
            canvas.line(at({8, 2.5f, 8, 8.5f}), 1.4f * s, ink);
            label = to_wide(text(lang_, "tray.exit"));
            break;
        }
        default:
            return false;
    }
    canvas.text(label, {px(40), 0, all.right - px(8), all.bottom}, font, color, DT_LEFT);
    return true;
}

POINT menu_position(POINT pointer, const RECT* icon) {
    if (!icon || PtInRect(icon, pointer)) return pointer;
    return {(icon->left + icon->right) / 2, icon->top};
}

}  // namespace oa
