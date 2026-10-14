#include <ant/query.hpp>
#include <doctest/doctest.h>

#include <type_traits>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant.testing/schema.hpp>
#include <ant/detail/query/compiled_query.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>

#include "detail/store/entity_creator.hpp"

namespace ant { namespace detail { namespace {

struct parent;
struct child;
struct iterator_relation : rel<one<parent>, many<child>>
{};
struct nested_relation : rel<one<parent>, many<child>>
{};

struct fixture
{
    using children_member = rel_member<iterator_relation, child>;
    using parent_member = rel_member<iterator_relation, parent>;
    using nested_children_member = rel_member<nested_relation, child>;
    using nested_parent_member = rel_member<nested_relation, parent>;

    schema _schema{[]<std::size_t... I>(std::index_sequence<I...>) {
        return testing::make_schema<testing::component<I>..., iterator_relation, nested_relation>();
    }(std::make_index_sequence<16>{})};
    detail::entity_registry _entity_registry;
    detail::catalog _catalog{_schema};
    entity_creator _creator{_schema, _entity_registry, _catalog};
};

TEST_CASE_FIXTURE(fixture, "query: supports multiple excluded component types")
{
    const entity e0 = _creator.create_entity<0>();
    const entity e1 = _creator.create_entity<0, 2>();
    const entity e2 = _creator.create_entity<0, 3>();
    const entity e3 = _creator.create_entity<0, 2, 3>();

    using signature = query_signature<testing::component<0>, exclude<testing::component<2>, testing::component<3>>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    CHECK(query.row(e0).has_value());
    CHECK_FALSE(query.row(e1).has_value());
    CHECK_FALSE(query.row(e2).has_value());
    CHECK_FALSE(query.row(e3).has_value());
}

TEST_CASE_FIXTURE(fixture, "query::row: returns nullopt for non-matching entities")
{
    const entity e0 = _creator.create_entity<0, 1>();
    const entity e1 = _creator.create_entity<1>();

    using signature = query_signature<testing::component<0>, testing::component<1>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    CHECK(query.row(e0).has_value());
    CHECK_FALSE(query.row(e1).has_value());
    CHECK_FALSE(query.row(entity{999}).has_value());
}

TEST_CASE_FIXTURE(fixture, "query::begin: equals end when all matching tables are empty")
{
    _catalog.ensure_of(component_bitset_of<testing::component<0>>());

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    CHECK_EQ(query.begin(), query.end());
}

TEST_CASE_FIXTURE(fixture, "query::begin: skips leading empty tables")
{
    // first table matching the query is empty
    _catalog.ensure_of(component_bitset_of<testing::component<0>>());

    // second table matching the query has one entity
    const entity e0 = _creator.create_entity<0, 1>();

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    REQUIRE_NE(query.begin(), query.end());
    CHECK_EQ((*query.begin()).entity(), e0);
}

TEST_CASE_FIXTURE(fixture, "query::iterator: postfix increment returns previous iterator")
{
    const entity e = _creator.create_entity<0>();

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());

    auto previous = it++;
    CHECK_EQ((*previous).entity(), e);
}

TEST_CASE_FIXTURE(fixture, "query::iterator: postfix increment advances the iterator")
{
    const entity e = _creator.create_entity<0>();

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), e);

    it++;
    CHECK_EQ(it, q.end());
}

TEST_CASE_FIXTURE(fixture, "query::begin: skips roots failing required joins")
{
    const auto failing = _creator.create_entity<0>(children_member{});
    const auto matching = _creator.create_entity<0>(children_member{});
    const auto child_without_required_component = _creator.create_entity<2>(parent_member{});
    const auto matching_child = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(failing, child_without_required_component);
    _creator.link<iterator_relation, parent, child>(matching, matching_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    REQUIRE_NE(q.begin(), q.end());
    CHECK_EQ((*q.begin()).entity(), matching);
}

TEST_CASE_FIXTURE(fixture, "query::iterator: skips roots failing required joins within a table")
{
    const auto first = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<0>(children_member{});
    const auto second = _creator.create_entity<0>(children_member{});
    const auto first_child = _creator.create_entity<1>(parent_member{});
    const auto failing_child = _creator.create_entity<2>(parent_member{});
    const auto second_child = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(first, first_child);
    _creator.link<iterator_relation, parent, child>(failing, failing_child);
    _creator.link<iterator_relation, parent, child>(second, second_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), first);

    ++it;
    REQUIRE_NE(it, q.end());
    CHECK_EQ((*it).entity(), second);
}

