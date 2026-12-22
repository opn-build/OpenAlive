// Starting with Windows from the package of the Microsoft Store (ADR 0029).
#pragma once
#include "core/autostart.hpp"

namespace oa {

// With the values of Windows.ApplicationModel.StartupTaskState.
enum class StartupState { disabled, disabled_by_user, enabled, disabled_by_policy, enabled_by_policy };

// Of asking Windows to turn it on, which refuses if the user or a policy turned it off.
Result startup_result(StartupState state);

// The task of installer/msix/AppxManifest.xml. The user sees it in the settings of
// Windows, and what they turn off there only they can turn on again.
class StartupTask : public Autostart {
public:
    // Both wait up to 3 seconds for the answer.
    Result set(bool enabled) override;
    std::optional<bool> is_on() override;
};

}  // namespace oa
