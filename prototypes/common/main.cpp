#include "app_window.hpp"
#include "trace.hpp"

#include <exception>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const auto options = oa::parse_options();
    if (!options) {
        MessageBoxW(nullptr, L"Invalid arguments. See prototypes/README.md.", L"OpenAlive prototype", MB_ICONERROR);
        return 2;
    }
    try {
        oa::open_trace(options->trace_path);
        return oa::AppWindow(*options).run();
    } catch (const std::exception&) {
        MessageBoxW(nullptr, L"The prototype could not start.", L"OpenAlive prototype", MB_ICONERROR);
        return 1;
    }
}
