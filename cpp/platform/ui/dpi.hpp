// Scaling of each monitor. The calls need Windows 10 version 1607; before it there is
// only the scaling of the system.
#pragma once
#include "platform/windows.hpp"

namespace oa {

int dpi_of(HWND window);
// Size of a window with that client area.
SIZE window_size(HWND window, SIZE client, int dpi);

}  // namespace oa
