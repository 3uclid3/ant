#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>

#include "coalescer_fixture.hpp"
#include "testing/expect_assert.hpp"

namespace ant::detail { namespace {

#if ANT_ASSERT_ENABLED
TEST_CASE("change_coalescer::consume: rejects an accumulator from another schema before clearing it")
{
    using scene = testing::scene<"component 0">;
    coalescer_fixture<scene> ctx;
    const auto other = scene::make_schema();
    change_accumulator foreign{other};
    foreign.emplace_set<testing::component<0>>(42);
    testing::expect_assert([&] { ctx.coalescer.consume(foreign); }, "accumulator belongs to another database");
    CHECK_EQ(foreign.size(), 1);
    CHECK(ctx.coalescer.coalesce().empty());
}
#endif

TEST_CASE("change_coalescer::coalesce: destroy entities")
{
    coalescer_fixture<testing::scene<"entity e0\nentity e1">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);
    ctx.accumulator.emplace_destroy(ctx.entities.e1);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 2);
    CHECK(std::ranges::any_of(changes.destroy_entities, [&ctx](const auto& change) { return change.entity == ctx.entities.e0; }));
    CHECK(std::ranges::any_of(changes.destroy_entities, [&ctx](const auto& change) { return change.entity == ctx.entities.e1; }));
}

TEST_CASE("change_coalescer::coalesce: destroy prevents any changes on the entity")
{
    coalescer_fixture<testing::scene<"component 0\nentity e0">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, ctx.entities.e0);
}

TEST_CASE("change_coalescer::coalesce: attach")
{
    coalescer_fixture<testing::scene<"component 0 1\nentity e0">> ctx;

    component_bitset expected;
    expected.set_safe(ctx.storage.schema.meta_of<testing::component<0>>().index);
    expected.set_safe(ctx.storage.schema.meta_of<testing::component<1>>().index);

    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<1>>(ctx.entities.e0, 42);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.ensure_of(expected));
    CHECK_EQ(coalesced_e.logical_attach_components, expected);
    CHECK(coalesced_e.logical_detach_components.none());

    REQUIRE_EQ(coalesced_e.ctors.size(), 2);
    CHECK_EQ(coalesced_e.ctors[0].meta, &ctx.storage.schema.meta_of<testing::component<0>>());
    CHECK_EQ(coalesced_e.ctors[1].meta, &ctx.storage.schema.meta_of<testing::component<1>>());
}

TEST_CASE("change_coalescer::coalesce: detach")
{
    coalescer_fixture<testing::scene<"entity e0 0 1 2">> ctx;

    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<1>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.index_of(component_bitset_of<testing::component<2>>()));
    CHECK(coalesced_e.logical_attach_components.none());
    CHECK_EQ(coalesced_e.logical_detach_components, component_bitset_of<testing::component<0>, testing::component<1>>());
}

TEST_CASE("change_coalescer::coalesce: reports only effective component changes")
{
    coalescer_fixture<testing::scene<"component 1\nentity e0 0">> ctx;

    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_detach<testing::component<1>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK(changes.entities[0].logical_attach_components.none());
    CHECK(changes.entities[0].logical_detach_components.none());
}

TEST_CASE("change_coalescer::coalesce: destroying an entity detaches all its components")
{
    coalescer_fixture<testing::scene<"entity e0 0 2">> ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities[0].entity, ctx.entities.e0);
    CHECK_EQ(changes.destroy_entities[0].logical_detach_components, component_bitset_of<testing::component<0>, testing::component<2>>());
}

TEST_CASE("change_coalescer::coalesce: detach prevent attach")
{
    coalescer_fixture<testing::scene<"entity e0 0 1 2">> ctx;

    ctx.accumulator.emplace_detach<testing::component<0>>(ctx.entities.e0);
    ctx.accumulator.emplace_attach<testing::component<0>>(ctx.entities.e0);

    coalesced_changes changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    const coalesced_entity_change& coalesced_e = changes.entities.back();

    CHECK_EQ(coalesced_e.entity, ctx.entities.e0);
    CHECK_EQ(coalesced_e.new_table_index, ctx.storage.catalog.index_of(component_bitset_of<testing::component<1>, testing::component<2>>()));
}

TEST_CASE("change_coalescer::coalesce: set env")
{
    coalescer_fixture<testing::scene<"component 0 1">> ctx;

    ctx.accumulator.emplace_set<testing::component<0>>();
    ctx.accumulator.emplace_set<testing::component<1>>(42);

    coalesced_changes changes = ctx.coalesce();

    CHECK_EQ(changes.set_envs.size(), 2);
    CHECK(std::ranges::any_of(changes.set_envs, [&ctx](const auto& change) { return change.ctor.meta == &ctx.storage.schema.meta_of<testing::component<0>>(); }));
    CHECK(std::ranges::any_of(changes.set_envs, [&ctx](const auto& change) { return change.ctor.meta == &ctx.storage.schema.meta_of<testing::component<1>>(); }));
}

TEST_CASE("change_coalescer::coalesce: unset env")
{
    coalescer_fixture<testing::scene<"component 0 1">> ctx;

    ctx.accumulator.emplace_unset<testing::component<0>>();
    ctx.accumulator.emplace_unset<testing::component<1>>();

    coalesced_changes changes = ctx.coalesce();

    vector<coalesced_unset_change> expected{{{.meta = &ctx.storage.schema.meta_of<testing::component<0>>()}, {.meta = &ctx.storage.schema.meta_of<testing::component<1>>()}}};
    CHECK(std::ranges::is_permutation(changes.unset_envs, expected, [](const auto& lhs, const auto& rhs) { return lhs.meta == rhs.meta; }));
}

TEST_CASE("change_coalescer::coalesce: unset prevent set env")
{
    coalescer_fixture<testing::scene<"component 0">> ctx;

    ctx.accumulator.emplace_unset<testing::component<0>>();
    ctx.accumulator.emplace_set<testing::component<0>>();

    coalesced_changes changes = ctx.coalesce();

    CHECK(changes.set_envs.empty());

    REQUIRE_EQ(changes.unset_envs.size(), 1);
    CHECK_EQ(changes.unset_envs[0].meta, &ctx.storage.schema.meta_of<testing::component<0>>());
}

}} // namespace ant::detail
