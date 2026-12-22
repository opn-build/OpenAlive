// Asks GitHub for the latest release, the only network request of the app (ADR 0025).
#pragma once
#include "platform/windows.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace oa {

// Returns the body of the answer, or nothing if it failed. Runs in another thread, which
// may outlive whoever started it: it must own everything it uses.
using Fetch = std::function<std::optional<std::string>()>;

// The request itself, with the proxy of Windows. Takes up to some seconds.
std::optional<std::string> fetch_latest_release();

// One request at a time, each in a thread that lives as long as it takes. Nothing waits
// for that thread, so the app can close meanwhile.
class UpdateCheck {
public:
    // Posts `message` to the window when the answer is ready.
    UpdateCheck(Fetch fetch, HWND window, UINT message);

    // False if no thread could start.
    bool start();
    // The answer of the last request.
    std::optional<std::string> take();

private:
    struct Shared;
    Fetch fetch_;
    HWND window_;
    UINT message_;
    std::shared_ptr<Shared> shared_;
};

}  // namespace oa
