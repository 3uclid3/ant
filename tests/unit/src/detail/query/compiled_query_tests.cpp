#include <ant/detail/query/compiled_query.hpp>
#include <doctest/doctest.h>

#include <iterator>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/query.hpp>

#include "testing/scene_backend.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

using testing::component;

TEST_CASE("compiled_query::compile: sequential queries retain independent table and column mappings")
{
    using scene = testing::scene<R"(
        entity matching 0=3
        entity excluded 0=5 1=7
    )">;
    auto [storage, entities] = scene_store<scene>{};

    compiled_query<query_signature<component<0>, exclude<component<1>>>> filtered{storage.catalog};
    compiled_query<query_signature<component<1>, component<0>>> reversed{storage.catalog};
    compiled_query<query_signature<component<0>, component<1>*>> optional{storage.catalog};

    auto first = filtered.query();
    REQUIRE_EQ(std::ranges::distance(first), 1);
    CHECK_EQ((*first.begin()).entity(), entities.matching);
    CHECK_EQ((*first.begin()).get<component<0>>().value, 3u);

    auto second = reversed.query();
    REQUIRE_EQ(std::ranges::distance(second), 1);
    CHECK_EQ((*second.begin()).entity(), entities.excluded);
    CHECK_EQ((*second.begin()).get<component<1>>().value, 7u);
    CHECK_EQ((*second.begin()).get<component<0>>().value, 5u);

    auto third = optional.query();
    REQUIRE_EQ(std::ranges::distance(third), 2);
    auto matching = third.row(entities.matching);
    auto excluded = third.row(entities.excluded);
    REQUIRE(matching.has_value());
    REQUIRE(excluded.has_value());
    CHECK_FALSE(matching->has<component<1>>());
    REQUIRE(excluded->has<component<1>>());
    CHECK_EQ(excluded->get<component<1>>()->value, 7u);
}

TEST_CASE("compiled_query::compile: refreshes the mapping only when the catalog changes")
{
    using scene = testing::scene<R"(
        component 1
        entity initial 0
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<component<0>, component<1>*>;

    compiled_query<signature> cq;
    REQUIRE(cq.compile(storage.catalog));
    CHECK_FALSE(cq.compile(storage.catalog));

    const auto epoch = cq.epoch();

    const auto next = testing::scene<"entity added 0 1=42">::setup(scene_backend{storage.schema, storage.entities, storage.catalog});
    CHECK_FALSE(cq.query().row(next.added).has_value());

    REQUIRE(cq.compile(storage.catalog));
    CHECK_NE(cq.epoch(), epoch);
    CHECK_FALSE(cq.compile(storage.catalog));
    CHECK(cq.query().row(entities.initial).has_value());
    auto row = cq.query().row(next.added);
    REQUIRE(row.has_value());
    REQUIRE(row->has<component<1>>());
    CHECK_EQ(row->get<component<1>>()->value, 42u);
}

}} // namespace ant::detail
