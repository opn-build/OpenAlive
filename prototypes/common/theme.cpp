#include "theme.hpp"

#include <dwmapi.h>

namespace oa {

static bool system_prefers_dark() {
    DWORD light = 1, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}

static bool system_high_contrast() {
    HIGHCONTRASTW hc{.cbSize = sizeof hc};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
}

Theme load_theme(const Options& options) {
    Theme t{};
    // Same status colors as v1.3.0 in both themes.
    t.badge_active = RGB(39, 174, 96);
    t.badge_paused = RGB(230, 126, 34);
    t.badge_off = RGB(192, 57, 43);
    t.badge_text = RGB(255, 255, 255);

    if (options.high_contrast || system_high_contrast()) {
        t.high_contrast = true;
        t.background = t.card = GetSysColor(COLOR_WINDOW);
        t.card_highlight = GetSysColor(COLOR_WINDOW);
        t.text = t.text_dim = t.border = t.log_current = GetSysColor(COLOR_WINDOWTEXT);
        t.accent = GetSysColor(COLOR_HIGHLIGHT);
        t.badge_active = t.badge_paused = t.badge_off = GetSysColor(COLOR_BTNFACE);
        t.badge_text = GetSysColor(COLOR_BTNTEXT);
        return t;
    }

    t.dark = options.theme == ThemeChoice::dark ||
             (options.theme == ThemeChoice::system && system_prefers_dark());
    if (t.dark) {
        t.background = RGB(32, 32, 32);
        t.card = RGB(43, 43, 43);
        t.card_highlight = RGB(38, 60, 47);
        t.border = RGB(62, 62, 62);
        t.text = RGB(243, 243, 243);
        t.text_dim = RGB(170, 170, 170);
        t.accent = RGB(76, 201, 128);
        t.log_current = RGB(126, 226, 168);
    } else {
        t.background = RGB(243, 243, 243);
        t.card = RGB(255, 255, 255);
        t.card_highlight = RGB(230, 245, 236);
        t.border = RGB(221, 221, 221);
        t.text = RGB(27, 27, 27);
        t.text_dim = RGB(96, 96, 96);
        t.accent = RGB(27, 132, 72);
        t.log_current = RGB(17, 94, 50);
    }
    return t;
}

static void set_menu_mode(bool dark) {
    // uxtheme ordinals 135 (SetPreferredAppMode) and 136 (FlushMenuThemes): not documented.
    // Ordinal 135 had another signature before Windows 10 1903, hence the build check.
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto get_version = reinterpret_cast<RtlGetVersionFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
    OSVERSIONINFOW version{.dwOSVersionInfoSize = sizeof version};
    if (!get_version || get_version(&version) != 0 || version.dwBuildNumber < 18362) return;

    const HMODULE uxtheme = GetModuleHandleW(L"uxtheme.dll");
    if (!uxtheme) return;
    const auto set_mode = reinterpret_cast<int(WINAPI*)(int)>(
        reinterpret_cast<void*>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(135))));
    const auto flush = reinterpret_cast<void(WINAPI*)()>(
        reinterpret_cast<void*>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(136))));
    if (!set_mode || !flush) return;
    constexpr int force_dark = 2, force_light = 3;
    set_mode(dark ? force_dark : force_light);
    flush();
}

void apply_to_window(HWND window, const Theme& theme, const Options& options) {
    const BOOL dark = theme.dark;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    if (!options.no_undocumented) set_menu_mode(theme.dark);
}

}  // namespace oa
