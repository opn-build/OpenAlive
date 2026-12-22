#pragma once
#include "core/config.hpp"
#include "platform/windows.hpp"

#include <array>

namespace oa {

// The colors that follow the status (ADR 0022), in the order of Tone.
struct ToneColors {
    COLORREF fill, hover, pressed;  // the status button
    COLORREF text;                  // on the button
    COLORREF track;                 // of the switch on the button
    COLORREF bar, hatch;            // the work hours gone, and the lunch over them
    COLORREF chip, chip_text;       // the time left to the next event
    COLORREF accent;                // in the console
    // The right end of the button and of the bar, the same color but for orange
    // (ADR 0023), and the mark under the tab.
    COLORREF fill_end, hover_end, pressed_end, bar_end, mark;
    COLORREF menu_text;  // the header of the tray menu
};

// The activity console, dark in every theme but high contrast.
struct ConsoleColors {
    COLORREF background, border, rule, label, time, text, muted, row;
};

struct Theme {
    bool dark;
    bool high_contrast;
    COLORREF background, card, field, field_border, border, divider;
    COLORREF text, text_dim, link, focus, soft, soft_text;
    COLORREF primary, primary_hover, primary_pressed, primary_text;  // buttons and check boxes
    COLORREF switch_off, switch_off_knob;                            // the notice of new versions (ADR 0027)
    COLORREF success, error;                                         // the messages of the forms
    COLORREF track;                                                  // the work hours to come
    COLORREF badge, badge_text;                                      // the version in the title bar
    COLORREF menu, menu_hover, menu_divider;                         // the tray menu (ADR 0023)
    std::array<ToneColors, 3> tones;
    ConsoleColors console;
};

// Only for the test programs: as if Windows used high contrast.
inline bool forced_high_contrast = false;

// High contrast in Windows goes before the choice of the user (ADR 0021).
Theme current_theme(ThemeChoice choice);

// The title bar, and the menu of the tray icon where Windows allows it (ADR 0007).
void apply_theme(HWND window, const Theme& theme);

}  // namespace oa
