#pragma once

#include <ant/concepts.hpp>
#include <ant/detail/core/type_indexer.hpp>

namespace ant::detail {

using component_indexer = basic_type_indexer<struct component_index_tag>;

} // namespace ant::detail

namespace ant {

using component_index = detail::component_indexer::index_type;

inline constexpr component_index component_npos = detail::component_indexer::npos;

template<component T>
[[nodiscard]] auto component_index_of() noexcept -> component_index;

template<component T>
auto component_index_of() noexcept -> component_index
{
    return detail::component_indexer::get<T>();
}

} // namespace ant
