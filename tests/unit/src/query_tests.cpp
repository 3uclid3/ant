#include <ant/query.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/query/compiled_query.hpp>

#include "testing/scene_backend.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

constexpr testing::scene_text relations{R"(
    relation iterator_relation one:parent many:child
    relation nested_relation one:parent many:child
)"};

using definitions = testing::scene<relations>;
using parent = definitions::role<"parent">;
using child = definitions::role<"child">;
using iterator_relation = definitions::relation<"iterator_relation">;
using nested_relation = definitions::relation<"nested_relation">;

template<testing::scene_text Text>
using query_scene = testing::scene<relations + Text>;

TEST_CASE("query: supports multiple excluded component types")
{
    using scene = testing::scene<R"(
        entity e0 0
        entity e1 0 2
        entity e2 0 3
        entity e3 0 2 3
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, exclude<testing::component<2>, testing::component<3>>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    CHECK(query.row(entities.e0).has_value());
    CHECK_FALSE(query.row(entities.e1).has_value());
    CHECK_FALSE(query.row(entities.e2).has_value());
    CHECK_FALSE(query.row(entities.e3).has_value());
}

TEST_CASE("query::row: returns nullopt for non-matching entities")
{
    using scene = testing::scene<R"(
        entity e0 0 1
        entity e1 1
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, testing::component<1>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    CHECK(query.row(entities.e0).has_value());
    CHECK_FALSE(query.row(entities.e1).has_value());
    CHECK_FALSE(query.row(entity{999}).has_value());
}

TEST_CASE("query::begin: equals end when all matching tables are empty")
{
    auto [storage, entities] = scene_store<testing::scene<"component 0">>{};
    storage.catalog.ensure_of(component_bitset_of<testing::component<0>>());

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    CHECK_EQ(query.begin(), query.end());
}

TEST_CASE("query::begin: skips leading empty tables")
{
    auto [storage, entities] = scene_store<testing::scene<"component 0 1">>{};
    storage.catalog.ensure_of(component_bitset_of<testing::component<0>>());
    const auto added = testing::scene<"entity e0 0 1">::setup(scene_backend{storage.schema, storage.entities, storage.catalog});

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    REQUIRE_NE(query.begin(), query.end());
    CHECK_EQ((*query.begin()).entity(), added.e0);
}

TEST_CASE("query::iterator: postfix increment returns previous iterator")
{
    auto [storage, entities] = scene_store<testing::scene<"entity e 0">>{};

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());

    auto previous = it++;
    CHECK_EQ((*previous).entity(), entities.e);
}

TEST_CASE("query::iterator: postfix increment advances the iterator")
{
    auto [storage, entities] = scene_store<testing::scene<"entity e 0">>{};

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), entities.e);

    it++;
    CHECK_EQ(it, q.end());
}

TEST_CASE("query::begin: skips roots failing required joins")
{
    using scene = query_scene<R"(
        entity failing 0
        entity matching 0
        entity child_without_required_component 2
        entity matching_child 1

        link iterator_relation failing child_without_required_component
        link iterator_relation matching matching_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    REQUIRE_NE(q.begin(), q.end());
    CHECK_EQ((*q.begin()).entity(), entities.matching);
}

TEST_CASE("query::iterator: skips roots failing required joins within a table")
{
    using scene = query_scene<R"(
        entity first 0
        entity failing 0
        entity second 0
        entity first_child 1
        entity failing_child 2
        entity second_child 1

        link iterator_relation first first_child
        link iterator_relation failing failing_child
        link iterator_relation second second_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), entities.first);

    ++it;
    REQUIRE_NE(it, q.end());
    CHECK_EQ((*it).entity(), entities.second);
}

TEST_CASE("query::iterator: skips roots failing required joins across tables")
{
    using scene = query_scene<R"(
        entity first 0
        entity failing 0 2
        entity second 0 2
        entity first_child 1
        entity failing_child 2
        entity second_child 1

        link iterator_relation first first_child
        link iterator_relation failing failing_child
        link iterator_relation second second_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), entities.first);

    ++it;
    REQUIRE_NE(it, q.end());
    CHECK_EQ((*it).entity(), entities.second);
}

