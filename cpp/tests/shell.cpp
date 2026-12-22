// The real application for the checks of tools/: it has names and a registry key of its
// own, keeps config.json next to it and never sends input.
// The notice of new versions reads release.json, also next to it, and not the network.
//   shell [contrast]   as if Windows used high contrast
//   shell [network]    asks GitHub for real
//   shell [store]      without that notice, as from the Microsoft Store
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
    forced_high_contrast = __argc > 1 && std::wstring_view(__wargv[1]) == L"contrast";
    ConfigFile file;
    ConfigFile setup(path_beside_program(L"setup.json"));
    if (SettingsStore(file).take_setup(setup)) (void)setup.remove();
    RunEntry autostart(kTestRunKey);
    (void)autostart.update_path();
    DryInput input;
    const bool network = __argc > 1 && std::wstring_view(__wargv[1]) == L"network";
    const bool store = __argc > 1 && std::wstring_view(__wargv[1]) == L"store";
    const Fetch fetch = store ? Fetch() : network ? Fetch(fetch_latest_release) : [] { return ConfigFile(path_beside_program(L"release.json")).read().value_or(std::nullopt); };
    App({kHostClass, file, autostart, input, fetch}).run();
    return 0;
}
