#pragma once
#include "core/presentation.hpp"
#include "platform/ui/theme.hpp"
#include "platform/windows.hpp"

#include <array>
#include <string>

namespace oa {

enum class TrayCommand { none, show, toggle, exit, download };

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

    // The theme colors the menu (ADR 0023).
    void update(Lang lang, Status status, const Theme& theme);
    void show_hint();
    // The new version that the menu offers; empty for none (ADR 0025).
    void offer(const std::string& version) { version_ = version; }
    // A balloon about that version; a click on it is `download`. False if it cannot show.
    bool notify_update();

    // What the user asked for with a message of the icon. May show the menu, and
    // then returns when it closes.
    TrayCommand handle(LPARAM event);

    // The menu is drawn: the window passes these messages on while it is open.
    bool measure(MEASUREITEMSTRUCT& item) const;
    bool draw(const DRAWITEMSTRUCT& item) const;

    // What the menu says, for the tests: the header, then the items.
    std::wstring header() const;
    std::wstring toggle_label() const;
    std::wstring download_label() const;  // empty if there is nothing to download
    std::wstring tooltip() const;
    HICON icon() const;

private:
    bool send(DWORD action, UINT flags, const wchar_t* hint = nullptr);
    TrayCommand show_menu();

    HWND window_;
    UINT message_;
    std::array<Icon, 3> icons_;  // active, paused, off
    Lang lang_ = Lang::en;
    Status status_ = Status::manual_off;
    std::string version_;             // the new one
    bool balloon_is_update_ = false;  // the last balloon
    Theme theme_ = current_theme(ThemeChoice::system);
    GdiObject<HFONT> font_, font_strong_;  // while the menu is open
    GdiObject<HBRUSH> background_;
    int dpi_ = 96;
    bool present_ = false;
    bool menu_open_ = false;
};

// Where the menu opens: at the pointer if it is on the icon, as with a click, or at
// the icon if it was opened with the keyboard.
POINT menu_position(POINT pointer, const RECT* icon);

}  // namespace oa
