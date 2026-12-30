#pragma once

#include <ant/detail/relation/relation_member.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation/relation_meta.hpp>
#include <ant/relation_traits.hpp>

namespace ant::detail {

template<typename T>
[[nodiscard]] auto make_relation_meta() noexcept -> relation_meta;

template<typename T>
auto make_relation_meta() noexcept -> relation_meta
{
    using first = typename relation_traits<T>::first;
    using second = typename relation_traits<T>::second;

    return relation_meta{
        .index = relation_indexer::get<T>(),
        .first = relation_end_meta{
            .vtable = relation_end_vtable_of<T, typename first::role>(),
            .cardinality = first::cardinality,
            .relation_member = component_indexer::get<relation_member<T, typename first::role>>(),
        },
        .second = relation_end_meta{
            .vtable = relation_end_vtable_of<T, typename second::role>(),
            .cardinality = second::cardinality,
            .relation_member = component_indexer::get<relation_member<T, typename second::role>>(),
        },
#if ANT_RELATION_NAME_ENABLED
        .name = relation_name_of<T>()
#endif
    };
}

} // namespace ant::detail
