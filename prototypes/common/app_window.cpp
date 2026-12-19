#include "app_window.hpp"

#include "trace.hpp"

#include <wtsapi32.h>

#include <format>
#include <system_error>

namespace oa {

static constexpr UINT_PTR kRefreshTimer = 1;

static const wchar_t* badge_text(Status s) {
    switch (s) {
    case Status::active: return L"●  ACTIVO";
    case Status::outside_hours: return L"⏸  FUERA DE HORARIO";
    default: return L"○  INACTIVO";
    }
}

static const wchar_t* status_label(Status s) {
    switch (s) {
    case Status::active: return L"Activo";
    case Status::outside_hours: return L"Fuera de horario";
    default: return L"Manual OFF";
    }
}

AppWindow::AppWindow(const Options& options)
    : options_(options),
      inputs_{.active = options.active, .ignore_idle = options.ignore_idle,
              .interval_seconds = options.interval_seconds, .work = options.work,
              .clock_offset = 0, .forced_lock = {}},
      theme_(load_theme(options)),
      background_(CreateSolidBrush(theme_.background)),
      taskbar_created_(RegisterWindowMessageW(L"TaskbarCreated")) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{.cbSize = sizeof wc, .lpfnWndProc = proc, .hInstance = instance,
                   .hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1)),
                   .hCursor = LoadCursorW(nullptr, IDC_ARROW), .lpszClassName = L"OpenAlivePrototype"};
    RegisterClassExW(&wc);

    const int dpi = static_cast<int>(GetDpiForSystem());
    const std::wstring title = std::format(L"OpenAlive prototype {}", kVariantName);
    CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, title.c_str(),
                    (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX) | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                    MulDiv(440, dpi, 96), MulDiv(320, dpi, 96), nullptr, nullptr, instance, this);
    if (!window_) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());

    apply_to_window(window_, theme_, options_);
    view_ = make_view(window_, theme_, options_, dpi);
    RECT client;
    GetClientRect(window_, &client);
    view_->resize(client.right, client.bottom);
    tray_.emplace(window_);
    WTSRegisterSessionNotification(window_, NOTIFY_FOR_THIS_SESSION);
    refresh();
    show();
    timer_.emplace(window_, inputs_);
}

int AppWindow::run() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (IsDialogMessageW(window_, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK AppWindow::proc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* self = static_cast<AppWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!self) return DefWindowProcW(window, msg, wp, lp);
    try {
        return self->handle(msg, wp, lp);
    } catch (...) {  // nothing may cross a window procedure
        trace("exception in message %u", msg);
        return 0;
    }
}

LRESULT AppWindow::handle(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbar_created_ && tray_) {
        tray_->add();
        return 0;
    }
    LRESULT result = 0;
    if (view_ && view_->message(msg, wp, lp, result)) return result;

    switch (msg) {
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(window_, &r);
        FillRect(reinterpret_cast<HDC>(wp), &r, background_.get());
        return 1;
    }
    case WM_GETMINMAXINFO: {
        const int dpi = static_cast<int>(GetDpiForSystem());
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {MulDiv(400, dpi, 96), MulDiv(320, dpi, 96)};
        return 0;
    }
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) {
            if (tray_ && tray_->present()) hide();
        } else if (view_) {
            view_->resize(LOWORD(lp), HIWORD(lp));
        }
        return 0;
    case WM_SETFOCUS:
        if (view_) view_->focus();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == kToggleCommand) toggle();
        return 0;
    case WM_TIMER:
        if (wp == kRefreshTimer) refresh();
        return 0;
    case WM_CLOSE:
        if (options_.close_exits || !tray_->present()) DestroyWindow(window_);
        else hide();
        return 0;

    case kStatusChanged:
        tray_->update(static_cast<Status>(wp));
        refresh();
        return 0;
    case kAction:
        trace("ui action");
        log(std::format(L"Mouse ±{}px (simulado)", wp));
        return 0;
    case kTrayEvent:
        if (lp == WM_LBUTTONDOWN) show();
        if (lp == WM_RBUTTONUP) {
            trace("menu open");
            const int command = tray_->menu();
            trace("menu closed");
            if (command == Tray::kShow) show();
            if (command == Tray::kToggle) toggle();
            if (command == Tray::kExit) DestroyWindow(window_);
        }
        return 0;

    case WM_TIMECHANGE:
        if (timer_) timer_->wake("time");
        refresh();
        return 0;
    case WM_POWERBROADCAST:
        if (timer_ && wp == PBT_APMRESUMEAUTOMATIC) timer_->wake("resume");
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (timer_ && (wp == WTS_SESSION_LOCK || wp == WTS_SESSION_UNLOCK)) timer_->wake("session");
        return 0;
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        reload_theme();
        return 0;
    case kTestHook:
        if (options_.test_hooks) test_hook(wp, lp);
        return 0;

    case WM_DESTROY:
        timer_.reset();
        WTSUnRegisterSessionNotification(window_);
        tray_.reset();
        view_.reset();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window_, msg, wp, lp);
}

