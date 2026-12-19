#pragma once
#include "platform/windows.hpp"

#include <cstdint>
#include <string>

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
    void box(const RECT& area, int radius, COLORREF fill, COLORREF border, int border_width = 1);
    void text(const std::wstring& text, RECT area, HFONT font, COLORREF color, UINT format);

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

}  // namespace oa
