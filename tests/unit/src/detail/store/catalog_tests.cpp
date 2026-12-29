#include <ant/detail/store/catalog.hpp>
#include <doctest/doctest.h>

#include <algorithm>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/component/component_bitset.hpp>

namespace ant::detail { namespace {

struct fixture
{
    // Recursively enumerate all non-empty subsets of {0..Size-1}
    // Cs... holds the currently included components in ascending order.
    template<std::size_t Size, std::size_t I = 0, typename... Cs>
    auto emplace_combinations() -> void
    {
        if constexpr (I == Size)
        {
            if constexpr (sizeof...(Cs) > 0)
            {
                auto _ = _catalog.ensure_of(component_bitset_of<Cs...>());
            }
        }
        else
        {
            // Case 1: skip I
            emplace_combinations<Size, I + 1, Cs...>();
            // Case 2: include I
            emplace_combinations<Size, I + 1, Cs..., testing::component<I>>();
        }
    }

    schema _schema{testing::scene<"component 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15">::make_schema()};
    catalog _catalog{_schema};
};

TEST_CASE_FIXTURE(fixture, "catalog::ensure_of: create and retrieve table index matching components")
{
    component_bitset components = component_bitset_of<testing::component<1>, testing::component<2>>();

    CHECK(_catalog.empty());

    auto first_idx = _catalog.ensure_of(components);
    auto second_idx = _catalog.ensure_of(components);

    CHECK_EQ(first_idx, second_idx);
    CHECK_EQ(_catalog.size(), 1u);

    const auto& table = _catalog.at(first_idx);
    CHECK_EQ(table.components(), components);
}

TEST_CASE_FIXTURE(fixture, "catalog: trailing zero bits do not change table identity")
{
    const auto components = component_bitset_of<testing::component<0>>();
    auto padded = components;
    const auto extra = GENERATE(component_bitset::size_type{1}, component_bitset::bits_per_block * 3, component_bitset::inplace_capacity + component_bitset::bits_per_block);
    padded.resize(components.size() + extra);

    const auto index = _catalog.ensure_of(padded);
    REQUIRE_NE(index, catalog::npos);
    CHECK_EQ(_catalog.at(index).components(), components);
    CHECK_EQ(_catalog.index_of(components), index);
    CHECK_EQ(_catalog.index_of(padded), index);
    CHECK_EQ(_catalog.ensure_of(components), index);
    CHECK_EQ(_catalog.size(), 1u);
}

TEST_CASE_FIXTURE(fixture, "catalog::index_of: returns npos for non-existing table")
{
    component_bitset components = component_bitset_of<testing::component<3>, testing::component<4>>();

    CHECK_EQ(_catalog.index_of(components), _catalog.npos);
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: match tables by components")
{
    emplace_combinations<3>();

    component_bitset required{GENERATE(
        component_bitset_of<testing::component<0>, testing::component<1>>(),
        component_bitset_of<testing::component<0>, testing::component<2>>(),
        component_bitset_of<testing::component<1>, testing::component<2>>())};

    std::vector<std::size_t> matched_tables;
    _catalog.for_each(required, [&matched_tables](std::size_t idx, const auto& table [[maybe_unused]]) {
        matched_tables.push_back(idx);
    });

    std::vector<std::size_t> expected_tables{
        _catalog.index_of(required),
        _catalog.index_of(component_bitset_of<testing::component<0>, testing::component<1>, testing::component<2>>())};

    CHECK(std::ranges::is_permutation(matched_tables, expected_tables));
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: required none matches all tables")
{
    emplace_combinations<2>();

    component_bitset required; // empty

    std::vector<std::size_t> matched_tables;
    _catalog.for_each(required, [&matched_tables](std::size_t idx, const auto& table [[maybe_unused]]) {
        matched_tables.push_back(idx);
    });

    std::vector<std::size_t> expected_tables{
        _catalog.index_of(component_bitset_of<testing::component<0>>()),
        _catalog.index_of(component_bitset_of<testing::component<1>>()),
        _catalog.index_of(component_bitset_of<testing::component<0>, testing::component<1>>())};
    CHECK(std::ranges::is_permutation(matched_tables, expected_tables));
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: required none matches no tables when catalog empty")
{
    component_bitset required; // empty

    std::vector<std::size_t> matched_tables;
    _catalog.for_each(required, [&matched_tables](std::size_t idx, const auto& table [[maybe_unused]]) {
        matched_tables.push_back(idx);
    });

    CHECK(matched_tables.empty());
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: no matches when required component absent")
{
    emplace_combinations<2>();

    component_bitset required{component_bitset_of<testing::component<2>>()};

    bool found = false;
    _catalog.for_each(required, [&found](std::size_t idx [[maybe_unused]], const auto& table [[maybe_unused]]) {
        found = true;
    });

    CHECK_FALSE(found);
}

TEST_CASE("catalog::for_each: an empty schema cannot match a required component")
{
    const auto types = schema::builder{}.build();
    catalog tables{types};
    bool found = false;

    tables.for_each(component_bitset_of<testing::component<0>>(), [&](std::size_t, const table&) { found = true; });

    CHECK_FALSE(found);
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: a required component outside the schema range rules out an otherwise matching table")
{
    auto required = component_bitset_of<testing::component<0>>();
    _catalog.ensure_of(required);
    required.set_safe(_schema.component_range());
    bool found = false;

    _catalog.for_each(required, [&](std::size_t, const table&) { found = true; });

    CHECK_FALSE(found);
}

TEST_CASE_FIXTURE(fixture, "catalog::for_each: matches after capacity growth")
{
    // 9 components -> 2^9 - 1 = 511 tables (> 256 inplace capacity)
    emplace_combinations<9>();

    // Require two components -> 2^(9-2) = 128 matches
    component_bitset required{component_bitset_of<testing::component<0>, testing::component<1>>()};

    std::size_t count = 0;

    _catalog.for_each(required, [&count](std::size_t idx [[maybe_unused]], const auto& table [[maybe_unused]]) {
        ++count;
    });

    CHECK_EQ(count, 128u);
}

}} // namespace ant::detail
