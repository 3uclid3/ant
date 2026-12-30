#pragma once

#include <ant/component/component_index.hpp>
#include <ant/detail/relation/relation_vtable.hpp>
#include <ant/rel.hpp>
#include <ant/relation/relation_end.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation/relation_name.hpp>

namespace ant {

struct relation_end_meta
{
    using vtable_type = detail::relation_end_vtable;

    vtable_type vtable;
    ant::cardinality cardinality;
    component_index relation_member;
};

struct relation_meta
{
    constexpr auto end(relation_end end) const noexcept -> const relation_end_meta&;
    constexpr auto end(relation_end end) noexcept -> relation_end_meta&;
    constexpr auto end_from_relation_member(component_index index) const noexcept -> const relation_end_meta&;
    constexpr auto end_from_relation_member(component_index index) noexcept -> relation_end_meta&;

    constexpr auto opposite_end(relation_end end) const noexcept -> const relation_end_meta&;
    constexpr auto opposite_end(relation_end end) noexcept -> relation_end_meta&;
    constexpr auto opposite_end_from_relation_member(component_index index) const noexcept -> const relation_end_meta&;
    constexpr auto opposite_end_from_relation_member(component_index index) noexcept -> relation_end_meta&;

    relation_index index{0};
    relation_end_meta first;
    relation_end_meta second;
#if ANT_RELATION_NAME_ENABLED
    std::string_view name{};
#endif
};

constexpr auto relation_meta::end(relation_end end) const noexcept -> const relation_end_meta&
{
    return end == relation_end::first ? first : second;
}

constexpr auto relation_meta::end(relation_end end) noexcept -> relation_end_meta&
{
    return end == relation_end::first ? first : second;
}

constexpr auto relation_meta::end_from_relation_member(component_index index) const noexcept -> const relation_end_meta&
{
    return index == first.relation_member ? first : second;
}

constexpr auto relation_meta::end_from_relation_member(component_index index) noexcept -> relation_end_meta&
{
    return index == first.relation_member ? first : second;
}

constexpr auto relation_meta::opposite_end(relation_end end) const noexcept -> const relation_end_meta&
{
    return end == relation_end::first ? second : first;
}

constexpr auto relation_meta::opposite_end(relation_end end) noexcept -> relation_end_meta&
{
    return end == relation_end::first ? second : first;
}

constexpr auto relation_meta::opposite_end_from_relation_member(component_index index) const noexcept -> const relation_end_meta&
{
    return index == first.relation_member ? second : first;
}

constexpr auto relation_meta::opposite_end_from_relation_member(component_index index) noexcept -> relation_end_meta&
{
    return index == first.relation_member ? second : first;
}

} // namespace ant
