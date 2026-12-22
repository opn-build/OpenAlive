#include "platform/host_window.hpp"

#include "platform/single_instance.hpp"
#include "platform/timer_thread.hpp"

#include <wtsapi32.h>

#include <system_error>

namespace oa {
namespace {

constexpr UINT_PTR kUpdateTimer = 1;

}  // namespace

HostWindow::HostWindow(const wchar_t* class_name, HostEvents events)
    : class_name_(class_name), events_(std::move(events)), taskbar_created_(RegisterWindowMessageW(L"TaskbarCreated")) {
    WNDCLASSW type{};
    type.lpfnWndProc = procedure;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = class_name_;
    RegisterClassW(&type);
    // A top-level window: the ones only for messages do not get broadcasts.
    window_ = CreateWindowExW(WS_EX_TOOLWINDOW, class_name_, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
    if (!window_) throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    // When running as administrator, also from programs that are not.
    ChangeWindowMessageFilterEx(window_, taskbar_created_, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(window_, show_window_message(), MSGFLT_ALLOW, nullptr);
    WTSRegisterSessionNotification(window_, NOTIFY_FOR_THIS_SESSION);
    tray_ = std::make_unique<Tray>(window_, kTrayMessage);
}

HostWindow::~HostWindow() {
    tray_.reset();
    SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
    WTSUnRegisterSessionNotification(window_);
    DestroyWindow(window_);
    UnregisterClassW(class_name_, GetModuleHandleW(nullptr));
}

void HostWindow::wait_for_update(UINT ms) {
    if (ms == 0)
        KillTimer(window_, kUpdateTimer);
    else
        SetTimer(window_, kUpdateTimer, ms, nullptr);
}

LRESULT CALLBACK HostWindow::procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<HostWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!self || !self->tray_) return DefWindowProcW(window, message, wparam, lparam);
    try {
        return self->on_message(message, wparam, lparam);
    } catch (...) {
        return 0;  // an exception must not cross the window procedure
    }
}

LRESULT HostWindow::on_message(UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == taskbar_created_) {
        tray_->add();
        return 0;
    }
    if (message == show_window_message()) {
        events_.command(TrayCommand::show);
        return 0;
    }
    switch (message) {
        case kEngineMessage:
            events_.engine(decode({wparam, lparam}));
            return 0;
        case kTrayMessage:
            if (const TrayCommand command = tray_->handle(lparam); command != TrayCommand::none) events_.command(command);
            return 0;
        case kUpdateMessage:
            if (events_.update_answered) events_.update_answered();
            return 0;
        case WM_TIMER:
            if (wparam != kUpdateTimer) break;
            KillTimer(window_, kUpdateTimer);
            if (events_.update_due) events_.update_due();
            return 0;
        // The tray menu is drawn (ADR 0023).
        case WM_MEASUREITEM:
            if (tray_->measure(*reinterpret_cast<MEASUREITEMSTRUCT*>(lparam))) return TRUE;
            break;
        case WM_DRAWITEM:
            if (tray_->draw(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam))) return TRUE;
            break;
        case WM_TIMECHANGE:
            events_.conditions_changed();
            return 0;
        case WM_POWERBROADCAST:
            if (wparam == PBT_APMRESUMEAUTOMATIC) events_.conditions_changed();
            return TRUE;
        case WM_WTSSESSION_CHANGE:
            if (wparam == WTS_SESSION_LOCK || wparam == WTS_SESSION_UNLOCK) events_.conditions_changed();
            return 0;
    }
    return DefWindowProcW(window_, message, wparam, lparam);
}

}  // namespace oa
