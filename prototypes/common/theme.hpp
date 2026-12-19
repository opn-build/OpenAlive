#pragma once
#include "options.hpp"

#include <windows.h>

namespace oa {

struct Theme {
    bool dark;
    bool high_contrast;
    COLORREF background, card, card_highlight, border;
    COLORREF text, text_dim, accent, log_current;
    COLORREF badge_active, badge_paused, badge_off, badge_text;
};

Theme load_theme(const Options& options);

// Title bar through the documented API; popup menus need undocumented calls,
// skipped with --no-undocumented or when Windows does not have them.
void apply_to_window(HWND window, const Theme& theme, const Options& options);

}  // namespace oa