TEST_CASE("query::iterator: reaches end after skipping trailing failed joins")
{
    using scene = query_scene<R"(
        entity matching 0
        entity trailing 0 2
        entity matching_child 1
        entity trailing_child 2

        link iterator_relation matching matching_child
        link iterator_relation trailing trailing_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), entities.matching);

    ++it;
    CHECK_EQ(it, q.end());
}

TEST_CASE("query::iterator: std::distance counts only roots satisfying required joins")
{
    using scene = query_scene<R"(
        entity first 0
        entity failing 0
        entity second 0 2
        entity first_child 1
        entity failing_child 2
        entity second_child 1

        link iterator_relation first first_child
        link iterator_relation failing failing_child
        link iterator_relation second second_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    CHECK_EQ(std::distance(q.begin(), q.end()), 2);
}

TEST_CASE("query::begin: equals end when every root fails required joins")
{
    using scene = query_scene<R"(
        component 1
        entity failing 0
        entity failing_extra 0 2
        entity failing_child 2
        entity failing_extra_child 2

        link iterator_relation failing failing_child
        link iterator_relation failing_extra failing_extra_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    CHECK_EQ(q.begin(), q.end());
}

TEST_CASE("query::row: rejects roots failing required joins")
{
    using scene = query_scene<R"(
        component 1
        entity root 0
        entity related 2

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    CHECK_FALSE(q.row(entities.root).has_value());
}

TEST_CASE("query::row: accepts roots satisfying required joins")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();

    auto row = q.row(entities.root);
    REQUIRE(row.has_value());
    CHECK_EQ(row->entity(), entities.root);
}

TEST_CASE("query_row::join one: returns the specifically linked entity")
{
    using scene = query_scene<R"(
        entity other_parent 0
        entity linked_parent 0
        entity other_child 1
        entity linked_child 1

        link iterator_relation other_parent other_child
        link iterator_relation linked_parent linked_child
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.linked_child);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, parent>();
    CHECK_EQ(joined.entity(), entities.linked_parent);
}

TEST_CASE("query_row::join one: component access writes through to the linked entity")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.related);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, parent>();
    joined.get<testing::component<0>>().value = 42;

    const auto location = storage.entities.locate(entities.root);
    CHECK_EQ(storage.catalog.at(location.table).at<testing::component<0>>(location.row).value, 42);
}

TEST_CASE("query_rows::begin: skips related entities missing required components")
{
    using scene = query_scene<R"(
        entity root 0
        entity failing 2
        entity matching 1

        link iterator_relation root failing
        link iterator_relation root matching
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    REQUIRE_NE(joined.begin(), joined.end());
    CHECK_EQ((*joined.begin()).entity(), entities.matching);
}

TEST_CASE("query_rows::iterator: advances past related entities with excluded components")
{
    using scene = query_scene<R"(
        entity root 0
        entity first 1
        entity excluded 1 2
        entity second 1 3

        link iterator_relation root first
        link iterator_relation root excluded
        link iterator_relation root second
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, exclude<const testing::component<2>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    std::vector<entity> matches;
    for (auto related : joined)
    {
        matches.push_back(related.entity());
    }
    CHECK(std::ranges::is_permutation(matches, std::array{entities.first, entities.second}));
}

TEST_CASE("query_rows::iterator: reaches end after trailing nonmatches")
{
    using scene = query_scene<R"(
        entity root 0
        entity matching 1
        entity trailing 2

        link iterator_relation root matching
        link iterator_relation root trailing
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    ++it;
    CHECK_EQ(it, joined.end());
}

TEST_CASE("query_rows::iterator: postfix increment returns the previous iterator")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    auto previous = it++;
    CHECK_EQ((*previous).entity(), entities.related);
}

TEST_CASE("query_rows::iterator: postfix increment advances the iterator")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    it++;
    CHECK_EQ(it, joined.end());
}

TEST_CASE("query_rows::iterator: std::distance counts only matching related entities")
{
    using scene = query_scene<R"(
        entity root 0
        entity first 1
        entity failing 2
        entity second 1 3
        entity other_root 0
        entity unrelated 1

        link iterator_relation root first
        link iterator_relation root failing
        link iterator_relation root second
        link iterator_relation other_root unrelated
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_EQ(std::distance(joined.begin(), joined.end()), 2);
}

