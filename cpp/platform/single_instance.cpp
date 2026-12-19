#include "platform/single_instance.hpp"

namespace oa {

SingleInstance::SingleInstance(const wchar_t* name) : mutex_(CreateMutexW(nullptr, FALSE, name)) {
    const DWORD error = GetLastError();
    // Access is denied if the other instance runs as administrator.
    first_ = mutex_ ? error != ERROR_ALREADY_EXISTS : error != ERROR_ACCESS_DENIED;
}

UINT show_window_message() {
    static const UINT message = RegisterWindowMessageW(L"OpenAliveShowWindow");
    return message;
}

bool show_running_instance(const wchar_t* window_class, DWORD wait_ms) {
    for (DWORD waited = 0;; waited += 100) {
        if (HWND window = FindWindowW(window_class, nullptr)) {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            AllowSetForegroundWindow(process);
            return PostMessageW(window, show_window_message(), 0, 0);
        }
        if (waited >= wait_ms) return false;
        Sleep(100);
    }
}

}  // namespace oa
