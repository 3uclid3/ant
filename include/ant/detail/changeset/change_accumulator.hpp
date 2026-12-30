#pragma once

#include <concepts>
#include <utility>

#include <ant/concepts.hpp>
#include <ant/detail/changeset/change.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/relation_vtable.hpp>
#include <ant/entity.hpp>
#include <ant/relation_traits.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

class change_accumulator
{
public:
    using iterator = vector<change>::iterator;
    using const_iterator = vector<change>::const_iterator;

    explicit change_accumulator(const ant::schema& schema) noexcept;

    change_accumulator(const change_accumulator&) = delete;
    change_accumulator& operator=(const change_accumulator&) = delete;

    change_accumulator(change_accumulator&&) = default;
    change_accumulator& operator=(change_accumulator&& other) = default;

    [[nodiscard]] auto schema() const noexcept -> const ant::schema&;

    auto emplace_destroy(entity e) -> void;

    template<component Component, typename... Args>
    auto emplace_attach(entity e, Args&&... args) -> void;

    template<component Component>
    auto emplace_detach(entity e) -> void;

    template<typename Relation, typename FirstRole, typename SecondRole>
    requires relation_role_pair<Relation, FirstRole, SecondRole>
    auto emplace_link(entity first, entity second) -> void;

    template<typename Relation, typename FirstRole, typename SecondRole>
    requires relation_role_pair<Relation, FirstRole, SecondRole>
    auto emplace_unlink(entity first, entity second) -> void;

    template<component Component, typename... Args>
    auto emplace_set(Args&&... args) -> void;

    template<component Component>
    auto emplace_unset() -> void;

    auto empty() const noexcept -> bool;
    auto size() const noexcept -> std::size_t;
    auto begin() noexcept -> iterator;
    auto end() noexcept -> iterator;
    auto begin() const noexcept -> const_iterator;
    auto end() const noexcept -> const_iterator;
    auto clear() noexcept -> void;

private:
    template<typename Change, typename Relation, typename FirstRole>
    auto emplace_relation(entity first, entity second) -> void;

    const ant::schema* _schema;
    vector<change> _buffer;
};

template<component Component, typename... Args>
auto change_accumulator::emplace_attach(entity e, Args&&... args) -> void
{
    _buffer.emplace_back(attach_change{.entity = e, .ctor = make_component_construct<Component>(_schema->meta_of<Component>(), std::forward<Args>(args)...)});
}

template<component Component>
auto change_accumulator::emplace_detach(entity e) -> void
{
    _buffer.emplace_back(detach_change{.entity = e, .meta = &_schema->meta_of<Component>()});
}

template<typename Relation, typename FirstRole, typename SecondRole>
requires relation_role_pair<Relation, FirstRole, SecondRole>
auto change_accumulator::emplace_link(entity first, entity second) -> void
{
    using traits = relation_traits<Relation>;
    using change = link_change<traits::first::cardinality, traits::second::cardinality>;
    emplace_relation<change, Relation, FirstRole>(first, second);
}

template<typename Relation, typename FirstRole, typename SecondRole>
requires relation_role_pair<Relation, FirstRole, SecondRole>
auto change_accumulator::emplace_unlink(entity first, entity second) -> void
{
    emplace_relation<unlink_change, Relation, FirstRole>(first, second);
}

template<component Component, typename... Args>
auto change_accumulator::emplace_set(Args&&... args) -> void
{
    _buffer.emplace_back(set_change{.ctor = make_component_construct<Component>(_schema->meta_of<Component>(), std::forward<Args>(args)...)});
}

template<component Component>
auto change_accumulator::emplace_unset() -> void
{
    _buffer.emplace_back(unset_change{.meta = &_schema->meta_of<Component>()});
}

template<typename Change, typename Relation, typename FirstRole>
auto change_accumulator::emplace_relation(entity first, entity second) -> void
{
    ANT_ASSERT(first != second);

    if constexpr (std::same_as<FirstRole, typename relation_traits<Relation>::second::role>)
    {
        std::swap(first, second);
    }

    _buffer.emplace_back(Change{first, second, &_schema->meta_of<Relation>()});
}

} // namespace ant::detail
