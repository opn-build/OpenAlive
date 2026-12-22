#pragma once
#include "platform/windows.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa {

// Bitmap to draw on, copied to its place when destroyed, so nothing flickers.
class Canvas {
public:
    Canvas(HDC target, const RECT& area);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    HDC dc() const { return dc_.get(); }
    RECT bounds() const { return {0, 0, width_, height_}; }

    void fill(const RECT& area, COLORREF color);
    // With smooth corners, which GDI does not have.
    void round_rect(const RECT& area, int radius, COLORREF color);
    // The same, with a color that goes from `left` to `right` (ADR 0023).
    void gradient(const RECT& area, int radius, COLORREF left, COLORREF right);
    void box(const RECT& area, int radius, COLORREF fill, COLORREF border, int border_width = 1);
    // Only the border of a rounded rectangle, inside the area.
    void frame(const RECT& area, int radius, COLORREF color, int width);
    void text(const std::wstring& text, RECT area, HFONT font, COLORREF color, UINT format);

    // Smooth too. The points go x, y, x, y... `from` and `to` are fractions of the length
    // of the whole line, to draw only part of it. The ends and joins are round.
    void line(std::span<const float> points, float width, COLORREF color, float from = 0, float to = 1);
    // `opacity` from 0 to 1. With `right_half`, only the half right of the center.
    void disk(float x, float y, float radius, COLORREF color, float opacity = 1, bool right_half = false);
    // A closed shape, smooth. The points go x, y, x, y...
    void shape(std::span<const float> points, COLORREF color);
    // Marks the area as solid where the window frame shows through (ADR 0023). What
    // is black elsewhere in that band lets the frame of the system show.
    void opaque(const RECT& area);
    // Lines up from left to right, `width` pixels in every `period`.
    void stripes(const RECT& area, COLORREF color, int period, int width);

private:
    HDC target_;
    RECT area_;
    int width_;
    int height_;
    std::unique_ptr<std::remove_pointer_t<HDC>, Closer<DeleteDC>> dc_;
    GdiObject<HBITMAP> bitmap_;
    std::uint32_t* pixels_ = nullptr;
    HGDIOBJ old_bitmap_ = nullptr;
};

// The heart of the Support tab (ADR 0022), as a closed line in a square of `size`.
std::vector<float> heart(float left, float top, float size);

// The bell of the notice of new versions (ADR 0027), as two lines: the body is closed.
struct Bell {
    std::vector<float> body, clapper;
};
Bell bell(float left, float top, float size);

}  // namespace oa
