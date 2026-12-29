#pragma once

#include <ant/component/component_bitset.hpp>
#include <ant/detail/changeset/change.hpp>
#include <ant/detail/changeset/coalesced_change.hpp>
#include <ant/detail/core/containers.hpp>

namespace ant {

class schema;
class change_accumulator;

namespace detail {

class catalog;
class entity_registry;

class change_coalescer
{
public:
    change_coalescer(const schema& schema, entity_registry& entity_registry, catalog& catalog);

    auto consume(change_accumulator& accumulator) -> void;
    auto coalesce() -> coalesced_changes;

private:
    struct coalescing_entity
    {
        component_bitset detach_components;
        component_bitset attach_components;
        vector<component_construct> attach_component_ctors;
    };

    auto consume_change(destroy_change& change) -> void;
    auto consume_change(attach_change& change) -> void;
    auto consume_change(detach_change& change) -> void;
    auto consume_change(link_one_to_one_change& change) -> void;
    auto consume_change(link_one_to_many_change& change) -> void;
    auto consume_change(link_many_to_one_change& change) -> void;
    auto consume_change(link_many_to_many_change& change) -> void;
    auto consume_change(unlink_one_to_one_change& change) -> void;
    auto consume_change(unlink_one_to_many_change& change) -> void;
    auto consume_change(unlink_many_to_one_change& change) -> void;
    auto consume_change(unlink_many_to_many_change& change) -> void;
    auto consume_change(set_change& change) -> void;
    auto consume_change(unset_change& change) -> void;

    auto coalesce_destroy_entity_relations() -> void;
    auto coalesce_one_to_one_relations() -> void;
    auto coalesce_relations() -> void;
    auto coalesce_entities() -> void;

    auto ensure_entity(entity entity) -> coalescing_entity&;

    auto is_being_destroyed(entity entity) const noexcept -> bool;
    auto is_being_destroyed(entity first, entity second) const noexcept -> bool;

private:
    const schema& _schema;
    entity_registry& _entity_registry;
    catalog& _catalog;

    coalesced_changes _changes;
    unordered_map<entity, coalescing_entity> _changing_entities;
    vector<link_one_to_one_change> _link_one_to_one_changes;
    vector<unlink_one_to_one_change> _unlink_one_to_one_changes;
};

} // namespace detail
} // namespace ant
