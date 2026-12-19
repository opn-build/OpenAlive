// Prototype A: native controls (tab, button, static) painted with GDI.
#include "raii.hpp"
#include "view.hpp"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace oa {

const wchar_t* const kVariantName = L"A (native + GDI)";

namespace {

constexpr int kTabsId = 101, kLogId = 102;

// Off-screen bitmap, copied to the screen when destroyed.
class Canvas {
public:
    Canvas(HDC target, const RECT& area)
        : target_(target), area_(area), width_(area.right - area.left), height_(area.bottom - area.top),
          dc_(CreateCompatibleDC(target)) {
        BITMAPINFO info{};
        info.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = width_, .biHeight = -height_,
                          .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB};
        void* bits = nullptr;
        bitmap_.reset(CreateDIBSection(target, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
        bits_ = static_cast<std::uint32_t*>(bits);
        if (bitmap_) old_ = SelectObject(dc_.get(), bitmap_.get());
        SetBkMode(dc_.get(), TRANSPARENT);
    }
    ~Canvas() {
        BitBlt(target_, area_.left, area_.top, width_, height_, dc_.get(), 0, 0, SRCCOPY);
        if (old_) SelectObject(dc_.get(), old_);
    }
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    HDC dc() const { return dc_.get(); }
    RECT bounds() const { return {0, 0, width_, height_}; }

    void fill(const RECT& r, COLORREF color) {
        SetDCBrushColor(dc_.get(), color);
        FillRect(dc_.get(), &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }

    // GDI draws jagged corners, so the coverage of each pixel is computed here.
    void round_rect(const RECT& r, float radius, COLORREF color) {
        if (!bits_) return;
        GdiFlush();
        const float cx = (r.left + r.right) / 2.0f, cy = (r.top + r.bottom) / 2.0f;
        const float hx = (r.right - r.left) / 2.0f - radius, hy = (r.bottom - r.top) / 2.0f - radius;
        for (int y = std::max(r.top, 0L); y < std::min<LONG>(r.bottom, height_); ++y) {
            for (int x = std::max(r.left, 0L); x < std::min<LONG>(r.right, width_); ++x) {
                const float dx = std::max(std::abs(x + 0.5f - cx) - hx, 0.0f);
                const float dy = std::max(std::abs(y + 0.5f - cy) - hy, 0.0f);
                const float cover = std::clamp(radius - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f);
                if (cover > 0) blend(bits_[y * width_ + x], color, cover);
            }
        }
    }

    void text(const std::wstring& s, RECT r, HFONT font, COLORREF color, UINT format) {
        const HGDIOBJ old = SelectObject(dc_.get(), font);
        SetTextColor(dc_.get(), color);
        DrawTextW(dc_.get(), s.c_str(), static_cast<int>(s.size()), &r,
                  format | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc_.get(), old);
    }

private:
    static void blend(std::uint32_t& pixel, COLORREF c, float a) {
        const auto mix = [a](std::uint32_t from, std::uint32_t to) {
            return static_cast<std::uint32_t>(from + (static_cast<float>(to) - from) * a + 0.5f);
        };
        pixel = mix(pixel >> 16 & 255, GetRValue(c)) << 16 | mix(pixel >> 8 & 255, GetGValue(c)) << 8 |
                mix(pixel & 255, GetBValue(c));
    }

    HDC target_;
    RECT area_;
    int width_, height_;
    MemoryDc dc_;
    Gdi<HBITMAP> bitmap_;
    std::uint32_t* bits_ = nullptr;
    HGDIOBJ old_ = nullptr;
};

class NativeView final : public View {
public:
    NativeView(HWND parent, const Theme& theme, int dpi) : parent_(parent), dpi_(dpi), theme_(theme) {
        const INITCOMMONCONTROLSEX init{sizeof init, ICC_TAB_CLASSES};
        InitCommonControlsEx(&init);
        font_ = font(10, FW_NORMAL, L"Segoe UI");
        font_small_ = font(9, FW_NORMAL, L"Segoe UI");
        font_badge_ = font(14, FW_SEMIBOLD, L"Segoe UI");
        font_log_ = font(10, FW_NORMAL, L"Consolas");
        background_.reset(CreateSolidBrush(theme.background));

        tabs_ = control(WC_TABCONTROLW, WS_TABSTOP, kTabsId, font_);
        TabCtrl_SetPadding(tabs_, px(14), px(6));
        for (int i = 0; i < static_cast<int>(kTabs.size()); ++i) {
            TCITEMW item{.mask = TCIF_TEXT, .pszText = const_cast<wchar_t*>(kTabs[i])};
            TabCtrl_InsertItem(tabs_, i, &item);
        }
        SetWindowSubclass(tabs_, tabs_proc, 0, reinterpret_cast<DWORD_PTR>(this));
        badge_ = control(WC_BUTTONW, WS_TABSTOP | BS_OWNERDRAW, kToggleCommand, font_badge_);
        next_event_ = control(WC_STATICW, SS_CENTER | SS_NOPREFIX | SS_CENTERIMAGE, 0, font_);
        schedule_ = control(WC_STATICW, SS_CENTER | SS_NOPREFIX | SS_CENTERIMAGE, 0, font_small_);
        log_ = control(WC_STATICW, SS_OWNERDRAW, kLogId, font_log_);
        other_ = control(WC_STATICW, SS_CENTER | SS_CENTERIMAGE, 0, font_);
        SetWindowTextW(other_, kOtherTab);
        show_page();
    }

    ~NativeView() override { RemoveWindowSubclass(tabs_, tabs_proc, 0); }

    void resize(int width, int height) override {
        const Layout l = layout(width, height, dpi_);
        place(tabs_, l.tabs);
        place(badge_, l.badge);
        place(next_event_, l.next_event);
        place(schedule_, l.schedule);
        place(log_, l.log);
        place(other_, {0, l.badge.top, width, l.log.bottom});
        line_ = l.line;
    }

    void update(const ViewModel& m) override {
        const bool repaint = m.status != model_.status;
        model_ = m;
        set_text(badge_, m.badge);
        set_text(next_event_, m.next_event);
        set_text(schedule_, m.schedule);
        // The text is also what a screen reader gets.
        set_text(log_, m.log_previous + L"\r\n" + m.log_current + L"\r\n" + m.log_next);
        if (repaint) InvalidateRect(badge_, nullptr, FALSE);
    }

    void set_theme(const Theme& theme) override {
        theme_ = theme;
        background_.reset(CreateSolidBrush(theme.background));
    }

    void shown(bool) override {}
    void focus() override { SetFocus(last_focus_ ? last_focus_ : badge_); }

    bool message(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) override {
        switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                const HWND f = GetFocus();
                if (f && IsChild(parent_, f)) last_focus_ = f;
            }
            return false;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            SetTextColor(reinterpret_cast<HDC>(wp),
                         reinterpret_cast<HWND>(lp) == schedule_ ? theme_.text_dim : theme_.text);
            SetBkColor(reinterpret_cast<HDC>(wp), theme_.background);
            result = reinterpret_cast<LRESULT>(background_.get());
            return true;
        case WM_DRAWITEM: {
            const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (item.hwndItem == badge_) draw_badge(item);
            if (item.hwndItem == log_) draw_log(item);
            result = TRUE;
            return true;
        }
        case WM_NOTIFY:
            if (reinterpret_cast<const NMHDR*>(lp)->code != static_cast<UINT>(TCN_SELCHANGE)) return false;
            show_page();
            return true;
        case WM_SETCURSOR:
            if (reinterpret_cast<HWND>(wp) != badge_) return false;
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            result = TRUE;
            return true;
        }
        return false;
    }

private:
    int px(int v) const { return MulDiv(v, dpi_, 96); }

