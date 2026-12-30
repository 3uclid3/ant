#include <ant/type_indexer.hpp>
#include <doctest/doctest.h>

#include <concepts>

#include <ant/component/component_index.hpp>
#include <ant/rel.hpp>
#include <ant/relation/relation_index.hpp>

namespace ant { namespace {

template<typename Indexer, typename T>
concept can_index = requires { Indexer::template get<T>(); };

struct position
{};

struct parenthood : rel<one<struct parent>, many<struct child>>
{};

static_assert(can_index<component_indexer, position>);
static_assert(!can_index<component_indexer, parenthood>);
static_assert(can_index<relation_indexer, parenthood>);
static_assert(!can_index<relation_indexer, position>);

static_assert(std::same_as<decltype(component_indexer::get<position>()), component_index>);
static_assert(std::same_as<decltype(relation_indexer::get<parenthood>()), relation_index>);

TEST_CASE("basic_type_indexer: each tag assigns indices in its own order")
{
    using first = basic_type_indexer<struct first_tag>;
    using second = basic_type_indexer<struct second_tag>;

    CHECK_EQ(first::get<int>(), 0u);
    CHECK_EQ(first::get<float>(), 1u);
    CHECK_EQ(second::get<float>(), 0u);
    CHECK_EQ(second::get<int>(), 1u);
}

TEST_CASE("basic_type_indexer: repeated lookups return the original index")
{
    using indexer = basic_type_indexer<struct stable_tag>;
    const auto index = indexer::get<int>();
    CHECK_NE(indexer::get<float>(), index);
    CHECK_EQ(indexer::get<int>(), index);
}

}} // namespace ant