TEST_CASE_FIXTURE(fixture, "query::iterator: skips roots failing required joins across tables")
{
    const auto first = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<0, 2>(children_member{});
    const auto second = _creator.create_entity<0, 2>(children_member{});
    const auto first_child = _creator.create_entity<1>(parent_member{});
    const auto failing_child = _creator.create_entity<2>(parent_member{});
    const auto second_child = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(first, first_child);
    _creator.link<iterator_relation, parent, child>(failing, failing_child);
    _creator.link<iterator_relation, parent, child>(second, second_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), first);

    ++it;
    REQUIRE_NE(it, q.end());
    CHECK_EQ((*it).entity(), second);
}

TEST_CASE_FIXTURE(fixture, "query::iterator: reaches end after skipping trailing failed joins")
{
    const auto matching = _creator.create_entity<0>(children_member{});
    const auto trailing = _creator.create_entity<0, 2>(children_member{});
    const auto matching_child = _creator.create_entity<1>(parent_member{});
    const auto trailing_child = _creator.create_entity<2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(matching, matching_child);
    _creator.link<iterator_relation, parent, child>(trailing, trailing_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto it = q.begin();
    REQUIRE_NE(it, q.end());
    REQUIRE_EQ((*it).entity(), matching);

    ++it;
    CHECK_EQ(it, q.end());
}

TEST_CASE_FIXTURE(fixture, "query::iterator: std::distance counts only roots satisfying required joins")
{
    const auto first = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<0>(children_member{});
    const auto second = _creator.create_entity<0, 2>(children_member{});
    const auto first_child = _creator.create_entity<1>(parent_member{});
    const auto failing_child = _creator.create_entity<2>(parent_member{});
    const auto second_child = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(first, first_child);
    _creator.link<iterator_relation, parent, child>(failing, failing_child);
    _creator.link<iterator_relation, parent, child>(second, second_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    CHECK_EQ(std::distance(q.begin(), q.end()), 2);
}

TEST_CASE_FIXTURE(fixture, "query::begin: equals end when every root fails required joins")
{
    const auto failing = _creator.create_entity<0>(children_member{});
    const auto failing_extra = _creator.create_entity<0, 2>(children_member{});
    const auto failing_child = _creator.create_entity<2>(parent_member{});
    const auto failing_extra_child = _creator.create_entity<2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(failing, failing_child);
    _creator.link<iterator_relation, parent, child>(failing_extra, failing_extra_child);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    CHECK_EQ(q.begin(), q.end());
}

TEST_CASE_FIXTURE(fixture, "query::row: rejects roots failing required joins")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    CHECK_FALSE(q.row(root).has_value());
}

TEST_CASE_FIXTURE(fixture, "query::row: accepts roots satisfying required joins")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();

    auto row = q.row(root);
    REQUIRE(row.has_value());
    CHECK_EQ(row->entity(), root);
}

TEST_CASE_FIXTURE(fixture, "query_row::join one: returns the specifically linked entity")
{
    const auto other_parent = _creator.create_entity<0>(children_member{});
    const auto linked_parent = _creator.create_entity<0>(children_member{});
    const auto other_child = _creator.create_entity<1>(parent_member{});
    const auto linked_child = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(other_parent, other_child);
    _creator.link<iterator_relation, parent, child>(linked_parent, linked_child);

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(linked_child);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, parent>();
    CHECK_EQ(joined.entity(), linked_parent);
}

TEST_CASE_FIXTURE(fixture, "query_row::join one: component access writes through to the linked entity")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(related);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, parent>();
    joined.get<testing::component<0>>().value = 42;

    const auto location = _entity_registry.locate(root);
    CHECK_EQ(_catalog.at(location.table).at<testing::component<0>>(location.row).value, 42);
}

