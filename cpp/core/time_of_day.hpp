#pragma once
#include <optional>
#include <string_view>

namespace oa {

inline constexpr int kMinutesPerDay = 24 * 60;

// Minutes since midnight. Accepts the same loose forms as v1.3.0.
std::optional<int> parse_time(std::string_view text);

}  // namespace oa
