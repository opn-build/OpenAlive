#include "platform/ui/canvas.hpp"

#include <algorithm>
#include <cmath>

namespace oa {
namespace {

void blend(std::uint32_t& pixel, COLORREF color, float amount) {
    const auto mix = [&](int shift, int to) {
        const auto from = static_cast<float>(pixel >> shift & 255);
        return static_cast<std::uint32_t>(from + (static_cast<float>(to) - from) * amount + 0.5f) << shift;
    };
    pixel = mix(16, GetRValue(color)) | mix(8, GetGValue(color)) | mix(0, GetBValue(color));
}

}  // namespace

Canvas::Canvas(HDC target, const RECT& area)
    : target_(target), area_(area), width_(area.right - area.left), height_(area.bottom - area.top), dc_(CreateCompatibleDC(target)) {
    BITMAPINFO info{};
    info.bmiHeader = {.biSize = sizeof info.bmiHeader,
                      .biWidth = width_,
                      .biHeight = -height_,
                      .biPlanes = 1,
                      .biBitCount = 32,
                      .biCompression = BI_RGB};
    void* bits = nullptr;
    bitmap_.reset(CreateDIBSection(target, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
    pixels_ = static_cast<std::uint32_t*>(bits);
    if (bitmap_) old_bitmap_ = SelectObject(dc_.get(), bitmap_.get());
    SetBkMode(dc_.get(), TRANSPARENT);
}

Canvas::~Canvas() {
    BitBlt(target_, area_.left, area_.top, width_, height_, dc_.get(), 0, 0, SRCCOPY);
    if (old_bitmap_) SelectObject(dc_.get(), old_bitmap_);
}

void Canvas::fill(const RECT& area, COLORREF color) {
    SetDCBrushColor(dc_.get(), color);
    FillRect(dc_.get(), &area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void Canvas::round_rect(const RECT& area, int radius, COLORREF color) {
    if (!pixels_) return;
    if (radius <= 0) return fill(area, color);
    GdiFlush();
    const auto r = static_cast<float>(radius);
    const float center_x = static_cast<float>(area.left + area.right) / 2;
    const float center_y = static_cast<float>(area.top + area.bottom) / 2;
    const float half_x = static_cast<float>(area.right - area.left) / 2 - r;
    const float half_y = static_cast<float>(area.bottom - area.top) / 2 - r;
    for (int y = std::max<int>(area.top, 0); y < std::min<int>(area.bottom, height_); ++y) {
        for (int x = std::max<int>(area.left, 0); x < std::min<int>(area.right, width_); ++x) {
            const float dx = std::max(std::abs(static_cast<float>(x) + 0.5f - center_x) - half_x, 0.0f);
            const float dy = std::max(std::abs(static_cast<float>(y) + 0.5f - center_y) - half_y, 0.0f);
            const float cover = std::clamp(r - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f);
            if (cover > 0) blend(pixels_[y * width_ + x], color, cover);
        }
    }
}

void Canvas::box(const RECT& area, int radius, COLORREF fill, COLORREF border, int border_width) {
    round_rect(area, radius, border);
    RECT inner = area;
    InflateRect(&inner, -border_width, -border_width);
    round_rect(inner, radius - border_width, fill);
}

void Canvas::text(const std::wstring& text, RECT area, HFONT font, COLORREF color, UINT format) {
    const HGDIOBJ old = SelectObject(dc_.get(), font);
    SetTextColor(dc_.get(), color);
    DrawTextW(dc_.get(), text.c_str(), static_cast<int>(text.size()), &area,
              format | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc_.get(), old);
}

}  // namespace oa
