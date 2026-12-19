#pragma once
#include "options.hpp"
#include "theme.hpp"
#include "timer_thread.hpp"
#include "tray.hpp"
#include "view.hpp"

#include <memory>
#include <optional>

namespace oa {

class AppWindow {
public:
    explicit AppWindow(const Options& options);
    int run();

private:
    static LRESULT CALLBACK proc(HWND window, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);

    void show();
    void hide();
    void toggle();
    void log(const std::wstring& text);
    void refresh();
    void reload_theme();
    void test_hook(WPARAM what, LPARAM value);

    Options options_;
    Inputs inputs_;
    ViewModel model_;
    Theme theme_;
    Gdi<HBRUSH> background_;
    HWND window_ = nullptr;
    UINT taskbar_created_;
    std::unique_ptr<View> view_;
    std::optional<Tray> tray_;
    std::optional<TimerThread> timer_;
};

}  // namespace oa