    Gdi<HFONT> font(int points, int weight, const wchar_t* face) const {
        return Gdi<HFONT>(CreateFontW(-MulDiv(points, dpi_, 72), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                      CLEARTYPE_QUALITY, 0, face));
    }

    HWND control(const wchar_t* type, DWORD style, int id, const Gdi<HFONT>& font) const {
        const HWND h = CreateWindowExW(0, type, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent_,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                       GetModuleHandleW(nullptr), nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font.get()), FALSE);
        return h;
    }

    static void place(HWND h, const RECT& r) {
        SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(h, nullptr, FALSE);
    }

    static void set_text(HWND h, const std::wstring& text) {
        wchar_t old[512];
        if (GetWindowTextW(h, old, 512) == static_cast<int>(text.size()) && text == old) return;
        SetWindowTextW(h, text.c_str());
        InvalidateRect(h, nullptr, TRUE);
    }

    void show_page() {
        const bool status = TabCtrl_GetCurSel(tabs_) == 0;
        for (const HWND h : {badge_, next_event_, schedule_, log_}) ShowWindow(h, status ? SW_SHOW : SW_HIDE);
        ShowWindow(other_, status ? SW_HIDE : SW_SHOW);
    }

    void focus_frame(Canvas& c, RECT r, COLORREF color) const {
        const Gdi<HBRUSH> brush(CreateSolidBrush(color));
        for (int i = 0; i < px(2); ++i) {
            FrameRect(c.dc(), &r, brush.get());
            InflateRect(&r, -1, -1);
        }
    }

