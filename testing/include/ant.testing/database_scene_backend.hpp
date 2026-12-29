#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include <ant/database.hpp>

namespace ant::testing {

class database_scene_backend
{
public:
    explicit database_scene_backend(database& db);
    auto begin(std::size_t count) -> void;

    template<typename Component>
    auto attach(std::size_t owner, std::size_t value) -> void;

    template<typename Relation>
    auto link(std::size_t first, std::size_t second) -> void;

    auto build(std::span<entity> handles) -> void;

private:
    database& _db;
    change_accumulator _changes;
    std::vector<entity> _entities;
};

template<typename Component>
auto database_scene_backend::attach(std::size_t owner, std::size_t value) -> void
{
    _db.execute(
        [&](changeset_of<ant::attach<Component>> cs) {
            cs.template attach<Component>(_entities[owner], value);
        },
        _changes);
}

template<typename Relation>
auto database_scene_backend::link(std::size_t first, std::size_t second) -> void
{
    _db.execute(
        [&](changeset_of<ant::link<Relation>> cs) {
            cs.template link<Relation, typename Relation::first_role, typename Relation::second_role>(_entities[first], _entities[second]);
        },
        _changes);
}

} // namespace ant::testing
