#pragma once
#include "freecam_fast_runtime.hpp"

namespace dq9::freecam::generated {
inline constexpr auto kSelectorProjection = [] {
    std::array<std::uint32_t, fast::metadata::kActionCount> result{};
    for (std::uint16_t id = 0; id < result.size(); ++id)
        result[id] = fast::metadata::SelectorProjection(id);
    return result;
}();
}
