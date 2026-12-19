// The thread that runs the engine. It sleeps until the next useful moment.
#pragma once
#include "core/engine.hpp"
#include "platform/windows.hpp"

#include <mutex>
#include <thread>

namespace oa {

class TimerThread {
public:
    struct Inputs {
        Settings settings;
        bool manual_on = false;
    };

    // The clock, input and sink are used only from the new thread while it runs.
    TimerThread(Clock& clock, Input& input, EventSink& sink, Inputs inputs);
    // Waits for an action in progress.
    ~TimerThread();
    TimerThread(const TimerThread&) = delete;
    TimerThread& operator=(const TimerThread&) = delete;

    // Replaces the settings and the switch.
    void publish(Inputs inputs);
    // The system clock or the session changed, or the PC resumed.
    void wake();

private:
    void run() noexcept;

    Clock& clock_;
    Input& input_;
    EventSink& sink_;
    std::mutex mutex_;
    Inputs inputs_;  // guarded by mutex_
    Handle timer_;
    Handle wake_;
    Handle exit_;
    std::thread thread_;  // last: it uses everything above
};

// Engine events as window messages, which is how they reach the UI thread.

struct PostedEvent {
    WPARAM wparam;
    LPARAM lparam;
};
PostedEvent encode(const EngineEvent& event);
EngineEvent decode(PostedEvent event);

class PostingSink : public EventSink {
public:
    PostingSink(HWND window, UINT message) : window_(window), message_(message) {}
    void publish(const EngineEvent& event) override;

private:
    HWND window_;
    UINT message_;
};

}  // namespace oa
