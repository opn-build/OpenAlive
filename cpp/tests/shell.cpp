// Joins the tray, the timer thread and the engine, without the main window, to check
// them with tools/behavior.ps1 and measure them. It uses names of its own and never
// sends input.
//   shell [--on] [--interval N] [--trace FILE]
#include "platform/host_window.hpp"
#include "platform/run_entry.hpp"
#include "platform/single_instance.hpp"
#include "platform/system_clock.hpp"
#include "platform/system_input.hpp"
#include "platform/timer_thread.hpp"

#include <cstdio>
#include <string>

namespace {

using namespace oa;

constexpr const wchar_t* kMutex = L"OpenAliveShellTest";
constexpr const wchar_t* kWindowClass = L"OpenAliveShellTestHost";
constexpr const wchar_t* kTestRunKey = L"Software\\OpenAliveShellTest";

FILE* trace_file = nullptr;

void trace(const std::string& line) {
    if (!trace_file) return;
    std::fprintf(trace_file, "%s\n", line.c_str());
    std::fflush(trace_file);
}

UINT WINAPI do_not_send(UINT count, INPUT*, int) { return count; }

// Reads the real desktop, but pretends that nobody uses the PC.
struct DryInput : SystemInput {
    DryInput() : SystemInput(do_not_send) {}
    Result set_cursor(Position) override { return {}; }
    std::optional<Duration> since_last_input() override { return std::chrono::hours{24}; }
};

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    TimerThread::Inputs inputs;
    for (int i = 1; i < __argc; ++i) {
        const std::wstring_view argument = __wargv[i];
        if (argument == L"--on") inputs.manual_on = true;
        if (argument == L"--interval" && i + 1 < __argc) inputs.settings.mouse_interval_seconds = std::stoi(__wargv[++i]);
        if (argument == L"--trace" && i + 1 < __argc) trace_file = _wfsopen(__wargv[++i], L"a", _SH_DENYNO);
    }

    const SingleInstance instance(kMutex);
    if (!instance.is_first()) return show_running_instance(kWindowClass) ? 2 : 3;

    trace(RunEntry(kTestRunKey).update_path() ? "run entry checked" : "run entry error");

    SystemClock clock;
    DryInput input;
    std::unique_ptr<TimerThread> thread;
    Status status = Status::manual_off;
    HostWindow host(kWindowClass,
                    {.command =
                         [&](TrayCommand command) {
                             trace("command " + std::to_string(static_cast<int>(command)));
                             if (command == TrayCommand::exit) PostQuitMessage(0);
                             if (command != TrayCommand::toggle) return;
                             inputs.manual_on = !inputs.manual_on;
                             thread->publish(inputs);
                         },
                     .engine =
                         [&](const EngineEvent& event) {
                             if (const auto* changed = std::get_if<StatusChanged>(&event)) {
                                 status = changed->status;
                                 trace("status " + std::to_string(static_cast<int>(status)));
                                 host.tray().update(Lang::es, status);
                             }
                             if (const auto* done = std::get_if<ActionDone>(&event)) trace(action_text(Lang::en, *done));
                             if (const auto* failed = std::get_if<ActionFailed>(&event)) trace(failure_text(Lang::en, *failed));
                         },
                     .conditions_changed =
                         [&] {
                             trace("conditions changed");
                             thread->wake();
                         }});
    trace(host.tray().is_present() ? "icon present" : "icon missing");
    PostingSink sink(host.handle(), HostWindow::kEngineMessage);
    thread = std::make_unique<TimerThread>(clock, input, sink, inputs);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    thread.reset();
    trace("closed");
    return 0;
}
