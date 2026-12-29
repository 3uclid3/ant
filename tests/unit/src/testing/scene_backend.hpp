#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include <ant.testing/scene_error.hpp>
#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

class scene_backend
{
public:
    scene_backend(const schema& types, entity_registry& registry, catalog& tables);

    auto begin(std::size_t count) -> void;

    template<typename Component>
    auto attach(std::size_t owner, std::size_t value) -> void;

    template<typename Relation>
    auto link(std::size_t first, std::size_t second) -> void;

    auto build(std::span<entity> entities) -> void;

private:
    struct membership
    {
        std::size_t owner;
        const relation_end_meta* end;
        std::vector<std::size_t> partners;
    };

    auto add(std::size_t owner, const relation_end_meta& end, cardinality limit, std::size_t partner) -> void;

    const schema& _types;
    entity_registry& _registry;
    catalog& _tables;
    std::vector<std::vector<component_construct>> _rows;
    std::vector<membership> _memberships;
};

template<typename Component>
auto scene_backend::attach(std::size_t owner, std::size_t value) -> void
{
    if (!_types.is_defined<Component>())
    {
        throw testing::scene_error("scene component missing from schema");
    }
    _rows[owner].push_back(make_component_construct<Component>(_types.meta_of<Component>(), value));
}

template<typename Relation>
auto scene_backend::link(std::size_t first, std::size_t second) -> void
{
    if (!_types.is_defined<Relation>())
    {
        throw testing::scene_error("scene relation missing from schema");
    }
    const auto& relation = _types.meta_of<Relation>();
    add(first, relation.first, relation.second.cardinality, second);
    add(second, relation.second, relation.first.cardinality, first);
}

} // namespace ant::detail
