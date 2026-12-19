#pragma once
#include <cstdint>
#include <expected>

namespace oa {

using ErrorCode = std::uint32_t;  // of the system, 0 if it gave none
using Result = std::expected<void, ErrorCode>;

}  // namespace oa