TEST_CASE("query_rows::row: returns a matching related entity")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto found = joined.row(entities.related);
    REQUIRE(found.has_value());
    CHECK_EQ(found->entity(), entities.related);
}

TEST_CASE("query_rows::row: rejects an unrelated matching entity")
{
    using scene = query_scene<R"(
        entity root 0
        entity other_root 0
        entity related 1
        entity unrelated 1

        link iterator_relation root related
        link iterator_relation other_root unrelated
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(entities.unrelated).has_value());
}

TEST_CASE("query_rows::row: rejects a related entity missing required components")
{
    using scene = query_scene<R"(
        entity root 0
        entity matching 1
        entity failing 2

        link iterator_relation root matching
        link iterator_relation root failing
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(entities.failing).has_value());
}

TEST_CASE("query_rows::row: rejects an absent entity")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(entity{999}).has_value());
}

TEST_CASE("query_rows::iterator: component access uses the selected child table's columns")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1 2

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, testing::component<2>*>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto child_row = *joined.begin();
    const auto* optional = child_row.get<testing::component<2>>();
    REQUIRE_NE(optional, nullptr);
    CHECK_EQ(optional->value, 2);
}

TEST_CASE("query_rows::begin: skips a child whose nested join fails")
{
    using scene = query_scene<R"(
        entity root 0
        entity failing 1
        entity matching 1
        entity failing_leaf 3
        entity matching_leaf 2

        link iterator_relation root failing
        link iterator_relation root matching
        link nested_relation failing failing_leaf
        link nested_relation matching matching_leaf
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    REQUIRE_NE(joined.begin(), joined.end());
    CHECK_EQ((*joined.begin()).entity(), entities.matching);
}

TEST_CASE("query_rows::row: rejects a child whose nested join fails")
{
    using scene = query_scene<R"(
        entity root 0
        entity failing 1
        entity matching 1
        entity failing_leaf 3
        entity matching_leaf 2

        link iterator_relation root failing
        link iterator_relation root matching
        link nested_relation failing failing_leaf
        link nested_relation matching matching_leaf
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(entities.failing).has_value());
}

TEST_CASE("query_row::join: sibling many joins expose independent ranges on a single root")
{
    using scene = query_scene<R"(
        entity root
        entity first
        entity second
        entity third
        entity fourth

        link iterator_relation root first
        link iterator_relation root second
        link nested_relation root third
        link nested_relation root fourth
    )">;
    auto [storage, entities] = scene_store<scene>{};
    using signature = query_signature<join<iterator_relation, child>, join<nested_relation, child>>;
    compiled_query<signature> compiled{storage.catalog};
    auto roots = compiled.query();
    REQUIRE_EQ(std::ranges::distance(roots), 1);
    auto root = *roots.begin();
    CHECK_EQ(root.entity(), entities.root);

    auto left = root.join<iterator_relation, child>();
    auto right = root.join<nested_relation, child>();
    const auto ids = std::views::transform([](auto row) { return row.entity(); });
    const auto first = left | ids | std::ranges::to<std::vector>();
    const auto second = right | ids | std::ranges::to<std::vector>();
    CHECK(std::ranges::is_permutation(first, std::array{entities.first, entities.second}));
    CHECK(std::ranges::is_permutation(second, std::array{entities.third, entities.fourth}));
}

TEST_CASE("query_row::join: traverses nested many joins")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1
        entity leaf 2

        link iterator_relation root related
        link nested_relation related leaf
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto children = row->join<iterator_relation, child>();
    auto child_row = *children.begin();
    auto leaves = child_row.join<nested_relation, child>();
    REQUIRE_NE(leaves.begin(), leaves.end());
    CHECK_EQ((*leaves.begin()).entity(), entities.leaf);
}

TEST_CASE("query_row::join: traverses a single join nested inside a many join")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<iterator_relation, parent, testing::component<0>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.root);
    REQUIRE(row.has_value());

    auto children = row->join<iterator_relation, child>();
    auto child_row = *children.begin();
    auto parent_row = child_row.join<iterator_relation, parent>();
    CHECK_EQ(parent_row.entity(), entities.root);
}

