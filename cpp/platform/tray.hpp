#pragma once
#include "core/presentation.hpp"
#include "platform/windows.hpp"

#include <array>

namespace oa {

enum class TrayCommand { none, show, toggle, exit };

class Tray {
public:
    // The icon sends `message` to the window.
    Tray(HWND window, UINT message);
    ~Tray();
    Tray(const Tray&) = delete;
    Tray& operator=(const Tray&) = delete;

    // Also needed after Explorer restarts.
    void add();
    bool is_present() const { return present_; }

    void update(Lang lang, Status status);
    void show_hint();

    // What the user asked for with a message of the icon. May show the menu, and
    // then returns when it closes.
    TrayCommand handle(LPARAM event);

private:
    bool send(DWORD action, UINT flags, const wchar_t* hint = nullptr);
    TrayCommand show_menu();

    HWND window_;
    UINT message_;
    std::array<Icon, 3> icons_;  // active, paused, off
    Lang lang_ = Lang::en;
    Status status_ = Status::manual_off;
    bool present_ = false;
    bool menu_open_ = false;
};

// Where the menu opens: at the pointer if it is on the icon, as with a click, or at
// the icon if it was opened with the keyboard.
POINT menu_position(POINT pointer, const RECT* icon);

}  // namespace oa
