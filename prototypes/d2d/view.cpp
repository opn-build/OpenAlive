// Prototype B: one window drawn with Direct2D and DirectWrite.
#include "trace.hpp"
#include "view.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <windowsx.h>
#include <wrl/client.h>

#include <cmath>
#include <string_view>
#include <system_error>

namespace oa {

const wchar_t* const kVariantName = L"B (Direct2D)";

namespace {

using Microsoft::WRL::ComPtr;

void require(HRESULT hr) {
    if (FAILED(hr)) throw std::system_error(hr, std::system_category());
}

D2D1_COLOR_F color(COLORREF c, float scale = 1) {
    return {GetRValue(c) / 255.0f * scale, GetGValue(c) / 255.0f * scale, GetBValue(c) / 255.0f * scale, 1};
}

D2D1_RECT_F rect(const RECT& r) {
    return {static_cast<float>(r.left), static_cast<float>(r.top), static_cast<float>(r.right),
            static_cast<float>(r.bottom)};
}

class D2dView final : public View {
public:
    D2dView(HWND parent, const Theme& theme, const Options& options, int dpi)
        : dpi_(dpi), software_(options.software_rendering), theme_(theme) {
        require(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory_.GetAddressOf()));
        require(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                    reinterpret_cast<IUnknown**>(write_.GetAddressOf())));
        font_ = format(L"Segoe UI", 10, DWRITE_FONT_WEIGHT_NORMAL, true);
        font_small_ = format(L"Segoe UI", 9, DWRITE_FONT_WEIGHT_NORMAL, true);
        font_label_ = format(L"Segoe UI", 9, DWRITE_FONT_WEIGHT_NORMAL, false);
        font_badge_ = format(L"Segoe UI", 14, DWRITE_FONT_WEIGHT_SEMI_BOLD, true);
        font_log_ = format(L"Consolas", 10, DWRITE_FONT_WEIGHT_NORMAL, false);

        const HINSTANCE instance = GetModuleHandleW(nullptr);
        const WNDCLASSEXW wc{.cbSize = sizeof wc, .lpfnWndProc = proc, .hInstance = instance,
                             .hCursor = nullptr, .lpszClassName = L"OpenAliveD2dView"};
        RegisterClassExW(&wc);
        window_ = CreateWindowExW(0, wc.lpszClassName, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 0, 0, parent,
                                  nullptr, instance, nullptr);
        if (!window_) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
        SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        measure_tabs();
    }

    ~D2dView() override { SetWindowLongPtrW(window_, GWLP_USERDATA, 0); }

    void resize(int width, int height) override {
        layout_ = layout(width, height, dpi_);
        SetWindowPos(window_, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        if (target_) target_->Resize(D2D1::SizeU(width, height));
        repaint();
    }
    void update(const ViewModel& m) override {
        model_ = m;
        repaint();
    }
    void set_theme(const Theme& theme) override {
        theme_ = theme;
        repaint();
    }
    void shown(bool visible) override {
        if (!visible) release_target();  // the graphics memory is not needed in the tray
    }
    void focus() override { SetFocus(window_); }
    bool message(UINT, WPARAM, LPARAM, LRESULT&) override { return false; }

private:
    enum class Focus { tabs, badge };

    int px(int v) const { return MulDiv(v, dpi_, 96); }
    void repaint() { InvalidateRect(window_, nullptr, FALSE); }
    void release_target() {
        brush_.Reset();
        target_.Reset();
    }

    ComPtr<IDWriteTextFormat> format(const wchar_t* face, int points, DWRITE_FONT_WEIGHT weight, bool center) {
        ComPtr<IDWriteTextFormat> f;
        require(write_->CreateTextFormat(face, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, points * dpi_ / 72.0f, L"es", &f));
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if (center) f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        return f;
    }

    void measure_tabs() {
        for (std::size_t i = 0; i < kTabs.size(); ++i) {
            ComPtr<IDWriteTextLayout> text;
            require(write_->CreateTextLayout(kTabs[i], static_cast<UINT32>(wcslen(kTabs[i])), font_.Get(), 1000, 100, &text));
            DWRITE_TEXT_METRICS m;
            require(text->GetMetrics(&m));
            tab_width_[i] = std::ceil(m.width) + px(28);
        }
    }

    D2D1_RECT_F tab_rect(int index) const {
        float x = static_cast<float>(layout_.tabs.left);
        for (int i = 0; i < index; ++i) x += tab_width_[i];
        return {x, 0, x + tab_width_[index], static_cast<float>(layout_.tabs.bottom)};
    }

    HRESULT make_target() {
        if (target_) return S_OK;
        RECT r;
        GetClientRect(window_, &r);
        // 96 DPI: coordinates are pixels, as in prototype A.
        auto properties = D2D1::RenderTargetProperties(
            software_ ? D2D1_RENDER_TARGET_TYPE_SOFTWARE : D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), 96, 96);
        HRESULT hr = factory_->CreateHwndRenderTarget(
            properties, D2D1::HwndRenderTargetProperties(window_, D2D1::SizeU(r.right, r.bottom)), &target_);
        if (SUCCEEDED(hr)) hr = target_->CreateSolidColorBrush(color(0), &brush_);
        if (FAILED(hr)) release_target();
        return hr;
    }