TEST_CASE("query_row::join: traverses a many join nested inside a single join")
{
    using scene = query_scene<R"(
        entity root 0
        entity related 1

        link iterator_relation root related
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>, join<iterator_relation, child, testing::component<1>>>>;
    compiled_query<signature> compiled{storage.catalog};
    auto q = compiled.query();
    auto row = q.row(entities.related);
    REQUIRE(row.has_value());

    auto parent_row = row->join<iterator_relation, parent>();
    auto children = parent_row.join<iterator_relation, child>();
    REQUIRE_NE(children.begin(), children.end());
    CHECK_EQ((*children.begin()).entity(), entities.related);
}

TEST_CASE("query_row: has and get optional stay consistent")
{
    using scene = testing::scene<R"(
        entity e0 0
        entity e1 0 3
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, const testing::component<3>*>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row01 = query.row(entities.e0);
    REQUIRE(row01.has_value());

    CHECK_FALSE(row01->has<testing::component<3>>());
    CHECK_EQ(row01->get<testing::component<3>>(), nullptr);

    auto row02 = query.row(entities.e1);
    REQUIRE(row02.has_value());

    REQUIRE(row02->has<testing::component<3>>());
    CHECK_EQ(std::as_const(row02)->get<testing::component<3>>()->value, 3);
}

TEST_CASE("query_row::get: mutable access writes through")
{
    auto [storage, entities] = scene_store<testing::scene<"entity e0 0">>{};

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row = query.row(entities.e0);
    REQUIRE(row.has_value());
    row->get<testing::component<0>>().value = 42;

    auto updated_row = query.row(entities.e0);
    REQUIRE(updated_row.has_value());
    CHECK_EQ(updated_row->get<testing::component<0>>().value, 42);
}

TEST_CASE("query_row::get optional mutable: writes through pointer")
{
    using scene = testing::scene<R"(
        entity e0 0 1
        entity e1 0
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, testing::component<1>*>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row = query.row(entities.e0);
    REQUIRE(row.has_value());
    REQUIRE(row->has<testing::component<1>>());
    row->get<testing::component<1>>()->value = 99;

    auto updated = query.row(entities.e0);
    REQUIRE(updated.has_value());
    CHECK_EQ(updated->get<testing::component<1>>()->value, 99);

    auto row2 = query.row(entities.e1);
    REQUIRE(row2.has_value());
    CHECK_FALSE(row2->has<testing::component<1>>());
    CHECK_EQ(row2->get<testing::component<1>>(), nullptr);
}

TEST_CASE("query_row::get optional const: reads mutable component")
{
    auto [storage, entities] = scene_store<testing::scene<"entity e 0 1 2">>{};

    using signature = query_signature<testing::component<0>, testing::component<2>*, testing::component<1>*>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row = query.row(entities.e);
    REQUIRE(row.has_value());

    auto* writable = row->get<testing::component<1>>();
    REQUIRE_NE(writable, nullptr);
    writable->value = 99;

    const auto& const_row = std::as_const(*row);
    auto* readable = const_row.get<testing::component<1>>();
    static_assert(std::is_same_v<decltype(readable), const testing::component<1>*>);
    REQUIRE_EQ(readable, writable);
    CHECK_EQ(readable->value, 99);
}

TEST_CASE("query_row::get optional const: returns nullptr for absent mutable component")
{
    using scene = testing::scene<R"(
        component 1
        entity e 0 2
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, testing::component<2>*, testing::component<1>*>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row = query.row(entities.e);
    REQUIRE(row.has_value());

    CHECK_EQ(std::as_const(*row).get<testing::component<1>>(), nullptr);
}

TEST_CASE("query_row::operator bool: true for valid row")
{
    auto [storage, entities] = scene_store<testing::scene<"entity e0 0">>{};

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{storage.catalog};
    query query = cq.query();

    auto row = query.row(entities.e0);
    REQUIRE(row.has_value());
    CHECK(bool(*row));
}

}} // namespace ant::detail
