#pragma once

#include <limits>

#include <ant/detail/relation/relation_index.hpp>

namespace ant {

using relation_index = detail::relation_index;

inline constexpr relation_index relation_npos = std::numeric_limits<relation_index>::max();

template<typename T>
[[nodiscard]] auto relation_index_of() noexcept -> relation_index;

template<typename T>
auto relation_index_of() noexcept -> relation_index
{
    static relation_index index = detail::next_relation_index();
    return index;
}

} // namespace ant