    ID2D1Brush* paint(D2D1_COLOR_F c) {
        brush_->SetColor(c);
        return brush_.Get();
    }
    void text(std::wstring_view s, const D2D1_RECT_F& r, const ComPtr<IDWriteTextFormat>& f, COLORREF c) {
        target_->DrawTextW(s.data(), static_cast<UINT32>(s.size()), f.Get(), r, paint(color(c)),
                           D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    }

    void draw() {
        const HRESULT made = make_target();
        if (FAILED(made)) {
            trace("render target failed %08lx", made);
            return;
        }
        target_->BeginDraw();
        target_->Clear(color(theme_.background));
        const bool cues = GetFocus() == window_ && keyboard_;

        for (int i = 0; i < static_cast<int>(kTabs.size()); ++i) {
            const auto r = tab_rect(i);
            text(kTabs[i], r, font_, i == selected_ ? theme_.text : theme_.text_dim);
            if (i != selected_) continue;
            const float h = static_cast<float>(px(3));
            const D2D1_RECT_F line{r.left + px(12), r.bottom - px(5), r.right - px(12), r.bottom - px(5) + h};
            target_->FillRoundedRectangle({line, h / 2, h / 2}, paint(color(theme_.accent)));
            if (cues && focus_ == Focus::tabs) {
                const D2D1_RECT_F f{r.left + 3.5f, r.top + 6.5f, r.right - 3.5f, r.bottom - 6.5f};
                target_->DrawRoundedRectangle({f, 4, 4}, paint(color(theme_.text)));
            }
        }
        if (selected_ == 0) {
            draw_status(cues);
        } else {
            auto r = rect(layout_.badge);
            r.bottom = static_cast<float>(layout_.log.bottom);
            text(kOtherTab, r, font_, theme_.text);
        }
        const HRESULT hr = target_->EndDraw();
        if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
            release_target();
            repaint();
        }
    }

    void draw_status(bool cues) {
        const float radius = theme_.high_contrast ? 0 : static_cast<float>(px(8));
        const auto badge = rect(layout_.badge);
        target_->FillRoundedRectangle({badge, radius, radius},
                                      paint(color(badge_color(theme_, model_.status), pressed_ ? 0.85f : 1)));
        if (theme_.high_contrast) target_->DrawRectangle(inset(badge, 0.5f), paint(color(theme_.badge_text)));
        if (cues && focus_ == Focus::badge)
            target_->DrawRoundedRectangle({inset(badge, px(5) + 1.0f), radius / 2, radius / 2},
                                          paint(color(theme_.badge_text)), 2);
        text(model_.badge, badge, font_badge_, theme_.badge_text);
        text(model_.next_event, rect(layout_.next_event), font_, theme_.text);
        text(model_.schedule, rect(layout_.schedule), font_small_, theme_.text_dim);

        const auto log = rect(layout_.log);
        target_->FillRoundedRectangle({log, radius, radius}, paint(color(theme_.card)));
        D2D1_RECT_F row{log.left + px(12), log.top + px(6), log.right - px(12), log.top + px(24)};
        const float line = static_cast<float>(layout_.line);
        text(L"Actividad", row, font_label_, theme_.text_dim);
        row.top = row.bottom;
        row.bottom += line;
        text(model_.log_previous, row, font_log_, theme_.text_dim);
        row.top += line;
        row.bottom += line;
        if (!theme_.high_contrast)
            target_->FillRectangle({log.left, row.top, log.right, row.bottom}, paint(color(theme_.card_highlight)));
        text(model_.log_current, row, font_log_, theme_.log_current);
        row.top += line;
        row.bottom += line;
        text(model_.log_next, row, font_log_, theme_.text);
        target_->DrawRoundedRectangle({inset(log, 0.5f), radius, radius}, paint(color(theme_.border)));
    }

