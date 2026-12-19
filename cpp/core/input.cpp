#include "core/input.hpp"

namespace oa {

std::optional<Key> find_key(std::string_view name) {
    for (std::size_t i = 0; i < kKeyNames.size(); ++i) {
        if (kKeyNames[i] == name) return static_cast<Key>(i);
    }
    return {};
}

}  // namespace oa