TEST_CASE_FIXTURE(fixture, "query_rows::begin: skips related entities missing required components")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<2>(parent_member{});
    const auto matching = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, failing);
    _creator.link<iterator_relation, parent, child>(root, matching);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    REQUIRE_NE(joined.begin(), joined.end());
    CHECK_EQ((*joined.begin()).entity(), matching);
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: advances past related entities with excluded components")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto first = _creator.create_entity<1>(parent_member{});
    const auto excluded = _creator.create_entity<1, 2>(parent_member{});
    const auto second = _creator.create_entity<1, 3>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, first);
    _creator.link<iterator_relation, parent, child>(root, excluded);
    _creator.link<iterator_relation, parent, child>(root, second);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, exclude<testing::component<2>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());
    const auto previous = (*it).entity();

    ++it;
    REQUIRE_NE(it, joined.end());
    CHECK_NE((*it).entity(), previous);
    CHECK(((*it).entity() == first || (*it).entity() == second));
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: reaches end after trailing nonmatches")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto matching = _creator.create_entity<1>(parent_member{});
    const auto trailing = _creator.create_entity<2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, matching);
    _creator.link<iterator_relation, parent, child>(root, trailing);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    ++it;
    CHECK_EQ(it, joined.end());
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: postfix increment returns the previous iterator")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    auto previous = it++;
    CHECK_EQ((*previous).entity(), related);
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: postfix increment advances the iterator")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto it = joined.begin();
    REQUIRE_NE(it, joined.end());

    it++;
    CHECK_EQ(it, joined.end());
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: std::distance counts only matching related entities")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto first = _creator.create_entity<1>(parent_member{});
    const auto failing = _creator.create_entity<2>(parent_member{});
    const auto second = _creator.create_entity<1, 3>(parent_member{});
    const auto other_root = _creator.create_entity<0>(children_member{});
    const auto unrelated = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, first);
    _creator.link<iterator_relation, parent, child>(root, failing);
    _creator.link<iterator_relation, parent, child>(root, second);
    _creator.link<iterator_relation, parent, child>(other_root, unrelated);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_EQ(std::distance(joined.begin(), joined.end()), 2);
}

TEST_CASE_FIXTURE(fixture, "query_rows::row: returns a matching related entity")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto found = joined.row(related);
    REQUIRE(found.has_value());
    CHECK_EQ(found->entity(), related);
}

TEST_CASE_FIXTURE(fixture, "query_rows::row: rejects an unrelated matching entity")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto other_root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});
    const auto unrelated = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);
    _creator.link<iterator_relation, parent, child>(other_root, unrelated);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(unrelated).has_value());
}

TEST_CASE_FIXTURE(fixture, "query_rows::row: rejects a related entity missing required components")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto matching = _creator.create_entity<1>(parent_member{});
    const auto failing = _creator.create_entity<2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, matching);
    _creator.link<iterator_relation, parent, child>(root, failing);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(failing).has_value());
}

TEST_CASE_FIXTURE(fixture, "query_rows::row: rejects an absent entity")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(entity{999}).has_value());
}

TEST_CASE_FIXTURE(fixture, "query_rows::iterator: component access uses the selected child table's columns")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1, 2>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, testing::component<2>*>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    auto child_row = *joined.begin();
    const auto* optional = child_row.get<testing::component<2>>();
    REQUIRE_NE(optional, nullptr);
    CHECK_EQ(optional->value, 2);
}

TEST_CASE_FIXTURE(fixture, "query_rows::begin: skips a child whose nested join fails")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<1>(parent_member{}, nested_children_member{});
    const auto matching = _creator.create_entity<1>(parent_member{}, nested_children_member{});
    const auto failing_leaf = _creator.create_entity<3>(nested_parent_member{});
    const auto matching_leaf = _creator.create_entity<2>(nested_parent_member{});

    _creator.link<iterator_relation, parent, child>(root, failing);
    _creator.link<iterator_relation, parent, child>(root, matching);
    _creator.link<nested_relation, parent, child>(failing, failing_leaf);
    _creator.link<nested_relation, parent, child>(matching, matching_leaf);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    REQUIRE_NE(joined.begin(), joined.end());
    CHECK_EQ((*joined.begin()).entity(), matching);
}

TEST_CASE_FIXTURE(fixture, "query_rows::row: rejects a child whose nested join fails")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto failing = _creator.create_entity<1>(parent_member{}, nested_children_member{});
    const auto matching = _creator.create_entity<1>(parent_member{}, nested_children_member{});
    const auto failing_leaf = _creator.create_entity<3>(nested_parent_member{});
    const auto matching_leaf = _creator.create_entity<2>(nested_parent_member{});

    _creator.link<iterator_relation, parent, child>(root, failing);
    _creator.link<iterator_relation, parent, child>(root, matching);
    _creator.link<nested_relation, parent, child>(failing, failing_leaf);
    _creator.link<nested_relation, parent, child>(matching, matching_leaf);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto joined = row->join<iterator_relation, child>();
    CHECK_FALSE(joined.row(failing).has_value());
}

TEST_CASE_FIXTURE(fixture, "query_row::join: traverses nested many joins")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{}, nested_children_member{});
    const auto leaf = _creator.create_entity<2>(nested_parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);
    _creator.link<nested_relation, parent, child>(related, leaf);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<nested_relation, child, testing::component<2>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto children = row->join<iterator_relation, child>();
    auto child_row = *children.begin();
    auto leaves = child_row.join<nested_relation, child>();
    REQUIRE_NE(leaves.begin(), leaves.end());
    CHECK_EQ((*leaves.begin()).entity(), leaf);
}