    static D2D1_RECT_F inset(D2D1_RECT_F r, float by) {
        return {r.left + by, r.top + by, r.right - by, r.bottom - by};
    }

    bool on_badge(int x, int y) const {
        const POINT p{x, y};
        return selected_ == 0 && PtInRect(&layout_.badge, p);
    }
    int tab_at(int x, int y) const {
        for (int i = 0; i < static_cast<int>(kTabs.size()); ++i) {
            const auto r = tab_rect(i);
            if (y < r.bottom && x >= r.left && x < r.right) return i;
        }
        return -1;
    }
    void select(int tab) {
        selected_ = tab;
        if (tab != 0) focus_ = Focus::tabs;
        repaint();
    }
    void toggle() { SendMessageW(GetParent(window_), WM_COMMAND, kToggleCommand, 0); }

    bool key(WPARAM code) {
        keyboard_ = true;
        const int count = static_cast<int>(kTabs.size());
        if (code == VK_TAB) {
            focus_ = focus_ == Focus::tabs && selected_ == 0 ? Focus::badge : Focus::tabs;
        } else if (focus_ == Focus::tabs && (code == VK_LEFT || code == VK_RIGHT)) {
            select(std::clamp(selected_ + (code == VK_RIGHT ? 1 : -1), 0, count - 1));
        } else if (focus_ == Focus::badge && (code == VK_SPACE || code == VK_RETURN)) {
            toggle();
        } else {
            return false;
        }
        repaint();
        return true;
    }

    static LRESULT CALLBACK proc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
        auto* self = reinterpret_cast<D2dView*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!self) return DefWindowProcW(window, msg, wp, lp);
        const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(window, &ps);
            self->draw();
            EndPaint(window, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_SETFOCUS:
        case WM_KILLFOCUS: self->repaint(); return 0;
        case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
        case WM_KEYDOWN:
            if (self->key(wp)) return 0;
            break;
        case WM_LBUTTONDOWN:
            self->keyboard_ = false;
            SetFocus(window);
            if (const int tab = self->tab_at(x, y); tab >= 0) {
                self->focus_ = Focus::tabs;
                self->select(tab);
            } else if (self->on_badge(x, y)) {
                self->focus_ = Focus::badge;
                self->pressed_ = true;
                SetCapture(window);
                self->repaint();
            }
            return 0;
        case WM_LBUTTONUP:
            if (self->pressed_) {
                ReleaseCapture();
                if (self->on_badge(x, y)) self->toggle();
            }
            return 0;
        case WM_CAPTURECHANGED:
            self->pressed_ = false;
            self->repaint();
            return 0;
        case WM_SETCURSOR: {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(window, &p);
            SetCursor(LoadCursorW(nullptr, self->on_badge(p.x, p.y) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        }
        return DefWindowProcW(window, msg, wp, lp);
    }

    int dpi_;
    bool software_;
    Theme theme_;
    ViewModel model_;
    Layout layout_{};
    HWND window_ = nullptr;
    int selected_ = 0;
    Focus focus_ = Focus::badge;
    bool pressed_ = false, keyboard_ = false;
    std::array<float, kTabs.size()> tab_width_{};
    ComPtr<ID2D1Factory> factory_;
    ComPtr<IDWriteFactory> write_;
    ComPtr<IDWriteTextFormat> font_, font_small_, font_label_, font_badge_, font_log_;
    ComPtr<ID2D1HwndRenderTarget> target_;
    ComPtr<ID2D1SolidColorBrush> brush_;
};

}  // namespace

std::unique_ptr<View> make_view(HWND parent, const Theme& theme, const Options& options, int dpi) {
    return std::make_unique<D2dView>(parent, theme, options, dpi);
}

}  // namespace oa
