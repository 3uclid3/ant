#pragma once

#include <limits>

#include <ant/detail/component/component_index.hpp>
#include <ant/detail/type_traits/rel_traits_impl.hpp>

namespace ant {

using component_index = detail::component_index;

inline constexpr component_index component_npos = std::numeric_limits<component_index>::max();

template<detail::storage_component_type T>
[[nodiscard]] auto component_index_of() noexcept -> component_index
{
    static component_index index = detail::next_component_index();
    return index;
}

} // namespace ant