TEST_CASE_FIXTURE(fixture, "query_row::join: traverses a single join nested inside a many join")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<0>, join<iterator_relation, child, testing::component<1>, join<iterator_relation, parent, testing::component<0>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(root);
    REQUIRE(row.has_value());

    auto children = row->join<iterator_relation, child>();
    auto child_row = *children.begin();
    auto parent_row = child_row.join<iterator_relation, parent>();
    CHECK_EQ(parent_row.entity(), root);
}

TEST_CASE_FIXTURE(fixture, "query_row::join: traverses a many join nested inside a single join")
{
    const auto root = _creator.create_entity<0>(children_member{});
    const auto related = _creator.create_entity<1>(parent_member{});

    _creator.link<iterator_relation, parent, child>(root, related);

    using signature = query_signature<testing::component<1>, join<iterator_relation, parent, testing::component<0>, join<iterator_relation, child, testing::component<1>>>>;
    compiled_query<signature> compiled{_catalog};
    auto q = compiled.query();
    auto row = q.row(related);
    REQUIRE(row.has_value());

    auto parent_row = row->join<iterator_relation, parent>();
    auto children = parent_row.join<iterator_relation, child>();
    REQUIRE_NE(children.begin(), children.end());
    CHECK_EQ((*children.begin()).entity(), related);
}

TEST_CASE_FIXTURE(fixture, "query_row: has and get optional stay consistent")
{
    const entity e0 = _creator.create_entity<0>();
    const entity e1 = _creator.create_entity<0, 3>();

    using signature = query_signature<testing::component<0>, const testing::component<3>*>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row01 = query.row(e0);
    REQUIRE(row01.has_value());

    CHECK_FALSE(row01->has<testing::component<3>>());
    CHECK_EQ(row01->get<testing::component<3>>(), nullptr);

    auto row02 = query.row(e1);
    REQUIRE(row02.has_value());

    REQUIRE(row02->has<testing::component<3>>());
    CHECK_EQ(std::as_const(row02)->get<testing::component<3>>()->value, 3);
}

TEST_CASE_FIXTURE(fixture, "query_row::get: mutable access writes through")
{
    const entity e0 = _creator.create_entity<0>();

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row = query.row(e0);
    REQUIRE(row.has_value());
    row->get<testing::component<0>>().value = 42;

    auto updated_row = query.row(e0);
    REQUIRE(updated_row.has_value());
    CHECK_EQ(updated_row->get<testing::component<0>>().value, 42);
}

TEST_CASE_FIXTURE(fixture, "query_row::get optional mutable: writes through pointer")
{
    const entity e0 = _creator.create_entity<0, 1>();
    const entity e1 = _creator.create_entity<0>();

    using signature = query_signature<testing::component<0>, testing::component<1>*>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row = query.row(e0);
    REQUIRE(row.has_value());
    REQUIRE(row->has<testing::component<1>>());
    row->get<testing::component<1>>()->value = 99;

    auto updated = query.row(e0);
    REQUIRE(updated.has_value());
    CHECK_EQ(updated->get<testing::component<1>>()->value, 99);

    auto row2 = query.row(e1);
    REQUIRE(row2.has_value());
    CHECK_FALSE(row2->has<testing::component<1>>());
    CHECK_EQ(row2->get<testing::component<1>>(), nullptr);
}

TEST_CASE_FIXTURE(fixture, "query_row::get optional const: reads mutable component")
{
    const entity e = _creator.create_entity<0, 1, 2>();

    using signature = query_signature<testing::component<0>, testing::component<2>*, testing::component<1>*>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row = query.row(e);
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

TEST_CASE_FIXTURE(fixture, "query_row::get optional const: returns nullptr for absent mutable component")
{
    const entity e = _creator.create_entity<0, 2>();

    using signature = query_signature<testing::component<0>, testing::component<2>*, testing::component<1>*>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row = query.row(e);
    REQUIRE(row.has_value());

    CHECK_EQ(std::as_const(*row).get<testing::component<1>>(), nullptr);
}

TEST_CASE_FIXTURE(fixture, "query_row::operator bool: true for valid row")
{
    const entity e0 = _creator.create_entity<0>();

    using signature = query_signature<testing::component<0>>;
    compiled_query<signature> cq{_catalog};
    query query = cq.query();

    auto row = query.row(e0);
    REQUIRE(row.has_value());
    CHECK(bool(*row));
}

}}} // namespace ant::detail
