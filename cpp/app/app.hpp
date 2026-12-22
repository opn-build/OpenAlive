// Joins everything: owns the settings, the language and the switch, and is the only one
// that changes them. Runs on the thread of the windows.
#pragma once
#include "core/settings_store.hpp"
#include "core/update.hpp"
#include "platform/host_window.hpp"
#include "platform/system_clock.hpp"
#include "platform/timer_thread.hpp"
#include "platform/ui/main_window.hpp"
#include "platform/update_check.hpp"

#include <memory>

namespace oa {

// What the test shell replaces.
struct Environment {
    const wchar_t* host_class;
    SettingsStorage& storage;
    Autostart& autostart;
    Input& input;
    Fetch fetch;  // the latest release (ADR 0025); empty if the app is not who tells about it (ADR 0029)
};

class App {
public:
    explicit App(const Environment& environment);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Until the user quits.
    void run();

private:
    Status status();
    void refresh();
    void publish();
    void toggle();
    void toggle_theme();
    void set_update_check(bool on);
    void look_for_update();
    void on_update_answer();
    void hide();
    void close();
    void quit();
    void on_tray(TrayCommand command);
    void on_engine(const EngineEvent& event);
    Message save_schedule(const ScheduleForm& form);
    Message save_settings(const SettingsForm& form);

    Autostart& autostart_;
    SettingsStore store_;
    Settings settings_;
    Lang lang_;
    bool manual_on_;
    SystemClock clock_;         // of this thread
    SystemClock engine_clock_;  // of the timer thread
    UpdateNotice notice_;
    std::optional<Status> last_status_;
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<HostWindow> host_;
    std::unique_ptr<UpdateCheck> update_check_;
    std::unique_ptr<PostingSink> sink_;
    std::unique_ptr<TimerThread> thread_;
};

}  // namespace oa
