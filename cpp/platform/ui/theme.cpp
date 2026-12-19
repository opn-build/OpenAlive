#include "platform/ui/theme.hpp"

#include <dwmapi.h>

namespace oa {
namespace {

bool apps_are_dark() {
    DWORD light = 1;
    DWORD size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}

bool high_contrast() {
    HIGHCONTRASTW info{.cbSize = sizeof info};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof info, &info, 0) && (info.dwFlags & HCF_HIGHCONTRASTON);
}

// Two undocumented functions of uxtheme, the only way to a dark popup menu. The
// first one had another signature before build 18362. Without them the menu is light.
void set_menu_theme(bool dark) {
    const auto address = [](HMODULE module, const char* name) {
        return module ? reinterpret_cast<void*>(GetProcAddress(module, name)) : nullptr;
    };
    OSVERSIONINFOW version{.dwOSVersionInfoSize = sizeof version};
    const auto get_version =
        reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(address(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    if (!get_version || get_version(&version) != 0 || version.dwBuildNumber < 18362) return;

    const HMODULE uxtheme = GetModuleHandleW(L"uxtheme.dll");
    const auto set_mode = reinterpret_cast<int(WINAPI*)(int)>(address(uxtheme, MAKEINTRESOURCEA(135)));
    const auto flush_menus = reinterpret_cast<void(WINAPI*)()>(address(uxtheme, MAKEINTRESOURCEA(136)));
    if (!set_mode || !flush_menus) return;
    constexpr int kForceDark = 2;
    constexpr int kForceLight = 3;
    set_mode(dark ? kForceDark : kForceLight);
    flush_menus();
}

ThemeKind theme_kind() {
    if (forced_theme) return *forced_theme;
    if (high_contrast()) return ThemeKind::high_contrast;
    return apps_are_dark() ? ThemeKind::dark : ThemeKind::light;
}

}  // namespace

Theme current_theme() {
    const ThemeKind kind = theme_kind();
    if (kind == ThemeKind::high_contrast) {
        const COLORREF window = GetSysColor(COLOR_WINDOW);
        const COLORREF text = GetSysColor(COLOR_WINDOWTEXT);
        return {.dark = false,
                .high_contrast = true,
                .background = window,
                .card = window,
                .field = window,
                .border = text,
                .highlight = window,
                .text = text,
                .text_dim = GetSysColor(COLOR_GRAYTEXT),
                .accent = GetSysColor(COLOR_HIGHLIGHT),
                .accent_text = GetSysColor(COLOR_HIGHLIGHTTEXT),
                .success = text,
                .error = text,
                .log_current = text};
    }
    if (kind == ThemeKind::dark) {
        return {.dark = true,
                .high_contrast = false,
                .background = RGB(32, 32, 32),
                .card = RGB(43, 43, 43),
                .field = RGB(55, 55, 55),
                .border = RGB(80, 80, 80),
                .highlight = RGB(38, 60, 47),
                .text = RGB(243, 243, 243),
                .text_dim = RGB(170, 170, 170),
                .accent = RGB(76, 201, 128),
                .accent_text = RGB(16, 40, 25),
                .success = RGB(108, 203, 130),
                .error = RGB(255, 153, 164),
                .log_current = RGB(126, 226, 168)};
    }
    return {.dark = false,
            .high_contrast = false,
            .background = RGB(243, 243, 243),
            .card = RGB(255, 255, 255),
            .field = RGB(255, 255, 255),
            .border = RGB(208, 208, 208),
            .highlight = RGB(230, 245, 236),
            .text = RGB(27, 27, 27),
            .text_dim = RGB(96, 96, 96),
            .accent = RGB(27, 132, 72),
            .accent_text = RGB(255, 255, 255),
            .success = RGB(30, 120, 30),  // both as in v1.3.0
            .error = RGB(160, 30, 30),
            .log_current = RGB(17, 94, 50)};
}

void apply_theme(HWND window, const Theme& theme) {
    const BOOL dark = theme.dark;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    set_menu_theme(theme.dark);
}

}  // namespace oa
