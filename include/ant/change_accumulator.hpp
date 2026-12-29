#pragma once

#include <concepts>
#include <utility>

#include <ant/detail/changeset/change.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/relation_vtable.hpp>
#include <ant/entity.hpp>
#include <ant/rel_traits.hpp>
#include <ant/schema.hpp>

namespace ant {

namespace detail {
class change_accumulator_consumer;
} // namespace detail

class change_accumulator
{
public:
    explicit change_accumulator(const ant::schema& schema);

    change_accumulator(const change_accumulator&) = delete;
    change_accumulator& operator=(const change_accumulator&) = delete;

    change_accumulator(change_accumulator&&) = default;
    change_accumulator& operator=(change_accumulator&& other) = default;

    [[nodiscard]] auto schema() const noexcept -> const ant::schema&;

    auto emplace_destroy(entity e) -> void;

    template<detail::component_type Component, typename... Args>
    auto emplace_attach(entity e, Args&&... args) -> void;

    template<detail::component_type Component>
    auto emplace_detach(entity e) -> void;

    template<typename Rel, typename FirstRole, typename SecondRole>
    requires detail::relation_role_pair<Rel, FirstRole, SecondRole>
    auto emplace_link(entity first, entity second) -> void;

    template<typename Rel, typename FirstRole, typename SecondRole>
    requires detail::relation_role_pair<Rel, FirstRole, SecondRole>
    auto emplace_unlink(entity first, entity second) -> void;

    template<detail::component_type Component, typename... Args>
    auto emplace_set(Args&&... args) -> void;

    template<detail::component_type Component>
    auto emplace_unset() -> void;

    auto empty() const noexcept -> bool;
    auto size() const noexcept -> std::size_t;

private:
    template<template<cardinality, cardinality> class Change, typename Rel, typename FirstRole, typename SecondRole>
    auto emplace_relation(entity first, entity second) -> void;

    const ant::schema* _schema;
    detail::vector<detail::change> _buffer;

    friend class detail::change_accumulator_consumer;
};

template<detail::component_type Component, typename... Args>
auto change_accumulator::emplace_attach(entity e, Args&&... args) -> void
{
    _buffer.emplace_back(detail::attach_change{.entity = e, .ctor = detail::make_component_construct<Component>(_schema->meta_of<Component>(), std::forward<Args>(args)...)});
}

template<detail::component_type Component>
auto change_accumulator::emplace_detach(entity e) -> void
{
    _buffer.emplace_back(detail::detach_change{.entity = e, .meta = &_schema->meta_of<Component>()});
}

template<typename Rel, typename FirstRole, typename SecondRole>
requires detail::relation_role_pair<Rel, FirstRole, SecondRole>
auto change_accumulator::emplace_link(entity first, entity second) -> void
{
    emplace_relation<detail::link_change, Rel, FirstRole, SecondRole>(first, second);
}

template<typename Rel, typename FirstRole, typename SecondRole>
requires detail::relation_role_pair<Rel, FirstRole, SecondRole>
auto change_accumulator::emplace_unlink(entity first, entity second) -> void
{
    emplace_relation<detail::unlink_change, Rel, FirstRole, SecondRole>(first, second);
}

template<detail::component_type Component, typename... Args>
auto change_accumulator::emplace_set(Args&&... args) -> void
{
    _buffer.emplace_back(detail::set_change{.ctor = detail::make_component_construct<Component>(_schema->meta_of<Component>(), std::forward<Args>(args)...)});
}

template<detail::component_type Component>
auto change_accumulator::emplace_unset() -> void
{
    _buffer.emplace_back(detail::unset_change{.meta = &_schema->meta_of<Component>()});
}

template<template<cardinality, cardinality> class Change, typename Rel, typename FirstRole, typename SecondRole>
auto change_accumulator::emplace_relation(entity first, entity second) -> void
{
    using traits = rel_traits<Rel>;
    ANT_ASSERT(first != second);

    if constexpr (std::same_as<FirstRole, typename traits::second::role>)
    {
        std::swap(first, second);
    }

    using change = Change<traits::first::cardinality, traits::second::cardinality>;
    _buffer.emplace_back(change{first, second, &_schema->meta_of<Rel>()});
}

} // namespace ant
