#pragma once

#include <ant/detail/core/containers.hpp>
#include <ant/detail/store/entity_traits.hpp>
#include <ant/entity.hpp>
#include <ant/rel.hpp>
#include <ant/relation_traits.hpp>

namespace ant::detail {

template<typename Relation, typename Role>
struct relation_member;

template<typename Relation, typename Role>
requires(relation_traits<Relation>::template opposite_end<Role>::cardinality == cardinality::one)
struct relation_member<Relation, Role>
{
    entity related{entity_traits::invalid()};
};

template<typename Relation, typename Role>
requires(relation_traits<Relation>::template opposite_end<Role>::cardinality == cardinality::many)
struct relation_member<Relation, Role>
{
    vector<ant::entity> related;
};

} // namespace ant::detail