void AppWindow::show() {
    refresh();
    view_->shown(true);
    ShowWindow(window_, SW_RESTORE);
    SetForegroundWindow(window_);
    SetTimer(window_, kRefreshTimer, 10'000, nullptr);
}

void AppWindow::hide() {
    KillTimer(window_, kRefreshTimer);  // nothing to refresh while hidden
    ShowWindow(window_, SW_HIDE);
    view_->shown(false);
}

void AppWindow::toggle() {
    inputs_.active = !inputs_.active;
    timer_->publish(inputs_);
    log(std::format(L"Toggle manual → {}", status_label(status_of(inputs_))));
    refresh();
}

void AppWindow::log(const std::wstring& text) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    model_.log_previous = std::move(model_.log_current);
    model_.log_current = std::format(L"[{:02}:{:02}:{:02}] {}", t.wHour, t.wMinute, t.wSecond, text);
    view_->update(model_);
}

void AppWindow::refresh() {
    if (!view_) return;
    const Status status = status_of(inputs_);
    std::wstring next = status == Status::manual_off ? L"Sin evento (manual OFF)" : L"Sin horario activo";
    if (inputs_.work && status != Status::manual_off) {
        const Ms minutes = day_state(*inputs_.work, time_of_day(inputs_.clock_offset)).until_change / 60'000;
        const wchar_t* what = status == Status::active ? L"Fin laboral" : L"Inicio laboral";
        next = minutes >= 60 ? std::format(L"{} en {}h {}m", what, minutes / 60, minutes % 60)
                             : std::format(L"{} en {} min", what, minutes);
    }
    model_.status = status;
    model_.badge = badge_text(status);
    model_.next_event = L"Próximo evento: " + next;
    model_.log_next = L"→ " + next;
    model_.schedule.clear();
    if (const auto& w = inputs_.work) {
        const auto h = [](Ms t) { return t / 3'600'000; };
        const auto m = [](Ms t) { return t / 60'000 % 60; };
        model_.schedule = std::format(L"Trabajo {:02}:{:02}–{:02}:{:02}", h(w->start), m(w->start), h(w->end), m(w->end));
    }
    view_->update(model_);
}

void AppWindow::reload_theme() {
    if (!view_) return;
    theme_ = load_theme(options_);
    background_.reset(CreateSolidBrush(theme_.background));
    apply_to_window(window_, theme_, options_);
    view_->set_theme(theme_);
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void AppWindow::test_hook(WPARAM what, LPARAM value) {
    if (what == 1) {  // then the path of WM_TIMECHANGE
        inputs_.clock_offset = value * 60'000;
        timer_->publish(inputs_);
        refresh();
    } else if (what == 2) {
        inputs_.forced_lock = value != 0;
        timer_->publish(inputs_);
    } else if (what == 3) {
        options_.theme = value ? ThemeChoice::dark : ThemeChoice::light;
        reload_theme();
    }
}

}  // namespace oa
