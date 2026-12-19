#include "platform/system_input.hpp"

#include <wtsapi32.h>

#include <span>

namespace oa {
namespace {

WORD virtual_key(Key key) {
    constexpr WORD codes[] = {VK_SHIFT, VK_CONTROL, VK_MENU,   VK_F13,     VK_F14,
                              VK_F15,   VK_F16,     VK_SCROLL, VK_NUMLOCK, VK_CAPITAL};
    return codes[static_cast<std::size_t>(key)];
}

}  // namespace

INPUT move_event(std::int32_t dx, std::int32_t dy) {
    INPUT event{.type = INPUT_MOUSE};
    event.mi = {.dx = dx, .dy = dy, .dwFlags = MOUSEEVENTF_MOVE};
    return event;
}

std::vector<INPUT> key_events(Key key) {
    INPUT down{.type = INPUT_KEYBOARD};
    down.ki = {.wVk = virtual_key(key)};
    INPUT up = down;
    up.ki.dwFlags = KEYEVENTF_KEYUP;
    if (key == Key::scroll_lock || key == Key::num_lock || key == Key::caps_lock) return {down, up, down, up};
    return {down, up};
}

Result SystemInput::move_by(std::int32_t dx, std::int32_t dy) {
    INPUT event = move_event(dx, dy);
    if (send_(1, &event, sizeof event) != 1) return last_error();
    return {};
}

Result SystemInput::set_cursor(Position position) {
    if (!SetCursorPos(position.x, position.y)) return last_error();
    return {};
}

Result SystemInput::tap(Key key) {
    std::vector<INPUT> events = key_events(key);
    const UINT count = static_cast<UINT>(events.size());
    const UINT sent = send_(count, events.data(), sizeof(INPUT));
    if (sent == count) return {};
    const Result result = last_error();
    if (sent > 0) {
        // Finish what was started: no key stays down and no lock stays changed.
        const auto rest = std::span(events).subspan(sent);
        send_(static_cast<UINT>(rest.size()), rest.data(), sizeof(INPUT));
    }
    return result;
}

std::optional<Position> SystemInput::cursor() {
    POINT at;
    if (!GetCursorPos(&at)) return {};
    return Position{at.x, at.y};
}

std::optional<Duration> SystemInput::since_last_input() {
    LASTINPUTINFO info{.cbSize = sizeof info};
    if (!GetLastInputInfo(&info)) return {};
    // Both counts wrap every 49 days, and so does the difference.
    return std::chrono::milliseconds{static_cast<DWORD>(GetTickCount() - info.dwTime)};
}

std::optional<bool> SystemInput::session_locked() {
    LPWSTR buffer = nullptr;
    DWORD size = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, &buffer, &size)) return {};
    const std::unique_ptr<wchar_t, Closer<WTSFreeMemory>> memory(buffer);
    const auto* info = reinterpret_cast<const WTSINFOEXW*>(buffer);
    if (size < sizeof *info || info->Level != 1) return {};
    switch (info->Data.WTSInfoExLevel1.SessionFlags) {
        case WTS_SESSIONSTATE_LOCK:
            return true;
        case WTS_SESSIONSTATE_UNLOCK:
            return false;
    }
    return {};
}

}  // namespace oa
