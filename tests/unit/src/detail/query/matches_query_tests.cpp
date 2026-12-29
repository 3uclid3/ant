#include <ant/detail/query/matches_query.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/schema.hpp>

#include "../store/entity_creator.hpp"

namespace ant::detail { namespace {

struct parent;
struct child;
struct one_to_many : rel<one<parent>, many<child>>
{};
struct one_to_one : rel<one<parent>, one<child>>
{};
struct many_to_many : rel<many<parent>, many<child>>
{};
struct many_to_one : rel<many<parent>, one<child>>
{};

template<std::size_t I>
using component = testing::component<I>;

struct fixture
{
    schema _schema{testing::make_schema<component<0>, component<1>, component<2>, component<3>, one_to_many, one_to_one, many_to_many, many_to_one>()};
    entity_registry _registry;
    catalog _catalog{_schema};
    entity_creator _creator{_schema, _registry, _catalog};
};

TEST_CASE_FIXTURE(fixture, "matches_query: accepts a selected row without joins")
{
    const auto e = _creator.create_entity<0>();

    query_layout<query_signature<component<0>>> layout;
    layout.build(_catalog);

    REQUIRE_EQ(layout.view().tables()[0]->entity_at(0), e);
    CHECK(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: searches past a child whose nested join fails")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, join<many_to_many, parent, component<2>>>>;

    const auto root = _creator.create_entity<0>(rel_member<one_to_many, parent>{});
    const auto failing = _creator.create_entity<1>(rel_member<one_to_many, child>{}, rel_member<many_to_many, child>{});
    const auto matching = _creator.create_entity<1>(rel_member<one_to_many, child>{}, rel_member<many_to_many, child>{});
    const auto nested_failing = _creator.create_entity<3>(rel_member<many_to_many, parent>{});
    const auto nested_matching = _creator.create_entity<2>(rel_member<many_to_many, parent>{});

    _creator.link<one_to_many, parent, child>(root, failing);
    _creator.link<one_to_many, parent, child>(root, matching);
    _creator.link<many_to_many, parent, child>(nested_failing, failing);
    _creator.link<many_to_many, parent, child>(nested_matching, matching);

    query_layout<signature> layout;
    layout.build(_catalog);

    const query_cursor cursor{layout.view().tables(), 0, 0};
    CHECK(matches_query(cursor, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: rejects a child failing its nested join")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, join<many_to_many, parent, component<2>>>>;

    const auto root = _creator.create_entity<0>(rel_member<one_to_many, parent>{});
    const auto related = _creator.create_entity<1>(rel_member<one_to_many, child>{}, rel_member<many_to_many, child>{});
    const auto nested = _creator.create_entity<3>(rel_member<many_to_many, parent>{});

    _creator.link<one_to_many, parent, child>(root, related);
    _creator.link<many_to_many, parent, child>(nested, related);

    query_layout<signature> layout;
    layout.build(_catalog);

    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: requires every sibling join to match")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>>, join<many_to_many, parent, component<2>>>;

    const auto root = _creator.create_entity<0>(rel_member<one_to_many, parent>{}, rel_member<many_to_many, child>{});
    const auto child_entity = _creator.create_entity<1>(rel_member<one_to_many, child>{});
    const auto failing_parent = _creator.create_entity<3>(rel_member<many_to_many, parent>{});
    const auto matching_parent = _creator.create_entity<2>(rel_member<many_to_many, parent>{});

    _creator.link<one_to_many, parent, child>(root, child_entity);
    _creator.link<many_to_many, parent, child>(failing_parent, root);

    query_layout<signature> layout;
    layout.build(_catalog);

    const query_cursor cursor{layout.view().tables(), 0, 0};
    CHECK_FALSE(matches_query(cursor, layout.view()));

    _creator.link<many_to_many, parent, child>(matching_parent, root);
    CHECK(matches_query(cursor, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: rejects a related entity with an excluded component")
{
    using signature = query_signature<component<0>, join<one_to_many, child, component<1>, exclude<component<3>>>>;

    const auto root = _creator.create_entity<0>(rel_member<one_to_many, parent>{});
    const auto excluded_child = _creator.create_entity<1, 3>(rel_member<one_to_many, child>{});

    _creator.link<one_to_many, parent, child>(root, excluded_child);

    query_layout<signature> layout;
    layout.build(_catalog);

    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: one-to-one join requires the linked entity to match")
{
    using signature = query_signature<component<0>, join<one_to_one, child, component<1>>>;

    const auto root = _creator.create_entity<0>(rel_member<one_to_one, parent>{});
    const auto failing_root = _creator.create_entity<0>(rel_member<one_to_one, parent>{});
    const auto matching = _creator.create_entity<1>(rel_member<one_to_one, child>{});
    const auto failing = _creator.create_entity<2>(rel_member<one_to_one, child>{});

    _creator.link<one_to_one, parent, child>(root, matching);
    _creator.link<one_to_one, parent, child>(failing_root, failing);

    query_layout<signature> layout;
    layout.build(_catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), 0, 1}, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: many-to-one join requires the linked child to match")
{
    using signature = query_signature<component<0>, join<many_to_one, child, component<1>>>;

    const auto root = _creator.create_entity<0>(rel_member<many_to_one, parent>{});
    const auto failing_root = _creator.create_entity<0>(rel_member<many_to_one, parent>{});
    const auto matching = _creator.create_entity<1>(rel_member<many_to_one, child>{});
    const auto failing = _creator.create_entity<2>(rel_member<many_to_one, child>{});

    _creator.link<many_to_one, parent, child>(root, matching);
    _creator.link<many_to_one, parent, child>(failing_root, failing);

    query_layout<signature> layout;
    layout.build(_catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), 0, 1}, layout.view()));
}

TEST_CASE_FIXTURE(fixture, "matches_query: many-to-many join requires at least one matching related entity")
{
    using signature = query_signature<component<0>, join<many_to_many, child, component<1>>>;

    const auto root = _creator.create_entity<0>(rel_member<many_to_many, parent>{});
    const auto failing_root = _creator.create_entity<0>(rel_member<many_to_many, parent>{});
    const auto matching = _creator.create_entity<1>(rel_member<many_to_many, child>{});
    const auto failing = _creator.create_entity<2>(rel_member<many_to_many, child>{});

    _creator.link<many_to_many, parent, child>(root, failing);
    _creator.link<many_to_many, parent, child>(root, matching);
    _creator.link<many_to_many, parent, child>(failing_root, failing);

    query_layout<signature> layout;
    layout.build(_catalog);

    CHECK(matches_query(query_cursor{layout.view().tables(), 0, 0}, layout.view()));
    CHECK_FALSE(matches_query(query_cursor{layout.view().tables(), 0, 1}, layout.view()));
}

}} // namespace ant::detail
