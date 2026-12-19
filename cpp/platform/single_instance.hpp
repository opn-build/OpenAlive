#pragma once
#include "platform/windows.hpp"

namespace oa {

// The name that v1.3.0 also uses, so the two builds never run together.
inline constexpr const wchar_t* kInstanceName = L"OpenAliveSingleInstance_v1";

class SingleInstance {
public:
    explicit SingleInstance(const wchar_t* name = kInstanceName);

    bool is_first() const { return first_; }

private:
    Handle mutex_;
    bool first_;
};

// Message between instances that asks to show the window.
UINT show_window_message();

// Asks the running instance, whose window has that class, to show itself. Waits for
// it a moment in case it is still starting. False if there is none, as with v1.3.0,
// or if it does not accept the message.
bool show_running_instance(const wchar_t* window_class, DWORD wait_ms = 2000);

}  // namespace oa
