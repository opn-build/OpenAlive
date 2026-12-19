// The real application for the checks of tools/: it has names and a registry key of its
// own, keeps config.json next to it and never sends input.
//   shell [dark | light | contrast]
#include "app/app.hpp"
#include "platform/config_file.hpp"
#include "platform/run_entry.hpp"
#include "platform/single_instance.hpp"
#include "platform/system_input.hpp"

namespace {

using namespace oa;

constexpr const wchar_t* kMutex = L"OpenAliveShellTest";
constexpr const wchar_t* kHostClass = L"OpenAliveShellTestHost";
constexpr const wchar_t* kTestRunKey = L"Software\\OpenAliveShellTest";

UINT WINAPI do_not_send(UINT count, INPUT*, int) { return count; }

// Reads the real desktop, but pretends that nobody uses the PC.
struct DryInput : SystemInput {
    DryInput() : SystemInput(do_not_send) {}
    Result set_cursor(Position) override { return {}; }
    std::optional<Duration> since_last_input() override { return std::chrono::hours{24}; }
};

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    const SingleInstance instance(kMutex);
    if (!instance.is_first()) return show_running_instance(kHostClass) ? 2 : 3;
    if (__argc > 1) {
        const std::wstring_view theme = __wargv[1];
        forced_theme = theme == L"dark" ? ThemeKind::dark : theme == L"contrast" ? ThemeKind::high_contrast : ThemeKind::light;
    }
    ConfigFile file;
    RunEntry autostart(kTestRunKey);
    (void)autostart.update_path();
    DryInput input;
    App({kHostClass, file, autostart, input}).run();
    return 0;
}
