#include "platform/timer_thread.hpp"

namespace oa {
namespace {

// The cursor position must be in real pixels to return it exactly, also between
// monitors with different scaling. Windows 10 before version 1607 lacks this.
void use_real_pixels() {
    using SetContext = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    const auto set_context = reinterpret_cast<SetContext>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext")));
    if (set_context) set_context(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
}

}  // namespace

TimerThread::TimerThread(Clock& clock, Input& input, EventSink& sink, Inputs inputs)
    : clock_(clock),
      input_(input),
      sink_(sink),
      inputs_(std::move(inputs)),
      timer_(require(CreateWaitableTimerW(nullptr, FALSE, nullptr))),
      wake_(require(CreateEventW(nullptr, FALSE, FALSE, nullptr))),
      exit_(require(CreateEventW(nullptr, TRUE, FALSE, nullptr))),
      thread_([this] { run(); }) {}

TimerThread::~TimerThread() {
    SetEvent(exit_.get());
    thread_.join();
}

void TimerThread::publish(Inputs inputs) {
    {
        const std::scoped_lock lock(mutex_);
        inputs_ = std::move(inputs);
    }
    wake();
}

void TimerThread::wake() { SetEvent(wake_.get()); }

void TimerThread::run() noexcept {
    use_real_pixels();
    Engine engine(clock_, input_, sink_, GetTickCount());
    const HANDLE handles[] = {exit_.get(), wake_.get(), timer_.get()};
    for (;;) {
        Inputs inputs;
        {
            const std::scoped_lock lock(mutex_);
            inputs = inputs_;
        }
        if (const auto sleep = engine.run(inputs.settings, inputs.manual_on)) {
            const LARGE_INTEGER due{.QuadPart = -(sleep->count() + 99) / 100};
            SetWaitableTimer(timer_.get(), &due, 0, nullptr, nullptr, FALSE);
        } else {
            CancelWaitableTimer(timer_.get());
        }

        switch (MsgWaitForMultipleObjectsEx(3, handles, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE)) {
            case WAIT_OBJECT_0:
                return;
            case WAIT_OBJECT_0 + 1:
                engine.notify();
                break;
            case WAIT_OBJECT_0 + 2:
                break;
            case WAIT_OBJECT_0 + 3: {
                // The thread has no windows, but the system may still post to it.
                MSG message;
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
                break;
            }
            default:
                Sleep(1000);  // should not happen; never spin
        }
    }
}

namespace {
enum class EventKind : WPARAM { status_changed, action_done, action_failed };
}

PostedEvent encode(const EngineEvent& event) {
    if (const auto* status = std::get_if<StatusChanged>(&event))
        return {static_cast<WPARAM>(EventKind::status_changed), static_cast<LPARAM>(status->status)};
    if (const auto* failed = std::get_if<ActionFailed>(&event))
        return {static_cast<WPARAM>(EventKind::action_failed), static_cast<LPARAM>(failed->code)};
    const auto& done = std::get<ActionDone>(event);
    const LPARAM key = done.key ? static_cast<LPARAM>(*done.key) + 1 : 0;
    return {static_cast<WPARAM>(EventKind::action_done), static_cast<LPARAM>(done.pixels) << 8 | key};
}

EngineEvent decode(PostedEvent event) {
    switch (static_cast<EventKind>(event.wparam)) {
        case EventKind::status_changed:
            return StatusChanged{static_cast<Status>(event.lparam)};
        case EventKind::action_failed:
            return ActionFailed{static_cast<ErrorCode>(event.lparam)};
        case EventKind::action_done:
            break;
    }
    ActionDone done{.pixels = event.lparam >> 8, .key = {}};
    if (const auto key = event.lparam & 0xFF) done.key = static_cast<Key>(key - 1);
    return done;
}

void PostingSink::publish(const EngineEvent& event) {
    const PostedEvent posted = encode(event);
    PostMessageW(window_, message_, posted.wparam, posted.lparam);
}

}  // namespace oa
