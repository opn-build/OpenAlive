#pragma once
#include "platform/windows.hpp"

namespace oa {

struct Theme {
    bool dark;
    bool high_contrast;
    COLORREF background, card, field, border, highlight;
    COLORREF text, text_dim, accent, accent_text, success, error, log_current;
};

// Follows the Windows settings: light, dark or high contrast.
Theme current_theme();

// The title bar, and the menu of the tray icon where Windows allows it (ADR 0007).
void apply_theme(HWND window, const Theme& theme);

}  // namespace oa
