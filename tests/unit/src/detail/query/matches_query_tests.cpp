#include <ant/detail/query/matches_query.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using testing::component;

constexpr testing::scene_text relations{R"(
    relation one_to_one one:parent one:child
    relation one_to_many one:parent many:child
    relation many_to_one many:parent one:child
    relation many_to_many many:parent many:child
)"};

using definitions = testing::scene<relations>;
using parent = definitions::role<"parent">;
using child = definitions::role<"child">;
using one_to_one = definitions::relation<"one_to_one">;
using one_to_many = definitions::relation<"one_to_many">;
using many_to_one = definitions::relation<"many_to_one">;
using many_to_many = definitions::relation<"many_to_many">;

template<testing::scene_text Text>
using query_scene = testing::scene<relations + Text>;

TEST_CASE("matches_query: accepts a selected row without joins")
{
    auto [storage, entities] = scene_store<testing::scene<"entity selected 0">>{};

    query_layout<query_signature<component<0>>> layout;
    layout.build(storage.catalog);

    REQUIRE_EQ(layout.view().tables()[0]->entity_at(0), entities.selected);
    CHECK(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
}

TEST_CASE("matches_query: searches past a child whose nested join fails")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, join<many_to_many, parent, component<2>>>>;
    using scene = query_scene<R"(
        entity root 0
        entity failing 1
        entity matching 1
        entity nested_failing 3
        entity nested_matching 2

        link one_to_many root failing
        link one_to_many root matching
        link many_to_many nested_failing failing
        link many_to_many nested_matching matching
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    const query_cursor cursor{layout.view().tables(), entities.root};
    CHECK(matches_query(cursor, layout.view()));
}

TEST_CASE("matches_query: rejects a child failing its nested join")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, join<many_to_many, parent, component<2>>>>;
    using scene = query_scene<R"(
        component 2
        entity root 0
        entity related 1
        entity nested 3

        link one_to_many root related
        link many_to_many nested related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), entities.root}, layout.view()));
}

TEST_CASE("matches_query: requires every sibling join to match")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>>, join<many_to_many, parent, component<2>>>;
    using scene = query_scene<R"(
        entity root 0
        entity child_entity 1
        entity failing_parent 3
        entity matching_parent 2
        entity unrelated

        link one_to_many root child_entity
        link many_to_many failing_parent root
        link many_to_many matching_parent unrelated
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    const query_cursor cursor{layout.view().tables(), entities.root};
    CHECK_FALSE(matches_query(cursor, layout.view()));

    // Both memberships already exist, so the cursor and layout remain valid.
    const auto parent_location = storage.entities.locate(entities.matching_parent);
    const auto root_location = storage.entities.locate(entities.root);
    storage.catalog.at(parent_location.table).at<relation_member<many_to_many, parent>>(parent_location.row).related.push_back(entities.root);
    storage.catalog.at(root_location.table).at<relation_member<many_to_many, child>>(root_location.row).related.push_back(entities.matching_parent);

    CHECK(matches_query(cursor, layout.view()));
}

TEST_CASE("matches_query: rejects a related entity with an excluded component")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, exclude<component<3>>>>;
    using scene = query_scene<R"(
        entity root 0
        entity excluded_child 1 3
        link one_to_many root excluded_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), entities.root}, layout.view()));
}

TEST_CASE("matches_query: one-to-one join requires the linked entity to match")
{
    using signature = query_signature<component<0>, join<one_to_one, child, component<1>>>;
    using scene = query_scene<R"(
        entity root 0
        entity failing_root 0
        entity matching 1
        entity failing 2

        link one_to_one root matching
        link one_to_one failing_root failing
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), entities.root}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), entities.failing_root}, layout.view()));
}

TEST_CASE("matches_query: many-to-one join requires the linked child to match")
{
    using signature = query_signature<component<0>, join<many_to_one, child, component<1>>>;
    using scene = query_scene<R"(
        entity root 0
        entity failing_root 0
        entity matching 1
        entity failing 2

        link many_to_one root matching
        link many_to_one failing_root failing
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), entities.root}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), entities.failing_root}, layout.view()));
}

TEST_CASE("matches_query: many-to-many join requires at least one matching related entity")
{
    using signature = query_signature<component<0>, join<many_to_many, child, component<1>>>;
    using scene = query_scene<R"(
        entity root 0
        entity failing_root 0
        entity matching 1
        entity failing 2

        link many_to_many root failing
        link many_to_many root matching
        link many_to_many failing_root failing
    )">;
    auto [storage, entities] = scene_store<scene>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), entities.root}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), entities.failing_root}, layout.view()));
}

}} // namespace ant::detail
