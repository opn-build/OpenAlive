#include "app/app.hpp"
#include "platform/config_file.hpp"
#include "platform/package.hpp"
#include "platform/run_entry.hpp"
#include "platform/single_instance.hpp"
#include "platform/startup_task.hpp"
#include "platform/system_input.hpp"

#include <exception>

namespace {

constexpr const wchar_t* kHostClass = L"OpenAliveHost";

void show_message(std::string_view text) { MessageBoxW(nullptr, oa::to_wide(text).c_str(), L"OpenAlive", MB_ICONINFORMATION); }

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    try {
        const std::wstring family = oa::package_family();  // empty outside of the Microsoft Store (ADR 0029)
        oa::ConfigFile file = family.empty() ? oa::ConfigFile() : oa::ConfigFile(oa::package_file(family, L"config.json"));
        const oa::SingleInstance instance;
        if (!instance.is_first()) {
            if (!oa::show_running_instance(kHostClass)) {  // ADR 0011
                const oa::Settings settings = oa::SettingsStore(file).load();
                show_message(oa::text(oa::language_or_english(settings.language), "app.already_running"));
            }
            return 0;
        }

        oa::SystemInput input;
        if (!family.empty()) {
            oa::StartupTask autostart;
            oa::App({kHostClass, file, autostart, input, {}}).run();
            return 0;
        }

        oa::ConfigFile setup(oa::path_beside_program(L"setup.json"));
        if (oa::SettingsStore(file).take_setup(setup)) (void)setup.remove();  // ADR 0026

        oa::RunEntry autostart;
        (void)autostart.update_path();  // ADR 0014: nobody asked for it, so errors are not shown
        oa::App({kHostClass, file, autostart, input, oa::fetch_latest_release}).run();
        return 0;
    } catch (const std::exception& error) {
        show_message(error.what());
        return 1;
    }
}
