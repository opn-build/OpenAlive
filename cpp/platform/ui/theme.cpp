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
    if (forced_high_contrast) return true;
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

}  // namespace

// The colors of the design (ADR 0022). Text on its background has a contrast of at
// least 4.5:1, white on the buttons too.
Theme current_theme(ThemeChoice choice) {
    if (high_contrast()) {
        const COLORREF window = GetSysColor(COLOR_WINDOW);
        const COLORREF text = GetSysColor(COLOR_WINDOWTEXT);
        const COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
        const COLORREF button = GetSysColor(COLOR_BTNFACE);
        const COLORREF button_text = GetSysColor(COLOR_BTNTEXT);
        const ToneColors tone{button, highlight, highlight, button_text, window, highlight, window, window, text, text,
                              button, highlight, highlight, highlight, text, text};
        return {.dark = false,
                .high_contrast = true,
                .background = window,
                .card = window,
                .field = window,
                .field_border = text,
                .border = text,
                .divider = text,
                .text = text,
                .text_dim = text,
                .link = GetSysColor(COLOR_HOTLIGHT),
                .focus = text,
                .soft = window,
                .soft_text = text,
                .primary = button,
                .primary_hover = highlight,
                .primary_pressed = highlight,
                .primary_text = button_text,
                .switch_off = window,
                .switch_off_knob = text,
                .success = text,
                .error = text,
                .track = window,
                .badge = window,
                .badge_text = text,
                .menu = GetSysColor(COLOR_MENU),
                .menu_hover = highlight,
                .menu_divider = text,
                .tones = {tone, tone, tone},
                .console = {window, text, text, text, text, text, text, window}};
    }
    constexpr COLORREF white = RGB(255, 255, 255);
    constexpr COLORREF green = RGB(0x1A, 0x7F, 0x45);
    constexpr COLORREF bar_on = RGB(0x1F, 0x9D, 0x55);
    constexpr COLORREF console_on = RGB(0x91, 0xCA, 0xA0);
    const bool dark = choice == ThemeChoice::dark || (choice == ThemeChoice::system && apps_are_dark());
    // Only the background of the bar, its stripes and the chips change with the theme.
    const COLORREF hatch_on = dark ? RGB(0x19, 0x42, 0x2A) : RGB(0xD2, 0xEB, 0xDD);
    const COLORREF chip_on = dark ? RGB(0x25, 0x3F, 0x2C) : RGB(0xE5, 0xF2, 0xE8);
    const COLORREF chip_on_text = dark ? RGB(0x91, 0xCA, 0xA0) : RGB(0x0B, 0x50, 0x28);
    // The same color at both ends, but for orange.
    const auto solid = [](COLORREF fill, COLORREF hover, COLORREF pressed, COLORREF text, COLORREF track, COLORREF bar,
                          COLORREF hatch, COLORREF chip, COLORREF chip_text, COLORREF accent) {
        return ToneColors{fill, hover, pressed, text, track, bar, hatch, chip, chip_text, accent, fill, hover, pressed, bar, fill, fill};
    };
    // Orange outside the work hours and at lunch (ADR 0023): a soft gradient, with dark
    // brown text, since white would have 2.8:1.
    const COLORREF orange_left = RGB(0xEC, 0x8B, 0x34);
    const COLORREF orange_right = RGB(0xE2, 0x74, 0x2A);
    const ToneColors orange{.fill = orange_left,
                            .hover = RGB(0xDE, 0x83, 0x31),
                            .pressed = RGB(0xD0, 0x7A, 0x2E),
                            .text = RGB(0x3D, 0x18, 0x03),
                            .track = RGB(0xC4, 0x6A, 0x1C),
                            .bar = orange_left,
                            .hatch = RGB(0xFC, 0xE6, 0xD5),
                            .chip = dark ? RGB(0x3A, 0x26, 0x19) : RGB(0xFC, 0xE6, 0xD5),
                            .chip_text = dark ? RGB(0xF5, 0xB9, 0x8E) : RGB(0x8A, 0x3A, 0x12),
                            .accent = RGB(0xF5, 0xB9, 0x8E),
                            .fill_end = orange_right,
                            .hover_end = RGB(0xD4, 0x6D, 0x27),
                            .pressed_end = RGB(0xC7, 0x66, 0x25),
                            .bar_end = orange_right,
                            .mark = RGB(0xE6, 0x7E, 0x22),
                            .menu_text = dark ? RGB(0xF5, 0xB9, 0x8E) : RGB(0x8A, 0x3A, 0x12)};
    std::array<ToneColors, 3> tones{{
        solid(green, RGB(0x17, 0x72, 0x3E), RGB(0x15, 0x66, 0x37), white, RGB(0x63, 0xA8, 0x81), bar_on, hatch_on, chip_on,
              chip_on_text, console_on),
        orange,
        solid(RGB(0xC2, 0x36, 0x2F), RGB(0xAF, 0x31, 0x2A), RGB(0x9B, 0x2B, 0x26), white, RGB(0xCF, 0x62, 0x5D),
              dark ? RGB(0x5E, 0x68, 0x63) : RGB(0x8C, 0x96, 0x90), dark ? RGB(0x2C, 0x32, 0x2E) : RGB(0xE8, 0xEA, 0xE9),
              dark ? RGB(0x2A, 0x32, 0x2D) : RGB(0xE6, 0xEA, 0xE8), dark ? RGB(0xC2, 0xCC, 0xC6) : RGB(0x3F, 0x4A, 0x44),
              RGB(0xE8, 0xA1, 0x9B)),
    }};
    tones[0].menu_text = dark ? RGB(0x91, 0xCA, 0xA0) : RGB(0x0B, 0x50, 0x28);
    tones[2].menu_text = dark ? RGB(0xE8, 0xA1, 0x9B) : RGB(0xA1, 0x2A, 0x24);
    const ConsoleColors console{.background = dark ? RGB(0x0B, 0x0F, 0x0D) : RGB(0x0F, 0x15, 0x12),
                                .border = dark ? RGB(0x26, 0x2F, 0x2A) : RGB(0x0F, 0x15, 0x12),
                                .rule = RGB(0x22, 0x2D, 0x27),
                                .label = RGB(0x8D, 0x9B, 0x93),
                                .time = RGB(0x7E, 0x8C, 0x84),
                                .text = RGB(0xD6, 0xE2, 0xDB),
                                .muted = RGB(0xA3, 0xB0, 0xA9),
                                .row = dark ? RGB(0x17, 0x1B, 0x19) : RGB(0x1B, 0x21, 0x1E)};
    if (dark) {
        return {.dark = true,
                .high_contrast = false,
                .background = RGB(0x16, 0x1B, 0x18),
                .card = RGB(0x1E, 0x24, 0x20),
                .field = RGB(0x16, 0x1B, 0x18),
                .field_border = RGB(0x3A, 0x44, 0x3E),
                .border = RGB(0x2A, 0x32, 0x2D),
                .divider = RGB(0x2A, 0x32, 0x2D),
                .text = RGB(0xE6, 0xEC, 0xE8),
                .text_dim = RGB(0x9D, 0xA9, 0xA2),
                .link = RGB(0x91, 0xCA, 0xA0),
                .focus = RGB(0x91, 0xCA, 0xA0),
                .soft = RGB(0x25, 0x3F, 0x2C),
                .soft_text = RGB(0x91, 0xCA, 0xA0),
                .primary = green,
                .primary_hover = RGB(0x17, 0x72, 0x3E),
                .primary_pressed = RGB(0x15, 0x66, 0x37),
                .primary_text = white,
                .switch_off = RGB(0x3A, 0x44, 0x3E),
                .switch_off_knob = RGB(0xC2, 0xCC, 0xC6),
                .success = RGB(108, 203, 130),
                .error = RGB(255, 153, 164),
                .track = RGB(0x2E, 0x37, 0x32),
                .badge = RGB(0x2A, 0x32, 0x2D),
                .badge_text = RGB(0xC2, 0xCC, 0xC6),
                .menu = RGB(0x1E, 0x24, 0x20),
                .menu_hover = RGB(0x2A, 0x32, 0x2D),
                .menu_divider = RGB(0x2A, 0x32, 0x2D),
                .tones = tones,
                .console = console};
    }
    return {.dark = false,
            .high_contrast = false,
            .background = RGB(0xF4, 0xF6, 0xF5),
            .card = white,
            .field = white,
            .field_border = RGB(0xC9, 0xD1, 0xCC),
            .border = RGB(0xE0, 0xE5, 0xE2),
            .divider = RGB(0xEC, 0xEF, 0xED),
            .text = RGB(0x18, 0x21, 0x1C),
            .text_dim = RGB(0x56, 0x61, 0x5B),
            .link = RGB(0x1F, 0x6E, 0x43),
            .focus = green,
            .soft = RGB(0xE5, 0xF2, 0xE8),
            .soft_text = green,
            .primary = green,
            .primary_hover = RGB(0x17, 0x72, 0x3E),
            .primary_pressed = RGB(0x15, 0x66, 0x37),
            .primary_text = white,
            .switch_off = RGB(0xB7, 0xC0, 0xBB),
            .switch_off_knob = white,
            .success = RGB(30, 120, 30),  // both as in v1.3.0
            .error = RGB(160, 30, 30),
            .track = RGB(0xE3, 0xE8, 0xE5),
            .badge = RGB(0xE2, 0xE7, 0xE4),
            .badge_text = RGB(0x3F, 0x4A, 0x44),
            .menu = RGB(0xF9, 0xFA, 0xF9),
            .menu_hover = RGB(0xEA, 0xEE, 0xEC),
            .menu_divider = RGB(0xE3, 0xE8, 0xE5),
            .tones = tones,
            .console = console};
}

void apply_theme(HWND window, const Theme& theme) {
    const BOOL dark = theme.dark;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    // Windows 11 only: the title bar takes the colors of the window, with round corners.
    // Windows 10 refuses these three.
    const COLORREF caption = theme.high_contrast ? DWMWA_COLOR_DEFAULT : theme.background;
    DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &caption, sizeof caption);
    const COLORREF title = theme.high_contrast ? DWMWA_COLOR_DEFAULT : theme.text;
    DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &title, sizeof title);
    const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
    DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof corners);
    set_menu_theme(theme.dark);
}

}  // namespace oa
