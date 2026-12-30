#pragma once

#include <ant/detail/core/type_indexer.hpp>

namespace ant::detail {

using relation_indexer = basic_type_indexer<struct relation_index_tag>;

} // namespace ant::detail

namespace ant {

using relation_index = detail::relation_indexer::index_type;

inline constexpr relation_index relation_npos = detail::relation_indexer::npos;

template<typename T>
[[nodiscard]] auto relation_index_of() noexcept -> relation_index;

template<typename T>
auto relation_index_of() noexcept -> relation_index
{
    return detail::relation_indexer::get<T>();
}

} // namespace ant
