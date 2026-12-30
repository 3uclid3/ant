#pragma once

#include <meta>
#include <span>
#include <string_view>

#include <ant/concepts.hpp>
#include <ant/detail/relation/relation_member.hpp>
#include <ant/entity.hpp>
#include <ant/inspector.hpp>
#include <ant/reflection/relation.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation_traits.hpp>

namespace ant::reflection::detail {

struct relation_vtable
{
    struct endpoint
    {
        relation::endpoint descriptor;
        std::span<const entity> (*read)(const inspector&, entity) noexcept;
    };

    relation_index index;
    std::string_view name;
    endpoint first;
    endpoint second;

    [[nodiscard]] auto end(relation_end role) const noexcept -> const endpoint&;
};

template<ant::relation T, typename End>
consteval auto make_endpoint() -> relation_vtable::endpoint;

template<ant::relation T>
auto relation_vtable_of() noexcept -> const relation_vtable&;

inline auto relation_vtable::end(relation_end role) const noexcept -> const endpoint&
{
    return role == relation_end::first ? first : second;
}

template<ant::relation T, typename End>
consteval auto make_endpoint() -> relation_vtable::endpoint
{
    using role = typename End::role;
    return {
        .descriptor = {std::meta::display_string_of(std::meta::dealias(^^role)), End::cardinality},
        .read = [](const inspector& inspect, entity e) noexcept -> std::span<const entity> {
            const auto* member = inspect.get<ant::detail::relation_member<T, role>>(e);
            if (!member)
            {
                return {};
            }
            if constexpr (relation_traits<T>::template opposite_end<role>::cardinality == cardinality::one)
            {
                return {&member->related, 1};
            }
            else
            {
                return member->related;
            }
        },
    };
}

template<ant::relation T>
auto relation_vtable_of() noexcept -> const relation_vtable&
{
    using traits = relation_traits<T>;
    static const relation_vtable vtable{
        .index = relation_indexer::get<T>(),
        .name = std::meta::display_string_of(^^T),
        .first = make_endpoint<T, typename traits::first>(),
        .second = make_endpoint<T, typename traits::second>(),
    };
    return vtable;
}

} // namespace ant::reflection::detail
