#pragma once

#include <span>

#include <ant/component/component_bitset.hpp>
#include <ant/detail/changeset/change.hpp>
#include <ant/detail/changeset/coalesced_change.hpp>
#include <ant/detail/core/containers.hpp>

namespace ant {

struct relation_end_meta;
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
    using entity_pair = std::pair<entity, entity>;

    struct entity_pair_hash
    {
        auto operator()(const entity_pair& pair) const noexcept -> std::size_t;
    };

    struct coalescing_entity
    {
        component_bitset detach_components;
        component_bitset attach_components;
        vector<component_construct> attach_component_ctors;
    };

    struct coalescing_link_relation_one_to_one
    {
        unordered_map<entity, entity> link_first_to_second;
        unordered_map<entity, entity> link_second_to_first;
    };

    using coalescing_link_relation_many_to_many = unordered_set<entity_pair, entity_pair_hash>;

    // For either declaration order, the parent is the one role and the child is the many role.
    struct coalescing_link_relation_one_many
    {
        unordered_map<entity, vector<entity>> children_by_parent;
        unordered_set<entity> claimed_children;
    };

    struct coalescing_relation
    {
        using link_type = std::variant<
            std::monostate,
            coalescing_link_relation_one_to_one,
            coalescing_link_relation_many_to_many,
            coalescing_link_relation_one_many>;
        using unlink_type = unordered_set<entity_pair, entity_pair_hash>;

        template<typename T>
        auto links_as() -> T&;

        template<typename T>
        auto links_if() const noexcept -> const T*;

        template<typename T>
        auto links_if() noexcept -> T*;

        link_type links;
        unlink_type unlinks;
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

    auto consume_one_many_link(relation_index index, entity parent, entity child) -> void;
    auto consume_unlink(relation_index index, entity first, entity second) -> void;

    auto coalesce_destroy_entity_relations() -> void;
    auto coalesce_one_to_one_relations() -> void;
    auto coalesce_one_many_relations() -> void;
    auto coalesce_many_to_many_relations() -> void;
    auto coalesce_relations() -> void;
    auto coalesce_entities() -> void;

    auto insert_many_end(entity owner, const relation_end_meta& end, std::span<const entity> partners) -> void;
    auto ensure_entity(entity entity) -> coalescing_entity&;
    auto ensure_many_end_change(entity owner, const relation_end_meta& end) -> coalesced_relation_many_end_change&;

    auto is_being_destroyed(entity entity) const noexcept -> bool;
    auto is_being_destroyed(entity first, entity second) const noexcept -> bool;

private:
    const schema& _schema;
    entity_registry& _entity_registry;
    catalog& _catalog;

    unordered_map<entity, coalescing_entity> _changing_entities;
    unordered_map<relation_index, coalescing_relation> _changing_relations;

    coalesced_changes _changes;
};

} // namespace detail
} // namespace ant
