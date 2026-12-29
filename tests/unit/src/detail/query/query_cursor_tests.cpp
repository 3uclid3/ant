#include <ant/detail/query/query_cursor.hpp>
#include <doctest/doctest.h>

#include <array>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/component/component_bitset.hpp>
#include <ant/detail/store/entity_traits.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using two_tables = testing::scene<R"(
    entity first 0
    entity second 1
)">;

TEST_CASE("query_cursor: valid")
{
    auto [storage, entities] = scene_store<testing::scene<"entity first 0">>{};

    std::array tables{&storage.catalog.at(0)};
    query_cursor cursor{tables, 0, 0};

    CHECK(cursor.is_valid());
}

TEST_CASE("query_cursor: invalid")
{
    query_cursor cursor;

    CHECK_FALSE(cursor.is_valid());
}

TEST_CASE("query_cursor::ctor: positions at the selected entity")
{
    using scene = testing::scene<R"(
        entity first 0
        entity second 1
        entity selected 1
    )">;
    auto [storage, entities] = scene_store<scene>{};

    std::array tables{&storage.catalog.at(0), &storage.catalog.at(1)};
    query_cursor cursor{tables, entities.selected};

    REQUIRE(cursor.is_valid());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 1);
    CHECK_EQ(cursor.entity(), entities.selected);
}

TEST_CASE("query_cursor::ctor: positions at end when the entity is absent")
{
    auto [storage, entities] = scene_store<two_tables>{};

    std::array tables{&storage.catalog.at(0), &storage.catalog.at(1)};
    query_cursor cursor{tables, entity{999}};
    query_cursor end{tables, tables.size(), 0};

    CHECK_FALSE(cursor.is_valid());
    CHECK_EQ(cursor, end);
}

TEST_CASE("query_cursor::ctor: rejects a stale handle after entity index reuse")
{
    auto schema = testing::scene<"component 0">::make_schema();
    table selected{component_bitset_of<testing::component<0>>(), schema};
    const auto stale = entity_traits::construct(0);
    const auto current = entity_traits::bump(stale);
    selected.insert(current);

    std::array tables{&selected};
    query_cursor live{tables, current};
    REQUIRE(live.is_valid());
    REQUIRE_EQ(live.entity(), current);

    query_cursor cursor{tables, stale};
    CHECK_FALSE(cursor.is_valid());
    CHECK_EQ(cursor, (query_cursor{tables, tables.size(), 0}));
}

TEST_CASE("query_cursor::advance: returns false when empty")
{
    std::array<table*, 0> tables{};
    query_cursor cursor{tables, 0, 0};

    CHECK_FALSE(cursor.advance());
}

TEST_CASE("query_cursor::advance: returns true when not empty")
{
    auto [storage, entities] = scene_store<two_tables>{};

    std::array tables{&storage.catalog.at(0), &storage.catalog.at(1)};
    query_cursor cursor{tables, 0, 0};

    CHECK(cursor.advance());
}

TEST_CASE("query_cursor::advance: cursor moves within same table")
{
    using scene = testing::scene<R"(
        entity first 0
        entity second 0
    )">;
    auto [storage, entities] = scene_store<scene>{};

    std::array tables{&storage.catalog.at(0)};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 0);
    CHECK_EQ(cursor.row_index(), 1);
}

TEST_CASE("query_cursor::advance: cursor moves to next table")
{
    auto [storage, entities] = scene_store<two_tables>{};

    std::array tables{&storage.catalog.at(0), &storage.catalog.at(1)};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 0);
}

TEST_CASE("query_cursor::advance: returns false and cursor at end after last row")
{
    auto [storage, entities] = scene_store<testing::scene<"entity first 0">>{};

    std::array tables{&storage.catalog.at(0)};
    query_cursor cursor{tables, 0, 0};

    CHECK_FALSE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 0);
    CHECK_FALSE(cursor.is_valid());
}

TEST_CASE("query_cursor::advance: skips empty intermediate table")
{
    using scene = testing::scene<R"(
        component 1
        entity first 0
        entity last 2
    )">;
    auto [storage, entities] = scene_store<scene>{};
    const auto empty = storage.catalog.ensure_of(component_bitset_of<testing::component<1>>());

    std::array tables{&storage.catalog.at(0), &storage.catalog.at(empty), &storage.catalog.at(1)};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 2);
    CHECK_EQ(cursor.row_index(), 0);
}

TEST_CASE("query_cursor::entity: returns entity at current row")
{
    using scene = testing::scene<R"(
        entity first 0
        entity selected 0
    )">;
    auto [storage, entities] = scene_store<scene>{};

    std::array tables{&storage.catalog.at(0)};
    query_cursor cursor{tables, 0, 1};

    CHECK_EQ(cursor.entity(), entities.selected);
}

TEST_CASE("query_cursor::table: returns table at current row")
{
    auto [storage, entities] = scene_store<testing::scene<"entity first 0">>{};

    std::array tables{&storage.catalog.at(0)};
    query_cursor cursor{tables, 0, 0};

    CHECK_EQ(&cursor.table(), &storage.catalog.at(0));
}

}} // namespace ant::detail
