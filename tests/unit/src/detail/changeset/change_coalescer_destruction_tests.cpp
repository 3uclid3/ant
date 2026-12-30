#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "coalescer_fixture.hpp"

namespace ant::detail { namespace {

TEST_CASE("change_coalescer::coalesce: destroying a parent detaches the surviving child's membership")
{
    parenthood_fixture<R"(
        entity owner 0
        entity survivor 0
        link parenthood owner survivor
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.owner);

    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, ctx.entities.survivor);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<child_member>());
    CHECK_EQ(changes.entities.front().new_table_index, ctx.storage.catalog.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE("change_coalescer::coalesce: destroyed siblings share one removal plan while another child survives")
{
    parenthood_fixture<R"(
        entity owner 0
        entity a 0
        entity b 0
        entity remaining 0
        link parenthood owner a
        link parenthood owner b
        link parenthood owner remaining
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.a);
    ctx.accumulator.emplace_destroy(ctx.entities.b);

    const auto changes = ctx.coalesce();

    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    const auto& update = changes.relation_many_end_changes.front();
    CHECK_EQ(update.owner, ctx.entities.owner);
    CHECK_EQ(update.relation_member, component_indexer::get<parent_member>());
    CHECK(update.inserts.empty());
    REQUIRE_EQ(update.removes.size(), 2);
    CHECK(std::ranges::contains(update.removes, ctx.entities.a));
    CHECK(std::ranges::contains(update.removes, ctx.entities.b));
    CHECK(update.update != nullptr);
}

TEST_CASE("change_coalescer::coalesce: destroying the last child detaches the surviving parent's membership")
{
    parenthood_fixture<R"(
        entity owner 0
        entity last 0
        link parenthood owner last
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.last);

    const auto changes = ctx.coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, ctx.entities.owner);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<parent_member>());
    CHECK_EQ(changes.entities.front().new_table_index, ctx.storage.catalog.ensure_of(component_bitset_of<testing::component<0>>()));
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE("change_coalescer::coalesce: destroying both endpoints skips relationship updates")
{
    parenthood_fixture<R"(
        entity owner 0
        entity e 0
        link parenthood owner e
    )">
        ctx;

    ctx.accumulator.emplace_destroy(ctx.entities.owner);
    ctx.accumulator.emplace_destroy(ctx.entities.e);

    const auto changes = ctx.coalesce();

    CHECK_EQ(changes.destroy_entities.size(), 2);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

}} // namespace ant::detail
