#pragma once
#include "core/config.hpp"
#include "platform/windows.hpp"

namespace oa {

struct Theme {
    bool dark;
    bool high_contrast;
    COLORREF background, card, field, border, highlight;
    COLORREF text, text_dim, accent, accent_text, success, error, log_current;
};

// Only for the test programs: as if Windows used high contrast.
inline bool forced_high_contrast = false;

// High contrast in Windows goes before the choice of the user (ADR 0021).
Theme current_theme(ThemeChoice choice);

// The title bar, and the menu of the tray icon where Windows allows it (ADR 0007).
void apply_theme(HWND window, const Theme& theme);

}  // namespace oa
