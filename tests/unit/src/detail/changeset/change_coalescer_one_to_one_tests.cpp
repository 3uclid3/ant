#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>

#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "coalescer_fixture.hpp"
#include "testing/expect_assert.hpp"

namespace ant::detail { namespace {

constexpr testing::scene_text assignment_schema{"relation assignment one:driver one:vehicle\n"};
using assignment = testing::scene<assignment_schema>::relation<"assignment">;
using driver = assignment::first_role;
using vehicle = assignment::second_role;

template<testing::scene_text Text>
using assignment_fixture = coalescer_fixture<testing::scene<assignment_schema + Text>>;

using one_to_one_fixture = assignment_fixture<R"(
    entity first
    entity second
)">;

using competing_fixture = assignment_fixture<R"(
    entity first
    entity second
    entity competitor
)">;

using assigned_fixture = assignment_fixture<R"(
    entity a
    entity b
    entity second
    link assignment a b
)">;

using driver_member = relation_member<assignment, driver>;
using vehicle_member = relation_member<assignment, vehicle>;

auto check_assignment(const auto& ctx, coalesced_changes& changes) -> void;

auto check_assignment(const auto& ctx, coalesced_changes& changes) -> void
{
    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());

    auto check_member = [&](entity owner, entity partner, auto member) {
        using Member = decltype(member);

        auto it = std::ranges::find(changes.entities, owner, &coalesced_entity_change::entity);
        REQUIRE_NE(it, changes.entities.end());

        CHECK_EQ(it->logical_attach_components, component_bitset_of<Member>());
        REQUIRE_EQ(it->ctors.size(), 1);

        auto& ctor = it->ctors.front();
        REQUIRE_EQ(ctor.meta, &ctx.storage.schema.template meta_of<Member>());

        REQUIRE(ctor.fn);
        ctor.fn(&member);
        CHECK_EQ(member.related, partner);
    };

    check_member(ctx.entities.first, ctx.entities.second, relation_member<assignment, driver>{});
    check_member(ctx.entities.second, ctx.entities.first, relation_member<assignment, vehicle>{});
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: linking two fresh entities constructs reciprocal one-to-one memberships")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the first endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.first);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.first);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: destroying the second endpoint after consuming a one-to-one link discards the whole link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.second);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.second);
    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the first endpoint")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.competitor);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: the first one-to-one link wins a conflict at the second endpoint")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);
    auto changes = coalesce();

    check_assignment(*this, changes);
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: unlinking the winner does not revive a competing vehicle")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.competitor);
    coalescer.consume(accumulator);

    accumulator.emplace_unlink<assignment, vehicle, driver>(entities.second, entities.first);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: unlinking the winner does not release its vehicle to a later driver")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);

    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(competing_fixture, "change_coalescer::coalesce: destroying the winner does not revive a rejected one-to-one link")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.competitor, entities.second);
    coalescer.consume(accumulator);

    accumulator.emplace_destroy(entities.first);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: a one-to-one link is not replayed in the next round")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);
    const auto changes = coalesce();
    REQUIRE_EQ(changes.entities.size(), 2);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: repeating an existing one-to-one link produces no changes")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: one-to-one replacement retains the driver in place")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.second);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    auto changes = coalesce();

    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, entities.a);
    CHECK_EQ(update.partner, entities.second);
    CHECK_EQ(update.relation_member, component_indexer::get<driver_member>());
    REQUIRE_EQ(changes.entities.size(), 2);
    const auto old = std::ranges::find(changes.entities, entities.b, &coalesced_entity_change::entity);
    REQUIRE_NE(old, changes.entities.end());
    CHECK_EQ(old->logical_detach_components, component_bitset_of<vehicle_member>());
    CHECK_EQ(construct_member<vehicle_member>(storage.schema, changes, entities.second).related, entities.a);
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: one-to-one replacement retains the vehicle after driver destruction")
{
    accumulator.emplace_destroy(entities.a);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.second, entities.b);
    auto changes = coalesce();

    REQUIRE_EQ(changes.relation_one_end_changes.size(), 1);
    const auto& update = changes.relation_one_end_changes.front();
    CHECK_EQ(update.owner, entities.b);
    CHECK_EQ(update.partner, entities.second);
    CHECK_EQ(update.relation_member, component_indexer::get<vehicle_member>());
    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(construct_member<driver_member>(storage.schema, changes, entities.second).related, entities.b);
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink detaches both memberships of an existing one-to-one pair")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink overrides a pending link for an existing one-to-one pair")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    for (const auto& change : changes.entities)
    {
        CHECK(change.ctors.empty());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlinking the winner detaches a repeated stored pair without reassignment")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.b);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.second);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(std::ranges::is_permutation(changes.entities, std::array{entities.a, entities.b}, {}, &coalesced_entity_change::entity));
    for (const auto& change : changes.entities)
    {
        CHECK(change.logical_attach_components.none());
        CHECK_EQ(change.logical_detach_components, change.entity == entities.a ? component_bitset_of<driver_member>() : component_bitset_of<vehicle_member>());
    }
}

TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: unlink ignores a mismatched one-to-one partner")
{
    accumulator.emplace_unlink<assignment, driver, vehicle>(entities.a, entities.second);
    CHECK(coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when link is consumed first")
{
    change_accumulator unlink{storage.schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);

    coalescer.consume(accumulator);
    coalescer.consume(unlink);

    CHECK(coalescer.coalesce().empty());
}

TEST_CASE_FIXTURE(one_to_one_fixture, "change_coalescer::coalesce: unlink suppresses a fresh one-to-one link when unlink is consumed first")
{
    change_accumulator unlink{storage.schema};
    unlink.emplace_unlink<assignment, driver, vehicle>(entities.first, entities.second);
    accumulator.emplace_link<assignment, driver, vehicle>(entities.first, entities.second);

    coalescer.consume(unlink);
    CHECK(coalesce().empty());
}

#if ANT_ASSERT_ENABLED
TEST_CASE_FIXTURE(assigned_fixture, "change_coalescer::coalesce: replacing an occupied one-to-one endpoint requires unlinking")
{
    accumulator.emplace_link<assignment, driver, vehicle>(entities.a, entities.second);
    testing::expect_assert([&] { coalesce(); }, "Endpoint already linked to a different partner");
}
#endif

}} // namespace ant::detail
