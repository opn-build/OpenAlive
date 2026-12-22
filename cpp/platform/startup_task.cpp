#include "platform/startup_task.hpp"

#include "platform/windows.hpp"

#include <roapi.h>
#include <windows.applicationmodel.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>

#include <atomic>
#include <mutex>
#include <system_error>
#include <thread>

namespace oa {
namespace {

namespace model = ABI::Windows::ApplicationModel;
using ABI::Windows::Foundation::IAsyncOperation;
using ABI::Windows::Foundation::IAsyncOperationCompletedHandler;
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HStringReference;

constexpr wchar_t kTask[] = L"OpenAliveStartup";  // the TaskId of AppxManifest.xml
constexpr DWORD kPatience = 3'000;

static_assert(static_cast<int>(StartupState::disabled_by_user) == model::StartupTaskState_DisabledByUser);
static_assert(static_cast<int>(StartupState::enabled) == model::StartupTaskState_Enabled);
static_assert(static_cast<int>(StartupState::disabled_by_policy) == model::StartupTaskState_DisabledByPolicy);
static_assert(static_cast<int>(StartupState::enabled_by_policy) == model::StartupTaskState_EnabledByPolicy);

// Runs in the thread of below, which may wait as long as it takes.
template <class T, class Value>
HRESULT wait(IAsyncOperation<T>* operation, Value* value) {
    const std::shared_ptr<void> done(CreateEventW(nullptr, TRUE, FALSE, nullptr), [](HANDLE event) { if (event) CloseHandle(event); });
    if (!done) return HRESULT_FROM_WIN32(GetLastError());
    const auto handler = Callback<IAsyncOperationCompletedHandler<T>>([done](IAsyncOperation<T>*, AsyncStatus) {
        SetEvent(done.get());
        return S_OK;
    });
    if (!handler) return E_OUTOFMEMORY;
    if (const HRESULT result = operation->put_Completed(handler.Get()); FAILED(result)) return result;
    WaitForSingleObject(done.get(), INFINITE);
    return operation->GetResults(value);
}

enum class Order { read, turn_on, turn_off };

using Found = std::expected<StartupState, ErrorCode>;

struct Answer {
    Handle ready{require(CreateEventW(nullptr, TRUE, FALSE, nullptr))};
    std::mutex mutex;
    Found found;  // guarded by mutex
    std::atomic<bool> abandoned = false;  // nobody waits for it: too late to change anything
};

HRESULT carry_out(Order order, const Answer& answer, model::StartupTaskState& state) {
    ComPtr<model::IStartupTaskStatics> tasks;
    HRESULT result = RoGetActivationFactory(HStringReference(RuntimeClass_Windows_ApplicationModel_StartupTask).Get(), IID_PPV_ARGS(&tasks));
    if (FAILED(result)) return result;
    ComPtr<IAsyncOperation<model::StartupTask*>> finding;
    if (FAILED(result = tasks->GetAsync(HStringReference(kTask).Get(), &finding))) return result;
    ComPtr<model::IStartupTask> task;
    if (FAILED(result = wait(finding.Get(), task.GetAddressOf()))) return result;
    if (order == Order::read) return task->get_State(&state);
    // The user was already told that it failed, and may have asked for something else since.
    if (answer.abandoned) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    if (order == Order::turn_off) return task->Disable();
    ComPtr<IAsyncOperation<model::StartupTaskState>> enabling;
    if (FAILED(result = task->RequestEnableAsync(&enabling))) return result;
    return wait(enabling.Get(), &state);
}

Found carry_out_in_this_thread(Order order, const Answer& answer) {
    HRESULT result = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(result)) return std::unexpected(static_cast<ErrorCode>(result));
    model::StartupTaskState state = model::StartupTaskState_Disabled;
    result = carry_out(order, answer, state);
    RoUninitialize();
    if (FAILED(result)) return std::unexpected(static_cast<ErrorCode>(result));
    return static_cast<StartupState>(state);
}

// In another thread, because the one of the windows must not wait without a limit. It
// owns all it uses, so it can end later.
Found ask(Order order) {
    try {
        const auto answer = std::make_shared<Answer>();
        std::thread([answer, order] {
            const Found found = carry_out_in_this_thread(order, *answer);
            {
                const std::lock_guard lock(answer->mutex);
                answer->found = found;
            }
            SetEvent(answer->ready.get());
        }).detach();
        if (WaitForSingleObject(answer->ready.get(), kPatience) != WAIT_OBJECT_0) {
            answer->abandoned = true;
            return std::unexpected<ErrorCode>(ERROR_TIMEOUT);
        }
        const std::lock_guard lock(answer->mutex);
        return answer->found;
    } catch (const std::system_error& error) {
        return std::unexpected(static_cast<ErrorCode>(error.code().value()));
    }
}

}  // namespace

Result startup_result(StartupState state) {
    if (state == StartupState::enabled || state == StartupState::enabled_by_policy) return {};
    return std::unexpected<ErrorCode>(ERROR_ACCESS_DENIED);
}

Result StartupTask::set(bool enabled) {
    const Found found = ask(enabled ? Order::turn_on : Order::turn_off);
    if (!found) return std::unexpected(found.error());
    return enabled ? startup_result(*found) : Result{};
}

std::optional<bool> StartupTask::is_on() {
    const Found found = ask(Order::read);
    if (!found) return {};
    return startup_result(*found).has_value();
}

}  // namespace oa
