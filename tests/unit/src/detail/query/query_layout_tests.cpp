#include <ant/detail/query/query_layout.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>

#include "testing/scene_backend.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using testing::component;

constexpr testing::scene_text relations{"relation family one:parent many:child\n"};
using definitions = testing::scene<relations>;
using relation = definitions::relation<"family">;
using parent = definitions::role<"parent">;
using child = definitions::role<"child">;

template<testing::scene_text Text>
using layout_scene = testing::scene<relations + Text>;

TEST_CASE("query_layout::build: requires membership and rejects excluded tables")
{
    using signature = query_signature<const component<0>, exclude<const component<1>>, join<relation, child, component<2>>>;

    using scene = layout_scene<R"(
        entity plain 0
        entity wrong_role 0
        entity excluded 0 1
        entity selected 0
        entity related 2

        link family excluded wrong_role
        link family selected related
    )">;
    auto [storage, entities] = scene_store<scene>{};
    const auto selected = storage.entities.locate(entities.selected).table;

    query_layout<signature> layout;
    layout.build(storage.catalog);

    query_layout_view view = layout.view();
    std::span tables = view.tables();

    REQUIRE_EQ(tables.size(), 1);
    CHECK_EQ(tables[0], &storage.catalog.at(selected));
}

TEST_CASE("query_layout::build: unfiltered joins select only tables with reciprocal membership")
{
    using scene = layout_scene<R"(
        entity owner
        entity related
        entity unrelated 0
        link family owner related
    )">;
    auto [storage, entities] = scene_store<scene>{};
    query_layout<query_signature<join<relation, child>>> layout;
    layout.build(storage.catalog);

    const auto joined = layout.view().sublayout<relation, child>();
    REQUIRE_EQ(joined.tables().size(), 1u);
    CHECK_EQ(joined.tables()[0], &storage.catalog.at(storage.entities.locate(entities.related).table));
}

TEST_CASE("query_layout::column: maps components and membership for each table")
{
    using membership = relation_member<relation, parent>;
    using signature = query_signature<const component<0>, const component<1>*, join<relation, child, component<2>>>;

    using scene = layout_scene<R"(
        entity absent 0
        entity present 0 1
        entity first 2
        entity second 2

        link family absent first
        link family present second
    )">;
    auto [storage, entities] = scene_store<scene>{};
    const auto absent = storage.entities.locate(entities.absent).table;
    const auto present = storage.entities.locate(entities.present).table;

    query_layout<signature> layout;
    layout.build(storage.catalog);

    query_layout_view view = layout.view();
    std::span tables = view.tables();

    REQUIRE_EQ(tables.size(), 2u);
    bool saw_absent = false;
    bool saw_present = false;
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto* table = tables[i];
        saw_absent |= table == &storage.catalog.at(absent);
        saw_present |= table == &storage.catalog.at(present);
        CHECK_EQ(view.column<component<0>>(i), table->column_of<component<0>>());
        CHECK_EQ(view.column<component<1>>(i), table->column_of<component<1>>());
        CHECK_EQ(view.column<membership>(i), table->column_of<membership>());
    }

    CHECK(saw_absent);
    CHECK(saw_present);
}

TEST_CASE("query_layout::sublayout: selects nested subtrees and following siblings")
{
    using membership = relation_member<relation, parent>;
    using nested = join<relation, child, component<2>>;
    using signature = query_signature<component<0>,
                                      join<relation, parent, component<1>, nested>,
                                      join<relation, child, component<3>>>;

    using scene = layout_scene<R"(
        entity root 0
        entity branch 1
        entity descendant 2
        entity sibling 3

        link family branch root
        link family branch descendant
        link family root sibling
    )">;
    auto [storage, entities] = scene_store<scene>{};
    const auto branch_table = storage.entities.locate(entities.branch).table;
    const auto nested_table = storage.entities.locate(entities.descendant).table;
    const auto sibling_table = storage.entities.locate(entities.sibling).table;

    query_layout<signature> layout;
    layout.build(storage.catalog);

    const auto branch = layout.view().sublayout<relation, parent>();
    const auto descendant = branch.sublayout<relation, child>();
    const auto sibling = layout.view().sublayout<relation, child>();

    REQUIRE_EQ(branch.tables().size(), 1u);
    REQUIRE_EQ(descendant.tables().size(), 1u);
    REQUIRE_EQ(sibling.tables().size(), 1u);
    CHECK_EQ(branch.tables()[0], &storage.catalog.at(branch_table));
    CHECK_EQ(branch.column<membership>(0), storage.catalog.at(branch_table).column_of<membership>());
    CHECK_EQ(descendant.tables()[0], &storage.catalog.at(nested_table));
    CHECK_EQ(descendant.column<component<2>>(0), storage.catalog.at(nested_table).column_of<component<2>>());
    CHECK_EQ(sibling.tables()[0], &storage.catalog.at(sibling_table));
    CHECK_EQ(sibling.column<component<3>>(0), storage.catalog.at(sibling_table).column_of<component<3>>());
}

TEST_CASE("query_layout::build: rebuilds column mappings after catalog growth")
{
    using signature = query_signature<component<0>, component<1>*>;
    auto [storage, entities] = scene_store<testing::scene<"component 1\nentity initial 0">>{};

    query_layout<signature> layout;
    layout.build(storage.catalog);
    testing::scene<"entity added 0 1">::setup(scene_backend{storage.schema, storage.entities, storage.catalog});
    layout.build(storage.catalog);

    query_layout_view view = layout.view();
    std::span tables = view.tables();

    REQUIRE_EQ(tables.size(), 2u);
    CHECK_NE(tables[0], tables[1]);

    for (std::size_t i = 0; i < 2; ++i)
    {
        CHECK_EQ(view.column<component<0>>(i), tables[i]->column_of<component<0>>());
        CHECK_EQ(view.column<component<1>>(i), tables[i]->column_of<component<1>>());
    }
}

}} // namespace ant::detail