    void draw_badge(const DRAWITEMSTRUCT& item) {
        Canvas c(item.hDC, item.rcItem);
        const RECT all = c.bounds();
        c.fill(all, theme_.background);
        const float radius = static_cast<float>(px(8));
        if (theme_.high_contrast) {
            c.fill(all, theme_.badge_text);
            RECT inner = all;
            InflateRect(&inner, -1, -1);
            c.fill(inner, theme_.badge_active);
        } else {
            COLORREF color = badge_color(theme_, model_.status);
            if (item.itemState & ODS_SELECTED)
                color = RGB(GetRValue(color) * 85 / 100, GetGValue(color) * 85 / 100, GetBValue(color) * 85 / 100);
            c.round_rect(all, radius, color);
        }
        if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT)) {
            RECT f = all;
            InflateRect(&f, -px(5), -px(5));
            focus_frame(c, f, theme_.badge_text);
        }
        c.text(model_.badge, all, font_badge_.get(), theme_.badge_text, DT_CENTER);
    }

    void draw_log(const DRAWITEMSTRUCT& item) {
        Canvas c(item.hDC, item.rcItem);
        const RECT all = c.bounds();
        c.fill(all, theme_.background);
        const float radius = static_cast<float>(px(8));
        RECT inner = all;
        InflateRect(&inner, -1, -1);
        if (theme_.high_contrast) {
            c.fill(all, theme_.border);
            c.fill(inner, theme_.card);
        } else {
            c.round_rect(all, radius, theme_.border);
            c.round_rect(inner, radius - 1, theme_.card);
        }
        RECT row{px(12), px(6), all.right - px(12), px(6) + px(18)};
        c.text(L"Actividad", row, font_small_.get(), theme_.text_dim, DT_LEFT);
        row = {row.left, row.bottom, row.right, row.bottom + line_};
        c.text(model_.log_previous, row, font_log_.get(), theme_.text_dim, DT_LEFT);
        OffsetRect(&row, 0, line_);
        if (!theme_.high_contrast) c.fill({1, row.top, all.right - 1, row.bottom}, theme_.card_highlight);
        c.text(model_.log_current, row, font_log_.get(), theme_.log_current, DT_LEFT);
        OffsetRect(&row, 0, line_);
        c.text(model_.log_next, row, font_log_.get(), theme_.text, DT_LEFT);
    }

    void paint_tabs() {
        PAINTSTRUCT ps;
        const HDC dc = BeginPaint(tabs_, &ps);
        RECT client;
        GetClientRect(tabs_, &client);
        {
            Canvas c(dc, client);
            c.fill(client, theme_.background);
            const int selected = TabCtrl_GetCurSel(tabs_);
            const bool cues = !(SendMessageW(tabs_, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
            for (int i = 0; i < static_cast<int>(kTabs.size()); ++i) {
                RECT r;
                TabCtrl_GetItemRect(tabs_, i, &r);
                r.top = 0;
                r.bottom = client.bottom;
                c.text(kTabs[i], r, font_.get(), i == selected ? theme_.text : theme_.text_dim, DT_CENTER);
                if (i != selected) continue;
                c.round_rect({r.left + px(12), r.bottom - px(5), r.right - px(12), r.bottom - px(2)},
                             px(3) / 2.0f, theme_.accent);
                if (GetFocus() == tabs_ && cues) {
                    RECT f = r;
                    InflateRect(&f, -px(3), -px(6));
                    DrawFocusRect(c.dc(), &f);
                }
            }
        }
        EndPaint(tabs_, &ps);
    }

    static LRESULT CALLBACK tabs_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) {
        auto& self = *reinterpret_cast<NativeView*>(ref);
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: self.paint_tabs(); return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_UPDATEUISTATE: InvalidateRect(h, nullptr, FALSE); break;
        }
        return DefSubclassProc(h, msg, wp, lp);
    }

    HWND parent_;
    int dpi_;
    Theme theme_;
    ViewModel model_;
    int line_ = 0;
    Gdi<HFONT> font_, font_small_, font_badge_, font_log_;
    Gdi<HBRUSH> background_;
    HWND tabs_, badge_, next_event_, schedule_, log_, other_;
    HWND last_focus_ = nullptr;
};

}  // namespace

std::unique_ptr<View> make_view(HWND parent, const Theme& theme, const Options&, int dpi) {
    return std::make_unique<NativeView>(parent, theme, dpi);
}

}  // namespace oa
