#pragma once

#include <variant>

#include <ant/detail/component/component_construct.hpp>
#include <ant/entity.hpp>
#include <ant/rel_traits.hpp>

namespace ant {

struct component_meta;
struct relation_meta;

namespace detail {

class table;

struct destroy_change
{
    ant::entity entity;
};

struct attach_change
{
    ant::entity entity;
    component_construct ctor;
};

struct detach_change
{
    ant::entity entity;
    const component_meta* meta{nullptr};
};

template<cardinality First, cardinality Second>
struct link_change
{
    static constexpr cardinality first_cardinality = First;
    static constexpr cardinality second_cardinality = Second;

    ant::entity first;
    ant::entity second;
    const relation_meta* relation{nullptr};
};

template<cardinality First, cardinality Second>
struct unlink_change
{
    static constexpr cardinality first_cardinality = First;
    static constexpr cardinality second_cardinality = Second;

    ant::entity first;
    ant::entity second;
    const relation_meta* relation{nullptr};
};

struct set_change
{
    component_construct ctor;
};

struct unset_change
{
    const component_meta* meta{nullptr};
};

using link_one_to_one_change = link_change<cardinality::one, cardinality::one>;
using link_one_to_many_change = link_change<cardinality::one, cardinality::many>;
using link_many_to_many_change = link_change<cardinality::many, cardinality::many>;
using link_many_to_one_change = link_change<cardinality::many, cardinality::one>;

using unlink_one_to_one_change = unlink_change<cardinality::one, cardinality::one>;
using unlink_one_to_many_change = unlink_change<cardinality::one, cardinality::many>;
using unlink_many_to_many_change = unlink_change<cardinality::many, cardinality::many>;
using unlink_many_to_one_change = unlink_change<cardinality::many, cardinality::one>;

using change = std::variant<
    destroy_change,
    attach_change,
    detach_change,
    link_one_to_one_change,
    link_one_to_many_change,
    link_many_to_many_change,
    link_many_to_one_change,
    unlink_one_to_one_change,
    unlink_one_to_many_change,
    unlink_many_to_many_change,
    unlink_many_to_one_change,
    set_change,
    unset_change>;

} // namespace detail
} // namespace ant
