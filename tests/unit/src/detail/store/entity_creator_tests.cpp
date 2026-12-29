#include "entity_creator.hpp"
#include <doctest/doctest.h>

#include <ant.testing/schema.hpp>

namespace ant::detail { namespace {

struct parent;
struct child;
struct one_to_one : rel<one<parent>, one<child>>
{};
struct one_to_many : rel<one<parent>, many<child>>
{};
struct many_to_one : rel<many<parent>, one<child>>
{};
struct many_to_many : rel<many<parent>, many<child>>
{};

static_assert(rel_member<one_to_one, child>{}.related == entity_traits::invalid());
static_assert(rel_member<one_to_one, parent>{}.related == entity_traits::invalid());
static_assert(rel_member<one_to_one, child>{entity{0}}.related == entity{0});

TEST_CASE_TEMPLATE("entity_creator::link: updates both pre-created memberships", Rel, one_to_one, one_to_many, many_to_one, many_to_many)
{
    const auto schema = testing::make_schema<testing::component<0>, testing::component<1>, Rel>();
    entity_registry registry;
    catalog catalog{schema};
    entity_creator creator{schema, registry, catalog};

    const auto first = creator.create_entity<0>(rel_member<Rel, parent>{});
    const auto second = creator.create_entity<1>(rel_member<Rel, child>{});
    creator.link<Rel, parent, child>(first, second);

    const auto check = [&]<typename Role>(entity e, entity expected) {
        const auto location = registry.locate(e);
        const auto& related = catalog.at(location.table).template at<rel_member<Rel, Role>>(location.row).related;
        if constexpr (rel_traits<Rel>::template opposite_end<Role>::cardinality == cardinality::one)
        {
            CHECK_EQ(related, expected);
        }
        else
        {
            REQUIRE_EQ(related.size(), 1);
            CHECK_EQ(related.front(), expected);
        }
    };

    check.template operator()<parent>(first, second);
    check.template operator()<child>(second, first);
}

TEST_CASE("entity_creator::link: repeating a link does not duplicate either membership")
{
    const auto schema = testing::make_schema<testing::component<0>, many_to_many>();
    entity_registry registry;
    catalog catalog{schema};
    entity_creator creator{schema, registry, catalog};

    const auto first = creator.create_entity<0>(rel_member<many_to_many, parent>{});
    const auto second = creator.create_entity<0>(rel_member<many_to_many, child>{});

    creator.link<many_to_many, parent, child>(first, second);
    creator.link<many_to_many, child, parent>(second, first);

    const auto first_location = registry.locate(first);
    const auto second_location = registry.locate(second);
    const auto& children = catalog.at(first_location.table).at<rel_member<many_to_many, parent>>(first_location.row).related;
    const auto& parents = catalog.at(second_location.table).at<rel_member<many_to_many, child>>(second_location.row).related;

    REQUIRE_EQ(children.size(), 1);
    CHECK_EQ(children.front(), second);
    REQUIRE_EQ(parents.size(), 1);
    CHECK_EQ(parents.front(), first);
}

TEST_CASE("entity_creator::create_entity: combines indexed defaults with supplied memberships")
{
    const auto schema = testing::make_schema<testing::component<0>, testing::component<1>, one_to_many, many_to_many>();
    entity_registry registry;
    catalog catalog{schema};
    entity_creator creator{schema, registry, catalog};

    const auto e = creator.create_entity<0, 1>(rel_member<one_to_many, parent>{{entity{12}, entity{13}}}, rel_member<many_to_many, child>{{entity{14}}});
    const auto location = registry.locate(e);
    const auto& table = catalog.at(location.table);

    CHECK_EQ(table.at<testing::component<0>>(location.row).value, 0);
    CHECK_EQ(table.at<testing::component<1>>(location.row).value, 1);

    const auto& children = table.at<rel_member<one_to_many, parent>>(location.row).related;
    REQUIRE_EQ(children.size(), 2);
    CHECK_EQ(children[0], entity{12});
    CHECK_EQ(children[1], entity{13});

    const auto& parents = table.at<rel_member<many_to_many, child>>(location.row).related;
    REQUIRE_EQ(parents.size(), 1);
    CHECK_EQ(parents[0], entity{14});
}

TEST_CASE("entity_creator::link: retains other links at a many endpoint")
{
    const auto schema = testing::make_schema<testing::component<0>, one_to_many>();
    entity_registry registry;
    catalog catalog{schema};
    entity_creator creator{schema, registry, catalog};

    const auto root = creator.create_entity<0>(rel_member<one_to_many, parent>{});
    const auto first = creator.create_entity<0>(rel_member<one_to_many, child>{});
    const auto second = creator.create_entity<0>(rel_member<one_to_many, child>{});

    creator.link<one_to_many, parent, child>(root, first);
    creator.link<one_to_many, parent, child>(root, second);

    const auto location = registry.locate(root);
    const auto& children = catalog.at(location.table).at<rel_member<one_to_many, parent>>(location.row).related;
    REQUIRE_EQ(children.size(), 2);
    CHECK_EQ(children[0], first);
    CHECK_EQ(children[1], second);

    const auto first_location = registry.locate(first);
    const auto second_location = registry.locate(second);
    CHECK_EQ(catalog.at(first_location.table).at<rel_member<one_to_many, child>>(first_location.row).related, root);
    CHECK_EQ(catalog.at(second_location.table).at<rel_member<one_to_many, child>>(second_location.row).related, root);
}

}} // namespace ant::detail
