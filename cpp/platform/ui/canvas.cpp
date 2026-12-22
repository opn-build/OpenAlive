#include "platform/ui/canvas.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace oa {
namespace {

void blend(std::uint32_t& pixel, COLORREF color, float amount) {
    const auto mix = [&](int shift, int to) {
        const auto from = static_cast<float>(pixel >> shift & 255);
        return static_cast<std::uint32_t>(from + (static_cast<float>(to) - from) * amount + 0.5f) << shift;
    };
    pixel = mix(16, GetRValue(color)) | mix(8, GetGValue(color)) | mix(0, GetBValue(color));
}

// The part of a line between two fractions of its length.
std::vector<float> part_of(std::span<const float> points, float from, float to) {
    float length = 0;
    for (std::size_t i = 2; i + 1 < points.size(); i += 2) length += std::hypot(points[i] - points[i - 2], points[i + 1] - points[i - 1]);
    const float start = from * length;
    const float end = to * length;
    std::vector<float> out;
    float at = 0;
    for (std::size_t i = 2; i + 1 < points.size(); i += 2) {
        const float ax = points[i - 2], ay = points[i - 1], bx = points[i], by = points[i + 1];
        const float size = std::hypot(bx - ax, by - ay);
        const float a = std::max(start, at);
        const float b = std::min(end, at + size);
        if (size > 0 && b > a) {
            const float t0 = (a - at) / size, t1 = (b - at) / size;
            if (out.empty()) out.insert(out.end(), {ax + (bx - ax) * t0, ay + (by - ay) * t0});
            out.insert(out.end(), {ax + (bx - ax) * t1, ay + (by - ay) * t1});
        }
        at += size;
    }
    return out;
}

std::uint32_t as_pixel(COLORREF color) {
    return static_cast<std::uint32_t>(GetRValue(color)) << 16 | static_cast<std::uint32_t>(GetGValue(color)) << 8 | GetBValue(color);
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
    if (radius <= 0) return fill(area, color);
    gradient(area, radius, color, color);
}

void Canvas::gradient(const RECT& area, int radius, COLORREF left, COLORREF right) {
    if (!pixels_ || area.right <= area.left) return;
    GdiFlush();
    const float span = static_cast<float>(std::max<LONG>(area.right - area.left - 1, 1));
    const auto color_at = [&](int x) {
        const float t = static_cast<float>(x - area.left) / span;
        const auto part = [&](int a, int b) { return static_cast<BYTE>(std::lround(static_cast<float>(a) + static_cast<float>(b - a) * t)); };
        return RGB(part(GetRValue(left), GetRValue(right)), part(GetGValue(left), GetGValue(right)), part(GetBValue(left), GetBValue(right)));
    };
    const auto r = static_cast<float>(std::max(radius, 0));
    const float center_x = static_cast<float>(area.left + area.right) / 2;
    const float center_y = static_cast<float>(area.top + area.bottom) / 2;
    const float half_x = static_cast<float>(area.right - area.left) / 2 - r;
    const float half_y = static_cast<float>(area.bottom - area.top) / 2 - r;
    for (int y = std::max<int>(area.top, 0); y < std::min<int>(area.bottom, height_); ++y) {
        for (int x = std::max<int>(area.left, 0); x < std::min<int>(area.right, width_); ++x) {
            const float dx = std::max(std::abs(static_cast<float>(x) + 0.5f - center_x) - half_x, 0.0f);
            const float dy = std::max(std::abs(static_cast<float>(y) + 0.5f - center_y) - half_y, 0.0f);
            const float cover = r > 0 ? std::clamp(r - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f) : 1.0f;
            if (cover > 0) blend(pixels_[y * width_ + x], color_at(x), cover);
        }
    }
}

void Canvas::opaque(const RECT& area) {
    if (!pixels_) return;
    GdiFlush();
    for (int y = std::max<int>(area.top, 0); y < std::min<int>(area.bottom, height_); ++y) {
        for (int x = std::max<int>(area.left, 0); x < std::min<int>(area.right, width_); ++x) pixels_[y * width_ + x] |= 0xFF000000u;
    }
}

void Canvas::box(const RECT& area, int radius, COLORREF fill, COLORREF border, int border_width) {
    round_rect(area, radius, border);
    RECT inner = area;
    InflateRect(&inner, -border_width, -border_width);
    round_rect(inner, radius - border_width, fill);
}

void Canvas::frame(const RECT& area, int radius, COLORREF color, int width) {
    if (!pixels_ || width <= 0) return;
    GdiFlush();
    // How much of a pixel a rounded rectangle covers.
    const auto cover = [](const RECT& r, float radius, float x, float y) {
        const float half_x = static_cast<float>(r.right - r.left) / 2 - radius;
        const float half_y = static_cast<float>(r.bottom - r.top) / 2 - radius;
        const float dx = std::max(std::abs(x - static_cast<float>(r.left + r.right) / 2) - half_x, 0.0f);
        const float dy = std::max(std::abs(y - static_cast<float>(r.top + r.bottom) / 2) - half_y, 0.0f);
        return std::clamp(radius - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f);
    };
    RECT inner = area;
    InflateRect(&inner, -width, -width);
    const auto outer_radius = static_cast<float>(std::max(radius, 0));
    const auto inner_radius = static_cast<float>(std::max(radius - width, 0));
    for (int y = std::max<int>(area.top, 0); y < std::min<int>(area.bottom, height_); ++y) {
        for (int x = std::max<int>(area.left, 0); x < std::min<int>(area.right, width_); ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            float amount = cover(area, outer_radius, px, py);
            if (x >= inner.left && x < inner.right && y >= inner.top && y < inner.bottom) amount -= cover(inner, inner_radius, px, py);
            if (amount > 0) blend(pixels_[y * width_ + x], color, amount);
        }
    }
}

void Canvas::text(const std::wstring& text, RECT area, HFONT font, COLORREF color, UINT format) {
    const HGDIOBJ old = SelectObject(dc_.get(), font);
    SetTextColor(dc_.get(), color);
    DrawTextW(dc_.get(), text.c_str(), static_cast<int>(text.size()), &area,
              format | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc_.get(), old);
}

void Canvas::line(std::span<const float> points, float width, COLORREF color, float from, float to) {
    if (!pixels_) return;
    const std::vector<float> xy = part_of(points, from, to);
    if (xy.size() < 4) return;
    GdiFlush();
    const float half = width / 2;
    std::vector<std::size_t> near_row;
    for (int y = 0; y < height_; ++y) {
        // Only the segments that reach this row.
        const float py = static_cast<float>(y) + 0.5f;
        near_row.clear();
        float left = 1e9f, right = -1e9f;
        for (std::size_t i = 2; i + 1 < xy.size(); i += 2) {
            if (py < std::min(xy[i - 1], xy[i + 1]) - half - 1 || py > std::max(xy[i - 1], xy[i + 1]) + half + 1) continue;
            near_row.push_back(i);
            left = std::min({left, xy[i - 2], xy[i]});
            right = std::max({right, xy[i - 2], xy[i]});
        }
        if (near_row.empty()) continue;
        for (int x = std::max(static_cast<int>(left - half - 1), 0); x < std::min(static_cast<int>(right + half + 2), width_); ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            float nearest = 1e9f;
            for (const std::size_t i : near_row) {
                const float ax = xy[i - 2], ay = xy[i - 1], dx = xy[i] - ax, dy = xy[i + 1] - ay;
                const float size = dx * dx + dy * dy;
                const float t = size > 0 ? std::clamp(((px - ax) * dx + (py - ay) * dy) / size, 0.0f, 1.0f) : 0.0f;
                const float ex = ax + t * dx - px, ey = ay + t * dy - py;
                nearest = std::min(nearest, ex * ex + ey * ey);
            }
            const float cover = std::clamp(half - std::sqrt(nearest) + 0.5f, 0.0f, 1.0f);
            if (cover > 0) blend(pixels_[y * width_ + x], color, cover);
        }
    }
}

void Canvas::disk(float x, float y, float radius, COLORREF color, float opacity, bool right_half) {
    if (!pixels_) return;
    GdiFlush();
    const int top = std::max(static_cast<int>(y - radius - 1), 0);
    const int bottom = std::min(static_cast<int>(y + radius + 2), height_);
    const int left = std::max(static_cast<int>((right_half ? x : x - radius) - 1), 0);
    const int right = std::min(static_cast<int>(x + radius + 2), width_);
    for (int row = top; row < bottom; ++row) {
        for (int column = left; column < right; ++column) {
            const float dx = static_cast<float>(column) + 0.5f - x;
            const float dy = static_cast<float>(row) + 0.5f - y;
            float cover = std::clamp(radius - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f);
            if (right_half) cover *= std::clamp(dx + 0.5f, 0.0f, 1.0f);
            if (cover > 0) blend(pixels_[row * width_ + column], color, cover * opacity);
        }
    }
}

void Canvas::shape(std::span<const float> points, COLORREF color) {
    if (!pixels_ || points.size() < 6) return;
    GdiFlush();
    float top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f;
    for (std::size_t i = 0; i + 1 < points.size(); i += 2) {
        left = std::min(left, points[i]);
        right = std::max(right, points[i]);
        top = std::min(top, points[i + 1]);
        bottom = std::max(bottom, points[i + 1]);
    }
    // Four by four samples in every pixel, inside by the even-odd rule.
    constexpr int kSamples = 4;
    const auto inside = [&](float x, float y) {
        bool in = false;
        for (std::size_t i = 0, j = points.size() - 2; i + 1 < points.size(); j = i, i += 2) {
            const float xi = points[i], yi = points[i + 1], xj = points[j], yj = points[j + 1];
            if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
        }
        return in;
    };
    for (int y = std::max(static_cast<int>(top), 0); y < std::min(static_cast<int>(bottom) + 1, height_); ++y) {
        for (int x = std::max(static_cast<int>(left), 0); x < std::min(static_cast<int>(right) + 1, width_); ++x) {
            int hits = 0;
            for (int sy = 0; sy < kSamples; ++sy) {
                for (int sx = 0; sx < kSamples; ++sx) {
                    hits += inside(static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / kSamples,
                                   static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / kSamples);
                }
            }
            if (hits) blend(pixels_[y * width_ + x], color, static_cast<float>(hits) / (kSamples * kSamples));
        }
    }
}

void Canvas::stripes(const RECT& area, COLORREF color, int period, int width) {
    if (!pixels_ || period <= 0) return;
    GdiFlush();
    const auto pixel = as_pixel(color);
    for (int y = std::max<int>(area.top, 0); y < std::min<int>(area.bottom, height_); ++y) {
        for (int x = std::max<int>(area.left, 0); x < std::min<int>(area.right, width_); ++x) {
            if ((x + y) % period < width) pixels_[y * width_ + x] = pixel;
        }
    }
}

namespace {

// Adds a curve given in units of `scale`, as short lines. The first point only if there
// is none yet: a curve starts where the last one ends.
void add_curve(std::vector<float>& points, const float (&c)[8], float left, float top, float scale) {
    constexpr int kSteps = 12;
    for (int step = points.empty() ? 0 : 1; step <= kSteps; ++step) {
        const float t = static_cast<float>(step) / kSteps, u = 1 - t;
        const float a = u * u * u, b = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;
        points.push_back(left + (a * c[0] + b * c[2] + d * c[4] + e * c[6]) * scale);
        points.push_back(top + (a * c[1] + b * c[3] + d * c[5] + e * c[7]) * scale);
    }
}

}  // namespace

std::vector<float> heart(float left, float top, float size) {
    // Six curves in a box of 16 units, from the bottom point and back to it.
    constexpr float kCurves[][8] = {
        {8, 13.5f, 8, 13.5f, 2, 9.8f, 2, 5.9f},      {2, 5.9f, 2, 4, 3.4f, 2.6f, 5.2f, 2.6f},
        {5.2f, 2.6f, 6.4f, 2.6f, 7.4f, 3.3f, 8, 4.3f}, {8, 4.3f, 8.6f, 3.3f, 9.6f, 2.6f, 10.8f, 2.6f},
        {10.8f, 2.6f, 12.6f, 2.6f, 14, 4, 14, 5.9f},  {14, 5.9f, 14, 9.8f, 8, 13.5f, 8, 13.5f},
    };
    std::vector<float> points;
    for (const auto& curve : kCurves) add_curve(points, curve, left, top, size / 16);
    return points;
}

Bell bell(float left, float top, float size) {
    const float scale = size / 16;
    Bell bell;
    add_curve(bell.body, {8, 2.2f, 5.8f, 2.2f, 4.4f, 3.9f, 4.4f, 6}, left, top, scale);
    constexpr float kRim[][2] = {{4.4f, 8.6f}, {3, 10.8f}, {13, 10.8f}, {11.6f, 8.6f}, {11.6f, 6}};
    for (const auto& [x, y] : kRim) bell.body.insert(bell.body.end(), {left + x * scale, top + y * scale});
    add_curve(bell.body, {11.6f, 6, 11.6f, 3.9f, 10.2f, 2.2f, 8, 2.2f}, left, top, scale);
    add_curve(bell.clapper, {6.6f, 12.4f, 6.8f, 13.3f, 7.3f, 13.8f, 8, 13.8f}, left, top, scale);
    add_curve(bell.clapper, {8, 13.8f, 8.7f, 13.8f, 9.2f, 13.3f, 9.4f, 12.4f}, left, top, scale);
    return bell;
}

}  // namespace oa
