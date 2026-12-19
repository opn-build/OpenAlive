#pragma once
#include <windows.h>

namespace oa {

enum class Status { active, outside_hours, manual_off };

// Timer thread to window.
inline constexpr UINT kStatusChanged = WM_APP + 1;  // wParam: Status
inline constexpr UINT kAction = WM_APP + 2;         // wParam: pixels
// Tray icon to window.
inline constexpr UINT kTrayEvent = WM_APP + 3;
// --test-hooks only. wParam 1: lParam is the clock offset in minutes; 2: locked; 3: theme.
inline constexpr UINT kTestHook = WM_APP + 9;

// View to window.
inline constexpr int kToggleCommand = 100;

}  // namespace oa
