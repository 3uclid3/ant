#include <ant/detail/query/query_cursor.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/schema.hpp>
#include <ant/component/component_bitset.hpp>
#include <ant/detail/store/catalog.hpp>

namespace ant::detail { namespace {

struct fixture
{
    fixture()
    {
        _table_idx0 = _catalog.ensure_of(component_bitset_of<testing::component<0>>());
        _table_idx1 = _catalog.ensure_of(component_bitset_of<testing::component<1>>());
    }

    auto table0() -> table&
    {
        return _catalog.at(_table_idx0);
    }

    auto table1() -> table&
    {
        return _catalog.at(_table_idx1);
    }

    schema _schema{testing::make_indexed_schema<16>()};
    catalog _catalog{_schema};

    std::size_t _table_idx0{};
    std::size_t _table_idx1{};
};

TEST_CASE_FIXTURE(fixture, "query_cursor: valid")
{
    table0().insert(entity{1});

    std::vector<detail::table*> tables{&table0()};
    query_cursor cursor{tables, 0, 0};

    CHECK(cursor.is_valid());
}

TEST_CASE_FIXTURE(fixture, "query_cursor: invalid")
{
    query_cursor cursor;

    CHECK_FALSE(cursor.is_valid());
}

TEST_CASE_FIXTURE(fixture, "query_cursor::ctor: positions at the selected entity")
{
    table0().insert(entity{1});
    table1().insert(entity{2});
    table1().insert(entity{3});

    std::vector<detail::table*> tables{&table0(), &table1()};
    query_cursor cursor{tables, entity{3}};

    REQUIRE(cursor.is_valid());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 1);
    CHECK_EQ(cursor.entity(), entity{3});
}

TEST_CASE_FIXTURE(fixture, "query_cursor::ctor: positions at end when the entity is absent")
{
    table0().insert(entity{1});
    table1().insert(entity{2});

    std::vector<detail::table*> tables{&table0(), &table1()};
    query_cursor cursor{tables, entity{999}};
    query_cursor end{tables, tables.size(), 0};

    CHECK_FALSE(cursor.is_valid());
    CHECK_EQ(cursor, end);
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: returns false when empty")
{
    std::vector<detail::table*> tables{};
    query_cursor cursor{tables, 0, 0};

    CHECK_FALSE(cursor.advance());
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: returns true when not empty")
{
    table0().insert(entity{0});
    table1().insert(entity{1});

    std::vector<detail::table*> tables{&table0(), &table1()};
    query_cursor cursor{tables, 0, 0};

    CHECK(cursor.advance());
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: cursor moves within same table")
{
    table0().insert(entity{0});
    table0().insert(entity{1});

    std::vector<detail::table*> tables{&table0()};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 0);
    CHECK_EQ(cursor.row_index(), 1);
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: cursor moves to next table")
{
    table0().insert(entity{0});
    table1().insert(entity{1});

    std::vector<detail::table*> tables{&table0(), &table1()};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 0);
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: returns false and cursor at end after last row")
{
    table0().insert(entity{0});

    std::vector<detail::table*> tables{&table0()};
    query_cursor cursor{tables, 0, 0};

    CHECK_FALSE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 1);
    CHECK_EQ(cursor.row_index(), 0);
    CHECK_FALSE(cursor.is_valid());
}

TEST_CASE_FIXTURE(fixture, "query_cursor::advance: skips empty intermediate table")
{
    table0().insert(entity{0});
    // table1 is empty
    table& table2 = _catalog.at(_catalog.ensure_of(component_bitset_of<testing::component<2>>()));
    table2.insert(entity{2});

    std::vector<detail::table*> tables{&table0(), &table1(), &table2};
    query_cursor cursor{tables, 0, 0};

    REQUIRE(cursor.advance());
    CHECK_EQ(cursor.table_index(), 2);
    CHECK_EQ(cursor.row_index(), 0);
}

TEST_CASE_FIXTURE(fixture, "query_cursor::entity: returns entity at current row")
{
    table0().insert(entity{42});

    std::vector<detail::table*> tables{&table0()};
    query_cursor cursor{tables, 0, 0};

    CHECK_EQ(cursor.entity(), entity{42});
}

TEST_CASE_FIXTURE(fixture, "query_cursor::table: returns table at current row")
{
    table0().insert(entity{1});

    std::vector<detail::table*> tables{&table0()};
    query_cursor cursor{tables, 0, 0};

    CHECK_EQ(&cursor.table(), &table0());
}

}} // namespace ant::detail
