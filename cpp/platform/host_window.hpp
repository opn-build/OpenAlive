// Hidden window that lives as long as the program. It gets the messages of the tray
// icon, of the engine and of the system, whether or not the main window is open.
#pragma once
#include "platform/tray.hpp"
#include "platform/windows.hpp"

#include <functional>

namespace oa {

struct HostEvents {
    std::function<void(TrayCommand)> command;  // also when another instance asks to show the window
    std::function<void(const EngineEvent&)> engine;
    // The clock or the session changed, or the PC resumed: wake the engine.
    std::function<void()> conditions_changed;
};

class HostWindow {
public:
    // The class name lets a second instance find this one. One object at a time.
    HostWindow(const wchar_t* class_name, HostEvents events);
    ~HostWindow();
    HostWindow(const HostWindow&) = delete;
    HostWindow& operator=(const HostWindow&) = delete;

    HWND handle() const { return window_; }
    Tray& tray() { return *tray_; }

    static constexpr UINT kEngineMessage = WM_APP + 1;
    static constexpr UINT kTrayMessage = WM_APP + 2;

private:
    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT on_message(UINT message, WPARAM wparam, LPARAM lparam);

    const wchar_t* class_name_;
    HostEvents events_;
    UINT taskbar_created_;
    HWND window_ = nullptr;
    std::unique_ptr<Tray> tray_;
};

}  // namespace oa
