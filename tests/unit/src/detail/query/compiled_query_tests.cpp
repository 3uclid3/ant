#include <ant/detail/query/compiled_query.hpp>
#include <doctest/doctest.h>

#include <iterator>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/query.hpp>

#include "testing/scene_backend.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

TEST_CASE("query_compiler::compile: supports sequential query construction")
{
    using scene = testing::scene<R"(
        entity matching 0
        entity excluded 0 1
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>, exclude<testing::component<1>>>;

    compiled_query<signature> cq;
    cq.compile(storage.catalog);

    query query = cq.query();
    CHECK(query.row(entities.matching).has_value());
    CHECK_EQ(std::distance(query.begin(), query.end()), 1u);
}

TEST_CASE("query_compiler::recompile: recompiles query when catalog changes")
{
    using scene = testing::scene<R"(
        component 1
        entity initial 0
    )">;
    auto [storage, entities] = scene_store<scene>{};

    using signature = query_signature<testing::component<0>>;

    compiled_query<signature> cq;
    cq.compile(storage.catalog);

    const auto epoch = cq.epoch();

    testing::scene<"entity added 0 1">::setup(scene_backend{storage.schema, storage.entities, storage.catalog});

    cq.compile(storage.catalog);

    CHECK_NE(cq.epoch(), epoch);
}

}} // namespace ant::detail
