#pragma once

#include <ant/detail/relation/rel_member.hpp>
#include <ant/rel_traits.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation/relation_meta.hpp>

namespace ant::detail {

template<typename T>
[[nodiscard]] auto make_relation_meta() noexcept -> relation_meta;

template<typename T>
auto make_relation_meta() noexcept -> relation_meta
{
    using first = typename rel_traits<T>::first;
    using second = typename rel_traits<T>::second;

    return relation_meta{
        .index = relation_index_of<T>(),
        .first = relation_end_meta{
            .vtable = relation_end_vtable_of<T, typename first::role>(),
            .cardinality = first::cardinality,
            .rel_member = component_index_of<rel_member<T, typename first::role>>(),
        },
        .second = relation_end_meta{
            .vtable = relation_end_vtable_of<T, typename second::role>(),
            .cardinality = second::cardinality,
            .rel_member = component_index_of<rel_member<T, typename second::role>>(),
        },
#if ANT_RELATION_NAME_ENABLED
        .name = relation_name_of<T>()
#endif
    };
}

} // namespace ant::detail
