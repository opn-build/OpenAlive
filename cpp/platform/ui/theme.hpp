#pragma once
#include "platform/windows.hpp"

#include <optional>

namespace oa {

struct Theme {
    bool dark;
    bool high_contrast;
    COLORREF background, card, field, border, highlight;
    COLORREF text, text_dim, accent, accent_text, success, error, log_current;
};

enum class ThemeKind { light, dark, high_contrast };

// Only for the test programs: used instead of the Windows settings.
inline std::optional<ThemeKind> forced_theme;

// Follows the Windows settings.
Theme current_theme();

// The title bar, and the menu of the tray icon where Windows allows it (ADR 0007).
void apply_theme(HWND window, const Theme& theme);

}  // namespace oa
