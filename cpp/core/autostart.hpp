#pragma once
#include "core/result.hpp"

#include <optional>

namespace oa {

// Interface to starting with Windows.
class Autostart {
public:
    virtual ~Autostart() = default;
    virtual Result set(bool enabled) = 0;
    // What Windows has now, if it can tell. The Run entry does not: there the settings
    // of the app decide, as in v1.3.0.
    virtual std::optional<bool> is_on() { return {}; }
};

}  // namespace oa
