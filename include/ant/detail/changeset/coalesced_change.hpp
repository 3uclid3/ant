#pragma once

#include <span>

#include <ant/component/component_bitset.hpp>
#include <ant/detail/changeset/change.hpp>
#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/store/entity_location.hpp>
#include <ant/entity.hpp>
#include <ant/relation/relation_index.hpp>

namespace ant::detail {

class table;

struct coalesced_destroy_entity_change
{
    ant::entity entity;
    component_bitset logical_detach_components;
};

struct coalesced_entity_change
{
    ant::entity entity;
    std::size_t new_table_index;
    vector<component_construct> ctors;
    component_bitset logical_attach_components;
    component_bitset logical_detach_components;
};

using update_relation_fn = void (*)(table&, std::size_t, std::span<const entity>, std::span<const entity>);

struct coalesced_relation_one_end_change
{
    component_index relation_member;
    entity owner;

    entity partner;
    update_relation_fn update;
};

struct coalesced_relation_many_end_change
{
    component_index relation_member;
    entity owner;

    vector<entity> inserts;
    vector<entity> removes;
    update_relation_fn update;
};

using coalesced_set_change = set_change;
using coalesced_unset_change = unset_change;

struct coalesced_changes
{
    constexpr auto empty() const noexcept -> bool;

    vector<coalesced_destroy_entity_change> destroy_entities;
    vector<coalesced_entity_change> entities;
    vector<coalesced_relation_one_end_change> relation_one_end_changes;
    vector<coalesced_relation_many_end_change> relation_many_end_changes;
    vector<coalesced_set_change> set_envs;
    vector<coalesced_unset_change> unset_envs;
};

constexpr auto coalesced_changes::empty() const noexcept -> bool
{
    return destroy_entities.empty()
           && entities.empty()
           && relation_one_end_changes.empty()
           && relation_many_end_changes.empty()
           && set_envs.empty() && unset_envs.empty();
}

} // namespace ant::detail
