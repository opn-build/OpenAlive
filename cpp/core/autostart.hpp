#pragma once
#include "core/result.hpp"

namespace oa {

// Interface to starting with Windows.
class Autostart {
public:
    virtual ~Autostart() = default;
    virtual Result set(bool enabled) = 0;
};

}  // namespace oa
