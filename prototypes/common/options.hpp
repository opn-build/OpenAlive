#pragma once
#include "timing.hpp"

#include <optional>
#include <string>

namespace oa {

enum class ThemeChoice { system, light, dark };

// Command line only: the prototype never reads or writes config.json.
struct Options {
    bool active = false;
    bool close_exits = false;
    bool ignore_idle = false;
    bool high_contrast = false;
    bool no_undocumented = false;
    bool software_rendering = false;
    bool test_hooks = false;
    ThemeChoice theme = ThemeChoice::system;
    int interval_seconds = 30;
    std::optional<WorkHours> work;
    std::wstring trace_path;
};

// Empty if an argument is not valid.
std::optional<Options> parse_options();

}  // namespace oa
