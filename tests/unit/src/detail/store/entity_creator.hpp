#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <span>
#include <type_traits>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant/component/component_bitset.hpp>
#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/rel_member.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

class entity_creator
{
public:
    entity_creator(const schema& schema, entity_registry& entity_registry, catalog& catalog);

    template<std::size_t... Cs>
    requires(sizeof...(Cs) > 0)
    [[nodiscard]] auto create_entity() -> entity;

    template<std::size_t... Cs, typename... Args>
    requires(sizeof...(Cs) > 0 && sizeof...(Cs) == sizeof...(Args) && (std::convertible_to<Args, std::size_t> && ...))
    [[nodiscard]] auto create_entity(Args... values) -> entity;

    template<std::size_t... Cs>
    requires(sizeof...(Cs) > 1)
    [[nodiscard]] auto create_entity(std::size_t value) -> entity;

    template<std::size_t... Cs, typename... Rel, typename... Role>
    requires(sizeof...(Rel) > 0)
    [[nodiscard]] auto create_entity(rel_member<Rel, Role>... members) -> entity;

    template<typename Rel, typename FirstRole, typename SecondRole>
    auto link(entity first, entity second) -> void;

private:
    const schema& _schema;
    entity_registry& _entity_registry;
    catalog& _catalog;
};

inline entity_creator::entity_creator(const schema& schema, entity_registry& entity_registry, catalog& catalog)
    : _schema(schema)
    , _entity_registry(entity_registry)
    , _catalog(catalog)
{
}

template<std::size_t... Cs>
requires(sizeof...(Cs) > 0)
[[nodiscard]] auto entity_creator::create_entity() -> entity
{
    const entity e = _entity_registry.create();

    const std::size_t table = _catalog.ensure_of(component_bitset_of<testing::component<Cs>...>());
    const std::size_t row = _catalog.at(table).insert(e);
    _entity_registry.relocate(e, {.table = table, .row = row});

    return e;
}

template<std::size_t... Cs, typename... Args>
requires(sizeof...(Cs) > 0 && sizeof...(Cs) == sizeof...(Args) && (std::convertible_to<Args, std::size_t> && ...))
[[nodiscard]] auto entity_creator::create_entity(Args... values) -> entity
{
    vector<component_construct> components;
    components.reserve(sizeof...(Cs));
    (components.emplace_back(make_component_construct<testing::component<Cs>>(_schema.meta_of<testing::component<Cs>>(), static_cast<std::size_t>(values))), ...);

    const entity e = _entity_registry.create();

    const std::size_t table = _catalog.ensure_of(component_bitset_of<testing::component<Cs>...>());
    const std::size_t row = _catalog.at(table).insert(e, std::span(components));
    _entity_registry.relocate(e, {.table = table, .row = row});

    return e;
}

template<std::size_t... Cs>
requires(sizeof...(Cs) > 1)
[[nodiscard]] auto entity_creator::create_entity(std::size_t value) -> entity
{
    vector<component_construct> components;
    components.reserve(sizeof...(Cs));
    (components.emplace_back(make_component_construct<testing::component<Cs>>(_schema.meta_of<testing::component<Cs>>(), value)), ...);

    const entity e = _entity_registry.create();

    const std::size_t table = _catalog.ensure_of(component_bitset_of<testing::component<Cs>...>());
    const std::size_t row = _catalog.at(table).insert(e, std::span(components));
    _entity_registry.relocate(e, {.table = table, .row = row});

    return e;
}

template<std::size_t... Cs, typename... Rel, typename... Role>
requires(sizeof...(Rel) > 0)
[[nodiscard]] auto entity_creator::create_entity(rel_member<Rel, Role>... members) -> entity
{
    vector<component_construct> components;
    components.reserve(sizeof...(Cs) + sizeof...(Rel));
    (components.emplace_back(make_component_construct<testing::component<Cs>>(_schema.meta_of<testing::component<Cs>>())), ...);
    (components.emplace_back(make_component_construct<rel_member<Rel, Role>>(_schema.meta_of<rel_member<Rel, Role>>(), std::move(members))), ...);
    std::ranges::sort(components, {}, [](const component_construct& component) { return component.meta->index; });

    const entity e = _entity_registry.create();
    const std::size_t table = _catalog.ensure_of(component_bitset_of<testing::component<Cs>..., rel_member<Rel, Role>...>());
    const std::size_t row = _catalog.at(table).insert(e, std::span(components));
    _entity_registry.relocate(e, {.table = table, .row = row});
    return e;
}

template<typename Rel, typename FirstRole, typename SecondRole>
auto entity_creator::link(entity first, entity second) -> void
{
    static_assert(is_rel_v<Rel>);
    static_assert(!std::same_as<FirstRole, SecondRole>);
    static_assert(std::same_as<FirstRole, typename rel_traits<Rel>::first::role> || std::same_as<FirstRole, typename rel_traits<Rel>::second::role>);
    static_assert(std::same_as<SecondRole, typename rel_traits<Rel>::first::role> || std::same_as<SecondRole, typename rel_traits<Rel>::second::role>);
    ANT_ASSERT(first != second);

    const auto first_location = _entity_registry.locate(first);
    const auto second_location = _entity_registry.locate(second);
    auto& first_table = _catalog.at(first_location.table);
    auto& second_table = _catalog.at(second_location.table);
    using first_member = rel_member<Rel, FirstRole>;
    using second_member = rel_member<Rel, SecondRole>;
    ANT_ASSERT(first_table.column_of<first_member>() != table::npos);
    ANT_ASSERT(second_table.column_of<second_member>() != table::npos);
    auto& first_related = first_table.at<first_member>(first_location.row).related;
    auto& second_related = second_table.at<second_member>(second_location.row).related;

    // Check both single endpoints before modifying either side.
    if constexpr (rel_traits<Rel>::template opposite_end<FirstRole>::cardinality == cardinality::one)
    {
        ANT_ASSERT(first_related == entity_traits::invalid() || first_related == second);
    }
    if constexpr (rel_traits<Rel>::template opposite_end<SecondRole>::cardinality == cardinality::one)
    {
        ANT_ASSERT(second_related == entity_traits::invalid() || second_related == first);
    }

    const auto add = [](auto& related, entity other) {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(related)>, entity>)
        {
            related = other;
        }
        else if (std::ranges::find(related, other) == related.end())
        {
            related.push_back(other);
        }
    };
    add(first_related, second);
    add(second_related, first);
}

} // namespace ant::detail
