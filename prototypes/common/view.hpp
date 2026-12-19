// What each prototype implements. The rest of the program is shared.
#pragma once
#include "messages.hpp"
#include "options.hpp"
#include "theme.hpp"

#include <array>
#include <memory>
#include <string>

namespace oa {

struct ViewModel {
    Status status = Status::manual_off;
    std::wstring badge, next_event, schedule, log_previous, log_current, log_next;
};

inline constexpr std::array<const wchar_t*, 4> kTabs{L"Estado", L"Horarios", L"Configuración", L"☕"};
inline constexpr const wchar_t* kOtherTab = L"Esta pestaña no es parte del prototipo.";

inline COLORREF badge_color(const Theme& t, Status s) {
    return s == Status::active ? t.badge_active : s == Status::outside_hours ? t.badge_paused : t.badge_off;
}

// Same geometry in both prototypes, in pixels.
struct Layout {
    RECT tabs, badge, next_event, schedule, log;
    int line;
};

inline Layout layout(int width, int height, int dpi) {
    const auto px = [dpi](int v) { return MulDiv(v, dpi, 96); };
    const int margin = px(14), right = width - margin;
    Layout l{};
    l.tabs = {px(8), 0, width - px(8), px(36)};
    l.badge = {margin, px(46), right, px(112)};
    l.next_event = {margin, px(119), right, px(139)};
    l.schedule = {margin, px(139), right, px(157)};
    l.log = {margin, height - margin - px(96), right, height - margin};
    l.line = px(22);
    return l;
}

class View {
public:
    virtual ~View() = default;
    virtual void resize(int width, int height) = 0;
    virtual void update(const ViewModel& model) = 0;
    virtual void set_theme(const Theme& theme) = 0;
    virtual void shown(bool visible) = 0;
    virtual void focus() = 0;
    // Messages the main window hands over. True if handled.
    virtual bool message(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) = 0;
};

std::unique_ptr<View> make_view(HWND parent, const Theme& theme, const Options& options, int dpi);
extern const wchar_t* const kVariantName;

}  // namespace oa
