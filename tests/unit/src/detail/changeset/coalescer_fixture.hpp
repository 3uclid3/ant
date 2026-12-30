#pragma once

#include <algorithm>
#include <memory>

#include <doctest/doctest.h>

#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/changeset/change_coalescer.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail {

template<typename Scene>
struct coalescer_fixture : scene_store<Scene>
{
    auto coalesce() -> coalesced_changes;

    change_accumulator accumulator{this->storage.schema};
    change_coalescer coalescer{this->storage.schema, this->storage.entities, this->storage.catalog};
};

inline constexpr testing::scene_text parenthood_schema{"relation parenthood one:parent many:child\n"};
using parenthood = testing::scene<parenthood_schema>::relation<"parenthood">;
using parent = testing::scene<parenthood_schema>::role<"parent">;
using child = testing::scene<parenthood_schema>::role<"child">;
using parent_member = relation_member<parenthood, parent>;
using child_member = relation_member<parenthood, child>;

template<testing::scene_text Text>
using parenthood_fixture = coalescer_fixture<testing::scene<parenthood_schema + Text>>;

template<typename Member>
auto construct_member(const schema& types, coalesced_changes& changes, entity e) -> Member;

template<typename Scene>
auto coalescer_fixture<Scene>::coalesce() -> coalesced_changes
{
    coalescer.consume(accumulator);
    return coalescer.coalesce();
}

template<typename Member>
auto construct_member(const schema& types, coalesced_changes& changes, entity e) -> Member
{
    auto it = std::ranges::find(changes.entities, e, &coalesced_entity_change::entity);
    REQUIRE_NE(it, changes.entities.end());
    CHECK_EQ(it->logical_attach_components, component_bitset_of<Member>());
    REQUIRE_EQ(it->ctors.size(), 1);
    auto& ctor = it->ctors.front();
    REQUIRE_EQ(ctor.meta, &types.meta_of<Member>());
    REQUIRE(ctor.fn);
    Member member;
    std::destroy_at(&member);
    ctor.fn(&member);
    return member;
}

} // namespace ant::detail
